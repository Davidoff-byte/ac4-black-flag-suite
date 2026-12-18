# B1 — is "send when `CharacterController+0x53D` is dirty" lossless?

Target: AC4BFSP.exe, VA space, base `0x400000`. Evidence = capstone decode of the live PE
(`runtime/b1_scan.py`, `runtime/b1_span.py`, `runtime/b1_fields.py`, `runtime/b1_callers.py`,
`runtime/b1_vtdis.py`, `runtime/b1_reach.py`) against `data/frame_tasks.tsv` (G1) and
`data/perframe_state.tsv` (G3). Raw access ledger: `data/b1_53d.tsv`.

## 0. Answer in three lines

1. **22 of 22** accesses to `+0x53D` are attributed (16 set, 2 clear, 4 read) across **17 functions**;
   **16** belong to `CharacterController` (same object), **6** are a foreign struct with a colliding offset.
2. Per-frame producer = **task #8** (`Engine::UniverseComponentStep`); per-frame consumer
   (`FUN_007C88C0`, `0x7C8BFB`) = **also inside #8**. There is **no observer task between them**:
   #8's component dispatch is a single call that returns only after the whole component array has run.
3. **Yes, it silently drops frames** — specifically every frame whose only movement came from the
   per-frame tick (the normal case), because the set is always cleared before any other task boundary.
   The flag is only visible when one of the 12 **non-tick** setters runs outside #8's tick chain
   (the component/parameter/spawn paths in §2), i.e. the gate reports the frames you don't need and
   misses the ones you do.

## 1. Completeness oracle

Three independent passes; the second and third add nothing, so the first is complete *for the same
object under any pointer scaling*.

```
## A. disp32 == +0x53D : 22 instructions
## span check: operands whose [disp,disp+size) covers +0x53D (decoded from fn start)
   <22 rows, all size=1, all disp=+0x53d>
   total span hits: 22
## lea-of-base aliases inside the cluster (disp 0x4C0..0x520, lea only)
   007C9BC3  lea ecx, [esi + 0x4d0]
   007CA8E9  lea eax, [esi + 0x4f0]      (also 007CACF6 / 007CAD3C / 007CAD6B)
```

* **A (raw disp32 sweep)** — every occurrence of the bytes `3d 05 00 00` in `.text`, accepted only
  when an instruction starting in the preceding 12 bytes decodes with an explicit memory operand
  `disp == 0x53D`. This catches `char*`, `int*`, `undefined4*` and any other base: the *encoded*
  displacement is what is searched, so `in_ECX[0x53D/4]`-style scaling cannot hide a hit.
* **B (span)** — re-decoded from each function start (so instruction boundaries are real) and reported
  any `[disp,disp+size)` covering `0x53D`. 22 rows = the same 22; **0 wider accesses** (`movaps`
  at `+0x530`, `movq` at `+0x538`, dword at `+0x53C`) touch this byte.
  The first run of `b1_scan.py` reported a 16-byte `subps [esi+0x538]` in `FUN_007CA880`; that was a
  **misaligned decode** — the real instruction is `007CA9AC subss xmm1,[esi+0x538]` (4 bytes, ends at
  `+0x53B`). Recorded here because it is the exact kind of false positive this check exists to kill.
* **C (alias)** — `lea` bases in the CC cluster are `+0x4D0` and `+0x4F0`; an alias reaching `+0x53D`
  would need `[reg+0x6D]` / `[reg+0x4D]` afterwards. None exists in `FUN_007C9970`/`FUN_007CA880`
  (grep of the full dumps returns only the `lea`s and the direct `[esi+0x4F0]` read).

**Reconciliation: 16 set + 2 clear + 4 read = 22; 16 CC + 6 foreign = 22. Nothing else in `.text`.**

## 2. Every access, grouped by function

| function | VA | op | task | what it is |
|---|---|---|---|---|
| `FUN_007c9970` | `007C9CAC` | set 1 | **#8** | the tick's `movmskps != 0xF` delta test |
| `FUN_007c7da0` | `007C809C` | set 1 | **#8** | immediately after the 64-byte node-matrix store |
| `FUN_007c8100` | `007C85C5` | set 1 | **#8** | inside the `+0xA0` accumulator path (mode `+0x5A0`==0 only) |
| `FUN_007c88c0` | `007C89AA` | read | **#8** | early-out gate |
| `FUN_007c88c0` | `007C8BFB` | **clear** | **#8** | after `FUN_0043CA10` appends the history record |
| `FUN_007ace60` | `007ACE91` | set 1 | none | force-dirty setter |
| `FUN_007acea0` | `007ACEBA` | set 1 | none | force-dirty setter |
| `FUN_007aced0` | `007ACF9A` | set 1 | none | force-dirty setter |
| `FUN_007af4b0` | `007AF6A7`, `007AF78D` | set 1 | none | two sites, same fn |
| `FUN_007af7c0` | `007AF914` | set 1 | none | vtable `01E6EE10` slots `+0x15C`/`+0x2EC` |
| `FUN_007af930` | `007AF94C` | set 1 | none | force-dirty |
| `FUN_007afe60` | `007B0005` | set 1 | none | force-dirty |
| `FUN_007b3440` | `007B3607` | set 1 | none | force-dirty |
| `FUN_007ca880` | `007CAE14` | set 1 | none | after its own update; reads node `+0x510` |
| `FUN_007cb3f0` | `007CB622` | set 1 | none | second node-matrix push (gated by `+0x5A0`==0, `+0x510`!=0) |
| `FUN_01129d60` | `01129DA9` `01129DBA` `01129DC0` `01129E08` | clr, set, read, read | none | **foreign struct** |
| `FUN_01133cc0` | `01133CE0` | read | none | **foreign struct** |
| `FUN_01138c00` | `011392D6` | set (al) | none | **shadow layout** (no `+0x510`/`+0x5A0`) |

