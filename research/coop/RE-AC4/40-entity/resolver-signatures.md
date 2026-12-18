# Object-id resolver signatures & pad-id finder — Hex-Rays verification

Scope: AC4BFSP.exe (AC4 Black Flag SP), IDB `AC4BFSP.exe.i64`, imagebase `0x400000`.
Session reopened headless (`run_auto_analysis=false`, `idle_ttl_sec=3600`), session `390094ed` left open.
All quotes below are verbatim `tools.ida.*` output from this session (disasm or Hex-Rays pseudocode).

Status: **two claims in the corpus are wrong or under-specified** — see §A.2 and §B.1a.

---

## A. `0x00744CF0` — *not* a pad-id enumerator

### A.1 It is a function

Yes. `sub_744CF0`, size **`0xC0`** bytes (0x744CF0–0x744DAF), 11 basic blocks, cyclomatic complexity 11.

```
744cf0  push ebp
744cf1  mov ebp, esp
744cf3  sub esp, 8
744cf6  push ebx
744cf7  push esi
744cf8  push edi
744cf9  mov edi, ecx          <-- `this` arrives in ECX
```

**Exact signature (IDA):** `char __thiscall sub_744CF0(_DWORD *this, _BYTE *a2)`
Confirmed by code: `this` in `ecx` (`mov edi, ecx`), one stack argument, callee-clean `retn 4` on both exits:

```
744d67  xor al, al        ; return 0
744d6d  retn 4
...
744da7  mov al, 1         ; return 1
744dad  retn 4
```

So: `char __thiscall(uint32_t *occupancy_table /*256 dwords*/, char *out_id)`.

### A.2 Full decompile, and what it really does

```c
char __thiscall sub_744CF0(_DWORD *this, _BYTE *a2)
{
  sub_A062A0(0);
  sub_A0A790(&v11);                       // build a candidate string into {ptr,len}
  v3 = v11;
  v4 = &v11[HIWORD(v12)];
  v5 = v11;
  if ( v11 == v4 )
  {
LABEL_4:
    ... release string ...
    return 0;
  }
  else
  {
    while ( *(this + (unsigned __int8)*v5) )   // THIS[char] != 0  => char already taken
    {
      if ( ++v5 == v4 )
        goto LABEL_4;
    }
    *a2 = *v5;                                 // first FREE char
    ... release string ...
    return 1;
  }
}
```

Semantics: it walks a candidate **character string** produced by `sub_A0A790` and returns the first byte `c`
for which `this[c] == 0`, writing `c` to `*a2` and returning `1`. If every candidate is already marked in the
caller's 256-dword occupancy table it returns `0` and does not touch `*a2`.

This is a **single-byte "first unused name" allocator**, not a numeric pad-id enumeration. The occupancy table
is caller-supplied (`v12 = *(_DWORD **)(*(_DWORD *)(v2 + 2040) + 4)` in the caller), so `0x744CF0` has no
notion of "pad id" of its own — it is a generic "pick an unused 1-char name" helper.

### A.3 The `sub_76BF10()` claim — half right

**`sub_76BF10` does return the constant 1. Verified, whole function, 6 bytes:**

```
76bf10  mov eax, 1
76bf15  retn
```
```c
int sub_76BF10()
{
  return 1;
}
```

**But `0x744CF0` does not call it.** The callee set of `0x744CF0` is exactly
`{0xA062A0, 0xA0A790, 0x80AC30}` — `0x76BF10` is not among them. The dependency is one level down:

`0x744CF0` → `sub_A0A790` → `sub_76BF10`.

In `sub_A0A790` (size 0xA1) the value is used as the **generator modulus**:

```c
v4 = sub_76BF10();          /*0xa0a7a7*/
v5 = *(this + 1);           // start character
v11 = v4;                   // == 1
v12 = v5;
...
  result = (v5 + 1) / v11;
  v5     = (v5 + 1) % v11;  // == 0, always
  if ( v5 == v12 ) return result;
  if ( (unsigned __int8)sub_A0D3C0(v5) ) goto LABEL_3;   // append v5
```
```
a0a82f  div [ebp+var_8]     ; var_8 == 1
a0a832  mov ebx, edx        ; ebx = remainder == 0, always
```

With `v11 == 1` the step `(v5+1) % 1` is identically `0`, so the iterator can never advance past the first
candidate. Consequence: the string produced is at most a single character (or the loop never terminates if the
start value was non-zero), i.e. **the generator cannot produce a second, let alone an N-th, candidate name**.
That is the mechanism behind the "only one pad id" observation.

Correction to the corpus wording: `sub_76BF10` is not a pad-id-specific constant — it is a generic
"iteration-count / step = 1" stub with **17 distinct callers** (`sub_5995B0`, `sub_7EFDB0`, `sub_7EFDF0`,
`sub_806AC0`, `sub_833550`, `sub_8335A0`, `sub_834510`, `sub_A0A790`, `sub_AEC670`, `sub_AEDE20`,
`sub_AF6200`, `sub_CF3080`, `sub_D45390`, `sub_FFF710`, `sub_FFF770`, `sub_15717A0`, `sub_1D26C40`) and
~303 xrefs total. Patching it would affect string-name generation globally, not pads.

