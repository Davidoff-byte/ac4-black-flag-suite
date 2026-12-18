# B-manager.md — consumer of RegionCellDataLoadingDistance / per-cell load-unload distance

IDB: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64`
IDA session: `4f76b23d` (shared, read-only pass — no renames, no comments, no save)

## 0. Addresses examined

| item | addr | result |
|---|---|---|
| `"RegionLayoutManager"` | 0x1e68090 | string confirmed; **0 code xrefs, 0 data xrefs** |
| `"RegionLayoutLoadingBlock"` | 0x1e640bc | string confirmed; **0 xrefs** |
| `"RegionLayout"` | 0x1e6e0b4 | string confirmed; **0 xrefs** |
| `"RegionCell"` | 0x1e5b3c8 | string confirmed; **0 xrefs** |
| `"RegionCellData"` | 0x1e56408 | string confirmed; **0 xrefs** |
| `"RegionCellDataLoadingDistance"` | 0x1e4eb94 | string confirmed; **0 xrefs** |
| `sub_4A8910` | 0x4a8910 | WorldPortalManager-class nearest-portal query (see §3) |
| `sub_4B84F0` | 0x4b84f0 | **distance-threshold collector — the consumer pattern (see §2)** |
| `sub_4B80B0` | 0x4b80b0 | 16-line wrapper -> `sub_4A8910` (see §4) |
| `sub_70E810` | 0x70e810 | camera/view position getter (400 xrefs; only 2 in 0x49xxxx-0x4Bxxxx) |

Negative results (recorded so nobody repeats them):

* `xrefs_to` on all five class-name strings and on the property-name string returns **"No cross-references"**.
* `find type=data_ref` and `find type=code_ref` on 0x1e68090 / 0x1e6e0b4 / 0x1e640bc / 0x1e5b3c8: **no matches**.
* `func_query filter="*Region*"` in the IDB: **no named functions** — none of these classes has been named in this IDB.
* `search_text` over the whole image for "RegionLayout" **times out (60 s)** on IDA 9.3; do not retry without a `start`/`end` bound.

Conclusion from this: the class and property names live only in a **reflection/type registry blob**, they are never referenced from code as strings. Any tooling that assumes `xrefs_to(str)` will find the code path is wrong for this binary.

## 1. How the names actually link to code (verified by raw bytes)

`find_bytes` for each name pointer as a little-endian dword gives exactly one hit per name, all in the
0x276xxxx-0x27bxxxx data range (the reflection registry), e.g.:

```
"RegionLayoutManager"            0x01E68090 -> 0x27a55dc
"RegionLayout"                   0x01E6E0B4 -> 0x25bf443 (raw bytes), 0x27b424c
"RegionLayoutLoadingBlock"       0x01E640BC -> 0x279a1b4
"RegionCellDataLoadingDistance"  0x01E4EB94 -> 0x276a354
"RegionCellData"                 0x01E56408 -> 0x277a184
```

Record dump at `0x27a55b0` (80 bytes):

```
0x27a55b0: 0D 00 00 02 | 6F 40 DA 6D A8 5A FB 17   (u32 tag, u64 hash)
0x27a55d4: 02 00 00 00 | D7 A4 E2 1E               <- type/flags, another name ptr
0x27a55dc: 90 80 E6 01  = 0x01E68090 "RegionLayoutManager"
0x27a55e0: 50 00 00 00  = 0x50 (80) instance size
0x27a55e8: 00 ...
0x27a55f8: FF 7F FF 7F  (tail sentinel of the record block)
```

Record dump at `0x276a330` (property record for the distance):

```
0x276a354: 94 EB E4 01  = 0x01E4EB94 "RegionCellDataLoadingDistance"
0x276a358: 2B 47 F1 B6 E3 50 48 08            = 64-bit name hash 0x084850E3B6F1472B
0x276a360: 0C 00 00 00                          = 0x0C (type tag / flags)
0x276a374: B0 F5 54 00                          = pointer 0x54F5B0 (see note)
```

Note (inferred, not proven): `0x54F5B0` sits immediately after `RegionCellDataLoadingDistance::vfunc_0`
@ 0x54F5D0 in `symbols/functions_v2.jsonl`, i.e. the registry record points at the constructor or the
default-value blob of the property, **not** at the consumer.

So: **the loading distance is a named *property* in a property registry, keyed by an FNV-style 64-bit hash
(0x084850E3B6F1472B).** A consumer normally reaches it through the owning `RegionCellData` object, not
through the name string.

### Vtables known from the project symbol DB (`bf-coop/RE-AC4/symbols/functions_v2.jsonl`)
These were *already* derived by the vtable detector; I did not need IDA to confirm them, and no
`RegionLayoutManager` vtable exists in that DB (grep `RegionLayoutManager::` -> 0 hits):

| class | vtable | notes |
|---|---|---|
| RegionLayoutLoadingBlock | 0x1e64d4c | slots 0,2,3,5,7 named |
| RegionCellData | 0x1e56ba8 | |
| CityRegionCellData | 0x1e56bf0 | |
| RegionCellUserData | 0x1e56c34 | |
| GenericRegionCellData | 0x1e56c60 | |
| AmbienceRegionCellData | 0x1e5aa98 | |
| RegionCellDataLoadingDistance | 0x1e4f490 | ~60 slots; getters/setters only, no distance math seen |
| OceanTopologyRegionLayout | 0x1e7f704 | |

`RegionLayoutManager` has a name string but **no vtable in the symbol DB and no RTTI-linked code** — it is
either non-virtual, or its vtable was not detected. That is why this dispatch could not "walk the
vtable" as planned; the code was found behaviourally instead (§2).

## 2. `sub_4B84F0` @ 0x4B84F0 — **the load/unload distance test (top candidate, full body)**

Role: given a manager object `a1` holding an array of streamable entries, and a growable result list
`a2 = {entries@0, count@4, capacity@8}`, append every entry whose **squared distance to the camera is
less than the entry's own squared threshold**.

Verified from decompile:
* camera/view object: `v20 = sub_70E810(a1)` — the same getter `sub_4A8910` (WorldPortalManager) uses.
* container: `*(a1 + 224)` = pointer to array of entry pointers, `*(a1 + 228)` = entry count,
  `a1 + 236` = a `CRITICAL_SECTION` (guard for the array).
* per-entry threshold: `v19 = (*v11)[2]` -> the 16-byte vector at **entry + 0x20**.
* per-entry position: `v12[3]` -> **entry + 0x30** (same +0x30 as the WorldPortalManager hint).
* camera position: `v14[3]` -> **+0x30 of the returned object** (via `sub_6BC3A0` when `+8 != 0`, else
  the object body at `+16` = +0x10, so position is object+0x30 in both cases).
* the compare is `distSq < threshold` and requires **all 4 lanes** true
  (`_mm_movemask_ps(...) == 15`), i.e. the threshold is broadcast across the 4 lanes — a scalar radius
  radius² replicated, exactly the shape you get from a per-class `LoadingDistance` value.

```c
void __cdecl sub_4B84F0(int a1, _DWORD *a2)
{
  int v2; // edi
  int v3; // ecx
  int v4; // eax
  int v5; // edi
  int v6; // eax
  int v7; // ecx
  const void *v8; // edi
  int v9; // eax
  int v10; // eax
  __m128 **v11; // edx
  __m128 *v12; // edi
  int v13; // ecx
  __m128 *v14; // eax
  __m128 v15; // xmm0
  __m128 v16; // xmm0
  __m128 v17; // xmm1
  __m128 **v18; // eax
  __m128 v19; // [esp-20h] [ebp-2Ch]
  int v20; // [esp-Ch] [ebp-18h]
  int v21; // [esp-Ch] [ebp-18h]
  void *v22; // [esp-8h] [ebp-14h]
  __m128 **v23; // [esp-8h] [ebp-14h]
  int v24; // [esp-4h] [ebp-10h]
  __m128 **i; // [esp-4h] [ebp-10h]

  v2 = a1;
  v20 = sub_70E810((_DWORD *)a1);
  sub_D587F0((LPCRITICAL_SECTION *)(a1 + 236));
  v3 = *(_DWORD *)(a1 + 228);
  if ( v3 )
  {
    v4 = v3 + a2[1];
    v24 = v4;
    if ( v4 > a2[2] )
    {
      v5 = 4 * v4;
      if ( 4 * v4 )
      {
        v6 = sub_A085B0(v5, -1, dword_4DD5EE0);
        v22 = (void *)sub_4061F0(v5, 1, v6);
        v4 = v24;
      }
      else
      {
        v22 = nullptr;
      }
      v7 = a2[1];
      if ( v7 > 0 )
      {
        memcpy(v22, (const void *)*a2, 4 * v7);
        v4 = v24;
      }
      v8 = (const void *)*a2;
      if ( *a2 )
      {
        v9 = sub_80AC30(*a2);
        (*(void (__thiscall **)(_DWORD, const void *, int))(**(_DWORD **)dword_2AC40F0 + 20))(
          *(_DWORD *)dword_2AC40F0,
          v8,
          v9);
        v4 = v24;
      }
      v2 = a1;
      *a2 = v22;
      a2[2] = v4;
    }
    v10 = *(_DWORD *)(v2 + 228);
    if ( v20 )
    {
      v11 = *(__m128 ***)(v2 + 224);
      v23 = v11;
      for ( i = &v11[v10]; v11 < i; v23 = v11 )
      {
        v12 = *v11;
        v13 = *(_DWORD *)(v20 + 8);
        v19 = (*v11)[2];                       // <== per-entry squared threshold, entry+0x20
        if ( v13 )
        {
          v14 = (__m128 *)sub_6BC3A0(v13);
          v11 = v23;
        }
        else
        {
          v14 = (__m128 *)(v20 + 16);
        }
        v15 = _mm_sub_ps(
                _mm_or_ps(
                  _mm_andnot_ps((__m128)xmmword_25DEBD0, v14[3]),   // camera pos, +0x30
                  _mm_and_ps((__m128)0LL, (__m128)xmmword_25DEBD0)),
                v12[3]);                                            // entry pos, +0x30
        v16 = _mm_mul_ps(v15, v15);
        v17 = _mm_add_ps(_mm_shuffle_ps(v16, v16, 78), v16);
        if ( _mm_movemask_ps(_mm_cmplt_ps(_mm_add_ps(_mm_shuffle_ps(v17, v17, 17), v17), v19)) == 15 )
        {
          v18 = (__m128 **)(*a2 + 4 * a2[1]);
          if ( v18 )
            *v18 = v12;
          ++a2[1];
        }
        ++v11;
      }
    }
    else
    {
      v21 = *(_DWORD *)(v2 + 228);
      memcpy((void *)(*a2 + 4 * a2[1]), *(const void **)(v2 + 224), 4 * v10);
      a2[1] += v21;
    }
  }
  if ( a1 != -236 )
    sub_AC6580((LPCRITICAL_SECTION *)(a1 + 236));
}
```

Reading notes:
* the `else` branch (no camera object) copies **everything** — a "camera unknown => load all" fallback.
* the horizontal add `shuffle(v,78); add; shuffle(v2,17); add` produces `dx²+dy²+dz²+dw²` broadcast to
  all four lanes (verified: lane-wise sum of all four components).
* the mask test is strict `<` — the load radius, not the unload radius. An unload test would be the same
  code with `>=` (or a second, larger threshold). **I did not find the `>=` sibling in this pass**
  (inferred: it is a separate function or a second constant, not verified).

## 3. `sub_4A8910` @ 0x4A8910 — nearest-entry query in the same neighbourhood (full body)

Role: predicate-filtered **nearest** query over the array at `manager + 0x14` (count at `manager + 0x1A`,
u16). This is the function the `09-world.md` WorldPortalManager hint refers to; it is *not* the loading
distance consumer, but it establishes the shared layout constants (entry position `+0x30`, camera via
`sub_70E810`, `sub_6BC3A0` for transform resolution) that `sub_4B84F0` reuses.

Distance here is compared against a **fixed** constant `xmmword_1E46160` (an absolute-cutoff
early-out / clamp), not against a per-entry property:

```c
        if ( _mm_movemask_ps(_mm_cmple_ps(_mm_max_ps(v11, _mm_sub_ps((__m128)0LL, v11)), (__m128)xmmword_1E46160)) == 15 )
        {
          v12 = 0;                 // all |d| <= const  -> treat as zero distance
        }
        else
        {
          v13 = _mm_mul_ps(v11, v11);
          v14 = _mm_add_ps(_mm_shuffle_ps(v13, v13, 78), v13);
          v12 = _mm_shuffle_ps(v14, v14, 17).m128_f32[0] + v14.m128_f32[0];   // d^2
        }
        if ( v25 > v12 )           // keep strictly smaller
        {
          ... v25 = v12; ...       // best = candidate
        }
