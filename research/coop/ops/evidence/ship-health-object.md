# The object returned by `sub_1038330(entity, 0)` — what the code proves

Session 2026-11-08, IDA session `7f0670e4`, `AC4BFSP.exe.i64` (imagebase 0x400000).
Everything below is quoted from `decompile`/`disasm` of that database. Anything not quoted is
labelled **UNPROVEN**.

**Bottom line**

1. The selection path contains **no class-id compare and no vtable compare**. There is no
   `sub_A1D0D0`-style id test, no immediate id, and no `cmp reg, offset vtable`. The object is
   reached **structurally**: `component[+0x0C]` (a second vtable embedded in the component) →
   its slot 3 → `*(result + 0x64)`. So "which component class" is answered by *position*, not by
   class identity.
2. The returned object's class is therefore **still UNPROVEN**. What is proven is its interface:
   vtable slots `0x198`, `0x19C` (bools), `0x1B4` (the value, returned in `st0`/float),
   `0x1B8` (a second value, used as the divisor for a percentage), plus `0x7C`, `0x8C`,
   `0x14`, and a 16-bit pair at `+0x2C`/`+0x2E`.
3. The `+0x1B4` **write site was not found**: without the class/vtable the field offset inside the
   getter could not be read, so no setter could be matched. `NO SETTER FOUND` (see UNPROVEN).

---

## 1. `sub_1038330` (0x1038330) — the selector

Decompiled body (Hex-Rays, `include_addresses=false`), verbatim:

```c
int __usercall sub_1038330@<eax>(int a1@<ebx>, int a2@<edi>, int a3, char a4)
{
  ...
  if ( !a3 )
    return 0;
  sub_FA3AA0(&v16);
  if ( a4 )
  {
    (*(void (__thiscall **)(int, int **, int))(*(_DWORD *)a3 + 104))(a3, &v16, 1);
  }
  else
  {
    v15 = &v16;
    sub_79B5E0();
    sub_525590(a3);
  }
  v14 = a1;
  v5 = v16;
  v13 = a2;
  v18 = &v16[HIWORD(v17)];
  if ( v16 == v18 )
  {
LABEL_13:
    ... /* releases v16 through sub_80AC30 / dword_2AC40F0 vtbl+20 */
    return 0;
  }
  else
  {
    while ( 1 )
    {
      if ( !a4
        || (v6 = *v5,
            v7 = sub_79B5E0(),
            v8 = (*(int (__thiscall **)(int, int, int, int **))(*(_DWORD *)v6 + 20))(v6, v13, v14, v15),
            v9 = *(unsigned __int16 *)(v8 + 46) - *((unsigned __int16 *)v7 + 23),
            ((unsigned __int8)(((*((unsigned __int16 *)v7 + 22) - *(unsigned __int16 *)(v8 + 44)) >> 31)
                             | ~(((*((unsigned __int16 *)v7 + 22) - *(unsigned __int16 *)(v8 + 44))
                                | (*(unsigned __int16 *)(v8 + 44) - *((unsigned __int16 *)v7 + 22))) >> 31))
           & (unsigned __int8)((v9 >> 31) | ~((v9 | -v9) >> 31))
           & 1) != 0) )
      {
        v10 = (*(int (__thiscall **)(int))(*(_DWORD *)(*v5 + 12) + 12))(*v5 + 12);
        v11 = *(_DWORD *)(v10 + 100);
        if ( v11 )
        {
          if ( (unsigned __int8)sub_101A430(*(_DWORD *)(v10 + 100)) )
            break;
        }
      }
      if ( ++v5 == v18 )
      {
        v5 = v16;
        goto LABEL_13;
      }
    }
    ... /* release v16 */
    return v11;
  }
}
```

Reading of the two paths (both quoted above):

- `a4 != 0`: the container `v16` is filled by the **entity's own virtual slot 0x68** —
  `(*(vtbl + 104))(a3, &v16, 1)` (104 = 0x68). Then every entry is additionally gated by the
  spatial test on `entry->vtbl[0x14]()` vs the `sub_79B5E0()` global.
- `a4 == 0` (**our call, `sub_1038330(target, 0)`**): the container is filled by `sub_525590(a3)`,
  and — because the gate is `if ( !a4 || (...predicate...) )` — **the spatial predicate is skipped
  entirely**. Every entry in `v16` reaches the `v10/v11` extraction.

The extraction is identical in both modes and is the answer to "what class":

```c
v10 = (*(int (__thiscall **)(int))(*(_DWORD *)(*v5 + 12) + 12))(*v5 + 12);  /* (component+0x0C)->vtbl[3] */
v11 = *(_DWORD *)(v10 + 100);                                               /* *(v10 + 0x64) */
if ( v11 && sub_101A430(v11) ) break;
return v11;
```

