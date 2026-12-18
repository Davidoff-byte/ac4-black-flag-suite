# Three defective negatives, re-tested (2026-11-10)

Re-tests the three negatives whose **method** was defective (not merely weak), per
`ops/evidence/negative-method-audit.md` claims 12, 8 and 5. Every address below was read in this session
from the opened IDB — IDA Pro 9.3 via the `ida` MCP server, session `326a6698`, image base `0x400000`.

**Binary scope.** All findings are about **`AC4BFSP.exe.i64`** (the pinned image at
`ref/ida/AC4BFSP.exe.i64`). `AC4BFMP.exe` was **not** opened in this pass, so every absence statement below
is "absent from the SP binary", not "absent from the engine" (RULES-RE.md rule 4).

Method tags used: **METHOD** (the exact calls run), **COVERED** (the encoding/address families actually
covered), **NAMES** (name-based filtering, if any — none of the conclusions here rely on names).

---

## 1. Boarding — the caller was missing because the index was broken, not because it does not exist

### 1.1 What the earlier note did and did not do

`boarding-trigger.md` §2 located the routine and quoted its gate, but its UNPROVEN section records the real
failure: "`sub_1235600` is a reporter, and its caller could not be located because the index is incomplete:
`functions.file_id` is **NULL for all rows** and `edges.src_id`/`dst_id` are **NULL**". No IDA `xrefs_to`
was ever issued. That is the defect.

### 1.2 METHOD — the xrefs, run now

```
xrefs_to 0x1235600  ->  1 code xref:  0x1236150   (fn sub_1236150, size 0x8)
xrefs_to 0x1236150  ->  1 xref, type DATA:  0x26A1928   (no containing function)
```

`0x1236150` is a two-instruction thunk (disasm, verbatim):

```
1236150 call sub_1235600
1236155 retn 4
```

And its **only** reference in the whole image is a **data** slot: `0x26A1928`. The dwords around it
(`get_bytes 0x26A18E0`, +0x90) are a vtable-shaped run in `.rdata` with the compiler's repeated stub slot
`0x01243A70` between real entries:

```
0x26a1918: 0x01243a70   0x26a191c: 0x009ee670   0x26a1920: 0x006c7780
0x26a1924: 0x01426100   0x26a1928: 0x01236150   0x26a192c: 0x01236160
0x26a1930: 0x01243a70   0x26a1934: 0x011f5310   0x26a1938: 0x01243a70
```

`0x01236150` is the thunk. **There is no direct `call sub_1235600` anywhere in the image.** The routine is
reached only as a virtual-dispatch slot.

That is the answer to "what triggers the call": **a dispatch through the object vtable at `0x26A1928`, not a
polled condition in the caller**. The identity of the object that owns that vtable (and therefore the event
or state transition that invokes the slot) is **not** established here — the vtable sits in a
multiple-inheritance block whose neighbouring slots are `0x01236160`, `0x011f5310`, `0x01426100`, and none
of those was resolved to a name.

### 1.3 The gate itself (re-decompiled, 408 lines, quoted)

The only branch in the image that emits `"No Boarding"`, verbatim from this session's decompile of
`0x1235600`:

```c
        if ( ((1 << (*((_WORD *)off_28EA4C0 + 33) & 0x1F)) /*0x1235829*/
            & *(_DWORD *)(*(_DWORD *)(v5 + 64) + 4 * (*((unsigned __int16 *)off_28EA4C0 + 33) >> 5))) == 0 )
        {
          sub_407A00("No Boarding"); /*0x123583e*/
          v12 = *((unsigned __int16 *)off_28EA4C0 + 33); /*0x1235855*/
          v82 = *(__int64 **)(*(_DWORD *)(v5 + 1392) + 460); /*0x123586e*/
          v13 = -((*(_DWORD *)(*(_DWORD *)(v5 + 64) + 4 * (v12 >> 5)) & (1 << (v12 & 0x1F))) != 0); /*0x123588d*/
          v14 = *(_DWORD *)(v5 + 1480) == 4; /*0x12358a2*/
```

and the same field read later as a payload copy, not a write:

```c
  *(_DWORD *)(v86 + 280) = *(_DWORD *)(v5 + 1480); /*0x1235ee4*/
```

### 1.4 Are the mask bit and the two enum fields set by anything this routine can reach?

