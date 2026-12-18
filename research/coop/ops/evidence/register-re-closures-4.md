# RE closure pass - the four RE-gated register rows (RES-1, SD-m3, UNIT-2, UNIT-3)

Date 2026-11-10. Binary: `AC4BFSP.exe.i64` opened through the `ida` MCP server (`idb_open`,
session `113fe70e`, `imagebase 0x400000`, `hexrays_ready true`). The server reports the idb it
loaded as `D:\AC4-RE\ida\AC4BFSP.exe.i64` (its `health.input_path` names the install the db was
built from; the db itself is the one the dispatch named). Nothing under `D:\SteamLibrary` was read
or written. The session is closed at the end of this pass.

Every line below that is marked with a VA is a quote from the idb at that address (`decompile` for
C, `disasm`/`get_bytes` for instruction and byte level). Where a statement rests on an inference
rather than a quote it is labelled **inference**.

---

## 1. RES-1 - the resolver short-circuit

### 1.1 The scan and the owner-first compare (`sub_A1E8D0`, `0xA1E8D0`, size `0x68`)

```c
sub_D587F0(&unk_4DD601C);                       /* 0xA1E8D0 - lock */

  v5 = *(unsigned __int16 *)(this + 22);        /* 0xA1E8D0 - entry count */
  v6 = 0;
  if ( *(_WORD *)(this + 22) )
  {
    v7 = *(_DWORD **)(this + 16);               /* 0xA1E8D0 - entry array base */
    v8 = v7;
    while ( v8[2] != a2 && (*v8 != a3 || v8[1] != a4) )    /* 0xA1E8D0 - THE COMPARE */
    {
      ++v6;
      v8 += 4;                                  /* 16-byte stride */
      if ( v6 >= v5 )
        goto LABEL_7;
    }
    v10 = &v7[4 * v6];
    sub_AC6580(&unk_4DD601C);
    return v10;                                 /* 0xA1E8D0 - returns the ENTRY, not the object */
  }
```

The record is 16 bytes: `+0x00`/`+0x04` = the id pair (`a3`,`a4`), `+0x08` = the object handle
(`a2` = the "owner" argument). `v8[2] != a2` is evaluated **first** and `&&` short-circuits, so a
record whose `+0x08` equals `a2` matches regardless of the id pair.

### 1.2 The load that returns the null object (`0xA1F160`, `HandleContainer_GetObjectByID`)

Disassembly, the source-1 branch and its return:

```
0xA1F191  push edi
0xA1F192  push esi
0xA1F193  push 0              ; <-- owner argument is the literal 0
0xA1F195  mov  ecx, ebx       ; container `this`
0xA1F197  call sub_A1E8D0
0xA1F19C  test eax, eax
0xA1F19E  jz   loc_A1F1B8     ; entry == 0  -> source 2
0xA1F1A0  mov  esi, [eax+8]   ; <-- THE LOAD: entry+8, the handle
0xA1F1A8  call sub_AC6580
0xA1F1B5  retn 8              ; returns esi (possibly 0)
```

Hex-Rays, same function:

```c
v2 = sub_A1E8D0(0, a1, a2);      /* owner 0 */
if ( v2 ) { v3 = *(_DWORD *)(v2 + 8); ... return v3; }   /* 0xA1F160 */
else { v5 = sub_A076F0(a1, a2); if (v5) return v5; else { v6 = sub_A1DC00(a1, a2); return v6; } }
```

**The short-circuit is real and exactly as `resolver-shortcircuit.md` described.** With `a2 == 0`,
the very first record whose `+8` is 0 satisfies `v8[2] != a2` as *false*, so the loop exits on that
record, `sub_A1E8D0` returns a non-null *entry*, `0xA1F160` takes the `if (v2)` branch, loads
`entry+8` = 0 and returns 0 **without ever calling `sub_A076F0` (source 2, `0xA1F1BF`) or
`sub_A1DC00` (source 3, `0xA1F1E4`)**. One poisoned slot therefore masks sources 2 and 3 for every
id looked up afterwards (the scan starts at index 0 each call).

### 1.3 What makes `entry+8` zero (`0xA1F160`'s writer chain)

- The **only** writer of `entry+8` in the idb is the registry insert `sub_A20230`:

