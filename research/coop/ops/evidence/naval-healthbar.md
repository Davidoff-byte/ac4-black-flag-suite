# NavalHealthBarComponent — runtime read path (AC4BFSP.exe, IDB 9b4546e9)

All addresses are VAs in `AC4BFSP.exe` (image base 0x400000). Everything below is copied from the
IDB (Hex-Rays / `ida.disasm`) or the decompiled tree `C:\Users\Administrator\ac4-decomp`, and the tool
that produced it is stated per block. Nothing here is inferred except where it is explicitly marked
**UNPROVEN**.

---

## 1. 0x012C4310 — the NavalHealthBarComponent constructor

Hex-Rays **fails** on this address (`Decompilation failed at 0x12c4310` — IDB has no function there),
so the body is disassembly (`tools.ida.disasm`):

```
12c4310  push ebp
12c4311  mov ebp, esp
12c4313  push esi
12c4314  mov esi, [ebp+8]              ; esi = this   (note: this in [esp+4], not ecx)
12c4317  mov ecx, esi
12c4319  call sub_14C1AD0              ; base-class (AbstractHealthBarComponent) ctor
12c431e  xor eax, eax
12c4320  mov [esi+78h], eax            ; +0x78 = 0
12c4323  mov [esi+80h], al             ; +0x80 = 0 (byte)
12c4329  mov eax, 64h                  ; 100
12c432e  mov dword ptr [esi], offset off_26AC9C8   ; <<< vtable
12c4334  mov dword ptr [esi+7Ch], 1770h            ; +0x7C = 0x1770 (6000)
12c433b  mov [esi+84h], eax            ; +0x84 = 100
12c4341  mov [esi+88h], eax            ; +0x88 = 100
12c4347  mov dword ptr [esi+34h], 0Fh  ; +0x34 = 15
12c434e  pop esi
12c434f  pop ebp
12c4350  retn
```

So 0x012C4310 is a **constructor**, not a register/factory: it chains to the base ctor
`sub_14C1AD0`, then writes the class vtable **off_26AC9C8** to `this+0x00`.

Object size from the descriptor is 0x8C — every field written above (+0x78, +0x7C, +0x80 byte,
+0x84, +0x88, +0x34) is inside that size. `+0x7C = 0x1770` and `+0x84/+0x88 = 100` are initial
values; **their meaning is UNPROVEN** (could be max value / width / segment count).

(Descriptor 0x291AD4C = name→"NavalHealthBarComponent", base 0x494006D8, id 0x5FC84515,
size 0x8C — re-dumped this session with `dump_va.py`; the stated code pointer 0x291AD70 → 0x012C4310
was taken from the dispatch and lies 4 bytes past the window I dumped.)

---

## 2. vtable off_26AC9C8 (raw dump, `ops/tools/dump_va.py 0x26AC9C8 --len 0xC0`)

```
0x26AC9C8: 012C4360   +0x00  deleting destructor (sub_12C4360)
0x26AC9CC: 009F0AB0   +0x04
0x26AC9D0: 012B46B0   +0x08  thunk -> sub_F73820
0x26AC9D4: 012C4390   +0x0C  sub_12C4390 (uses off_2916CC4 + sub_A38120, then sub_14B5510)
0x26AC9D8: 01243A70   +0x10  (shared no-op)
0x26AC9DC: 012B46C0   +0x14  sub_12B46C0: `return off_2916CC4;`  (class/type object)
0x26AC9E0: 006C7780   +0x18
0x26AC9E4: 01311310   +0x1C  thunk -> sub_19A2000
0x26AC9E8: 01243A70   +0x20
0x26AC9EC: 01243A70   +0x24
0x26AC9F0: 0169EB60   +0x28
0x26AC9F4: 01243A70   +0x2C
0x26AC9F8: 006C7780   +0x30
0x26AC9FC: 017591A0   +0x34
0x26ACA00: 014043F0   +0x38
0x26ACA04: 017E7A60   +0x3C
0x26ACA08: 01426100   +0x40
0x26ACA0C: 014F1740   +0x44
0x26ACA10: 013079E0   +0x48
0x26ACA14: 007F3820   +0x4C
0x26ACA18: 007FFA90   +0x50
0x26ACA1C: 00804B40   +0x54
0x26ACA20: 007F77B0   +0x58
0x26ACA24: 007EFAD0   +0x5C
0x26ACA28: 007EFAE0   +0x60
0x26ACA2C: 014E6720   +0x64
0x26ACA30: 00804CC0   +0x68
0x26ACA34: 014F1770   +0x6C
0x26ACA38: 007FA550   +0x70
0x26ACA3C: 013097D0   +0x74
0x26ACA40: 012B4720   +0x78   <<< the refresh/read function, section 3
0x26ACA44: 005AB080   +0x7C
0x26ACA48: 008016C0   +0x80
...
```