Inside `sub_1235600` they are **read only**. A line-level scan of all 408 decompiled lines for
`v5 + 64`, `v5 + 1392`+460 and `v5 + 1480` returns three occurrences, all right-hand-side reads
(quoted above) — the one assignment involving `+1480` copies **out** of the field into `v86 + 280`.

* boarding/action mask: `*(_DWORD *)(*(_DWORD *)(v5 + 64) + …)` — `*(v5+64)` is a **pointer** to the
  bitset; the routine indexes it, never writes it.
* `*(*(v5 + 1392) + 460)` — `v5+1392` is the naval-manager pointer (`naval-insert-path.md` §3 shows the
  same `[edi+570h]` = manager at `0x12350BB`); `+0x1CC` is read, never written here.
* `*(v5 + 1480)` — read twice, written nowhere in this body.

Writers elsewhere in the image were **not** enumerated in this pass, so "nothing sets these fields" is
**not** claimed. What is proven is narrower and sufficient for the route decision: this routine cannot be
made to *run* by writing them.

### 1.5 The second raiser caller (found by the same xref call)

`xrefs_to 0x107EC20` returns exactly two code sites:

```
0x12358d8  inside sub_1235600   (the gate above)
0x12d1819  inside sub_12D16F0   (a second, separate producer)
```

`sub_12D16F0` (decompiled, 0x139 bytes) uses the same object convention — `v4 = *(_DWORD **)(a1 + 12);` —
and guards its call on a mask test plus a field:

```c
  v4 = *(_DWORD **)(a1 + 12);
  v5 = (_DWORD *)v4[53];
  result = (int)v5[2] >> 31;
  if ( (result & *v5) != 0 && v4[55] )
  { … return sub_107EC20(v4[242], v13, v15 == 2, v14, 0, v12, 1, 0, a3); }
```

And `sub_107EC20` itself (0xCA bytes) is an **event emitter**, not a prompt builder:

```c
  sub_407A00(v10);
  sub_FE8B70("NAVAL_SINK", v14);
```

i.e. the "No Boarding" string is the *outcome field of a `NAVAL_SINK` script event*. That is a state
report, exactly as `boarding-trigger.md` said — now with the caller chain quoted instead of assumed.

### 1.6 Verdict

**Boarding is NOT forceable by state write at this seam; the original "event/state-machine" verdict is
CONFIRMED — but the stated reason ("caller could not be found") is withdrawn and replaced.**

- The routine has **zero direct callers**; its only entry is the vtable slot `0x26A1928` → thunk
  `0x1236150` (quoted). Writing the mask bit or either enum field changes what the routine *reports* when
  the dispatcher invokes it; it does not invoke it.
- All three gate inputs are **read-only inside the routine** (quoted).
- Still unproven (new, smaller hole): **which object owns vtable `0x26A1928`, and which event/transition
  invokes that slot.** A direct call to `sub_1235600` is mechanically possible but the function is
  `__usercall` with IDA's own warning ("bad sp value at call has been detected"), and it runs the full
  resolution including `*(v82 + 52) = 21` — not a state write.

---

## 2. Ship spawn — the "failed to decompile" wrapper, re-read

### 2.1 The function was defined all along; the error was inside it

```
lookup_funcs 0x106AA30 -> sub_106AA30, size 0x64
decompile   0x106AA30 -> succeeds, 21 lines, no error
```

The earlier failure address `0x106aa41` is exactly the `call sub_A085B0` instruction (disasm:

```
106aa3c push eax
106aa3d push 4
106aa3f push 14h
106aa41 call sub_A085B0
```

). So the recorded "Decompilation failed at 0x106aa30 (address: 0x106aa41)" was a **stack-pointer
disagreement at a call site inside a defined function**, not missing code — the `damage` pattern, confirmed.

### 2.2 The body, verbatim

```c
int sub_106AA30(int a1, ...)
{
  int v1; // eax
  int v2; // esi
  _QWORD *v3; // eax
  __int64 v4; // xmm1_8
  _BYTE v6[16]; // [esp+4h] [ebp-10h] BYREF
  va_list va; // [esp+20h] [ebp+Ch] BYREF

  va_start(va, a1);
  v1 = sub_A085B0(0x14u, 4, dword_4DD5EE0);
  v2 = sub_4061F0(20, 4u, v1);
  if ( !v2 )
    return 0;
  v3 = (_QWORD *)sub_463CB0(v6, a1, va);
  v4 = v3[1];
  *(_QWORD *)(v2 + 4) = *v3;
  *(_DWORD *)v2 = &off_26D98B4;
  *(_QWORD *)(v2 + 12) = v4;
  return v2;
}
```