So the returned object is `*( (component + 0x0C)->vtbl[3]() + 0x64 )`, and it must additionally
pass `sub_101A430`. `*v5` is a **component pointer** taken from the entity component array
(next section), and `component + 0x0C` is a **second vtable inside the component** (the code reads
`*(_DWORD *)(*v5 + 12)` as a vtable pointer and calls `[vtable+12]`, i.e. slot 3 — it is not a
dereferenced pointer-to-object).

## 2. `sub_525590` (0x525590) — where the candidate list comes from

Hex-Rays fails on this function; disassembly quoted (`disasm`, 0x525590):

```
525590  push ebp / mov ebp, esp / sub esp, 8
525596  mov eax, [ebp+8]                 ; key argument
525599  push ebx
52559a  push 0
52559c  push eax                         ; key
52559d  movzx eax, word ptr [ecx+66h]    ; component COUNT at entity+0x66  (u16)
5255a1  lea edx, [ebp+8]
5255a4  push edx
5255a5  mov edx, [ecx+60h]               ; component ARRAY at entity+0x60
5255a8  lea eax, [edx+eax*4]             ; end = array + count*4
5255ab  push eax
5255ac  push edx                         ; begin
5255ad  lea edx, [ebp-8]
5255b0  push edx
5255b1  call sub_521370                  ; lower_bound(begin,end,key)
5255b6  mov ebx, [ebp-8]                 ; returned iterator
...
5255c6  movzx edx, word ptr [esi+6]      ; destination.count (u16)
5255ca  mov ecx, [esi+4]
5255cd  mov eax, [ebx]                   ; *it  == component pointer
...
525614  add ebx, 4
525617  mov [esi+6], ax                  ; destination.count++
52561b  mov [ecx+eax*4-4], edx            ; destination[i] = component pointer
52561f  cmp ebx, [ebp-4]
525622  jnz short loc_5255C6
```

`[ecx+0x60]` / `movzx [ecx+0x66]` is exactly the live-measured ship layout
(`ops/evidence/ship-components-live.md`: "component array at `+0x60` / count at `+0x66`"). The
elements appended to the destination are the **component pointers themselves** (`mov eax,[ebx]`
→ stored), not ids and not copies.

## 3. `sub_521370` (0x521370) — the ordering key

Disassembly (0x521370), the comparison callback:

```
521393  mov ecx, [edi+esi*4]      ; mid element
521396  mov edx, [ecx]            ; component vtable
52138c  mov eax, [ebp+14h]        ; &key
52138f  mov eax, [eax]            ; key value
52139b  push eax                  ; -> passed to the virtual
52139c  mov eax, [edx+14h]        ; slot 0x14
52139f  call eax                  ; component->vtbl[0x14](key)
5213a1  push eax                  ; result
5213a5  call sub_512390           ; comparison(result, key)
```

So the component array is ordered by the value returned from **component vtable slot `0x14`**, and
`sub_525590` appends the `[begin, lower_bound)` range. No class id is consulted: the only thing
that distinguishes components here is the *numeric key* from slot 0x14.

## 4. `sub_101A430` (0x101A430) — the only accept-test

Hex-Rays fails; full body quoted (`disasm`, 0x101A430 — 29 instructions, `retn` at 0x101A487):

```
push esi / push edi
mov esi, ecx
call sub_13DC6F0            ; returns global off_29559BC  (see below)
mov edi, eax
mov eax, [esi]
mov edx, [eax+14h]          ; obj->vtbl[0x14]
mov ecx, esi
call edx
movzx esi, word ptr [eax+2Ch]   ; obj_slot5[0x2C]
movzx edx, word ptr [eax+2Eh]   ; obj_slot5[0x2E]
movzx ecx, word ptr [edi+2Ch]   ; global[0x2C]
movzx edi, word ptr [edi+2Eh]   ; global[0x2E]
sub ecx, esi  ...  (sign trick on x = global[0x2C]-obj[0x2C])
sub edx, edi  ...  (sign trick on y = obj[0x2E]-global[0x2E])
and ecx, eax
and cl, 1
cmp cl, 1
xor eax, eax
setz al
retn
```

The `(v | -v) >> 31` / `not` / `or` idiom decodes to "1 iff the difference is `<= 0`", so the
function returns `1` iff

```
global[0x2C] <= obj->vtbl[0x14]()[0x2C]   AND   obj->vtbl[0x14]()[0x2E] <= global[0x2E]
```