---

## 3. The read function: sub_12B4720 (vtable+0x78)

Verbatim Hex-Rays (`tools.ida.decompile`, `include_addresses:false`). Also present in the tree as
`ac4-decomp\12B4720.c`.

```c
// 0x12B4720  sub_12B4720  size=0xa8
int __thiscall sub_12B4720(int this)
{
  int v2; // ecx
  int v3; // eax
  int result; // eax
  unsigned __int16 v5; // [esp+Eh] [ebp-2h]

  sub_14D6700();
  v2 = *(_DWORD *)(this + 40);          // this+0x28  (a handle/weak-ref, not a raw component)
  *(_BYTE *)(this + 128) = 0;           // this+0x80 = 0
  if ( v2 )
    v3 = sub_7EFA90();                  // ecx = v2 -> entity
  else
    v3 = 0;
  result = sub_193D8F0(v3);             // entity -> health/threshold object
  if ( result )
  {
    dword_2916CBC = (__int64)(*(float *)(result + 1376) * 100.0);   // 0x560
    dword_2916CC0 = (__int64)(100.0 * *(float *)(result + 1372));   // 0x55C
    return v5 | 0xC00;
  }
  else
  {
    dword_2916CBC = 33;
    dword_2916CC0 = 66;
  }
  return result;
}
```

Notes that are **facts**, not guesses:
* `sub_14D6700()` is the base-class (AbstractHealthBarComponent) refresh; it links a small callback
  table into `this+0x5C/+0x60/+0x68/+0x6C` (`*(this+23)=this`, `*(this+24)=sub_14D2AC0`, …) and clears
  `this+0x80`.
* the two outputs are **integers in percent** (`(int)(float * 100.0)`), stored to the two globals
  `dword_2916CBC` (from `result+0x560`) and `dword_2916CC0` (from `result+0x55C`).
* those two globals have **exactly two xrefs each and both are the stores inside sub_12B4720**
  (`tools.ida.xrefs_to` on 0x2916CBC and 0x2916CC0) — no code in the image loads them back.
  They are therefore an out-parameter surface (UI/script side reads them indirectly) — **mechanism
  UNPROVEN**.
* the `33 / 66` and `100.0` constants plus section 6 make the **"threshold" reading** the strongest
  one; see the verdict.

---

## 4. sub_7EFA90 — handle → entity

```c
// 0x7EFA90  size=?  (verbatim)
int __thiscall sub_7EFA90(_DWORD *this)
{
  int v1; // eax

  v1 = *(this + 6);        // *(this + 0x18)
  if ( v1 )
    return *(_DWORD *)(v1 + 8);   // *(v1 + 0x08)
  else
    return 0;
}
```

Chain: `handle = *(this+0x28)` → `*(handle+0x18)` → `*(that+0x08)` = **entity**.

---

## 5. sub_193D8F0 — entity → the object that holds the float pair

