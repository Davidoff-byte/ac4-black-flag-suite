# A5 — does controller drive work without `SetGlobalMatrixInternal`?

Target: AC4BFSP.exe (VA space, base `0x400000`). Evidence = capstone decode of the live PE
(`bf-coop/subsystem-re/runtime/a5_dis.py`, `a5_recon.py`) cross-checked against the Hex-Rays corpus
`C:\Users\Administrator\bf4_re\sp_src\part_*.c`. Every instruction below was read out of the binary, not from
the decompiler.

## 0. Two corrections to the dispatch premises (both proved by instruction displacement)

1. **The mode byte is `+0x5A0`, not `+0x168`.** In `FUN_007c9970` the decompiler's base is `int *in_ECX`,
   so `in_ECX[0x168]` is `+0x168*4 = +0x5A0`. The binary agrees: `mov cl,[esi+0x5a0]` @ `0x007C99B7`,
   `mov [esi+0x5a0],al` @ `0x007C99C7`, `cmp byte [esi+0x5a0],0` @ `0x007C9CB3`.
   In `FUN_007C88C0` the base is a byte-offset `int in_ECX`, so **its** `+0x168` is a different field and is
   written only as lane 2 of a single `movaps [esi+0x160],xmm0` @ `0x007C8977`. The two "+0x168"s in the
   dispatch are the same number on different bases. (Same scaling trap explains G3 row "#74 +0x168 w".)
2. **`FUN_007c9970` ends at `0x007C9CE0` (`ret`), followed by `int3` padding to `0x007C9CEF`.** The code at
   `0x007C9CF0` is a **separate, corpus-absent function** (see §5). Any tool that treats the next corpus
   marker (`0x007C9EA0`) as the function end will wrongly attribute `0x007C9E78` to `FUN_007c9970`.

## 1. Every read of `+0x40` / `+0x50` / mode inside the two named functions

| fn | VA | field | op | instruction | role |
|---|---|---|---|---|---|
| `FUN_007c9970` | `007C99B7` | `+0x5A0` | **r** 1B | `mov cl,[esi+0x5a0]` | previous mode saved to `local_11` |
| `FUN_007c9970` | `007C9B2E` | **`+0x50`** | **r** 16B | `movaps xmm1,[esi+0x50]` | only read of `+0x50`; delta test vs new lerp (`maxps`,`cmpleps 0.001`,`movmskps`) |
| `FUN_007c9970` | `007C9CB3` | `+0x5A0` | **r** 1B | `cmp byte [esi+0x5a0],0` | selects `7C7DA0` only, or `7C7DA0`+`7C8100` |
| `FUN_007C88C0` | — | `+0x40` | **0 reads** | — | — |
| `FUN_007C88C0` | — | `+0x50` | **0 reads** | `[ecx+0x50]` @`007C8A56` is a *different* object (`ecx=local_14` from `[esi+0x2C]`), not `esi` |
| `FUN_007C88C0` | — | `+0x5A0` | **0 reads** | — | mode is never consulted by the consumer |

**ORACLE: 3 of 3 reads accounted for** (2 × mode `+0x5A0`, 1 × `+0x50`; `+0x40` = 0 reads).
So neither `+0x40` nor `+0x50` is an input to the accumulator *inside these two functions* — the only `+0x50`
read is a change detector.

## 2. Every write to `+0xA0` (the accumulator)

Inside the two functions the writes are **value-preserving mask stores**, not accumulations:

| fn | VA | instruction | effect |
|---|---|---|---|
| `FUN_007c9970` | `007C9C75`/`007C9C85` | `andps xmm2,[esi+0xa0]` … `movaps [esi+0xa0],xmm2` | `v &= {1,1,1,0}` (`[0x1E6C430]`; only lane 3 zeroed) |
| `FUN_007c9970` | `007C9C8C` | `movaps xmm0,[esi+0xa0]` | re-read for the `|v| > 0.0005` (`[0x1E6E400]`) dirty test |
| `FUN_007C88C0` | `007C8960`/`007C8970` | `andps`/`orps`/`movaps [esi+0xa0],xmm0` | identical lane-3 mask; value unchanged |
| `FUN_007C88C0` | `007C8977` | `movaps [esi+0x160],xmm0` | snapshot copy (`+0x160..+0x16F`, covers `+0x168`) |