`same_object = yes` is asserted only where the function also dereferences `CC+0x510` (scene node) or
`CC+0x5A0` (mode). The six foreign accesses (`FUN_01129d60` ×4, `FUN_01133cc0`, `FUN_01138c00`) were
already flagged by A5 as a layout coincidence; they are listed so the count closes at 22, not used for
the ordering argument.

## 3. Task mapping

`runtime/b1_reach.py` BFS'd direct `call`/`jmp` edges (depth 5) from every resolved task body in
`data/frame_tasks.tsv` (26 of 28; #13 `MenusAndSounds` and #23 `AfterAIAndSkel` have no VA):

```
## 007C9CF0   NOT REACHED from any of the 26 task entries (depth<=5)
## 007C9970   NOT REACHED
## 007C88C0   NOT REACHED
```

So **not one** of the 17 functions is on a direct path from a task. Both sides are vtable-dispatched,
which is why the mapping cannot come from the call lists in `frame_tasks.tsv`:

* producer entry `0x007C9CF0` — **ABSENT FROM CORPUS** (no `====` marker; `part_00044.c` jumps
  `FUN_007c9970` → `FUN_007c9ea0`). Recovered with `bdis.py`/`a5_dis.py`: `__chkstk` prologue, calls
  `FUN_007c9970` @`007C9D0C`, clears `+0x140`, scales `+0xA0`/`+0x6A0` by `sin(+0x608*dt)`, `ret` @
  `007C9E91`. Its only direct caller is `0x00435210` inside `FUN_004351F0`, and `0x004351F0` is
  vtable `01E42180` slot `+0xB4` with **no direct caller at all**.
  `FUN_007c9970` is vtable `01E6EE10` slot `+0xB4`, also with no direct caller.
* consumer `FUN_007C88C0` is vtable `01E6EE10` slot `+0x74`; its only direct call is the stub
  `007C91C0 jmp 007C88C0`, reached from `FUN_00451370`, which is vtable `01E42180` slot `+0x74`
  and again has no direct caller.

**Index assignment.** #8 `Engine::UniverseComponentStep` (`0x0045BF40` → `0x00651040`) is the only
task in the 28 that runs per-frame component callbacks: it walks the universe component array and
calls each element's inline function pointer (`G3` row #8: `(**(code **)(iVar2 + 0xc))(iVar2, flags)`,
"the set is not statically enumerable"). `CharacterController` is a component (ctor `FUN_007c0420`,
vtable `01E6EE10`), so its step and its post-step push are both inside that loop:
**producer task = #8, consumer task = #8.**

Explicit confidence: the *absence of a direct edge* is verified; the *#8* label is the dispatch layer,
not an instruction-level proof (the component array lives in runtime data). The falsifier in §6 is
written to test exactly this.

## 4. The ordering question

**No — an observer in a different task cannot read the flag before the consumer clears it.**

* Producer side (`#8`): `FUN_007c9970` sets `+0x53D` at `007C9CAC`, then at `007C9CB3` tests the mode
  (`cmp byte [esi+0x5a0],0`) and calls `FUN_007c7da0` (`007C9CBE` / `007C9CCC`), which sets it again at
  `007C809C`, then `FUN_007c8100` (`007C9CD3`) which sets it a third time at `007C85C5`.
  Corpus order (`part_00044.c:2615-2625`): `if (movmskps != 0xf) +0x53D=1; if (mode==0)
  { 7C7DA0(); 7C8100(); return; } 7C7DA0();`
* Consumer side (`#8`): `FUN_007C88C0` reads `+0x53D` at `007C89AA` and clears it at `007C8BFB`.
* **No observer task runs between them.** `UniverseComponentStep` is one call (`0x45BF40` →
  `0x651040`) that iterates the component array to completion and only then returns to the task graph;
  the next node (`#9 DominoStep`) cannot start until `#8` has returned. Whether the push is the same
  component's post-step or a second component in the same array, the set→clear interval is contained
  inside task #8 and never crosses a task boundary. An observer placed in #9…#28 therefore **always
  reads 0** for movement produced by the tick.