`sub_463CB0` (decompiled) fills that temp from the two arguments and a fixed thunk:

```c
int __cdecl sub_463CB0(int a1, int a2, _BYTE *a3)
{
  …
  if ( a3 ) { *(_BYTE *)a1 = *a3; *(_BYTE *)(a1 + 1) = a3[1]; *(_BYTE *)(a1 + 2) = a3[2]; *(_BYTE *)(a1 + 3) = a3[3]; }
  else      { *(_DWORD *)a1 = 0; }
  *(_DWORD *)(a1 + 12) = sub_736010;
  return result;
}
```

### 2.3 Which argument is the bag?

**None of them.** The call site is `v11 = sub_106AA30(a1, sub_1070CA0);` (`ship-spawn-path.md` §1,
`0x10a224d`), i.e. the wrapper receives **the naval layer and one handler function pointer**, packs them
into a 16-byte temp and copies that into a freshly allocated **20-byte object**:

| offset | content (from the quoted body) |
|---|---|
| `+0` | `&off_26D98B4` — the class vtable |
| `+4` | bytes 0..7 of the temp = {first vararg (the handler fn ptr), flags dword} |
| `+12` | bytes 8..15 of the temp = {`a1` (naval layer), `sub_736010`} |

`off_26D98B4`'s first dword is `0x004A74C0`, a deleting destructor
(`mov dword ptr [esi], offset off_1E42DF4; … call ??3@YAXPAX@Z ; operator delete(void *)`), so
`0x26D98B4` is the vtable of this small record. It is **generic**: `xrefs_to 0x26D98B4` returns 25 data
sites, including every sibling 0x64-byte registration wrapper (`sub_106A9C0`, `sub_106AA30`,
`sub_106AAA0`, `sub_106AB10`, `sub_106AB80`, `sub_1082700`) and 14 sites inside `sub_1622D70`. This is the
shared **event-binding record** class, not a naval type and not a property bag.

Consequently the bag seen by the handler is supplied at **dispatch time**: it is `a3` of
`sub_1070CA0` (`sub_986600(a3, "SHIPTYPE", …)`), the same a3 the sibling `NAVAL_SHOOT` handler takes as
`a2`. The registration wrapper never sees it.

### 2.4 Verdict

**Bag owner: still UNPROVEN — but the earlier proposition is refuted and the wall is gone.**

- Proven now (was UNPROVEN 1 in `ship-spawn-path.md`): the wrapper **allocates a 20-byte binding record**
  (`0x14` bytes, vtable `off_26D98B4`) holding `{handler, flags, layer, sub_736010}`. It does **not**
  allocate, receive or touch a property bag.
- Still unproven: which function allocates the per-event bag and passes it as `a3`/`a2`. The invoke thunk
  `sub_736010` (stored at `+16`) was not read, and no bag constructor was located in this pass.
- What failed, precisely: the dispatch-side constructor. The wrapper is not it.

---

## 3. Naval insert — the `lea`-materialised-base family, swept

### 3.1 METHOD

```
find_bytes "EE 03 00 00"                -> 108 matches image-wide (the disp32 of EVERY 3EE access)
find_bytes "66 89 87 EE 03 00 00"       -> 1 match at 0x109b607   (sanity: the tool can return non-empty)
find_bytes "8D 8? EE 03 00 00"          -> 0
find_bytes "8D 9? EE 03 00 00"          -> 0
find_bytes "81 C? EE 03 00 00" (add r32, 3EEh) -> 0
find_bytes "81 E? EE 03 00 00" (sub r32, 3EEh) -> 0
```

Then, for **each of the 108** disp32 sites, the 8 bytes *before* it were read with `get_bytes` and scanned
for `8D` whose following ModRM has mod=10 and whose displacement lands on the `EE 03 00 00` — covering
every `lea r32,[r32+3EEh]` register form (ModRM `0x80..0xBF`, including the SIB forms `0x84/0x8C/0x94/0x9C/
0xA4/0xAC/0xB4/0xBC` where the SIB byte sits between ModRM and disp32).