The **real** producer of `+0xA0` is `FUN_007c8100`, called from the tail of `FUN_007c9970` **only when mode
`+0x5A0` == 0** (`007C9CB3` → `007C9CCC call 007C7DA0` / `007C9CD3 call 007C8100`). It has **9 stores** to
`+0xA0` (`007C8295, 007C82BA, 007C82E7, 007C8503, 007C8523, 007C8686, 007C8836, 007C8867, 007C888C`) fed by
`+0x190`/`+0x180` position deltas and the pose, e.g.

```
007C84D8  movaps xmm0,[esi+0x190]        ; p_new
007C84E2  subps  xmm0,[ebp-0x20]         ; - p_old
007C84E6  mulps  xmm0,[ebp-0x50]         ; * k
007C84EA  subps  xmm1,xmm7               ; p_new - ref
007C84ED  mulps  xmm1,[ebp-0x50]
007C8503  movaps [esi+0xa0],xmm2         ; +0xA0 += xmm1
```

`+0x40` does reach `+0xA0`, but only through a **rotated offset correction**: `xorps xmm1,[esi+0x40]`
@`007C84A2` (xor with `[0x25D89A0]` = `(-0,-0,-0,-0)`, i.e. negate) → 3×3 product at `007C84A6..007C84CB` →
`[esi+0x190] -= xmm4` @`007C84D1` → the `+0xA0` add above. It is an indirect, gated input, not the position.
`+0x50` never reaches `+0xA0`.

**ORACLE — writes to `+0xA0` anywhere in `.text` (linear sweep of `0x401000..0x1E39A00`):**
`1895` object-relative stores (2235 instructions with `[reg+0xA0]` as destination incl. the 54 stack-relative
`[esp/ebp+0xA0]`), spread over `1562` distinct functions. Of those, the CharacterController set
(functions that also touch the dirty byte `+0x53D`) is **12 of 12 accounted for** (11 catalogued + 1 in the
corpus-absent function at `0x007C9CF0`):

| function | stores to `+0xA0` | note |
|---|---|---|
| `FUN_007c8100` | 9 | the actual accumulator |
| `FUN_007C88C0` | 1 (`007C8970`) | lane-3 mask only |
| `FUN_007c9970` | 1 (`007C9C85`) | lane-3 mask only |
| `0x007C9CF0` (corpus-absent) | 1 (`007C9E78`) | per-frame scaling, see §5 |

The remaining 1883 are other classes; they are not CharacterController (no `+0x53D`). The one near-miss,
`FUN_01138c00` (`01138CBB movss [esi+0xa0],xmm1`), is a different layout — scalar `movss` at `+0x40`/`+0x50`/
`+0xA0` and no `+0x510`/`+0x54C` — so `0x53D` there is a coincidence of a large struct.

## 3. What consumes `+0xA0` → the transform path

`FUN_007C88C0` (vtable slot `+0x74` of the CC vtable) does **not** write the live transform:

```
007C8960..007C8970  +0xA0 &= mask (lane 3), copy to +0x160
007C89AA            if (+0x53D==0 && local_14==0 && |+0xA0|<=0.0005) return
007C89FD            edi = [esi+0x510]                 ; the CC's spatial/trajectory node
007C8A03/06         ecx=[edi+0x10]; edx=[ecx]; edx=[edx+0x10]   ; node vtable +0x10 = "sample transform"
007C8A1E/26/2B      push 0.06f ([0x1E6F56C]); push [edi+0x18] (node id); push &local_70; call edx
007C8A2E/3E         local_40 = [+0xA0..+0xAB]        ; the accumulated offset
007C8B11            xmm0 = +0xA0 * [ [esi+8]+0x5C ].0x8A0   ; per-frame scale
007C8BD6            FUN_00baa790(&local_70)          ; monotonic sanity gate, else bail
007C8BDF..007C8BF6  FUN_0043ca10(&local_70, [edi+0x24])
007C8BFB            +0x53D = 0
```

