# ShipHealthCondition — read chain to runtime hull health

Session: IDA Pro 9.3 (MCP, idalib) on `AC4BFSP.exe.i64`, session `85d7c768`, image base `0x400000`.
All addresses are VAs in the IDB. Bodies below are verbatim Hex-Rays / IDA listings produced in this
session; nothing is paraphrased into a claim. Anything not shown by those listings is listed under
**UNPROVEN** at the end.

---

## 0. Descriptor of the class (verified by dump)

`ops/tools/find_ptr.py 3161428261` → one raw hit:

```
ptr 0xBC6F9125 (3161428261) -> 1 raw hit(s)
    file 0x262B8F4  .data VA 0x2A2D2F4
```

`ops/tools/dump_va.py 0x2A2D2F4 --before 0x20 --len 0x60`:

```
== VA 0x2A2D2D4 .. 0x2A2D334
  0x2A2D2D4: 00030007
  0x2A2D2D8: 00000010
  0x2A2D2DC: 00000000
  0x2A2D2E0: 02A24CE0
  0x2A2D2E4: 02A24CCC
  0x2A2D2E8: 00000000
  0x2A2D2EC: 02701FAC -> "ShipHealthCondition"     <- name slot
  0x2A2D2F0: C7C045E7                              <- base id  = DamageCondition
  0x2A2D2F4: BC6F9125                              <- class id = 3161428261
  0x2A2D2F8: 00000040                              <- object size 0x40
  0x2A2D2FC: 00000000
  0x2A2D300: 00000000
  0x2A2D304: 00000000
  0x2A2D308: 00000000
  0x2A2D30C: 7FFF7FFF
  0x2A2D310: 018EAF50                              <- +0x24 from name slot: ctor
  0x2A2D314: 00000000
  0x2A2D318: 00000000
  0x2A2D31C: 00000000
  0x2A2D320: 00000000
  0x2A2D324: 00000000
  0x2A2D328: 00000000
  0x2A2D32C: 014E52F0
  0x2A2D330: 00A27040
```

Layout confirmation against a second class (`ActionShipDamage`, id 752690366): its descriptor starts at
`0x2A01AB4` and reads

```
0x2A01AB4: 0x026F572C (name ptr)   +0x04: 0xA02405B7 (base id)   +0x08: 0x2CDD24BE (id ✓)
           +0x0C: 0x00000034 (size 0x34 ✓)   +0x20: 0x7FFF7FFF
           +0x24: 0x017D12A0 (ctor)          +0x40: 0x014E52F0   +0x44: 0x00A27040
```

i.e. the same `[name][base][id][size] ... [+0x24]=ctor ... [+0x40]/[+0x44]=shared thunks` shape, and the
same `0x7FFF7FFF` word at `+0x20`. That independently corroborates that `0x2A2D2EC` starts the
`ShipHealthCondition` descriptor and that `+0x24` holds its constructor.

## 1. Constructor at `0x18EAF50` installs vtable `off_27022D8`

```
18eaf50  push ebp
18eaf51  mov ebp, esp
18eaf53  push esi
18eaf54  mov esi, [ebp+8]
18eaf57  mov ecx, esi
18eaf59  call sub_5D09E0
18eaf5e  xorps xmm0, xmm0
18eaf61  xor eax, eax
18eaf63  mov dword ptr [esi], offset off_27022D8     ; <- vtable
18eaf69  mov [esi+2Ch], eax
```

(Hex-Rays refuses this function: `Decompilation failed at 0x18eaf50`; the listing above is IDA's
disassembly, truncated by me at `0x18eaf69`, and is all I rely on.)

`xrefs_to 0x27022D8` returns exactly two sites — `0x18eaf63` (this ctor) and `0x18eaf96` (the scalar
deleting destructor `sub_18EAF90`). The vtable therefore belongs to exactly one class, the class whose
constructor the `ShipHealthCondition` descriptor stores at `+0x24`.

Vtable contents (`dump_va 0x27022D8 --len 0x60`, dwords):