```c
// 0x193D8F0  (verbatim Hex-Rays; the trailing JUMPOUT is the failed path at 0x193D890)
int __cdecl sub_193D8F0(int a1, int a2)
{
  int v2; // eax
  int result; // eax

  if ( a2 )
    v2 = *(_DWORD *)(a2 + 2292);      // entity + 0x8F4
  else
    v2 = 0;
  if ( !v2 || (result = (*(int *)(*(_DWORD *)(v2 + 200) + 8) >> 31) & **(_DWORD **)(v2 + 200)) == 0 )
    JUMPOUT(0x193D890);
  return result;
}
```

Disassembly (authoritative, decompiler folded `+0xC8` into the smart-pointer expression):

```
193d8f0  push ebp
193d8f1  mov ebp, esp
193d8f3  mov eax, [ebp+arg_0]      ; a1 = entity
193d8f6  test eax, eax
193d8f8  jz short loc_193D902
193d8fa  mov eax, [eax+8F4h]       ; *(entity + 0x8F4)
193d900  jmp short loc_193D904
193d902  xor eax, eax
193d904  test eax, eax
193d906  jz short loc_193D91A
193d908  mov eax, [eax+0C8h]       ; *(that + 0xC8)
193d90e  mov ecx, [eax+8]          ; flag/int at +8
193d911  mov eax, [eax]            ; pointer at +0
193d913  sar ecx, 1Fh
193d916  and eax, ecx              ; keep pointer only if +8 < 0
193d918  jnz short loc_193D920
193d91a  pop ebp
193d91b  jmp sub_193D890           ; failure/assert path
193d920  pop ebp
193d921  retn
```

So `+0xC8` points at a **2-word smart handle** `{ void* ptr @+0x00; int32 state @+0x08 }` whose `+8`
field must be negative for the pointer to be handed out (an ownership "strong/weak" tag —
**exact tag semantics UNPROVEN**).

### The verified pointer chase

```
navalHealthBar            = the NavalHealthBarComponent instance
h   = *(uint32*)(navalHealthBar + 0x28)            // component handle
e   = *(uint32*)(*(uint32*)(h + 0x18) + 0x08)      // entity
c   = *(uint32*)(e + 0x8F4)
sp  = *(uint32*)(c + 0xC8)                         // smart handle {ptr@0, state@8}
obj = (*(int32*)(sp+0x08) < 0) ? *(uint32*)(sp+0x00) : <fail path 0x193D890>

A = *(float*)(obj + 0x55C)     // 1372  — pushed as 100.0*A  -> dword_2916CC0
B = *(float*)(obj + 0x560)     // 1376  — pushed as B*100.0  -> dword_2916CBC
```

Both `sub_11A23A0` (a __cdecl wrapper that calls `sub_193D8F0(entity)` directly — i.e. its `a1` **is**
the entity) and `sub_12B4720` use this exact accessor, so the chain is consistent across two
independent call sites.

---

## 6. Cross-check of what 0x55C / 0x560 mean — the second and third readers

All three bodies below are verbatim from `C:\Users\Administrator\ac4-decomp`.

```c
// 0x11A23A0  sub_11A23A0
char __cdecl sub_11A23A0(int a1, unsigned int a2, _DWORD *a3, unsigned int *a4)
{
  int v4; // eax
  unsigned int v5; // esi
  unsigned int v6; // ecx
  unsigned int v7; // eax
  unsigned int v9; // eax

  v4 = sub_193D8F0(a1);
  if ( v4 )
  {
    v5 = (__int64)(*(float *)(v4 + 1376) * 100.0);   // B*100  (0x560)
    v6 = (__int64)(100.0 * *(float *)(v4 + 1372));   // A*100  (0x55C)
  }
  else
  {
    v5 = 33;
    v6 = 66;
  }
  v7 = a2;
  if ( a2 >= 0x64 )
    v7 = 100;
  if ( v7 > v5 )
  {
    if ( v7 > v6 )
    {
      *a3 = 2;
      v9 = 100 * (v7 - v6) / (100 - v6);
    }
    else
    {
      *a3 = 1;
      v9 = 100 * (v7 - v5) / (v6 - v5);
    }
    *a4 = v9;
    return 1;
  }
  else
  {
    *a3 = 0;
    *a4 = 100 * v7 / v5;
    return 1;
  }
}
```