### A.4 Callers — exactly one, and it is a vtable method

`xrefs_to 0x744CF0` = **1** code xref: `0x1831844`, inside `sub_18317F0` (size 0x1B3).

```c
v12 = *(_DWORD **)(*(_DWORD *)(v2 + 2040) + 4);
LOBYTE(a2) = 0;
sub_744CF0(v12, &a2);                      /*0x1831844*/
v5  = sub_79BEC0(a2);                      // make id/key from the chosen char
v14 = sub_79E120(v5, HIDWORD(v5));         // look it up
if ( !v14 )
{
  v13 = sub_79BEC0(a2);
  sub_407A00("local");                     // <-- string literal "local"
  v14 = sub_7A2840(v13, HIDWORD(v13), 1, &v16);   // create if absent
  ...
}
*(this + 63) = (unsigned __int8)a2;
sub_1B06CE0(v2, this + 76, v10);
return sub_734500(v12, *(this + 2), (unsigned __int8)a2);
```

`sub_18317F0` itself has **zero code callers**; its only xref is a **data** reference at `0x26FA978`
(vtable slot). Therefore `0x744CF0` is reached through a virtual dispatch, **once per call** of that method —
a create-or-lookup-by-generated-name path (`"local"`), not a per-frame path and not a debug-only path.

**Detour risk: low on frequency.** A hook here fires at object/ident creation, not per frame. The real risk is
semantic: it is one byte wide and its output feeds `sub_79BEC0`/`sub_7A2840` (string-keyed identity creation),
so a detour changes the *name*, not an id — and because of §A.3 the generator is already degenerate, so a
detour cannot recover the missing candidates. **This is not the right lever for pad ids.**

---

## B. Object-id functions

### B.0 The registry singleton — new, and the single most useful fact here

`unk_4DD9824` (VA `0x004DD9824`) is the global object-id registry. Proven twice, independently:

```
9f0b54  push ecx                       ; obj = incoming this
9f0b55  mov ecx, offset unk_4DD9824     ; registry
9f0b5a  call sub_A200D0
```
```
a0757c  mov ecx, offset unk_4DD9824     ; registry
a07581  call sub_A1F160
```

The registry's table is at `registry+16`, element count `uint16` at `registry+22`, stride **16 bytes**:

```c
v5 = *(unsigned __int16 *)(this + 22);
if ( *(_WORD *)(this + 22) )
{
  v7 = *(_DWORD **)(this + 16);
  v8 = v7;
  while ( v8[2] != a2 && (*v8 != a3 || v8[1] != a4) )   // match owner OR (id_lo,id_hi)
  {
    ++v6; v8 += 4;                                       // 4 dwords = 16 bytes
    if ( v6 >= v5 ) goto LABEL_7;
  }
  return &v7[4 * v6];
}
```
```c
sub_A1EAE0(a3, HIDWORD(a3), a2, dword_4DD5EF8);   // insert: (id_lo, id_hi, owner, extra)
sub_A1DCF0(a2, a3, HIDWORD(a3));
```
→ entry layout `{ uint32 id_lo; uint32 id_hi; void* owner; uint32 extra; }`.

Insert order proven by `sub_A1F2F0`: `sub_A1F160(a3, SHIDWORD(a3))` = **`(lo, hi)`**, low word first.
Independently confirmed by `sub_A07560`: `sub_A1F160(*a2, a2[1])` on a `_QWORD`, and
`if (!*(_QWORD *)a2)` treats the pair as one 64-bit id.

### B.1 `0x00A1F160` — this *is* the id→object resolver

size `0xB5`, 3 exits, all `retn 8`.

```
a1f163  push ecx
a1f166  mov esi, [ebp+arg_0]    ; id_lo
a1f16c  mov edi, [ebp+arg_4]    ; id_hi
a1f169  mov ebx, ecx            ; registry, in ECX  => __thiscall
...
a1f17e  mov ecx, offset unk_4DD601C
a1f183  call sub_D587F0         ; EnterCriticalSection
...
a1f1a0  mov esi, [eax+8]        ; entry->owner
...
a1f1b5  retn 8
```

```c
int __stdcall sub_A1F160(int a1, int a2)
{
  if ( !a1 && !a2 ) return 0;                 /*0xa1f178*/
  sub_D587F0(&unk_4DD601C);                   // lock
  if ( !byte_27F4AC6 ) { sub_AC6580(&unk_4DD601C); return 0; }   /*0xa1f20c*/
  v2 = sub_A1E8D0(0, a1, a2);                 // scan by (id_lo, id_hi)
  if ( v2 ) { v3 = *(_DWORD *)(v2 + 8); sub_AC6580(&unk_4DD601C); return v3; }  // owner
  v5 = sub_A076F0(a1, a2);  if (v5) { ...; return v5; }
  v6 = sub_A1DC00(a1, a2);  ...; return v6;
}
```