```c
void __stdcall sub_A20230(_DWORD *a1, int a2, int a3)   /* 0xA20230 */
{
  sub_D587F0(dword_4DD601C);            /* 0xA2023C */
  if ( a1 ) { *a1 = &off_1E3F4BC; a1[1] = 0; }   /* 0xA20246 - guards only the vtable slot */
  v3 = (_DWORD *)sub_A1EB90(1, dword_4DD5EE0);   /* 0xA20260 - record alloc */
  *v3   = a2;                            /* 0xA2026B - id lo */
  v3[1] = a3;                            /* 0xA20272 - id hi */
  v3[2] = a1;                            /* 0xA20275 - THE HANDLE, written verbatim */
  sub_AC6580(dword_4DD601C);
}
```

  `a1` is written to the record **as passed**, with no `if (!a1) return;` - the null check on
  `0xA20246` only suppresses the vtable write, the record is still inserted with `v3[2] = 0`.
- `sub_A20230` is called from the handle-container create path `sub_A359C0` at `0xA35A10`:
  `if ( a1 ) sub_A20230(v3, a1, HIDWORD(a1));` where `v3 = sub_4061F0(v4, 1, v5);` at `0xA359FA`.
- `sub_4061F0` (the handle allocator) returns 0 in exactly two ways:

```c
if ( !a1 ) return 0;                                /* 0x4061F9 - zero-size request */
...
do {
  v5 = /* allocator vtable slot +4 or +8 */ ;
  v6 = v5;
  if ( v5 ) break;
  if ( v7 ) break;
  v7 = sub_8197A0(1, a1, 0, 0, 0);                  /* 0x406254 - one grow/retry */
} while ( v7 );
return v6;                                          /* 0x4061FD - 0 on double failure */
```

**Answer:** `entry+8` is written zero by `sub_A20230` when its `a1` argument is zero, and that
argument is zero only when the allocator `sub_4061F0` returned zero at `0xA359FA` - i.e. on a
failed allocation (both attempts), or on a zero-size request (`*(a3+24) == 0` reaching
`0x4061F9`). **No other writer of `entry+8` exists in the idb**, so the slot cannot become 0
without an allocator/zero-size failure. The audit's "armed only by an allocator failure at
`0xA359FA`" is confirmed; whether that failure is reachable in a live session is a runtime
question and is *not* answered here.

### 1.4 Is the bounded retry safe? The lock, and calling `sub_A1DC00` twice

```c
void __thiscall sub_D587F0(LPCRITICAL_SECTION *this) { EnterCriticalSection(*this); }  /* 0xD587F0 */
void __thiscall sub_AC6580(LPCRITICAL_SECTION *this) { LeaveCriticalSection(*this); }   /* 0xAC6580 */
```

The registry lock is a **`CRITICAL_SECTION`** (`0x4DD601C`), acquired with `EnterCriticalSection`
and released with `LeaveCriticalSection`. Windows critical sections are recursive, which is also
why `0xA1F160` can hold the lock and then call `sub_A1E8D0`, which enters it a second time
(`0xA1F183` then `0xA1E8D0`) without deadlocking.

`sub_A1DC00` is a **pure two-level lookup**:

```c
int __thiscall sub_A1DC00(_DWORD *this, int a2, int a3)      /* 0xA1DC00, size 0x3B */
{
  v3 = (_DWORD **)sub_A5B4F0(*this, a3, 0);                   /* 0xA1DC00 - error out-param = 0 */
  if ( v3 && (v4 = sub_A5B4F0(**v3, a2, 0)) != 0 )
    return *(_DWORD *)v4;
  else
    return 0;
}
```

`sub_A5B4F0` (`0xA5B4F0`, size `0x322`) is the container's radix-tree find: a `switch` over the
node tag with `return 0;` on a miss and no store to the tree anywhere; its third parameter is the
error out-param (`*a3 = 9; a3[1] = 773;` on an unknown node tag), which `sub_A1DC00` passes as 0.
So `sub_A1DC00` takes no reference, allocates nothing, writes nothing: **calling it twice is
idempotent**, and the only state it can observe is what the registry already holds.

### 1.5 Verdict - **retry safe**

- The call to add, in `ResolveEntityById` (`ref/AC4Coop/src/phase1.cpp:5100`, today one call plus a
  read-back): when the resolver (`base()+0xA1F160`, `HandleContainer_GetObjectByID`) returns 0,
  make **one** direct source-3 call, bounded to one per resolve attempt:

  ```cpp
  // base()+0xA1DC00 - source 3 only; the resolver's owner-0 scan can mask it (entry+8==0)
  typedef int (__thiscall *HandleFindByIdFn)(void* container, int idLo, int idHi);
  int ent = ((HandleFindByIdFn)(base() + 0xA1DC00))(container, idLo, idHi);
  ```

  with the **same** container pointer that is passed to `0xA1F160` and the **same** two id
  arguments in the same order (`0xA1F160` forwards `arg_0`→`a2`/`esi` and `arg_4`→`a3`/`edi`;
  `sub_A1DC00(this, a2=arg_0, a3=arg_4)`).