i.e. a **two-coordinate range test against a global singleton**. (The *meaning* of those 16-bit
fields — cell / sector / LOD index — is **UNPROVEN**; nothing in this path names them.)

`sub_13DC6F0` is a nullary global getter, decompiled verbatim:

```c
void *sub_13DC6F0()  {  return off_29559BC;  }
```

and the other global, used by `sub_79B5E0` (0x79B5E0), verbatim:

```c
_UNKNOWN ****sub_79B5E0()  {  return off_27AF364;  }
```

`get_global_value(off_27AF364)` = `0x27afef0`. Note this **corrects the dispatch's premise**: both
"getters" take no entity at all — they return fixed globals, and the entity never flows into them.

## 5. What this means for "which of the 23 components"

**The selector does not pick a component class.** For `mode == 0` it takes the first element of
the `lower_bound` range over `entity+0x60` (ordered by component slot 0x14) whose
`(component+0x0C)->vtbl[3]()` result has a non-null `+0x64` that passes `sub_101A430`. There is no
per-class filter anywhere, so the question "which of the live ship's 23 ids" is not answerable from
this function: **any** component whose embedded sub-object at `+0x0C` yields a non-null `+0x64`
qualifies, and the array order (the slot-0x14 key) decides which one wins.

Corollary (evidence-based, not a guess): the object at `+0x64` is **not one of the 23 components** —
it is reached *through* a component, so its class id is not in `ship-components-live.md`'s table.

## 6. The consumer — `sub_1913100` (0x1913100), quoted

```c
case 3:
  v7 = (*(int (__thiscall **)(int *, _DWORD))(*a1 + 92))(a1, 0);        /* +0x5C: get target */
  result = sub_1038330(v7);
  if ( result )
  {
    v8 = *a1;
    v13 = ((double (__thiscall *)(int))*(_DWORD *)(*(_DWORD *)result + 436))(result);  /* 0x1B4 */
    result = (*(int (__thiscall **)(int *, _DWORD))(v8 + 104))(a1, LODWORD(v13));       /* 0x68 */
    *((_BYTE *)a1 + 16) = result;
  }
  break;
case 4:
  v9 = (*(int (__thiscall **)(int *, _DWORD))(*a1 + 92))(a1, 0);
  result = sub_1038330(v9);
  v10 = result;
  if ( result )
  {
    v11 = ((double (__thiscall *)(int, int))*(_DWORD *)(*(_DWORD *)result + 440))(result, a2); /* 0x1B8 */
    if ( v11 <= 0.0 ) v12 = 0;
    else { v15 = v11;
           v16 = ((double (__thiscall *)(int))*(_DWORD *)(*(_DWORD *)v10 + 436))(v10) / v15 * 100.0; /* 0x1B4 / 0x1B8 */
           v12 = v16; }
    result = (*(int (__thiscall **)(int *, float))(*a1 + 104))(a1, COERCE_FLOAT(LODWORD(v12)));
    *((_BYTE *)a1 + 16) = result;
  }
  break;
```

Proven from this body:

- slot `0x1B4` (436) is read as a **float returned in `st0`** (`double` in Hex-Rays because the
  function is `fld`-based; the value is then stored as a 32-bit float — `LODWORD(v13)` — into the
  condition via `a1->vtbl[0x68]`).
- slot `0x1B8` (440) takes one argument (`a2`, the other register parameter) and its value is a
  **divisor**: case 4 computes `slot1B4 / slot1B8 * 100.0` and clamps a non-positive divisor to 0.
  That is a "percent of max" shape.

Other callers, same getter, quoted:

```c
/* sub_113D7F0 (0x113D7F0) */
v4 = sub_1038330(a1, a2, a3, 0);
if ( v4 ) { *a4 = (int)((double (__thiscall *)(int))*(_DWORD *)(*(_DWORD *)v4 + 436))(v4); return 1; }
else if ( sub_6F5F70(a3) ) { *a4 = sub_1310500(a3); return 1; }
else { v6 = sub_1092CD0(a3, 0);
       if ( v6 ) { *a4 = (int)*(float *)(v6 + 364); return 1; }   /* +0x16C */
       else return 0; }

/* sub_1778D40 (0x1778D40) */
if ( *(a1+64)==1 && *(a1+68)==1 && *(a1+44)==1 )
    *(float *)(a1 + 84) = ((double (__thiscall *)(int))*(_DWORD *)(*(_DWORD *)v6 + 436))(v6);  /* cached at +0x54 */

/* sub_174ADE0 (0x174ADE0) — other slots of the same object */
v10 = (*(int (__thiscall **)(int))(*(_DWORD *)v6 + 140))(v6);   /* 0x8C */
v12 = (*(int (__thiscall **)(int))(v11 + 124))(v6);             /* 0x7C */
```