This is a **3-band bar mapper**: given a percentage `a2` (clamped to 100) it returns a band index
0/1/2 and a 0..100 position inside the band. The fallbacks `v5 = 33`, `v6 = 66` when the object is
missing show that the pair is the **band boundary percentages** — 33 % and 66 %.

```c
// 0x11E9ED0  sub_11E9ED0   (this + 350 dwords = +0x578 holds the same object)
int __thiscall sub_11E9ED0(void *this, int a2)
{
  ...
  if ( !a2 ) { v4 = *(float *)(*((_DWORD *)this + 350) + 1376); goto LABEL_7; }   // 0x560
  if ( a2 == 1 ) { result = *((_DWORD *)this + 350); v4 = *(float *)(result + 1372);  // 0x55C
LABEL_7: v3 = v4 * *((float *)this + 45); goto LABEL_8; }
  result = a2 - 2;
  if ( a2 == 2 ) v3 = *((float *)this + 45);      // 1.0 * scale
LABEL_8:
  if ( v3 >= *((float *)this + 52) )
    return (*(int (__stdcall **)(float))(*(_DWORD *)this + 300))(COERCE_FLOAT(LODWORD(v3)));
  return result;
}
```

```c
// 0x1220B60  sub_1220B60   (this + 1400 = +0x578 holds the same object)
void __thiscall sub_1220B60(int this)
{
  ...
  if ( *(_BYTE *)(this + 920) )
  {
    v2 = *(_DWORD *)(this + 1400);
    v3 = *(float *)(this + 180);
    v4 = *(float *)(this + 208);
    v5 = *(_DWORD *)(this + 216);
    v6 = *(float *)(v2 + 1376) * v3;          // 0x560 * scale
    if ( v6 < v4 )
    {
      v6 = *(float *)(v2 + 1372) * v3;        // 0x55C * scale
      if ( v6 < v4 ) { v6 = -1.0; *(_DWORD *)(this + 216) = 0; }
      else           { *(_DWORD *)(this + 216) = 1; }
    }
    else { *(_DWORD *)(this + 216) = 2; }
    ...
  }
}
```

Both readers compute a **0/1/2 tri-state** with the same ordering (`0x560` first, `0x55C` second),
matching the band index produced by `sub_11A23A0`. Combined with `sub_11A23A0`'s `33`/`66` fallback
this is strong evidence that

> `obj+0x55C` and `obj+0x560` are **normalised band-boundary floats (a low and a high threshold,
> ~0.33 / ~0.66)**, not the hull HP itself.

**This directly contradicts the hoped-for "the bar reads raw HP" hypothesis.** `sub_12B4720` publishes
*the bar's thresholds in percent* to `dword_2916CBC` / `dword_2916CC0`; the current-health percentage
arrives at `sub_11A23A0` as the `a2` argument from its caller (caller not yet identified).

Two other functions that write the same pair (from `ac4-decomp`, read but not fully decompiled here):
`13B8D50.c:653-655` (`*(this+1372) = *(this+1376) = **(a2+20)`) and `13D7CE0.c:315-316`
(a straight copy), i.e. the pair is initialised/copied together — consistent with a threshold/config
block.

---

## 7. Class descriptors found this session (all re-dumped with `dump_va.py`)

| VA | name | base id | class id | size |
|---|---|---|---|---|
| 0x291AD4C | NavalHealthBarComponent | 0x494006D8 | 0x5FC84515 | 0x8C |
| 0x298714C | AbstractHealthBarComponent | 0x5028334A | 0x494006D8 | 0x78 |
| 0x2A54CB0 | HealthBarComponent (name field at 0x2A54CB4, record shifted −4) | 0x494006D8 | 0xE8E56DB7 | 0x90 |