- Safety: the lock is recursive (1.4) and `sub_A1DC00` is a lookup (1.4), so the retry cannot
  corrupt the registry or deadlock. Log the retry, because a `0` after the retry means "the id has
  no handle", not "the registry is poisoned".
- It is a **mitigation, not a fix**: the poisoned slot still returns 0 from `0xA1F160` for every
  id. The retry only restores sources 2/3 for the ids that do exist.
- Do **not** retry by re-calling `0xA1F160`: it will hit the same poisoned slot first and return 0
  again. That is the trap the short-circuit sets.

---

## 2. SD-m3 - does `sub_7FA170` free `*(this+0x3C)`?

### 2.1 The call site (`sub_114CC30`, the marker deactivate, slot 3 of the class vtable)

```
0x114CC4A  lea  ecx, [esi+3Ch]     ; <-- address of the component's +0x3C field
0x114CC4D  push ecx
0x114CC4E  call sub_7FA170
0x114CC53  movzx eax, word ptr [esi+26h]     ; kind byte
...
0x114CCAB  push offset aMarkerRemove         ; "MARKER_REMOVE"
0x114CCB0  call sub_7FE9A0
```

The vtable family the mod identifies (`0x26A2700`/`0x26A2770`) does hold it: `get_bytes` at
`0x26A270C` = `30 CC 14 01` = `0x0114CC30`, i.e. slot `+0x0C` of the object's vtable.

### 2.2 What `sub_7FA170` does (`0x7FA170`, size `0x94`)

```c
_DWORD *__cdecl sub_7FA170(_DWORD *a1)          /* a1 = &field, e.g. this+0x3C */
{
  result = a1;  v2 = *a1;
  if ( *a1 )
  {
    v6 = sub_80AC30(v2);                        /* size of the wrapper */
    sub_AC1050(v5, 0); sub_AC10A0(v5, 0);
    v3 = *(_DWORD *)(v2 + 8);
    if ( v3 )
    {
      v4 = sub_80AC30(*(_DWORD *)(v2 + 8));
      (*(...)(**(_DWORD **)dword_2AC40F0 + 20))(*(_DWORD *)dword_2AC40F0, v3, v4);  /* FREE the +8 child */
    }
    *(_DWORD *)(v2 + 8) = 0;
    sub_AC1FA0(v2 + 4);                         /* release the handle at v2+4 */
    (*(...)(**(_DWORD **)dword_2AC40F0 + 20))(*(_DWORD *)dword_2AC40F0, v2, v6);   /* FREE the wrapper */
    *a1 = 0;
    return a1;
  }
  return result;
}
```

`(…+ 20)` is offset `0x14` of the global allocator's vtable (`dword_2AC40F0`), the same slot
`sub_4061F0` uses for allocation at `+4`/`+8` - it is the **free**.

**Answer:** it **frees**. `*(this+0x3C)` is the wrapper pointer `v2`; the function frees the child
at `v2+8` with the allocator free, releases the *refcounted handle* that sits at `v2+4`
(`sub_AC1FA0`: `_InterlockedExchange`/`sub_AD2710` under a critical section, destroy at refcount 0,
`0xAC1FA0`), frees `v2` itself, and clears the field. **The wrapper `v2` itself is not
refcounted on this path** - it is deleted unconditionally - so passing the address of a shared
field is a double free, exactly as the mod's comment states.

### 2.3 Is the clone's `+0x3C` private? The duplicate path

`DuplicateShip` (`phase1.cpp:2237`) uses `EntityGroup::Duplicate`. In the idb that is
`sub_503600` (`0x503600`, size `0xF6`) and it copies the component array like this:

```c
v5 = sub_A38120((int)off_275AFD0, a3);                       /* 0x503600 - new group */
sub_A2DAE0(v5, sub_5034B0, &unk_27F6A44, v7);
sub_52A980(v5, a4);
sub_616640(*(unsigned __int16 *)(a1 + 326), dword_4DD5EE0);  /* reserve count */
sub_4F9870(*(_DWORD *)(v5 + 320), *(_DWORD *)(a1 + 320), *(unsigned __int16 *)(a1 + 326), a4);
                                                             /* 0x503600 - (dst, src, count, arg) */
*(_OWORD *)(v5 + 256) = *(_OWORD *)(a1 + 256);               /* four 16-byte header fields */
*(_OWORD *)(v5 + 272) = *(_OWORD *)(a1 + 272);
*(_OWORD *)(v5 + 288) = *(_OWORD *)(a1 + 288);
*(_OWORD *)(v5 + 304) = *(_OWORD *)(a1 + 304);
*(_BYTE *)(v5 + 328)  = *(_BYTE  *)(a1 + 328);
```