`FUN_0043ca10` appends the 32-byte transform into a **history ring** on
`ecx = [[node+8]+0x380]` (`mov [eax],[ecx]; mov [eax+0x10],[ecx+0x10]` @`0043CAEA..0043CAF4`). It is a
trajectory/history record keyed on `node+0x24` — the node's own matrix is only *read*.

The **live** node matrix is written elsewhere, by `FUN_007c7da0` (called unconditionally from the tail of
`FUN_007c9970`, `007C9CBE`/`007C9CCC`):

```
007C807C  eax = [esi+0x510]                 ; node
007C8086  eax = [eax+0x18]                  ; node->matrix pointer
007C8089  movaps [eax],xmm0
007C8090  movaps [eax+0x10],xmm0
007C8094  movaps [eax+0x20],xmm2
007C8098  movaps [eax+0x30],xmm3            ; 64 bytes = the live 4x4
007C809C  mov byte [esi+0x53d],1
```
and its **translation comes from `+0x1A0`**, not from `+0x40`/`+0x50`/`+0xA0`:
`007C7FC7 movaps xmm2,[esi+0x1a0]`; rows 0-2 come from `007C7E88 movaps xmm2,[esi+0x1c0]` and the node's own
`+0xA0..+0xD8` (read at `007C7E37`). `FUN_007c7da0` contains **0 accesses to `+0x40`/`+0x50`**. Neither
`FUN_007c9970`, `FUN_007C88C0` nor `FUN_007c8100` touches `+0x1A0` or `+0x1C0` (register-disp sweep).

`SetGlobalMatrixInternal` (`FUN_00528200`, VA `0x00528200`) is a **third, disjoint** object:
`FUN_0063c2d0` copies 4×16 B into `entity+0x10..0x4F`, then `FUN_00512fd0` does
`esi = FUN_00423260(entity)` — a 0x80-byte record out of the global pool at `0x04DD2170`, indexed by
`entity+0xB8`/`+0xB4` — and copies the matrix into `esi+0x00..0x3F`, `esi+0x50` (rot), `[esi+0x74]|=2`,
`esi+0x60 = entity+0xB0`, then `0x5B...`. `FUN_00528200` itself never reads or writes `[entity+0x510]`
(full decode `00528200..00528288` touches only `+0x50`, `+0x54`, `+0xE1`, `+0xDB`, `+0x10`).
So: **`SetGlobalMatrixInternal` → global graphic-record; `FUN_007c7da0` → CC node matrix; `FUN_007C88C0` →
history ring.** Three different destinations, one writer each.

## 4. Verdict

**Drive-only movement is NOT sufficient.** Writing the `+0x40`/`+0x50` endpoints plus the mode and letting
`FUN_007c9970` → `FUN_007C88C0` run does **not** move the character. Exact chain:

```
[+0x40] --(only consumer)--> 007C84A2 xorps (in FUN_007c8100, direction/offset branch)
                              -> 007C84D1 [ +0x190 ]          (not a position of record)
                              -> 007C8503 [ +0xA0 ] += ...    (accumulator)
[+0x50] --(only consumer)--> 007C9B56 store; 007C9B5C call [vtbl+0x174]
                              CC vtable 01E6EE10 slot 93 = 00F17A13 = shared stub (4745 refs) -> no-op;
                              sibling table 01E410F0 slot 93 = 004351E0 = { call 0042D7E0; mov al,1; ret }
                              -> a notify/flag setter, never a transform write.
[+0xA0] --(only consumer)--> 007C8970 mask store -> 007C8A2E local_40
                              -> 007C8BD6 gate -> 007C8BF6 FUN_0043ca10 -> history ring [[[+0x510]+8]+0x380]
                              (the node matrix is sampled at 007C8A2C, never written)
```