`find_ptr.py 0x494006D8` gives exactly three raw hits in .data — 0x291AD50, 0x2987154, 0x2A54CB8 —
i.e. the base id is only ever stored as a **base-class field of a child**, and the base itself is at
0x298714C. Records live on a 0x60-byte grid in .data (0x291A94C, 0x291A9AC, 0x291AA0C, 0x291ACEC,
0x291AD4C, 0x291ADAC, …). NavalHealthBarComponent's neighbour records in that grid are unrelated
classes (`DrcRemotePlay`, `PresentEmailsGroup`, `UIWorldUpgradeContext`, …), i.e. the grid is a
registration table, not a class hierarchy.

`0x298714C+0x24` (the code slot) was **not** dumped; per the dispatch the Naval descriptor's code slot
is at +0x24 = 0x291AD70. Therefore the AbstractHealthBarComponent ctor is **not identified here**.

`off_2916CC4` is the static class/type object used by the NavalHealthBarComponent's ctor-adjacent
functions (`sub_12B46C0` returns it; `sub_12C4390` passes it to `sub_A38120`) — **meaning UNPROVEN**.

---

## 8. Verdict

**Verified:** the health-bar component's read function is `sub_12B4720` at vtable slot
`off_26AC9C8+0x78`, and the exact chase it uses to reach per-entity ship data is

```
entity            = *( *( *(bar+0x28) + 0x18 ) + 0x08 )
obj               = smart(*)(*(entity+0x8F4) + 0xC8)
value_low         = *(float*)(obj + 0x560)      // 1376
value_high        = *(float*)(obj + 0x55C)      // 1372
```

reached from the component itself as `bar+0x28 → +0x18 → +0x08 → entity`, exactly as
`entity+0x8F4 → +0xC8 → {ptr@0, state@8} → obj`.

**Not verified:** that either float is hull HP, and the identity of the owner class of `obj`.

### UNPROVEN
1. **The owner class of `obj`** (the object at `*(entity+0x8F4) → *(…+0xC8)`). Not resolved: the
   accessor `sub_193D8F0` is generic (100+ xrefs), and the object's vtable/class id was never observed
   statically. No class name can be reported for it.
2. **Which of 0x55C/0x560 is health vs max** — evidence (§6: 33/66 fallbacks, tri-state readers)
   points to *neither*: they behave as **band boundaries** (~33 % / ~66 %), so the hull HP is
   very likely **elsewhere**.
3. **The actual hull-HP field and offset.** Not found. The bar publishes thresholds, not HP; the
   current percentage reaches `sub_11A23A0(entity, percent, …)` as an argument from an unidentified
   caller.
4. **Meaning of `+0x7C = 0x1770` (6000), `+0x84 = 100`, `+0x88 = 100`, `+0x34 = 15`** written by the
   ctor. (Candidates: max value, bar width, segment count — all guesses.)
5. **Semantics of the smart-handle tag at `+0x08`** (`sar ecx,1Fh; and eax,ecx`) and of the failure
   path at `sub_193D890`.
6. **How `dword_2916CBC`/`dword_2916CC0` are consumed** — they have no in-image readers (only the two
   stores in `sub_12B4720`).
7. **AbstractHealthBarComponent's ctor / vtable** — base descriptor located (0x298714C) but its code
   slot (+0x24) was not dumped.

### Concrete next steps (cheap, in this order)
1. `xrefs_to 0x11A23A0` → its caller supplies the live health percentage; decompile that caller and
   follow the `a2` argument back to the field that decreases on a cannon hit.
2. `xrefs_to 0x1220B60` / `sub_11E9ED0` callers → the class that owns `+0x578` (same health object)
   is likely the ship-side controller and will name the owner class.
3. `dump_va 0x298714C --len 0x40` → read the AbstractHealthBarComponent code slot at 0x2987170, then
   `xrefs_to` it to get the base vtable and its "get current value" virtual.
4. Live probe: dump `[entity+0x8F4]` on a live ship (vtable fingerprint 0x01E4A128), fire one broadside,
   and diff the floats at `obj+0x55C`/`+0x560`; if they do not move, scan `obj` for a float that
   decreases — that measurement, not a decompile, will name the field.
