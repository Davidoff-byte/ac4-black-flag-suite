# C — Update loop / caller of the load-radius collector

IDB: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64`
Session: `4f76b23d` (shared, read-only; nothing renamed/commented/typed)
Date: 2026-10-27

---

## 1. The caller of `sub_4B84F0` — function DEFINED at `0x585820`

`ida.lookup_funcs` initially reported `0x58583C` / `0x585830` = "Not a function". The preceding
function is `sub_5853B0`, which ends with `retn` at `0x58581B` (verified by disassembly of
`0x585700..0x58581B`). The undefined block therefore starts at the 16-byte alignment boundary
`0x585820`.

**Action taken (allowed, non-destructive):** `ida.define_func({items:[{addr:"0x585820"}]})`
→ `{ "addr": "0x585820", "start": "0x585820", "end": "0x58585b" }`

So the caller is **`sub_585820`, size 0x3B, plain `__thiscall`-style (ecx = this), no callee-saved
frame, returns void**.

### Hex-Rays status
`ida.decompile(0x585820)` still **fails** even after the function was defined:

```
"error": "Decompilation failed at 0x585820 (address: 0x585833)"
```

(`0x585833` is the first `call sub_573D30` — Hex-Rays refuses that call site, most likely because
`sub_573D30` is typed as returning `LPCRITICAL_SECTION` and living in a container class. I did not
touch types, per read-only instruction.) **Raw disassembly is given below verbatim instead of a
decompiled body.**

### Raw disassembly — `sub_585820`, complete (0x585820–0x58585A)

```
585820  push    esi                                  ; loc_585820
585821  mov     esi, ecx
585823  mov     ecx, [esi]
585825  push    edi
585826  lea     edi, [esi+264h]
58582c  push    edi
58582d  add     ecx, 90h
585833  call    sub_573D30
585838  mov     eax, [esi]
58583a  push    edi
58583b  push    eax
58583c  call    sub_4B84F0
585841  add     esp, 8
585844  lea     ecx, [esi+33Ch]
58584a  push    ecx
58584b  mov     ecx, [esi]
58584d  add     ecx, 0B8h
585853  call    sub_573D30
585858  pop     edi
585859  pop     esi
58585a  retn
```

`0x58583C` is `call sub_4B84F0`, with `push edi` (= `this+0x264`) then `push eax` (= `[this]`),
i.e. cdecl `sub_4B84F0(manager = [this], resultList = this+0x264)`.

Structural transcription of the whole function (from the above, not inferred beyond register moves):

```
sub_585820(this):
    list264 = this + 0x264
    sub_573D30( [this] + 0x90 , list264 )     ; append container [this]+0x90  -> this+0x264
    sub_4B84F0( [this] , list264 )            ; append load-radius entries  -> this+0x264
    sub_573D30( [this] + 0xB8 , this + 0x33C ); append container [this]+0xB8 -> this+0x33C