The only matrix pushed by the pair is written by `FUN_007c7da0` at `007C8089..007C8098` into
`[[CC+0x510]+0x18]`, with translation `+0x1A0` and basis `+0x1C0` — fields written **outside** this pair
(corpus writers of `+0x1A0` at `part_00000.c:8433`, `part_00002.c:8504/8526/14691`), and neither
`FUN_007c9970` nor `FUN_007C88C0` nor `FUN_007c8100` contains a single access to `+0x1A0`/`+0x1C0`
(register-disp sweep).
Changing `+0x40`/`+0x50` therefore changes neither the node matrix nor `+0x1A0`.

Extra corroboration: `+0x5A0` is not a "movement enable"; it only selects whether `FUN_007c8100` (the `+0xA0`
accumulator) is called at all (`007C9CB3`), and `FUN_007c8100` itself is fed by pose/position deltas.
And the per-frame wrapper `0x007C9CF0` multiplies `+0xA0` by a periodic scalar derived from `+0x608`
(`007C9E54 movss xmm0,[esi+0x608]; 007C9E68 call 0F1B368 (sin); 007C9E71 mulps xmm0,[esi+0xa0]`) — the
signature of a **procedural sway/bob offset**, not of locomotion.

## 5. Falsifying observation (and the cheapest probe if the static picture is not enough)

What would overturn the verdict: **any write to `+0x1A0` (or to `[[CC+0x510]+0x18]+0x2C`, the matrix
translation) caused solely by a poke of `+0x40`/`+0x50`.** Static check already run and negative: the pair
contains **0** accesses to `+0x1A0`/`+0x1C0`, and `FUN_007c7da0` contains **0** accesses to `+0x40`/`+0x50`
(`a5_dis.py touches`).

Cheapest dynamic probe (needs a live process, ~5 minutes):
1. Cheat Engine / x64dbg hardware **write** BP, 4 bytes, on `CC+0x1A0` and on `CC+0x53D`.
2. Poke `CC+0x40..0x4F` (new endpoint), `CC+0x50..0x5C`, `CC+0x4E8=1`, `CC+0x588=1`, `CC+0x5A0=0`;
   step 2 frames; log writers of `+0x1A0`.
   *Prediction:* hits are the physics/AI writers from a different call stack, **never** `0x007C9970`,
   `0x007C9CF0`, `0x007C8100` or `0x007C88C0`.
3. Confirm the accumulator classification: HW **write** BP on `CC+0xA0` → expect exactly
   `007C8295/82BA/82E7/8503/8523/8686/8836/8867/888C` (8100) and `007C8970` (88C0); then HW **read** BP on
   `CC+0x40` → expect exactly `007C84A2` and `007C8729`.
If (2) shows `+0x1A0` moving, the verdict stands. If a fresh `+0x1A0` write appears whose stack is
`007C9970`-initiated, the verdict is refuted.

## 6. Corpus gap found (for C3)

`0x007C9CF0` is **ABSENT FROM CORPUS** (no `// ==== FUN_007c9cf0` marker; `part_00044.c` jumps from
`FUN_007c9970` to `FUN_007c9ea0`). It is a real function: `__chkstk` prologue (`push ebx/mov ebx,esp/
and esp,-16`), calls `FUN_007c9970` @`007C9D0C`, clears `+0x140`, and scales `+0xA0`/`+0x6A0` by the
`sin([+0x608]*dt)` factor, ending `ret` @`007C9E91`. It is the per-frame caller of the A5 producer.

## Files

* `data/a5_controller_fields.tsv` — the field ledger (every access in `9970`/`88C0` + the `+0xA0` writer list).
* `data/a5_a0_writers.tsv` — all 59 `+0xA0` stores in functions touching `+0x53D`/`+0x54C`/`+0x510`.
* `data/a5_stores_a0_all.tsv` — raw sweep header (`2235` `[reg+0xA0]` destinations, `0x401000..0x1E39A00`).
* `runtime/a5_dis.py` (dump/touches/vt/sweep), `runtime/a5_vt.py`, `runtime/a5_recon.py` — all re-runnable.