IDA labels it `__stdcall`, **but the body uses `ecx` (`mov ebx, ecx`, forwarded to `sub_A1E8D0`), and it ends
in `retn 8`** — therefore it is `__thiscall(registry, id_lo, id_hi)`, 8 bytes of stack args.

The `+8` field really is a pointer, not an index — two independent dereferences of the result:
`v3 = *a3; ... *(_DWORD *)(v3 + 4) & 0x3FFFF` (in `sub_A07560`) and `if ( !a1 && !a2 )` + `v8[2] != a2` where
`a2` is the object pointer in `sub_A200D0`'s reverse lookup.

**Failure semantics (the precise answer to "stale-safe?"):**

```
a1f172  test esi, esi
a1f174  jnz  short loc_A1F17E
a1f176  test edi, edi
a1f178  jz   loc_A1F20A        ; return 0
```
* id `(0,0)` → `0`
* id system not up (`byte_27F4AC6 == 0`) → `0`
* id not present in any of the three tables → `0`

It returns **0 for an id it does not know**. It does **not** validate that a *hit* is still alive: there is no
version check, no magic/liveness check, no generation counter in the scan — it is a pure linear table probe
(`while ( v8[2] != a2 && (*v8 != a3 || v8[1] != a4) )`). So an entry that was never removed on destruction
yields a **dangling pointer**, not 0. "Stale-safe" is true only in the "unknown ⇒ 0" sense.

### B.1a [REFUTED 2026-10-27] "0x009F0B50 returns only the low dword" — it returns EDX:EAX

**Status: REFUTED 2026-10-27 — disassembly of `sub_A200D0`'s epilogue, IDB session `4f76b23d`.** All three live
lookup paths share one epilogue (`a20123 mov edx,edi` / `a20126 mov eax,esi` / `a2012d retn 0Ch`), and a 4th mints
via `lock xadd [0x4DD982C]` with hi = 0, so every path returns EDX:EAX. The original reasoning trusted IDA's `int`
prototype, which truncates the decompiler view, not the machine's return. The correct row is the `0x009F0B50`
entry in the §C signature table. The text below is kept verbatim as history — it shows the failure mode.

```c
int __thiscall sub_9F0B50(void *this)
{
  return sub_A200D0(this, 0, 1);   /*0x9f0b5f*/
}
```
```
9f0b50  push 1
9f0b52  push 0
9f0b54  push ecx
9f0b55  mov ecx, offset unk_4DD9824
9f0b5a  call sub_A200D0
9f0b5f  retn
```

Real prototype: `int __thiscall GetObjectID(void* obj)` (obj in `ecx`, **zero** stack args, `retn`).
It forwards to `sub_A200D0(registry, obj, /*create*/0, /*fastpath*/1)`.

`sub_A200D0`'s hit path returns `*v4` — i.e. `entry[0] = id_lo` — and its persistent path returns
`sub_A076A0(a2)`, while its generic path does
`__int64 v8 = sub_A1EC40(a2); v5 = v8;` with `v5` a **32-bit** local. Every path narrows to 32 bits.
Since the table key is proven 64-bit (`{lo,hi}`, §B.0), **`0x9F0B50` yields the low half only**.