```

`[this]` is the *manager* object; `this` is the task/component that owns two scratch lists at
`+0x264` and `+0x33C`.

---

## 2. What happens to the result list — the chain

### 2a. `sub_573D30` (0x573D30) — the sink both lists are copied into

Decompiled verbatim:

```c
LPCRITICAL_SECTION __thiscall sub_573D30(LPCRITICAL_SECTION *this, int *a2)
{
  LPCRITICAL_SECTION *v2; // ebx
  LPCRITICAL_SECTION *v3; // esi
  LPCRITICAL_SECTION v4; // edi
  int v5; // eax
  int v7; // eax
  int v8; // ebx
  int v9; // eax
  LPCRITICAL_SECTION *v11; // [esp+Ch] [ebp-8h]
  int v13; // [esp+1Ch] [ebp+8h]

  v2 = this;                                  /*0x573d37*/
  v3 = this + 3;                              /*0x573d3a*/
  v11 = this + 3;                             /*0x573d43*/
  sub_D587F0(this + 3);                       /*0x573d46*/   ; lock container+0xC
  v4 = v2[1];                                 /*0x573d4b*/   ; container->count
  v5 = 0;
  if ( v4 )
  {
    if ( (int)v4 > a2[2] )                    /*0x573d5e*/   ; > dest capacity
    {
      if ( 4 * (_DWORD)v4 )
      {
        v7 = sub_A085B0(4 * (_DWORD)v4, -1, dword_4DD5EE0);  /*0x573d79*/
        v5 = sub_4061F0(4 * (_DWORD)v4, 1, v7);              /*0x573d82*/
      }
      v8 = *a2;
      v13 = v5;
      a2[1] = 0;                              /*0x573d8f*/   ; reset dest count
      if ( v8 )
      {
        v9 = sub_80AC30(v8);                  /*0x573da1*/
        (*(void (__thiscall **)(_DWORD, int, int))(**(_DWORD **)dword_2AC40F0 + 20))(*(_DWORD *)dword_2AC40F0, v8, v9); /*0x573db5*/
      }
      v2 = this;
      *a2 = v13;                              /*0x573dbd*/   ; dest buffer
      a2[2] = (int)v4;                        /*0x573dbf*/   ; dest capacity
    }
    else
    {
      a2[1] = 0;                              /*0x573d60*/
    }
    memcpy((void *)(*a2 + 4 * a2[1]), *v2, 4 * (_DWORD)v4);   /*0x573dd6*/
    a2[1] += (int)v4;                         /*0x573dde*/
    v3 = v11;
  }
  if ( v3 ) sub_AC6580(v3);                   /*0x573dea*/   ; unlock container+0xC
  return v4;                                  /*0x573df1*/
}
```

Semantics (read directly from the code): **`destList(a2).assign( container(this) )`** — it takes the
critical section at `container+0xC`, resets `a2->count`, copies the container's `count` pointers into
`a2`'s buffer, and returns the element count. **Direction: container → a2.** So in `sub_585820` the
`sub_573D30` calls PUSH manager-side data *into* the task's scratch lists, and `sub_4B84F0` appends
into the *same* `this+0x264` list.

Note the container layout implied by `sub_573D30`: `{ptr @+0, count @+4, capacity @+8, CRITICAL_SECTION @+0xC}`
= 0x28 bytes total — exactly the stride between `manager+0x90`, `manager+0xB8` and `manager+0xE0`.

### 2b. Downstream chain (addresses + role)

| # | Address | Symbol / role |
|---|---------|---------------|
| 1 | `0x4B84F0` | `sub_4B84F0(manager, list)` — per-entry **load-radius filter**: locks `manager+0xEC`, walks `manager+0xE0` (ptr) / `manager+0xE4` (int count), tests `distSq(cameraPos, entry+0x30) < entry[+0x20]` via `_mm_cmplt_ps`, mask `== 15`; appends matching entry pointers to `list`. If no camera (`sub_70E810` returned 0) it blindly `memcpy`s the whole `manager+0xE0` array. |
| 2 | `0x585820` | **the only caller** (xref `0x58583C`). Gather step: `manager+0x90` container → `this+0x264`; `sub_4B84F0(manager, this+0x264)`; `manager+0xB8` container → `this+0x33C`. |
| 3 | `0x573D30` | generic `destList.assign(container)` used as the publish/copy sink (lock at `container+0xC`). |
| 4 | `0x588A10` | the **only** xref to `sub_585820` (a *data* xref at `0x588A93`) — a task-graph registration/init function. It stores `sub_585820` into `[a1+0xC4]` (`*(_QWORD *)(a1 + 196) = (unsigned int)sub_585820`) with `sub_11A3180` into `[a1+0xCC]`, immediately followed by the profile/scope string pair **`sub_A10250("UpdatePreAIGather")` / `sub_A0E6D0("Ai::UpdatePreAIGather")`**. |
| 5 | `0x588A10` (other slots) | same function also registers the sibling tasks `Ai::UpdatePreAI` (`[a1+0x278]=sub_56A4A0`, callbacks `sub_70E7F0`/`sub_70E800`), `Ai::UpdatePreAIMultiThreaded` (`[a1+0x30C]`, `[a1+0x31C]`, `[a1+0x348]=sub_56A4C0`, `[a1+0x1D4]=1`, `[a1+0x274]=200`, name `Ai::UpdatePreAISingleThreaded` at the tail) and `Ai::UpdatePreAISingleThreaded` (same fn pointers at `[a1+0x30C]/[a1+0x31C]/[a1+0x324]`, `[a1+0x2AC]=1`, `[a1+0x34C]=200`). |

Verbatim registration body (key lines, `sub_588A10`):

```c
  v2 = sub_E05060((_DWORD *)(a1 + 17272));
  (*(void (__thiscall **)(int, int))(*(_DWORD *)v2 + 4))(v2, a1 + 4);
  (*(void (__thiscall **)(int, int))(*(_DWORD *)(a1 + 4) + 4))(a1 + 4, a1 + 636);
  (*(void (__thiscall **)(int, int))(*(_DWORD *)(a1 + 4) + 4))(a1 + 4, a1 + 420);
  (*(void (__thiscall **)(int, int))(*(_DWORD *)(a1 + 420) + 4))(a1 + 420, a1 + 17280);
  (*(void (__thiscall **)(int, int))(*(_DWORD *)(a1 + 636) + 4))(a1 + 636, a1 + 17280);
  ...
  *(_QWORD *)(a1 + 196) = (unsigned int)sub_585820;   /*0x588aa8*/
  HIDWORD(v11) = sub_11A3180;
  *(_QWORD *)(a1 + 204) = v11;                        /*0x588ac3*/
  sub_A10250("UpdatePreAIGather");                    /*0x588acb*/
  sub_A0E6D0("Ai::UpdatePreAIGather");                /*0x588ad7*/
  ...
  *(_DWORD *)(a1 + 632) = sub_56A4A0;                 /*0x588b7b*/
  sub_A0E6D0("Ai::UpdatePreAI");                      /*0x588b85*/
  sub_A10250("UpdatePreAIMultiThreaded");             /*0x588b95*/
  sub_A0E6C0(0);                                      /*0x588ba2*/
  *(_QWORD *)(a1 + 780) = (unsigned int)sub_70E7F0;   /*0x588be0*/
  *(_QWORD *)(a1 + 788) = v11;
  *(_QWORD *)(a1 + 796) = (unsigned int)sub_70E800;   /*0x588c1f*/
  ...
  *(_DWORD *)(a1 + 468) = 1;  *(_DWORD *)(a1 + 628) = 200;
  *(_QWORD *)(a1 + 804) = v9;
  *(_DWORD *)(a1 + 848) = sub_56A4C0;                 /*0x588c56*/
  sub_A0E6D0("Ai::UpdatePreAISingleThreaded");        /*0x588c60*/
  sub_A10250("UpdatePreAISingleThreaded");            /*0x588c6c*/
  *(_DWORD *)(a1 + 684) = 1;
  *(_DWORD *)(a1 + 844) = 200;
  return sub_A0E6C0(0);