```
index  0 0x27022D8 018EAF90 | 1 0x27022DC 009F0AB0 | 2 0x27022E0 018EAEE0 | 3 0x27022E4 018EAFC0
index  4 0x27022E8 01243A70 | 5 0x27022EC 018E6820 | 6 0x27022F0 006C7780 | 7 0x27022F4 0169B590
index  8 0x27022F8 01243A70 | 9 0x27022FC 01243A70 | 10 0x2702300 0169EB60 | 11 0x2702304 01243A70
index 12 0x2702308 006C7780 | 13 0x270230C 017591A0 | 14 0x2702310 01913100 | 15 0x2702314 0169EB60
index 16 0x2702318 00495D50 | 17 0x270231C 00495D50 | 18 0x2702320 01426100 | 19 0x2702324 01426100
index 20 0x2702328 0040AED0 | 21 0x270232C 017591A0 | 22 0x2702330 00411BA0 | 23 0x2702334 018FC560
index 24 0x2702338 ...
index 26 0x2702340 018E6830   (read via get_bytes: "0x30 0x68 0x8e 0x1 ...")
```

Two offsets matter later: **vtable+0x5C (index 23) = `0x18FC560`** and **vtable+0x68 (index 26) = `0x18E6830`**.

Of all vtable slots, index 14 (`0x1913100`) is the only one with the shape of a condition evaluation:
it writes a result byte into `this+0x10`, dispatches on a stored selector, and forwards a value to the
comparison virtual at `+0x68` (seen below in the disassembly).

## 2. `sub_1913100` (vtable index 14) — the evaluation, verbatim

Hex-Rays, `decompile 0x1913100`:

```c
int __usercall sub_1913100@<eax>(int *a1@<ecx>, int a2@<edi>)
{
  int result; // eax
  ...
  result = a1[11];                       // this+0x2C  -> value-source selector
  *((_BYTE *)a1 + 16) = 0;               // this+0x10  -> result flag cleared
  switch ( result )
  {
    case 0:
      v5 = (*(int (__thiscall **)(int *))(*a1 + 92))(a1);      // this->vtbl[23]  = GetTarget()
      result = sub_11DDFB0(v5);
      *((_BYTE *)a1 + 16) = result;
      break;
    case 1:
      v4 = (*(int (__thiscall **)(int *))(*a1 + 92))(a1);
      result = sub_11DE040(v4);
      *((_BYTE *)a1 + 16) = result;
      break;
    case 2:
      v6 = (*(int (__thiscall **)(int *))(*a1 + 92))(a1);
      result = sub_11DDFE0(v6);
      *((_BYTE *)a1 + 16) = result;
      break;
    case 3:
      v7 = (*(int (__thiscall **)(int *, _DWORD))(*a1 + 92))(a1, 0);
      result = sub_1038330(v7);
      if ( result )
      {
        v8 = *a1;
        v13 = ((double (__thiscall *)(int))*(_DWORD *)(*(_DWORD *)result + 436))(result);  // +0x1B4
        result = (*(int (__thiscall **)(int *, _DWORD))(v8 + 104))(a1, LODWORD(v13));     // vtbl[26]
        *((_BYTE *)a1 + 16) = result;
      }
      break;
    case 4:
      v9 = (*(int (__thiscall **)(int *, _DWORD))(*a1 + 92))(a1, 0);
      result = sub_1038330(v9);
      v10 = result;
      if ( result )
      {
        v11 = ((double (__thiscall *)(int, int))*(_DWORD *)(*(_DWORD *)result + 440))(result, a2); // +0x1B8
        if ( v11 <= 0.0 ) { v12 = 0; }
        else {
          v15 = v11;
          v16 = ((double (__thiscall *)(int))*(_DWORD *)(*(_DWORD *)v10 + 436))(v10) / v15 * 100.0; // +0x1B4 / +0x1B8
          v12 = v16;
        }
        result = (*(int (__thiscall **)(int *, float))(*a1 + 104))(a1, COERCE_FLOAT(LODWORD(v12)));  // vtbl[26]
        *((_BYTE *)a1 + 16) = result;
      }
      break;
    default:
      return result;
  }
  return result;
}
```

(The `sub_1038330(v7)` call is rendered with one argument by Hex-Rays; the disassembly shows two — see
below. `a2` in case 4 is an extra incoming register value Hex-Rays carries from the caller; the getter
at `+0x1B8` is given it, and the listing shows it is not used for the division.)

Disassembly of the same function (`disasm 0x1913100`, from the 0x111-byte body). Abridged: `...` marks
lines I omitted (the prologues/bodies of the short bool cases 0-2 and the shared epilogue). Nothing is
re-typed, and every line touching the value chase is reproduced:

```
1913100  push ebp
1913101  mov ebp, esp
1913103  push ecx
1913104  push esi
1913105  mov esi, ecx
1913107  mov eax, [esi+2Ch]            ; selector
191310a  mov byte ptr [esi+10h], 0     ; result = false
191310e  cmp eax, 4 ; switch 5 cases
1913111  ja   def_1913118
1913117  push edi
1913118  jmp  ds:jpt_1913118[eax*4]
...
191316a  mov eax, [esi]                ; case 3
191316c  mov edx, [eax+5Ch]            ; vtbl[23]  (GetTarget)
191316f  push 0
1913171  call edx
1913173  push eax
1913174  call sub_1038330             ; sub_1038330(target, 0)
1913179  add esp, 8
191317c  test eax, eax
191317e  jz   loc_191320B
1913184  mov edx, [eax]                ; vtable of the component/object
1913186  mov edi, [esi]                ; condition vtable
1913188  mov ecx, eax
191318a  mov eax, [edx+1B4h]           ; <-- GETTER
1913190  call eax
1913192  mov edx, [edi+68h]            ; condition vtbl[26] = comparison
1913195  push ecx
1913196  mov ecx, esi
1913198  fstp [esp+10h+var_10]         ; float (single) result
191319b  call edx
191319d  pop  edi
191319e  mov  [esi+10h], al
...
19131a6  mov eax, [esi]                ; case 4
19131a8  mov edx, [eax+5Ch]
19131ab  push 0
19131ad  call edx
19131af  push eax
19131b0  call sub_1038330             ; sub_1038330(target, 0)
19131b5  mov edi, eax
19131b7  add esp, 8
19131ba  test edi, edi
19131bc  jz   short loc_191320B
19131be  mov eax, [edi]
19131c0  mov edx, [eax+1B8h]           ; <-- MAX getter
19131c6  mov ecx, edi
19131c8  call edx
19131ca  fst  [ebp+var_C]
19131cd  fldz
19131cf  fxch st(1)
19131d1  fcomip st, st(1)
19131d3  fstp st
19131d5  jbe  short loc_19131F6
19131d7  mov eax, [edi]
19131d9  mov edx, [eax+1B4h]           ; <-- CURRENT getter
19131df  mov ecx, edi
19131e1  call edx
19131e3  fdiv [ebp+var_C]
19131e6  fmul ds:dword_1E42324         ; constant (Hex-Rays renders it as 100.0)
19131ec  fstp [ebp+var_C]
19131ef  movss xmm0, [ebp+var_C]
19131f4  jmp  short loc_19131F9
19131f6  xorps xmm0, xmm0
19131f9  mov eax, [esi]
19131fb  mov edx, [eax+68h]
19131fe  push ecx
19131ff  mov ecx, esi
1913201  movss [esp+0Ch+var_C_1], xmm0
1913206  call edx
1913208  mov [esi+10h], al
```

### The chase (exact)

Selector `this+0x2C == 3` (raw value) or `== 4` (percentage):

```
target    = (*(int (__thiscall **)(void *, int))(*(_DWORD*)this + 0x5C))(this, 0);   // 0x18FC560
comp      = sub_1038330(target, 0);                                                  // component/object lookup
cur       = (*(float (__thiscall **)(void *))(*(_DWORD*)comp + 0x1B4))(comp);        // FLOAT
max       = (*(float (__thiscall **)(void *, int))(*(_DWORD*)comp + 0x1B8))(comp, x); // FLOAT (case 4 only)
value     = cur;           // case 3
value     = cur / max * 100.0;  // case 4   (max <= 0 -> 0.0)
result    = (*(char (__thiscall **)(void *, float))(*(_DWORD*)this + 0x68))(this, value);
*(BYTE*)(this + 0x10) = result;
```

The reads are `fstp [esp+..]` / `fst`+`fdiv`+`fmul`, i.e. **single-precision floats returned in ST(0)**.
The value is *not* an int, and it is not a field read at a fixed offset from the condition: it is a
**virtual getter at vtable byte-offset `0x1B4`** on the object returned by `sub_1038330`.

## 3. `sub_1038330` — how the owner object is reached from the entity

Hex-Rays fails on it (`Decompilation failed at 0x1038330 (address: 0x1038463)`); IDA disassembly
(`0x103152` bytes), quoted in full where it matters:

```
1038330  push ebp
1038331  mov ebp, esp
1038333  sub esp, 10h
1038336  push esi
1038337  mov esi, [ebp+arg_0]
103833a  test esi, esi
103833c  jnz short loc_1038345
103833e  xor eax, eax
1038344  retn
1038345  push 1
1038347  lea ecx, [ebp+var_10]
103834a  call sub_FA3AA0
103834f  cmp [ebp+arg_4], 0            ; class-id filter
1038353  jz  short loc_1038364
1038355  mov eax, [esi]
1038357  mov edx, [eax+68h]            ; filtered list via vtbl[26] of the entity
103835a  lea ecx, [ebp+var_10]
103835d  push ecx
103835e  mov ecx, esi
1038360  call edx
1038362  jmp short loc_1038375
1038364  lea eax, [ebp+var_10]         ; UNFILTERED list (this is our path: arg_4 == 0)
1038367  push eax
1038368  call sub_79B5E0
103836d  push eax
103836e  mov ecx, esi
1038370  call sub_525590
1038375  mov ecx, [ebp+var_C]
1038379  mov ebx, [ebp+var_10]
103837c  shr ecx, 10h
103837f  lea eax, [ebx+ecx*4]          ; iterate component pointers
1038383  mov [ebp+arg_0], eax
1038386  cmp ebx, eax
1038388  jz  loc_103840D
1038390  cmp [ebp+arg_4], 0
1038394  jz  short loc_10383E3
...
10383e3  mov ecx, [ebx]                ; component
10383e5  mov edx, [ecx+0Ch]            ; -> subobject
10383e8  mov eax, [edx+0Ch]            ; -> subobject vtable
10383eb  add ecx, 0Ch
10383ee  call eax                      ; vtbl[3]
10383f0  mov esi, [eax+64h]            ; candidate runtime object
10383f3  test esi, esi
10383f5  jz  short loc_1038402         ; null -> next component
10383f7  mov ecx, esi
10383f9  call sub_101A430              ; validity/type test
10383fe  test al, al
1038400  jnz short loc_1038446        ; accepted -> return it
1038402  add ebx, 4
1038405  cmp ebx, [ebp+arg_0]
1038408  jnz short loc_1038390
...
103847b  mov eax, esi                  ; RETURN the accepted object
1038481  retn
```

So the owner is reached **from the ship entity, through its component list**, with no global service and
no map: `entity → component entry → [entry+0x0C] vtbl[3] → [obj+0x64] → validity test → object`.
Because `arg_4 == 0` (the pushed `push 0` in both case 3 and case 4), **no class-id filter is applied**:
the function takes the first entry of the entity's (unfiltered) list that passes `sub_101A430`.

## 4. Condition target resolution: `0x18FC560` (vtbl[23]) — verbatim

```c
int __thiscall sub_18FC560(_DWORD **this)
{
  int v3; // esi

  if ( *((_BYTE *)this + 60) )
  {
    if ( ((unsigned __int8 (__thiscall *)(_DWORD **))(*this)[20])(this) )
      return sub_11CE080(**(this + 5), *(this + 14));
    else
      return sub_11CE080(0, *(this + 14));
  }
  else if ( ((unsigned __int8 (__thiscall *)(_DWORD **))(*this)[20])(this) )
  {
    v3 = (int)*(this + 5);
    if ( *(_WORD *)(v3 + 10) )
      return (*(int *)(**(_DWORD **)(v3 + 4) + 8) >> 31) & ***(_DWORD ***)(v3 + 4);
    else
      return (off_27F3F90[2] >> 31) & *off_27F3F90;
  }
  else
  {
    return 0;
  }
}
```

Observations only (no semantics asserted beyond the listing): the condition holds a byte at `+0x3C`, a
handle at `+0x38`, and a pointer at `+0x14`; entity/id resolution goes through `sub_11CE080`, and the
"no handle" path returns a sentinel derived from the **global array `off_27F3F90`** — i.e. this is an
invalid/empty-handle value, not hull health.

## 5. Comparison virtual `0x18E6830` (vtbl[26]) — verbatim

```c
bool __thiscall sub_18E6830(int this, float a2)
{
  int v2; // eax
  int v3; // eax
  bool v5; // cc

  v2 = *(_DWORD *)(this + 48);          // this+0x30 : comparison mode
  if ( v2 )
  {
    v3 = v2 - 1;
    if ( v3 )
    {
      if ( v3 != 1 )
        return 0;
      return a2 == *(float *)(this + 52);   // this+0x34 : float threshold
    }
    v5 = *(float *)(this + 52) <= a2;
  }
  else
  {
    v5 = a2 <= *(float *)(this + 52);
  }
  return !v5;
}
```