Consequence for the gate: `if (CC+0x53D) send()` at any task boundary is false on every frame of
ordinary locomotion, so the sender goes silent while the character moves and only emits when one of
the 12 out-of-band setters fires (spawn/teleport/parameter load) — the inverse of what a co-op sync
wants, and silent because nothing errors.

## 5. Ordering rule

**Do not sample `+0x53D` from a task boundary. Latch your own byte at the producer.**

1. Hook the *set* sites of the per-frame chain — `007C9CAC`, `007C809C`, `007C85C5` (one hook on
   `FUN_007c7da0`/`FUN_007c8100`'s store is enough if you also cover `FUN_007c9970`'s `movmskps`
   branch) — and copy `1` into a byte you own. Provide a mod-side "pending" flag that only *your*
   sender clears after the snapshot is taken.
2. If you prefer to read the engine byte, read it **inside #8 after the CC step and before
   `FUN_007C88C0`**, i.e. in a component callback registered *after* the CharacterController and
   *before* the scene-node push in the universe component array. Reading it from #15
   `Online::UpdateOnline`, #17 `Ai::UpdateCamera` or #28 `Engine::EndFrame` is always too late.
3. Keep the out-of-band setters in the same latch (they are the only ones the engine byte would
   actually expose; missing them from your own latch would re-introduce drops on respawn/teleport).

Equivalent engine-side statement: the flag is an *intra-#8* handshake between two vtable slots
(`+0xB4` step → `+0x74` push), not a frame-scoped state variable. It was never designed to be read
from another task.

## 6. Falsifier (the check that would overturn this)

> **An observer in a task that runs between producer and consumer would see the set flag.** It is not
> possible if and only if both dispatches are inside task #8.

Checks already run, and what they returned:

| check | result |
|---|---|
| direct call edge from any of the 26 resolved task bodies to `0x7C9CF0`/`0x7C9970`/`0x7C88C0` (depth 5) | **0 of 26** |
| `call/jmp [reg+0x244]` (the `0x7C9CF0` vtable slot) anywhere in `.text` | **0** |
| direct callers of `0x7C9CF0` | exactly 1 (`0x435210`, inside the vtable-`+0xB4` method `0x4351F0`) |
| direct callers of `0x7C88C0` | exactly 1 (`007C91C0 jmp 007C88C0`, the vtable-`+0x74` stub) |
| wider/aliased encodings of `+0x53D` | **0** (22 span hits = the 22 exact ones) |

Runtime probe (the one live read that would settle the #8 label beyond doubt, ~10 min):
hardware **write** breakpoint on `CC+0x53D`, two frames. Prediction: exactly 4 hits per moving frame
in the order `007C9CAC → 007C809C → (007C85C5) → 007C8BFB`, all on the frame thread, all inside the
same `0x651040` component walk, with no task-log entry between the set and the clear. If any hit at
`007C8BFB` shows a stack rooted in `#15/#17/#20/#27/#28`, or if a task boundary appears between a set
and the clear, the answer flips to "observable, and the correct sample point is that task".
The same probe distinguishes the third possibility — a worker/simulation thread: if the four hits are
not all on the frame thread, the flag has no ordering relationship to the 28 tasks at all and a
task-boundary read is a data race, not just a stale read.

## 7. Corrections carried forward

* **C-006 scaling trap applies to `+0x53D` too, in reverse.** G3 row "ORACLE-a CharacterController
  `+0x53D`" is already byte-based and correct, but G3's framing "`FUN_007c9970` sets, `FUN_007C88C0`
  clears" is incomplete: there are **three** per-frame setters (`007C9CAC`, `007C809C`, `007C85C5`)
  and **twelve** out-of-band setters. `FUN_007c9970`'s `+0x53D` is the *first* write of the chain, not
  the last; a hook on it alone can be overwritten by the later two in the same call.
* A5's `subps [esi+0x538]` candidate is **not** a real access — it was a one-byte-off decode of
  `subss [esi+0x538]` @`007CA9AC`. No vector access overlaps `+0x53D`; the byte is a standalone flag.
* `0x007C9CF0` remains **ABSENT FROM CORPUS** (gap in `part_00044.c`); the body quoted in §3 was
  recovered from the PE, not the decompiler.

## Files

* `data/b1_53d.tsv` — 22 rows, one per access (fn, VA, encoding, op, same-object, task).
* `runtime/b1_scan.py` — disp32 sweep + span + cluster alias view.
* `runtime/b1_span.py` — verified-boundary span check + lea-alias check.
* `runtime/b1_fields.py` — CC field fingerprint per function (used to prove "same object").
* `runtime/b1_callers.py`, `runtime/b1_vtdis.py`, `runtime/b1_slots.py`, `runtime/b1_reach.py`,
  `runtime/b1_dwrefs.py`, `runtime/b1_ctx.py` — callers, vtable dispatch idioms, BFS, dword refs.