`sub_4F9870` (`0x4F9870`, size `0x114`) is **not** a memcpy - it re-clones each element through the
element's own virtual slot `+0x0C` and reference-counts the result:

```c
v9 = (*(int (__thiscall **)(int, _DWORD, int))(*(_DWORD *)v8 + 12))(v8, 0, a4);   /* clone virtual */
if ( v9 ) v6 = *(int **)(v9 + 200); else v6 = &dword_4DD5F8C;                     /* +0xC8 of the clone */
a1 = v6;
_InterlockedExchangeAdd(v6 + 2, 1u);                                              /* addref */
...
result = _InterlockedExchange(v7, v11);                                           /* swap into dst */
if ( ... _InterlockedDecrement(result + 8) == 0 ) sub_A0C160(byte_4DD5FA0, result);  /* release old */
```

So **the component array is deep-cloned through the component interface, not pointer-shared.** But
the marker class's slot `+0x0C` is `sub_114CC30` - the *deactivate* that frees `+0x3C` and pushes
`MARKER_REMOVE` (2.1) - not a clone. If the marker component were one of the array elements
copied by `sub_4F9870`, duplication would itself run the deactivate on the *source* component and
free the source's `+0x3C`. It does not (the clone arrives with an *active* marker that re-sends
`PLAYER_MARKER_ADD`, `phase1.cpp:2083-2084`), so the marker component reaches the clone by a route
this pass did **not** read. **Inference** (labelled): the marker is a sibling component attached to
the group, not a member of the `+0x320` array that `sub_4F9870` walks.

### 2.4 Verdict - **still unsafe; keep the current fallback**

- Proven: the teardown path (`sub_114CC30` → `sub_7FA170`) frees the object at `+0x3C` and its
  `+8` child unconditionally (2.1, 2.2). It is not a refcount release of the wrapper.
- Proven: `+0x3C` is not something any add path writes (`0x114CC30`/`0x1223790` read it only at
  teardown; the free is a no-op on a NULL field), and the clone's `+0x320` component array is a
  deep clone (2.3) - so *if* the marker component is in that array, its `+0x3C` would still come
  from whatever the marker's own clone/attach logic puts there, which is not read.
- **The fact that would settle it:** the function that attaches/copies the marker component onto
  the duplicate (the writer of the ghost's component slot for the class whose vtable slot `+0x0C`
  is `0x114CC30`), and whether it copies the *component object* pointer, copies the `+0x3C` field,
  or creates a fresh marker (`+0x3C` NULL). Until that is read, `MARKER_REMOVE` must not be
  emitted for a non-NULL `+0x3C`.
- Code: **no change.** `phase1.cpp:2149-2173` (guard `if (shared)`, local clear of `+0x44` bit 0 /
  `+0x30` / `+0x26`, one-shot log) stays as written. The `:2100` engine call remains for the
  `+0x3C == 0` case only, which is already what the code does.

---

## 3. UNIT-2 - the nine units with no candidate

**Not settled in this pass.** The gate was run at `ref/AC4Coop`:

```
py tools/spine_gate.py
...
  recorded sizes checked against the extraction header: 38   mismatched: 0   no candidate to check: 9
VERDICT: OK
```

The gate reports the **count** (9) and not the keys: the `no candidate to check` branch prints only
the tally. Enumerating them therefore needs either that branch instrumented or a diff of
`decomp/units.json` (47 keys) against the extraction header the gate hashes. The read budget for
this pass ran out before that diff, so **no keys are claimed here and no candidate was produced** -
listing nine keys from an unrun diff would be a guess.

**Precise next request (one small tooling edit, then one idb pass):**

1. In `tools/spine_gate.py`, in the branch that increments the `no candidate to check` counter, log
   the unit key (the same string used as the `units.json` key, e.g. `"00503330"`) at that point.
   Re-run `py tools/spine_gate.py` and capture the nine keys.
2. For each key, `lookup_funcs` the VA in this idb. A non-null `fn` with a sane `size` means a
   candidate **can** be produced: `py tools/decomp.py add <va> --name <name>` → `claim` →
   `submit --evidence`. A null `fn` ("Not a function") means there is no body at that address -
   record it as permanently uncandidateable with that exact idb answer as the reason.
3. Do not close UNIT-2 on a count: it stays open until nine keys exist in the register row.

---

## 4. UNIT-3 - is `0x00C4F2A0` a slice of a 25 KB function?