So the condition keeps a **float threshold at `this+0x34`** and a mode at `this+0x30`
(0: `value > threshold`, 1: `value < threshold`, 2: `value == threshold`). The value arriving in `a2`
is exactly the float produced by the chase in §2.

## 6. ActionShipDamage — partial only

`find_ptr 752690366` → descriptor id slot `0x2A01ABC`, descriptor base (name slot) `0x2A01AB4`,
size `0x34` (matches the dispatch). Constructor pointer `+0x24 = 0x017D12A0`; Hex-Rays fails on it,
disassembly (full prologue):

```
17d12a0  push ebp
17d12a1  mov ebp, esp
17d12a3  push esi
17d12a4  mov esi, [ebp+8]
17d12a7  mov ecx, esi
17d12a9  call sub_6C80D0
17d12ae  xorps xmm0, xmm0
17d12b1  xor eax, eax
17d12b3  mov dword ptr [esi], offset off_26F5F68   ; vtable
17d12b9  movss dword ptr [esi+20h], xmm0           ; float field at +0x20 zeroed
```

That is the only evidence gathered for the action: `ActionShipDamage` owns a float at `+0x20`
(presumably "amount" — *unverified*) and vtable `off_26F5F68`. **The executor / write site was not
traced** (budget). Nothing here shows where hull health is written.

---

## Verdict

Hull health is read **on the entity/component graph, not from a global**: the condition resolves its
target entity (vtbl[23] → `0x18FC560`), asks the entity's component list for an object
(`sub_1038330(target, 0)`, unfiltered), and then reads a **float** through the object's virtual
`vtable+0x1B4`, with a companion **float max** at `vtable+0x1B8`. Case 4 of the evaluation divides
`+0x1B4` by `+0x1B8` (×100.0) before the comparison, so a hull-percentage read is
`GetHealth()/GetMaxHealth()*100`; case 3 compares the raw float.

The identity of the owner object's class — and therefore the full "component class id + offset" answer —
is **not proven** by this session: `sub_1038330` is called with the class filter `0`, so the class name is
not an immediate anywhere in the path as reached here, and Hex-Rays could not decompile the lookup to
recover a type.

## UNPROVEN (do not treat as fact)

1. **Owner class of the `+0x1B4`/`+0x1B8` getters.** The class name, its class id, and the offset of the
   float field inside that class are all unproven. What is proven is the *access path*:
   `entity → sub_1038330(entity,0) → obj → vtbl[0x1B4] (float) / vtbl[0x1B8] (float)`.
   Cheapest closure: break at `0x191318a` (case 3) or `0x19131c0` (case 4) and read `[eax]` / `[edi]`
   to get the runtime vtable VA, then resolve it with `vt_rtti` / the class census.
2. **Which component `sub_1038330(entity,0)` actually returns.** The code takes the first entry of the
   unfiltered list that passes `sub_101A430`; the list order and the meaning of `sub_101A430` were not
   established.
3. **`dword_1E42324` == 100.0.** IDA renders the operand of `fmul ds:dword_1E42324` as `100.0` in the
   Hex-Rays reconstruction, but I did not read the four bytes to confirm.
4. **That `off_27022D8` is `ShipHealthCondition`'s vtable** rests on: descriptor `+0x24` = `0x18EAF50`,
   that ctor stores `off_27022D8`, and `off_27022D8` is referenced only by that ctor and its dtor. The
   chain is consistent and the object size `0x40` covers every field the class's own code touches
   (`+0x10, +0x2C, +0x30, +0x34, +0x38, +0x3C`), but it is inference from descriptor layout, not a
   type-system lookup.
5. **Field semantics** `+0x2C` = value-source selector, `+0x30` = comparison mode, `+0x34` = threshold:
   these come from what `sub_1913100` switches on and what `sub_18E6830` compares; no class field
   metadata was read to name them.
6. **`ActionShipDamage` is unresolved** beyond its ctor: vtable `off_26F5F68`, float at `+0x20`. The
   executor, the write site, and whether it is the *only* writer of hull health are all unproven.
7. **No live probe was run.** Everything above is static decompilation/disassembly; the chain was not
   observed at runtime, and no memory write to the hull value was watched.