```

Full body:

```c
_DWORD *__userpurge sub_4A8910@<eax>(int a1@<ecx>, __int32 a2@<ebp>, _DWORD *a3, int a4)
{
  __int32 v4; // esi
  int v5; // eax
  int v6; // eax
  __m128 *v7; // eax
  __int32 *v8; // edi
  int v9; // eax
  __m128 *v10; // eax
  __m128 v11; // xmm1
  float v12; // xmm0_4
  __m128 v13; // xmm1
  __m128 v14; // xmm0
  __int32 v15; // esi
  volatile signed __int32 *v16; // edi
  int v17; // eax
  __int32 v18; // eax
  int v19; // eax
  __m128 v21; // [esp-40h] [ebp-4Ch]
  __int32 *v22; // [esp-18h] [ebp-24h]
  __int32 *i; // [esp-14h] [ebp-20h]
  float v25; // [esp-8h] [ebp-14h]
  __int32 v26[4]; // [esp-4h] [ebp-10h] BYREF
  __int32 retaddr; // [esp+Ch] [ebp+0h]

  v26[1] = a2;
  v26[2] = retaddr;
  v4 = *(_DWORD *)(a4 + 16);
  v26[0] = (__int32)&dword_4DD5F8C;
  _InterlockedExchangeAdd((volatile signed __int32 *)(v4 + 4), 1u);
  _InterlockedExchangeAdd((volatile signed __int32 *)(v4 + 4), 1u);
  v5 = _InterlockedExchange(v26, v4);
  if ( !_InterlockedDecrement((volatile signed __int32 *)(v5 + 4))
    && (((unsigned int)&loc_FFFFF9 + 6) & *(_DWORD *)(v5 + 8)) == 0 )
  {
    sub_A094D0(byte_4DD5FA0, v5);
  }
  if ( !_InterlockedDecrement((volatile signed __int32 *)(v4 + 4))
    && (((unsigned int)&loc_FFFFF9 + 6) & *(_DWORD *)(v4 + 8)) == 0 )
  {
    sub_A094D0(byte_4DD5FA0, v4);
  }
  v6 = sub_70E810((_DWORD *)a4);
  if ( v6 )
  {
    v7 = (__m128 *)(*(_DWORD *)(v6 + 8) ? ((int (*)(void))sub_6BC3A0)() : v6 + 16);
    v8 = *(__int32 **)(a4 + 20);
    v21 = _mm_or_ps(_mm_and_ps((__m128)0LL, (__m128)xmmword_25DEBD0), _mm_andnot_ps((__m128)xmmword_25DEBD0, v7[3]));
    v25 = 3.4028235e38;
    v22 = v8;
    for ( i = &v8[*(unsigned __int16 *)(a4 + 26)]; v8 != i; v22 = v8 )
    {
      v9 = *(int *)(*v8 + 8) >> 31;
      if ( !*(_BYTE *)(a1 + 8)
        || *(_DWORD *)((v9 & *(_DWORD *)*v8) + 0xC) == *(_DWORD *)(a1 + 4)
        && *(_BYTE *)((v9 & *(_DWORD *)*v8) + 0x10) == *(_BYTE *)(a1 + 9) )
      {
        v10 = (__m128 *)(*(_DWORD *)(((*(int *)(*(_DWORD *)((v9 & *(_DWORD *)*v8) + 8) + 8) >> 31)
                                    & **(_DWORD **)((v9 & *(_DWORD *)*v8) + 8))
                                   + 8)
                       ? sub_6BC3A0(*(_DWORD *)(((*(int *)(*(_DWORD *)((v9 & *(_DWORD *)*v8) + 8) + 8) >> 31)
                                               & **(_DWORD **)((v9 & *(_DWORD *)*v8) + 8))
                                              + 8))
                       : ((*(int *)(*(_DWORD *)((v9 & *(_DWORD *)*v8) + 8) + 8) >> 31)
                        & **(_DWORD **)((v9 & *(_DWORD *)*v8) + 8))
                       + 16);
        v11 = _mm_sub_ps(
                _mm_or_ps(
                  _mm_andnot_ps((__m128)xmmword_25DEBD0, v10[3]),
                  _mm_and_ps((__m128)0LL, (__m128)xmmword_25DEBD0)),
                v21);
        if ( _mm_movemask_ps(_mm_cmple_ps(_mm_max_ps(v11, _mm_sub_ps((__m128)0LL, v11)), (__m128)xmmword_1E46160)) == 15 )
        {
          v12 = 0;
        }
        else
        {
          v13 = _mm_mul_ps(v11, v11);
          v14 = _mm_add_ps(_mm_shuffle_ps(v13, v13, 78), v13);
          v12 = _mm_shuffle_ps(v14, v14, 17).m128_f32[0] + v14.m128_f32[0];
        }
        if ( v25 > v12 )
        {
          v15 = *v8;
          v16 = (volatile signed __int32 *)(*v8 + 4);
          v25 = v12;
          _InterlockedExchangeAdd(v16, 1u);
          _InterlockedExchangeAdd(v16, 1u);
          v17 = _InterlockedExchange(v26, v15);
          if ( !_InterlockedDecrement((volatile signed __int32 *)(v17 + 4))
            && (((unsigned int)&loc_FFFFF9 + 6) & *(_DWORD *)(v17 + 8)) == 0 )
          {
            sub_A094D0(byte_4DD5FA0, v17);
          }
          if ( !_InterlockedDecrement(v16) && (((unsigned int)&loc_FFFFF9 + 6) & *(_DWORD *)(v15 + 8)) == 0 )
            sub_A094D0(byte_4DD5FA0, v15);
          v8 = v22;
        }
      }
      ++v8;
    }
  }
  v18 = v26[0];
  *a3 = v26[0];
  _InterlockedExchangeAdd((volatile signed __int32 *)(v18 + 4), 1u);
  v19 = v26[0];
  if ( !_InterlockedDecrement((volatile signed __int32 *)(v26[0] + 4))
    && (((unsigned int)&loc_FFFFF9 + 6) & *(_DWORD *)(v19 + 8)) == 0 )
  {
    sub_A094D0(byte_4DD5FA0, v19);
  }
  return a3;
}
```

Layout facts taken from this function (verified):
* manager: `+0x10` = owning/context handle (refcounted, `+4` refcount, `+8` flags), `+0x14` = array of
  entry smart-points, `+0x1A` = u16 count.
* entry smart-point (the "intrusive pointer" idiom here): value with bit31 as a tag; `tag & *ptr` gives the
  object base; `base+0xC` = dword filter key, `base+0x10` = byte filter key, `base+8` = child transform.
* object transform: `obj+8` non-zero -> resolve via `sub_6BC3A0`, else object body at `obj+0x10`;
  position is always the vector at **+0x30** (element index 3 of a `__m128[4]` at +0x10..+0x3F).

## 4. `sub_4B80B0` @ 0x4B80B0 (full body) — how `sub_4A8910` is entered

```c
_DWORD *__stdcall sub_4B80B0(_DWORD *a1, int a2, int a3, char a4)
{
  _DWORD v5[2]; // [esp+4h] [ebp-Ch] BYREF
  char v6; // [esp+Ch] [ebp-4h]
  char v7; // [esp+Dh] [ebp-3h]
  int savedregs; // [esp+10h] [ebp+0h] BYREF

  v7 = a4;
  v5[0] = &off_1E46670;   // predicate vtable (filter object)
  v6 = 1;
  v5[1] = a3;             // filter argument
  sub_4A8910((int)v5, (__int32)&savedregs, a1, a2);
  v5[0] = &off_1E4664C;   // unwind predicate vtable
  sub_A1C980(v5);
  return a1;
}
```

Reads: `a2` = manager instance, `a3` = filter parameter, `a4` = filter flag; result written through `a1`.
`off_1E46670` / `off_1E4664C` are the two halves (construct/destruct vtable pair) of the predicate that
`sub_4A8910` calls through `*(a1+8)/*(a1+4)/*(a1+9)`.

Callers: `sub_4A8910` called from `0x4b80d9` (inside `sub_4B80B0`) and referenced as data at
`0x1e46690` (vtable slot, alongside `off_1E46670`). That data xref is the useful one: it means
`0x1e46670`-region vtables register it, i.e. this is a **virtual slot**, so the class it belongs to can be
found by walking the vtable at `0x1e4664c`/`0x1e46670` backwards to its RTTI.

## 5. Status / what is proven vs inferred

VERIFIED from decompilation:
* `sub_4B84F0` compares per-entry `distSq` (entry `+0x30` vs camera `+0x30`) against a per-entry squared
  threshold at entry `+0x20`, strict `<`, all-4-lane mask; result appended to a growable list. This is a
  load-radius test and is the only such test found in the 0x49xxxx-0x4Bxxxx neighbourhood.
* `sub_4A8910` is a nearest-entry query using a *constant* cutoff `xmmword_1E46160`, not a property.
* The five class-name strings and the property-name string have **no code or data xrefs**; they are reached
  only from the reflection registry (`0x27a55dc`, `0x276a354`, `0x279a1b4`, `0x277a184`).
* The property `RegionCellDataLoadingDistance` has FNV-style hash `0x084850E3B6F1472B` and type tag `0x0C`.

INFERRED (not proven):
* `sub_4B84F0`'s `a1` is the streaming/region-layout manager whose array entries are region cells; the
  `+0x20` threshold is fed from `RegionCellData::LoadingDistance` (squared at build time). Not proven
  because no path from the property record to the entry `+0x20` was traced in this pass.
* The unload path (larger radius, `>=`) exists as a sibling function or a second constant; not located.

NEXT STEPS that would close it (for whoever picks this up):
1. Walk the vtable at `0x1e4664c`-`0x1e46670` backwards to its RTTI / class descriptor to name the class
   that owns `sub_4B80B0`/`sub_4A8910`.
2. Find callers of `sub_4B84F0` (only `0x58583c` shows up, in an undefined function — define it first) and
   of `sub_4B80B0`; the parent will be the per-frame streaming update, where the unload branch lives.
3. Trace writes to entry `+0x20` (squared distance) — the writer is the bridge to the property hash
   `0x084850E3B6F1472B`.