**Result: 0 hits.** The six `8D` bytes that do occur near a `3EE` displacement all have mod≠10
(ModRMs `0x4d`, `0x45`, `0x02`, `0x55`) — they are unrelated instructions.

### 3.2 COVERED / SKIPPED

- Covered: every byte-level occurrence of the displacement `EE 03 00 00`, so *any* instruction that names
  `+0x3EE` directly — 8/16/32-bit, `mov`/`add`/`sub`/`inc`/`dec`/`cmp`/`movzx`, ModRM and every SIB form.
- Covered: `lea r32,[r32+3EEh]` (all 8 registers) and `add/sub r32, 3EEh`.
- Skipped: a base computed as `mov reg, [this+0x3E8]` (the list pointer) followed by **arithmetic on an
  index**, which is not a `+0x3EE` access at all but an index into the list; and any base computed across
  a function boundary. Neither produces a count write (the count is a field, not an element).
- Names: none used.

### 3.3 The two parked writers, read

**`0x134508A`** — in `sub_1344FB0` (size `0x194`); decompiled line:

```c
  *((_WORD *)this + 503) = 0; /*0x134508a*/
```

Raw bytes confirm the source is a zeroed register: `33 D2  66 89 96 EE 03 00 00` = `xor edx, edx;
mov [esi+3EEh], dx`, preceded by `33 C0  89 86 10 04 00 00` = `xor eax, eax; mov [esi+410h], eax`.
It is a **clear/reset**, not an insertion.

**`0x16B4A01`** — in `sub_16B3F80` (size `0xB0F`); decompiled line:

```c
  *((_WORD *)this + 503) = 257; /*0x16b4a01*/
```

Raw bytes around it (`get_bytes 0x16B49D0`):

```
… 89 88 e8 03 00 00 | 66 c7 80 ec 03 00 00 01 01 | 66 c7 80 ee 03 00 00 01 01 | 66 c7 80 f0 03 00 …
```

i.e. three **adjacent** u16 fields `+0x3EC`, `+0x3EE`, `+0x3F0` are all initialised to `0x0101` in one
run. If this were the naval list, `+0x3EC` is the capacity dword (proven `& 0x3FFF`) and `+0x3EE` the
count — writing `0x0101` to both, and `0x0101` to the next word, is not a container operation. This is a
**different class sharing the offsets**, initialised with three flag words. Constant initialiser, not an
insertion.

### 3.4 Verdict

**CONFIRMED: exactly one increment (`0x109B607`), no second insertion path, class not choosable at the
insertion seam.**

The audit's named hole (a `lea`-materialised base) has been swept for every encoding that can name `0x3EE`,
and it is empty. The two parked writers are a zeroing clear and a three-word flag initialiser; neither adds
an element. Scope: `AC4BFSP.exe` only.

---

## 4. Register update

`ops/AUDIT-REGISTER.md` is the **code-review** register (rows keyed to `phase1.cpp` / `net.cpp` /
`sub_*` review findings). It contains **no row** mentioning boarding, `0x3EE`, `0x106AA30` or `0x1235600`
(searched for `boarding`, `0x3EE`, `3EE`, `106AA30`, `1235600`; only the unrelated word "claim" matched).

**No row was changed.** The verdicts here live in the evidence documents, not in that register; if a
claim-level register is intended for them, it is not `AUDIT-REGISTER.md` and should be named.

## 5. Summary

| # | original verdict | re-test result | change |
|---|---|---|---|
| 1 | boarding "event/state-machine only, not forceable" | caller **found**: vtable slot `0x26A1928` → `0x1236150` → `sub_1235600`; zero direct callers; gate fields read-only in the body | **verdict CONFIRMED, reason REPLACED** (index failure withdrawn) |
| 2 | `sub_106AA30` "failed to decompile"; bag owner unproven | decompiles cleanly; wrapper allocates a 20-byte **event-binding** record, never a bag | **wall REFUTED, bag owner still UNPROVEN** (dispatch-side constructor unnamed) |
| 3 | "exactly one increment of `+0x3EE`; class not choosable" | `lea`/`add`-family base sweep: 0 hits; both parked writers are reset/init | **CONFIRMED** |

`idb_close` was issued for session `326a6698` at the end of this pass.