`sub_113D7F0` matters: when the object is missing it falls back to `sub_1092CD0(a3,0)+0x16C` — the
same quantity stored as a plain float at another offset in another class. That is consistent with
`0x1B4` being a health-like scalar, but it is an **inference, not a proof**.

## 7. Class identity — what was ruled out and what was not

`class_census.py` (run this session) gives the descriptor sizes:

```
     class id     size     base id  name
     91423769  0x000C4  0xCB0F23F4  WatercraftAttributes
   4185998771  0x00238  0x7FE3107E  GcLHealth
   1658752733  0x001B0  0x7FE3107E  GcLNavalHealth
   1078350312  0x00248  0xF98145B3  GclHealthCN            base=GcLHealth
```

`WatercraftAttributes` being 0xC4 bytes does **not** by itself exclude it (a vtable's length is
independent of the object size), and nothing in `sub_1038330` names it. The id also appears exactly
once in the image (`find_bytes "19 04 73 05"` → `0x28c150c`), i.e. only in its class descriptor —
which is what the existing notes already said (ids are never immediates). So:

- **owner class: UNPROVEN.** The path carries no class identity at all.
- `GcLHealth` (0x238) and `GcLNavalHealth` (0x1B0) are the only health-named classes whose size
  could hold the `0x1B4`/`0x1B8` **fields** (`GcLNavalHealth` 0x1B0 < 0x1B4, so if it were that
  class the getter would have to read an offset below 0x1B0; `GcLHealth` 0x238 fits both). This is
  a *size* argument, not proof of identity, and it assumes the getter's field equals the slot
  offset, which is **unverified**.

## 8. The `+0x1B4` write site

**NO SETTER FOUND.** The getter at slot `0x1B4` could not be located because its vtable could not
be reached without the class: the descriptor dump around the id match (`0x28c150c`) and the three
`GcLNavalHealth` id matches (`0x288c624`, `0x288c730`, `0x28907ec`) yielded no vtable pointer and
no ctor (the dwords found there do not resolve to functions; the `0x288c6xx` region contains
`openSSL\dso\win32` related string pointers, so those three id hits are probably not descriptors at
all). Consequently:

- the exact field read by the `0x1B4` getter (`*(float*)(obj+0xNN)`) **could not be read**, so a
  byte-level search for the matching store (`movss/fst [reg+NN]`) was not attempted;
- whether a write is reachable from damage (**UNPROVEN**), and no VA can be given.

## UNPROVEN

1. The class (id or name) of the object returned by `sub_1038330(entity,0)`.
2. The field offset inside the `0x1B4` getter (and therefore the object layout).
3. The `+0x1B4` writer / setter and any damage path into it.
4. Which of the 23 live component ids carries the `+0x0C` sub-object that resolves to this object.
5. Semantics of the `+0x2C`/`+0x2E` 16-bit pair and of the two globals (`off_27AF364`→`0x27AFEF0`,
   `off_29559BC`) — believed spatial/streaming, not shown.
6. Meaning of the first two register parameters (`a1@ebx`, `a2@edi`): they are only used in the
   `a4 != 0` branch, so they are irrelevant to our `mode == 0` call, but what they are is not shown.
7. `sub_11DDFE0` (condition case 2) was not decompiled; the slot it reads is unknown.

## Resume here (concrete, cheap)

- Get a vtable: find the ctor of the class that answers slot `0x1B4`. Best handle found this
  session: the object is `*((component+0x0C)->vtbl[3]() + 0x64)`, so a **live** dump on a ship of
  `*(component+0x0C)` (the second vtable at component `+0x0C`) for each of the 23 components, plus
  `*(v10+0x64)` and `*(v10+0x64)->vtbl`, settles the class in one probe (`[ShipDump]` extension).
- Statically: scan `.data` for the real descriptor of `GcLHealth`/`GcLNavalHealth` (the id dword
  followed 4 bytes later by a plausible `size` and 8 bytes before by a name pointer) and check
  whether a factory/ctor pointer sits next to it; a ctor gives the vtable, and the vtable gives
  slot `0x1B4`.
- Do **not** re-derive: `sub_1038330` also has 100+ call sites (first page: `0x10955e0`,
  `0x109b7ce`, `0x113d7fa`, `0x122935d`, `0x1913174`, `0x19131b0`, …) if more usage context is
  needed; `sub_113D7F0`, `sub_1778D40`, `sub_174ADE0`, `sub_199E0B0` were already read and are
  quoted above.