Not proven to 100% from the decompile alone (IDA may have mis-sized `sub_A1EC40`'s return), so this is flagged
as high-confidence-but-verify: call `0x9F0B50` on a live NPC and compare `eax` against the 64-bit id observed on
the wire. If they differ in the upper half, read the pair from the registry entry instead.

### B.2 `0x009F0B10` — confirmed: **not** a stale-safe resolver

size `0x36`. Decompile and disassembly agree, and confirm the previous study exactly (calls `0xA38120`,
`0xA2B630`, `0x1426100`):

```c
int __thiscall sub_9F0B10(void *this, int a2, int a3)
{
  v4 = sub_A38120(off_27F27C4, a2);   /*0x9f0b27*/
  sub_A2B630(this, v4);               /*0x9f0b2b*/
  nullsub_26();                       /*0x9f0b36*/   == 0x1426100
  return v4;
}
```
```
9f0b1a  mov  ecx, off_27F27C4
9f0b20  push eax
9f0b21  push ecx
9f0b22  call sub_A38120
9f0b2b  call sub_A2B630
9f0b36  call nullsub_26
```

`sub_A38120` is allocate-or-pass-through and **has no failing path at all**:

```c
int __cdecl sub_A38120(int a1, int a2)
{
  result = a2;
  if ( !a2 )                                        /*0xa38128*/
  {
    v3 = *(_DWORD *)(a1 + 24);
    v4 = sub_A085B0(v3, *(_BYTE *)(a1 + 88) & 0x7F, dword_4DD5EE0);
    v5 = sub_4061F0(v3, 1, v4);
    (*(void (__cdecl **)(int))(a1 + 48))(v5);       // vtable call, +48
    return v5;                                      // NEW index
  }
  return result;                                    // id handed straight back
}
```

So `0x9F0B10(id)` = *"if `id` is 0, mint a fresh index; otherwise return `id` verbatim"*, then poke it into
`this`. It never consults the registry, never returns 0, and **cannot distinguish live from dead** — passing 0
silently constructs. Confirmed: unsuitable as a resolver; using it on a stale id resurrects an empty wrapper.

### B.3 `0x00A200D0` — object → id, the real body behind `GetObjectID`

size `0xCC`, `__thiscall`, 4 parameters (registry in `ecx` + 3 stack args ⇒ `retn 12`; the single call site at
`9f0b58..9f0b5a` pushes exactly 3).

```c
signed __int32 __thiscall sub_A200D0(volatile signed __int32 *this, int a2, char a3, char a4)
{
  if ( a2 )                                            /*0xa200e0*/
  {
    sub_D587F0(&unk_4DD601C);                          // lock
    if ( byte_27F4AC6 )                                /*0xa200f7*/
    {
      if ( a4 )                                        // fast path
      {
        v4 = (signed __int32 *)sub_A1E8D0(a2, 0, 0);   // reverse lookup by OWNER
        if ( v4 ) { v5 = *v4; return v5; }             // -> entry[0] = id_lo
        v7 = *(_DWORD *)(a2 + 4);
        if ( (v7 & 0x3FFFF) != 0 && (v7 & 0x10000000) != 0 )
          { v5 = sub_A076A0(a2); return v5; }          // persistent-id path
      }
      v8 = sub_A1EC40(a2);                              // 64-bit per IDA
      v5 = v8;
      if ( !v8 && a3 )                                  // create
      {
        v5 = _InterlockedIncrement(this + 2);           // registry+8: monotone counter
        sub_A1F2F0(a2, v5, 0, 0, 0);                    // register (obj, new id)
      }
      return v5;
    }
    sub_AC6580(&unk_4DD601C);                           // unlock
  }
  return 0;                                             /*0xa20128*/
}
```

Semantics: reverse-index lookup `owner → id_lo`; fall back to the object's own persistent handle when
`obj+4 & 0x3FFFF` and `obj+4 & 0x10000000` are both set; otherwise read the id from the object; mint a new one
only if `create` and both failed. Returns 0 for a null object or when the id system is down.
Note the counter is `registry+8` (`_InterlockedIncrement(this + 2)`), which is why runtime ids are allocation
order and therefore session-scoped.

### B.4 `0x00A38120` — allocate-or-pass-through (already quoted in §B.2)

size `0x41`, `int __cdecl(int classDescriptor, int existing_id)`, 2 args, `retn`. Never fails.
`off_27F27C4` is the class descriptor it allocates from. This is the function to **avoid** when you want a
lookup: its zero-input behaviour is *construction*.

### B.5 `0x009F0B10` vs `0x009F0B50` — two different accessors

`0x9F0B50` = object → id (read-only, `create=0`). `0x9F0B10` = id → *wrapper handle* (get-or-construct).
They share no edge; `0x9F0B10` never reaches `0xA200D0`. The earlier note
(`> dispatch stated: GetObjectID 0x9F0B50 → 0x9F0B10 → 0xA38120 → 0xA200D0`) is a chain that does not exist.

---

## C. Signature table

| address | prototype | returns on success | returns on failure | safe to call from a hook? | evidence quote |
|---|---|---|---|---|---|
| **`0x00A1F160`** | `void* __thiscall resolve(void* registry /*ecx, use 0x004DD9824*/, uint32_t id_lo, uint32_t id_hi)` — `retn 8` | the object pointer stored in `entry+8` | `0` for `(0,0)`, for "id system down", and for any id absent from all 3 tables. **A present-but-destroyed id returns a dangling pointer, not 0** | **Yes, with two gates.** CS is reentrant on the calling thread; the `byte_27F4AC6` check happens *after* the lock and short-circuits to `0` before any table deref. Must gate on `unk_4DD601C != 0` (the CS *pointer* is dereferenced before any check). O(n) linear probe **under a global CS** — fine at packet rates, not in a render-loop hook | `a1f17e mov ecx, offset unk_4DD601C` / `a1f183 call sub_D587F0` / `a1f1a0 mov esi, [eax+8]` / `a1f1b5 retn 8`; `if ( !byte_27F4AC6 ) { sub_AC6580(&unk_4DD601C); return 0; }` |
| `0x00A200D0` | `int __thiscall get_id(void* registry /*ecx*/, void* obj, char create, char fastpath)` — `retn 12` | `id_lo` (32-bit) | `0` (null object, or `byte_27F4AC6 == 0`, or no id and `create == 0`) | Yes, same CS discipline; takes the lock itself. **Do not pass `create=1`** from a hook — it registers/allocates (`_InterlockedIncrement(this+2)`) | `if ( a2 ) { sub_D587F0(...); if ( byte_27F4AC6 ) {` … `v4 = sub_A1E8D0(a2,0,0); if (v4) { v5 = *v4; ... return v5; }` |
| `0x009F0B50` | `int __thiscall GetObjectID(void* obj /*ecx*/)` - `retn` (the `int` prototype is **IDA's, not the machine's**) | **u64 in EDX:EAX** - the high half is real, not padding (**not** `id_lo` only) | `0` (both halves zero) | Yes - pure thunk, forwards `(registry, obj, 0, 1)`; never allocates. All three lookup paths share the epilogue `a20123 mov edx,edi` / `a20126 mov eax,esi` in `sub_A200D0`; a 4th path mints from `lock xadd [0x4DD982C]` (per-process counter, so minted ids cannot match across clients) | `9f0b50 push 1` / `9f0b52 push 0` / `9f0b54 push ecx` / `9f0b55 mov ecx, offset unk_4DD9824` / `9f0b5a call sub_A200D0` |
| `0x009F0B10` | `int __thiscall(id_or_zero, flags)` — `retn 8` | the id (passed straight through when non-zero) | **cannot fail** — `0` input ⇒ allocates a fresh index | Unsafe as a resolver: resurrects dead ids as empty wrappers | `result = a2; if ( !a2 ) { ... (*(...)(a1+48))(v5); return v5; } return result;` |
| `0x00A38120` | `int __cdecl alloc_or_pass(int classDescriptor, int existing_id)` — `retn` | `existing_id` if non-zero, else a newly minted index | **no failure path** | No — its `0` input constructs an object index | `if ( !a2 ) { ... v5 = sub_4061F0(v3,1,v4); (*(void (__cdecl **)(int))(a1+48))(v5); return v5; } return result;` |
| `0x00744CF0` | `char __thiscall(uint32_t* occupancy /*256 dwords*/, char* out)` — `retn 4` | `1`, `*out` = first unused char | `0`, `*out` untouched | Low frequency (1 caller, vtable-dispatched), but it names *strings*, not ids — wrong lever | `while ( *(this + (unsigned __int8)*v5) ) ... *a2 = *v5; ... return 1;` |

### Declaration to adopt

```c
// registry singleton lives in .data at a fixed VA
#define AC4_ID_REGISTRY  ((void*)0x004DD9824)

// 0x00A1F160 : id(64) -> object*, 0 on unknown
typedef void* (__thiscall *PFN_AC4_ResolveId)(void* registry, uint32_t id_lo, uint32_t id_hi);

static inline void* ac4_resolve_object(uint64_t id)
{
    return ((PFN_AC4_ResolveId)0x00A1F160)(AC4_ID_REGISTRY,
                                           (uint32_t)(id & 0xFFFFFFFF),   // low  first
                                           (uint32_t)(id >> 32));         // high second
}
```

`__thiscall` is correct and required: `registry` in `ecx`, `lo`/`hi` pushed right-to-left, callee pops 8.
If your toolchain cannot express `__thiscall` (or you are writing a naked detour), the equivalent that MSVC
also emits correctly is
`void* __fastcall f(void* registry /*ecx*/, void* edx_unused, uint32_t lo, uint32_t hi)` — same register
assignment and same callee-clean stack behaviour. **Do not** declare it `__cdecl` or `__stdcall` without `ecx`:
the registry is only ever read from `ecx` (`a1f169 mov ebx, ecx`), so a wrong convention silently scans
whatever happens to be in `ecx`.

---

## Recommendation

**Call `0x00A1F160` for id → object**, with `ecx = 0x004DD9824` and the 64-bit id split `(low, high)`. It is
the only one of the five with a genuine miss path: it returns `0` for an id absent from the registry, for
`(0,0)`, and for the whole "id system not up" case, and it does that head of any table dereference. It is
hooked-safe because the critical section it takes is a real `CRITICAL_SECTION` (reentrant on the calling
thread, so a hook invoked from inside the engine's own id code cannot self-deadlock), and because the
`byte_27F4AC6` guard turns a pre-world-load call into a clean `0` instead of a null deref. The two caveats are
unavoidable and must be coded around: (a) a *hit* is not proof of life — the scan is a pure table probe with no
liveness check, so maintain your own tombstones and treat "destroyed" as semantically different from "returns
0"; and (b) it is an O(n) linear probe over a 16-byte-stride array while holding a global lock, so cache the
result per id per frame rather than resolving the same id repeatedly, and do not call it from a render-thread
hook at high rate. **Avoid `0x9F0B10` and `0x00A38120` for lookups entirely** — `0xA38120` has no failing
branch and turns a `0` input into a freshly minted index, so feeding it a dead id resurrects an empty wrapper
rather than reporting a miss. Use `0x9F0B50` only for object → id; it returns the full 64-bit id in EDX:EAX
(the old "low 32 bits only" note in §B.1a was **refuted 2026-10-27** — see the §C table row). And
`0x744CF0` should be left alone: it is a one-byte string-name allocator reached once per vtable-dispatched
creation call, whose candidate generator is already degenerate because `sub_76BF10()` hard-codes the step to
`1` (making `% v11` identically 0); detouring it would rename objects, not fix pad ids.

---

## Resolver call verification (2026-10-25)

Read-only IDA pass over `ida:AC4BFSP.exe.i64` (session `390094ed`). Two assumptions behind the coop id
resolver were tested: the return width of `0x009F0B50` (`GetObjectID`) and the argument order / calling
convention of `0x00A1F160`. Both are answered below from raw disassembly; where the Hex-Rays output and the
machine code disagree, the machine code is quoted and the decompiler is called out as wrong.

### A1. `0x009F0B50` GetObjectID return width -- VERDICT: 64-BIT. The "narrows to 32 bits" note is REFUTED

Complete function (6 instructions):

```
9f0b50  push 1
9f0b52  push 0
9f0b54  push ecx
9f0b55  mov ecx, offset unk_4DD9824
9f0b5a  call sub_A200D0
9f0b5f  retn
```

Three separate reasons this returns a full 64-bit value in **EDX:EAX**:

1. Nothing between `call` and `retn` touches EDX (no `xor edx,edx`, no write at all), so the callee's EDX
   is the caller's high dword. On x86 a `uint64_t` return *is* EDX:EAX.
2. The decompiler line `int __thiscall sub_9F0B50(void *this) { return sub_A200D0(this, 0, 1); }` is a
   **mis-parse and must not be trusted**. The pushed `ecx` is the incoming `this` = the *object*, i.e. `a2`;
   ECX itself is reloaded with the registry address. The real call is
   `sub_A200D0(&unk_4DD9824 /*ecx*/, obj, /*create*/0, /*fast*/1)`.
3. `retn` with no operand after three `push`es proves three stack arguments, again matching (2) and not a
   one-argument call.

`sub_A200D0` return sites (raw asm; IDA's `signed __int32` return type there is a decompiler artifact):

```
a20114  mov esi, [eax]          ; entry[0] = id_lo   (object->id table hit)
a20116  mov edi, [eax+4]        ; entry[1] = id_hi
a20119  mov ecx, offset unk_4DD601C
a2011e  call sub_AC6580         ; LeaveCriticalSection
a20123  mov edx, edi            ; <-- HIGH dword into EDX
a20126  mov eax, esi            ; <-- low  dword into EAX
a2012d  retn 0Ch
```

```
a2014c  mov esi, eax / a2014e  mov edi, edx     ; sub_A076A0 (second table) 64-bit passthrough
a2015b  mov edi, edx / a2015d  mov esi, eax     ; sub_A1EC40 result 64-bit passthrough
a20190  xor eax, eax / a20193  xor edx, edx     ; miss => (0,0)
a20199  retn 0Ch
```

So **EDX carries the high dword on every non-miss path** -- and on the composition path it carries the
version bits, not garbage and not zero. The earlier "high-confidence-but-unverified" claim that `0xA200D0`
"narrows to 32 bits and returns only the low dword" (recorded as AC4-F-4205, part 1) is refuted at the
instruction level. It looked true because the decompiler rendered `v5 = v8` with an `__int64 v8` and silently
dropped the `mov edi, edx`; the binary keeps it.

#### The authoritative 64-bit composition: `sub_A1EC40`

```
a1ec46  mov eax, [ecx]           ; map holder = *(registry+4)
a1ec4a  mov edi, [ebp+arg_0]     ; obj
a1ec5b  call sub_A5B4F0          ; map lookup -> entry
a1ec67  mov edx, [edi+4]         ; obj->flags
a1ec6a  mov esi, [eax]           ; *mapValue = index
a1ec6c  sar edx, 12h
a1ec71  and edx, 3Fh             ; [37:32] 6-bit version
a1ec76  or  eax, esi             ; EAX = index
a1ec80  or  edx, ecx             ; EDX = version
a1ec86  retn 4
```

Return value: `EAX = *mapValue` (index, `[31:0]`), `EDX = (*(uint32_t*)(obj+4) >> 18) & 0x3F` (version,
`[37:32]`). That is exactly `CONCAT44((*(int*)(obj+4) >> 0x12) & 0x3F, *mapValue)`, the value the corpus
study described as `& 0x3fffffffff`; the 40-bit mask is realised by the `and edx,3Fh` on the high half rather
than by a 64-bit AND. The not-found path also returns EDX:EAX = 0 (`a1ec89 mov edx,[ebp+var_8]` /
`a1ec8c xor eax,eax` / `a1ec90 or eax,esi` / `a1ec93 or edx,ecx`). It is `retn 4`: `sub_A1EC40` is
`__thiscall` with **one** stack arg, called as `sub_A1EC40(registry+4, obj)`.

Relationship to `0x9F0B50` -> `sub_A200D0(reg, obj, 0, 1)`: three value-producing paths, in priority order,

1. `sub_A1E8D0(reg, obj, 0, 0)` hit -> returns `entry[0]` in EAX and `entry[1]` in EDX, i.e. the id that was
   registered for that object (16-byte entries; the object->id direction of the same table);
2. `(*(uint32_t*)(obj+4) & 0x3FFFF) && (*(uint32_t*)(obj+4) & 0x10000000)` -> `sub_A076A0(&byte_4DD5FA0, obj)`,
   64-bit passthrough;
3. otherwise -> `sub_A1EC40(reg+4, obj)`, the composition above.

All three produce the same shape: low dword = index, high dword = version in bits `[5:0]`. **The version is on
the wire on every path**, so the 64-bit id we store is the engine's own id, not an invention.

#### Verdict A1: YES, the full 64-bit id (index + 6-bit version) is obtainable from `0x9F0B50`

...but only if the declaration is 64-bit:

```cpp
// 0x009F0B50 : object* -> uint64_t id   (EDX:EAX).  IDA's 'int' return type is WRONG.
typedef uint64_t (__thiscall *PFN_AC4_GetObjectID)(void* obj);
```

This is the trap that made the old note look right: the IDB type is `int`, so anything generated from the
decompiler -- or any mod that declares `uint32_t GetObjectID()` -- reads EAX only and silently loses the
version, after which `((ManagedObject*)obj)->GetObjectID() != id` fails for every real id. Our wrapper is
correct **iff** `GetObjectID` is declared `uint64_t`. No other function is needed; `0x9F0B50` is the
authoritative object -> id entry point.

### A2. `0x00A1F160` prototype, argument order, calling convention -- VERDICT: our call is CORRECT

```
a1f160  push ebp
a1f161  mov ebp, esp
a1f163  push ecx
a1f164  push ebx
a1f165  push esi
a1f166  mov esi, [ebp+arg_0]     ; arg0 = id_lo
a1f169  mov ebx, ecx             ; registry comes from ECX  => __thiscall
a1f16b  push edi
a1f16c  mov edi, [ebp+arg_4]     ; arg1 = id_hi
a1f172  test esi, esi
a1f174  jnz  short loc_A1F17E
a1f176  test edi, edi
a1f178  jz   loc_A1F20A          ; (0,0) -> return 0
a1f17e  mov ecx, offset unk_4DD601C
a1f183  call sub_D587F0          ; EnterCriticalSection
a1f188  cmp  byte_27F4AC6, 0
a1f18f  jz   short loc_A1F200    ; id system down -> leave + return 0
a1f191  push edi                 ; a4 = id_hi
a1f192  push esi                 ; a3 = id_lo
a1f193  push 0                   ; a2 = 0  (object selector unused)
a1f195  mov ecx, ebx
a1f197  call sub_A1E8D0
a1f19c  test eax, eax
a1f19e  jz   short loc_A1F1B8
a1f1a0  mov esi, [eax+8]         ; entry[+8] = object pointer
a1f1a8  call sub_AC6580          ; LeaveCriticalSection
a1f1b5  retn 8                   ; __thiscall, 2 stack args, callee pops
```

**Exact prototype:** `void* __thiscall sub_A1F160(Registry* this /*ecx*/, uint32_t id_lo, uint32_t id_hi)`,
`retn 8`. **Two** stack arguments, not three. IDA's `__stdcall` label is wrong -- it reads `ecx`
(`a1f169 mov ebx, ecx`) and the callee pops the two args, which is `__thiscall` (or `__fastcall` with a
dummy EDX).

The three-argument shape quoted earlier --
`while (v8[2] != a2 && (*v8 != a3 || v8[1] != a4))` -- belongs to **`sub_A1E8D0`**, the linear scan that
`0xA1F160` calls, not to `0xA1F160` itself. `sub_A1E8D0` is
`(_DWORD* __thiscall)(this = registry, a2 = object-or-0, a3 = id_lo, a4 = id_hi)` and `0xA1F160` always
passes `a2 = 0` (`a1f193 push 0`), which switches the scan to pure id matching. So the "third argument we are
not passing" is the *object selector* used by the reverse (object -> id) direction; it is internal to the
scan, `0xA1F160` does not take it, and **nothing needs to be added to our call**.

Field mapping inside the scan: `a3` is compared with `*v8` = `entry[0]`, `a4` with `v8[1]` = `entry[1]`.
Entry stride is `v8 += 4` dwords = 16 bytes, layout `{uint32 id_lo; uint32 id_hi; void* obj; uint32 pad;}`,
count at `this+22` (uint16), array pointer at `this+16`:

```
_DWORD *__thiscall sub_A1E8D0(int this, int a2, int a3, int a4) {
  v5 = *(uint16*)(this + 22);  v7 = *(void**)(this + 16);
  while ( v8[2] != a2 && (*v8 != a3 || v8[1] != a4) ) { ++v6; v8 += 4; if (v6 >= v5) goto miss; }
  return &v7[4 * v6];   /* miss: return nullptr */
}
```

#### Registry base: `0x004DD9824` is the object's address, so ECX = the constant

Real caller (`sub_449600`, a thin facade over the resolver):

```
449600  push ebp
449601  mov ebp, esp
449603  mov eax, [ebp+arg_4]
449606  push esi
449607  mov esi, ecx
449609  mov ecx, [ebp+arg_0]
44960c  push eax
44960d  push ecx
44960e  mov ecx, offset unk_4DD9824
449613  call sub_A1F160
449618  test eax, eax
44961a  jz short loc_449628
44961c  mov edx, [esi+4]
44961f  push eax
449620  push edx
449621  mov ecx, esi
449623  call sub_441EC0
44962a  retn 8
```

`mov ecx, offset unk_4DD9824` loads the **address itself**; there is no dereference anywhere on this path.
`0x9F0B50` loads the same constant the same way (`9f0b55 mov ecx, offset unk_4DD9824`). A pointer variable
would have produced `mov ecx, dword_4DD9824` (or `mov ecx, ds:4DD9824`); it does not. This is also
consistent with `sub_A1E8D0` using it as `this` with struct fields at `+16` and `+22` -- the registry is a
struct residing in `.data`, and `ECX = 0x004DD9824` exactly. Our literal is right.

#### Miss behaviour and staleness

Three stages, then zero:

1. `sub_A1E8D0(registry, 0, id_lo, id_hi)` -- flat 16-byte entry array; hit returns `entry[+8]`.
2. `sub_A076F0(&byte_4DD5FA0, id_lo, id_hi)` -- second id table (nested maps at `this+164`):
   `if (v5 && (v6 = sub_A5B4F0(**v5, a2, 0)) != nullptr && (v7 = *v6) != nullptr) return *v7; else return 0;`
3. `sub_A1DC00(registry, id_lo, id_hi)` -- nested map: `return *(_DWORD*)v4;` else `return 0`.

A miss in all three returns **0**, as does `(0,0)` and `byte_27F4AC6 == 0` (tail: `a1f20b pop esi` /
`a1f20c xor eax, eax` ... `retn 8`).

Stale pointers: **yes, possible.** `0xA1F160` applies no liveness or version re-validation to `entry[+8]`;
it returns the stored pointer raw. The only anti-staleness property is that the 6-bit version is part of the
*lookup key*, so a recycled slot re-registered under a new generation will not match the old id. A slot that
was never unregistered -- or one destroyed without bumping its generation -- yields a **dangling pointer**,
not 0. Registration (`sub_A1F2F0`) writes `{id_lo, id_hi, obj}` via
`sub_A1EAE0(a3, HIDWORD(a3), a2, dword_4DD5EF8)`, which is what fixes the field order used above.

#### Verdict A2: our call is correct as written -- no change

```cpp
// void* __thiscall(Registry* /*ecx = 0x004DD9824*/, uint32_t id_lo, uint32_t id_hi) ; retn 8
Hook::CallClassMethod<void*, void*, uint32_t, uint32_t>(
    0x00A1F160, (void*)0x004DD9824, (uint32_t)id, (uint32_t)(id >> 32));
```

ECX = registry constant: correct. arg0 = id_lo: correct (`a3`, compared against `entry[0]`). arg1 = id_hi:
correct (`a4`, compared against `entry[1]`). Return `void*`: correct (`entry[+8]`), and it is the *object*
you asked for, not an id. No third argument is missing. Two behavioural notes for the caller, not fixes:
the returned pointer is **borrowed** (no AddRef, no liveness check at return, O(n) probe under the global id
`CRITICAL_SECTION`), so keep the resolving 64-bit id alongside it and treat `GetObjectID() == id` on use as
the validity test -- which is precisely the check A1 proves is meaningful, *provided* `GetObjectID` is
declared `uint64_t`.

### Summary of assumption status

| Assumption | Status | Consequence for our code |
|---|---|---|
| `0x9F0B50` returns only the low 32 bits | **REFUTED** | Full 64-bit id in EDX:EAX; keep storing 64 bits. Supersedes part (1) of AC4-F-4205. |
| `0x9F0B50` == `sub_A1EC40` composition | **CONFIRMED** (as path 3; paths 1-2 return the registered id) | `[31:0]` index, `[37:32]` 6-bit version |
| `0xA1F160` takes 2 args + ECX, `retn 8` | **CONFIRMED** | Our `CallClassMethod<void*, void*, uint32_t, uint32_t>` is right |
| `0x004DD9824` is the object address (no deref) | **CONFIRMED** | Pass the literal, not `*(void**)0x4DD9824` |
| Resolver validates liveness | **REFUTED** (no generation check) | Hits are borrowed pointers; cache per frame |