```

**Role (inferred, marked):** `sub_585820` is the *gather* stage of the AI pre-update pass
(`Ai::UpdatePreAIGather`). It publishes two candidate lists into the owning task structure, one of
which is the camera-radius-filtered entry set from the streaming manager. `sub_588A10` is the
task-graph builder that installs it alongside the threaded variants (which send `200` to `[a1+0x274]`
/ `[a1+0x34C]`, i.e. a batch size).

---

## 3. UNLOAD counterpart — NOT FOUND in this neighbourhood (negative result with evidence)

Searches run with `ida.find_bytes` over the **whole binary**, then filtered to
`0x4A0000–0x4C3000` (the `0x4A8xxx–0x4C0xxx` neighbourhood plus margin). `CMPPS` is
`0F C2 /r ib`; `ib`: 1 = LT, 2 = LE, 4 = NEQ, 5 = NLT(GE), 6 = NLE(GT).

| Byte pattern | meaning | hits (whole .exe) | hits inside 0x4A0000–0x4C3000 |
|---|---|---|---|
| `0F C2 ?? 05` | `_mm_cmpge_ps` / NLT | 12 | **0** |
| `0F C2 ?? 06` | `_mm_cmpgt_ps` | 108 | **0** |
| `0F C2 ?? 04` | `_mm_cmpneq_ps` | 14 | **0** |
| `0F C2 ?? 01` | `_mm_cmplt_ps` | 686 | **1** → `0x4B8667` (inside `sub_4B84F0` itself) |
| `80 F8 0F` | `cmp al,0Fh` (mask != 15 inverse test) | 3 | **0** |
| `3C 0F` | `cmp al,0Fh` short-form | 631 | 1 → `0x4BAB1E`, *not* a mask test (it is inside `sub_4BAA60`, a parallel-array resize routine — `cmp` with `0x0F`-ish immediate only by coincidence of encoding) |

All 12 `_mm_cmpge_ps` sites are `0xBAA87D … 0xBAB0AA` (a math/curve cluster, ~0xBA… region), none of
them in the streaming neighbourhood.

**Conclusion (from the bytes, not inferred): there is exactly ONE SIMD radius comparison in the
whole `0x4A0000–0x4C3000` region, and it is the load test in `sub_4B84F0`.** No `>=` variant, no
inverted-mask variant, and no second per-entry radius offset (`+0x24`/`+0x28`/`+0x2C`) is tested
anywhere in that region.

### Nearest structural siblings that were checked (both in 0x4Bxxxx, both *not* unload-radius tests)

**`sub_4B8000` (0x4B8000, vtable slot — data xref at `0x1E469F4`)** — a *drain/flush*, not a radius test:

```
4b8000  push ebp / mov ebp,esp / push ecx / push ebx
4b800a  movzx edi, word ptr [ebx+0DAh]      ; u16 count of a queue
4b8013  mov [ebp+var_4], ecx
4b8018  jle short loc_4B804D
4b8020  mov eax, [ebx+0D4h]                 ; array at +0xD4
4b8026  mov ecx, [eax+esi*8]                ; stride 8 (ptr + tag?)
4b802c  push ecx / push edx / call sub_41E7F0
4b8036  inc esi / cmp esi,edi / jl loc_4B8020
4b803b  ...
4b803f  mov [ebx+0DAh], ax                  ; count := 0   <-- flush
4b804a  retn 8
```

i.e. "for each queued item do `sub_41E7F0(...)`, then empty the queue". This is the shape an
unload/eviction pass would take, but the object it drains is `arg_4` (not proven to be the same
manager) and there is **no distance test at all**.

**`sub_4BAA60` (0x4BAA60)** — parallel-array resize/bookkeeping for an object with three u16 counts
`+0x32`, `+0x3A`, `+0x42` and arrays `+0x2C`, `+0x34`, `+0x3C`; new slots are filled with `0` and `3`
(state tags). No spatial comparison.

**Verdict for the unload path (INFERRED — marked as inference):** there is no hysteresis/`>=` radius
collector anywhere near the loader. The eviction decision must therefore be a **set difference**
between the candidate lists published by `sub_585820` (`this+0x264` = camera-radius set ∪
`manager+0x90` container; `this+0x33C` = `manager+0xB8` container) and whatever is currently active —
consumed downstream by the `Ai::UpdatePreAI` stage. That consumer has **not** been located in this
dispatch; a follow-up should look at the task object's `+0x264`/`+0x33C` readers.

---

## 4. Same class as WorldPortalManager (`sub_4A8910`)? — NO (unrelated classes)

`sub_4A8910` decompiled head (verbatim, key lines):

```c
  v4 = *(_DWORD *)(a4 + 16);
  ...
  v6 = sub_70E810((_DWORD *)a4);
  if ( v6 )
  {
    v7 = (__m128 *)(*(_DWORD *)(v6 + 8) ? ((int (*)(void))sub_6BC3A0)() : v6 + 16);
    v8 = *(__int32 **)(a4 + 20);                       /* a4+0x14 = entry-pointer array */
    v21 = _mm_or_ps(_mm_and_ps((__m128)0LL, (__m128)xmmword_25DEBD0),
                    _mm_andnot_ps((__m128)xmmword_25DEBD0, v7[3]));   /* camera pos */
    v25 = 3.4028235e38;                                /* running MIN distance */
    v22 = v8;
    for ( i = &v8[*(unsigned __int16 *)(a4 + 26)]; v8 != i; v22 = v8 )   /* a4+0x1A = u16 count */
    {
      v9 = *(int *)(*v8 + 8) >> 31;                    /* entry -> refcounted object */
      if ( !*(_BYTE *)(a1 + 8)
        || *(_DWORD *)((v9 & *(_DWORD *)*v8) + 0xC) == *(_DWORD *)(a1 + 4)
        && *(_BYTE *)((v9 & *(_DWORD *)*v8) + 0x10) == *(_BYTE *)(a1 + 9) )   /* filter on +0xC / +0x10 */
      { ... transform = entry->[+8] ... }
        if ( _mm_movemask_ps(_mm_cmple_ps(_mm_max_ps(v11, _mm_sub_ps((__m128)0LL, v11)),
                                          (__m128)xmmword_1E46160)) == 15 )   /* epsilon clamp */
          v12 = 0;
        else { v12 = distSq(v11); }
        if ( v25 > v12 ) { v15 = *v8; ...AddRef/Release...; v25 = v12; }      /* keep the NEAREST */
```

Layout comparison:

| | `sub_4A8910` (world/portal manager) | `sub_4B84F0` (streaming manager) |
|---|---|---|
| entry array | `+0x14` (`*(a4+20)`), stride 4 | `+0xE0` (`*(v2+224)`), stride 4 |
| count | `+0x1A`, **u16** (`*(unsigned __int16 *)(a4+26)`) | `+0xE4`, **int32** (`*(v2+228)`) |
| capacity / extra | none at that site | container header `{ptr,count,cap}` + `CRITICAL_SECTION` at `+0xC`, repeating every `0x28` (`+0x90`, `+0xB8`, `+0xE0`); lock/unlock `sub_D587F0`/`sub_AC6580` at `+0xEC` |
| element type | pointer to a **refcounted smart object**: refcount at `entry+4` (`_InterlockedExchangeAdd` / `sub_A094D0` release), filter fields `entry+0xC` (dword) and `entry+0x10` (byte), transform object at `entry+8` | **raw `__m128*` spatial record**: `radiusSq` at `entry+0x20`, position vec4 at `entry+0x30` (`v12[3]`, `(*v11)[2]`) |
| algorithm | **nearest-match search** (`v25 = FLT_MAX`, keeps minimum, with an epsilon clamp against `xmmword_1E46160`) after filtering by type/byte | **radius membership filter** (`distSq < radiusSq`, `_mm_cmplt_ps`, mask == 15), appends *all* matches |
| camera | `sub_70E810()` + `+0x30` of view or `sub_6BC3A0(view+8)` | identical idiom (`sub_70E810`, `sub_6BC3A0`, same `xmmword_25DEBD0` sign mask) |

**Verdict: unrelated classes.** They share only two *utility* idioms — the camera accessor pair
(`sub_70E810` / `sub_6BC3A0`, position at view `+0x30`) and the `xmmword_25DEBD0` mask
(`_mm_andnot_ps(mask, v)` = clear-sign, `_mm_and_ps(0, mask)` = zero). Those are shared helpers, not
a shared base class: the manager field offsets, the count width (u16 vs int32), the presence of an
embedded `CRITICAL_SECTION` in the streaming manager's container, the element types (refcounted
portal record vs raw 0x40-byte transform+radius record) and the search semantics (nearest-one vs
all-in-radius) all differ. Both merely hold spatially-placed entries.

---

## Follow-ups worth a targeted round
1. Who reads the task object's `+0x264` / `+0x33C` lists (the `Ai::UpdatePreAI` stage at
   `sub_56A4A0`, or the threaded variants at `sub_588A10`'s `+0x278`/`+0x348` slots) — that is where
   the load/unload set difference must live.
2. `sub_585820`'s `this` class: `[this]` is the streaming manager, `this` also owns `+0x2600+`
   fields; finding its ctor would name the manager class.
3. Hex-Rays fails at `0x585833`; a typed prototype for `sub_573D30` (container `{ptr,count,cap,lock}`)
   would make the whole gather stage decompilable.