### 4.1 What `lookup_funcs` says (this idb, this pass)

| query | `fn` |
|---|---|
| `0xC4DE20` | `sub_C4DE20`, `size: "0x5d"` (93 bytes) |
| `0xC4F2A0` | `sub_C4F2A0`, `size: "0x2f7"` (759 bytes) |
| `0xC4F597` | `null`, `"Not a function"` |
| `0xC4F598` | `null`, `"Not a function"` |

`0xC4DE20` is **not** a 25 KB function in this idb. Its whole body is 23 instructions and it ends in
a tail jump:

```
0xC4DE20  push esi
0xC4DE21  mov  esi, ecx
0xC4DE23  cmp  dword ptr [esi+0C4h], 0
...
0xC4DE75  mov  ecx, esi
0xC4DE77  pop  esi
0xC4DE78  jmp  sub_C54010          ; tail call, size 0x9B
```

so the "IDA merged `0xC4F2A0` as a tail chunk into a 25 KB `sub_C4DE20`" premise is **not
reproducible in this database**. Nothing containing `0xC4F2A0` is 25 KB.

### 4.2 Boundary bytes

`get_bytes(0xC4F290, 32)`:

```
0xC4F290  01 01 01 01 01 00 00 01 01 01 01 00 | CC CC CC CC |
0xC4F2A0  53 8B DC 83 EC 08 83 E4 F0 83 C4 04 55 8B 6B 04
```

The four `CC` are `int3` fill immediately before the entry, and `0xC4F2A0` begins with the
canonical aligned-frame prologue: `push ebx; mov ebx,esp; sub esp,8; and esp,0FFFFFFF0h;
add esp,4; push ebp; mov ebp,[ebx+4]`.

`get_bytes(0xC4F590, 32)`:

```
0xC4F590  5D 8B E3 5B C2 04 00 | CC CC CC CC CC CC CC CC CC CC | 53 8B DC 83 EC 08 ...
```

i.e. `pop ebp; mov esp,ebx; pop ebx; ret 4` with the `C2 04 00` at `0xC4F594`, ending **exactly**
at `0xC4F597` = `0xC4F2A0 + 0x2F7`. Then ten `int3` bytes, then the next aligned-frame prologue
(`sub_C4F5A0`, `size 0x1E8`, confirmed by `lookup_funcs` on its call xref at `0xC4F607`).

### 4.3 It is called as an entry

`xrefs_to(0xC4F2A0)` = 8 code references, from 8 distinct functions:

```
0x4BE12F  sub_4BDF10      0x50CC70  sub_50CBF0      0x5195B2  sub_519290
0x5B720E  sub_5B7140      0x79E308  sub_79E250      0x7B40F0  sub_7B4010
0xC40875  sub_C3F950      0xC4F607  sub_C4F5A0
```

### 4.4 Verdict - **separate function; the 759-byte unit is valid**

- `func_t`: a standalone `sub_C4F2A0` of `0x2F7` = 759 bytes, `0xC4F2A0..0xC4F597`.
- Bracketed on both sides by `int3` padding with an aligned-frame prologue at the entry and
  `ret 4` at the last byte - the standard MSVC `/Gy`-style function frame, not a mid-function tail.
- Called from 8 sites, one of them the *next* function's body (`0xC4F607`).
- The mod's own use confirms it is an entry: `Hook::CallClassMethod<void, void*, void*>(
  0x00C4F2A0, body, cinfo)` at `phase1.cpp:2071` (`ConstructGhostBody`).
- No unit change. The register row closes on this, and the receipts resting on `00C4F2A0` (size
  759) do not need re-reading.
- One correction to the earlier evidence file: the "25 KB `sub_C4DE20`" claim is not what this idb
  holds (4.1). If that came from a different analysis state, note it as such; either way it does
  not affect the unit.

---

## Summary

| id | verdict | code change |
|---|---|---|
| RES-1 | short-circuit **confirmed**; lock is a recursive `CRITICAL_SECTION`; `sub_A1DC00` is a pure lookup → **retry safe** | add one bounded source-3 retry in `ResolveEntityById` (`phase1.cpp:5100`) |
| SD-m3 | `sub_7FA170` **frees** `*(this+0x3C)` and its `+8` child unconditionally; the marker component's route onto the clone is still unread → **still unsafe** | none - keep the `if (shared)` fallback at `:2149-2173` |
| UNIT-2 | **0 of 9 closed** - gate prints a count, not keys; not enumerated | none (tooling: log the key in the gate's `no candidate` branch) |
| UNIT-3 | **separate function**, unit 759 valid | none |
