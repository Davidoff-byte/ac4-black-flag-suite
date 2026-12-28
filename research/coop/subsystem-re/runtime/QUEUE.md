# Runtime work queue (owner's menu, 2026-10-27)

Ordered by **"would change a decision"**, not "would add a fact". Each ask carries an oracle, because the
fleet's failures have all been **omissions that looked like answers** (the walk lied, the queue wasn't a
queue, the singleton was a field). Oracles that *count* catch those; prose doesn't.

## Rule attached to every dispatch

> State the check that would falsify your answer, run it, and paste its output. Prefer a count
> reconciliation: "N of N accounted for". If a thing is absent from the corpus, say `ABSENT FROM CORPUS` and
> recover it with `bdis.py` — never write "thunk/import/doesn't exist".

Deliverables land in `runtime/` (one file per ask) + `data/` (raw tables).

## Status

| # | ask | status | output |
|---|---|---|---|
| A1 | anim node owner + readers/writers of `[node+0x114]`/`[+0x118]` | **DONE** | `runtime/A1-anim-node.md` |
| A2 | who writes `0xFFFFFFFF` into an object's first dword | **DONE -- sentinel, not destruction** | `runtime/A2-ffffffff.md` |
| A3 | dynamic entity/AI driver — decides T3 | **DONE (A3b)** -- no by spawning; container is component-granular + ctor-time | `runtime/A3b-ai-driver.md` |
| A3c | name the 13 records; which one ticks entities | **DONE** -- 13/13 owned, 7/13 handlers; **none** ticks entities; entity list is Universe+0x18 via `0x006608A0` | `runtime/A3c-records.md` |
| A4 | the spawner that actually creates the entity | **DONE -- negative** | `runtime/A4-spawner.md` |
| A5 | controller drive vs matrix warp | **DONE -- drive-only NOT sufficient** | `runtime/A5-drive-vs-warp.md` |
| B1 | `+0x53D` ordering | **DONE -- droppable YES: producer and consumer are both task #8, cleared before #9** | `runtime/B1-dirty-ordering.md` |
| B2 | audit **our** `PlayerState` payload | **DONE** -- 32/32 fields; 3 re-sourced, 6 removed, 22 kept | `runtime/B2-wire-audit.md` |
| B3 | `+0x08` lane consumer — find or rule out; say `LANE DEAD` if zero | queued | |
| B4 | can `MissionStepDomino+0x4C` be re-pointed at runtime (handle vs stream pointer + post-load writers) | queued | |
| C1 | `CLAIMS.tsv` ledger + 5% sample reproduction | **DONE** (1860/1860 parsed, 92/92 sample PASS) | `CLAIMS.tsv`, `CLAIMS-REPORT.md` |
| C2 | settle every disputed length once | **DONE** -- 6/6 settled, 0 unresolved | `LENGTHS.tsv`, `LENGTHS.md` |
| C3 | close the corpus hole (1,704 missing slot targets + 13 body-less task functions) | queued | |
| C4 | slot-index proof per class for anything we intend to call (`FUN_009f0AB0`, listener slot 1, camera publish slot 43) | queued | |
| D1 | one invariant per object we touch | **DONE** -- 18/18 with static+dynamic, all re-read from the image | `runtime/D1-invariants.md`, `data/invariants.tsv` |
| D2 | a negative test per Tier-A claim | queued | |
| D3 | unit audit of every address (RVA vs VA) with the same mapper | queued | |

## What the hive cannot do — do not spend a wave on it

* the `0x651040` **breakpoint**, the controller write-probe, and any memory read need a **live process**
  (IDA-plus-game), not class mapping;
* "does the guard actually see the puppet" is an in-game oracle; the fleet gives the code path, not the
  behaviour.

## Known-good inputs for these asks

* `data/frame_tasks.tsv` — 28 tasks, `StepDispatchEvents -> 0x0045C130` oracle PASS (G1)
* `data/singletons.tsv` + `journal/00-runtime-backbone.md` — 69 globals; the 0x770-byte `Engine::Init`
  block at `0x02ABECBC` (vtable `0x01E445A8`) whose members are constructed in place (G2)
* `data/perframe_state.tsv` + `journal/00-sync-payload.md` — 50 per-frame / 18 guarded / 13 never fields;
  26-byte character payload gated on `+0x53D` (G3)
* `data/id_names.tsv` — 6,342 crc32-validated class records (E15)

## A4 result (2026-10-27) -- the spawner consumer does not exist

* `SpawnCharacterParams 0xFB7FF6A5` and `SpawnNPCParams 0x94D05600` appear **8 times total, all in `.data`, 0 in
  `.text`** -- 8/8 classified as descriptor/record (own id, parent links, property-type descriptors).
* Both are `crc32(name)` data keys. Each class record is referenced by exactly **3 code sites** (getter /
  Duplicate / the 4,672-entry descriptor array); **ctor calls = 0**.
* Baseline: `359 of 6,342` class ids appear in `.text` at all (918 aligned hits, chance ~10), and **0 of 41**
  spawn-family ids do -- the absence is structural, not a scanner artifact.
* Params are read only by the copy ctor `FUN_01898B20` and vtable slots 21/22 (`FUN_018A18D0`/`FUN_018A19D0`
  -> `FUN_01588240`), i.e. extra-object registration on an already-built instance.

**Verdict: a complete character cannot be spawned through this path, statically.**
Creation lives in `EntityBuilder::BuildEntityWithSelector` (`FUN_005FAC00`, vtable slot `+0x44`, **0 direct
xrefs**), fed a selector owned by base `SpawnEntityParams::GenerateEntity/SelectEntity` (named in the PS3
pubnames, not address-mapped to PC).

**Falsifiers run:** `.text` dword equal to either id -> 0; a 4th code site on handles `0x02A16650`/`0x02A166A0`
-> 3 each; direct ctor calls -> 0. Any of those flipping would overturn the verdict.

**What is left as a lead:** `EntityBuilder::BuildEntityWithSelector` is the only static creation path found,
and it is vtable-dispatched (slot `+0x44`) with no direct xref -- so reaching it needs the vtable owner, not
an id reference.

## C1 result (2026-10-27)

| metric | value |
|---|--:|
| claim rows parsed | **1860 of 1860** across 27 journals (grep delta 0, 0 duplicate ids) |
| rows with a runnable command | **1836 (98.7%)** |
| reproducible | **1831 (98.4%)** |
| seeded 5% sample (n=92, seed 20261027) | **92/92 PASS** |
| evidence types | decompile 1368, byte-read 404, disasm 78, registry 6, live 2, unknown 2 |
| FAIL rows | **29** = 24 `NONE` (no address in evidence) + 5 anchoring defects |

`output_hash` = SHA-256 of the resolved anchor record (`fn:FUN_x|part|start|end`); the sample re-runs the
command and rebuilds the record from stdout, so a passing row means the anchor really resolves.

**The five anchoring defects, by pattern:** cite is the 2-line banner only (`ENTITY-001`); cite starts inside
the previous function (`ENTITY-007`); cite starts before the body and ends before the tail
(`GRAPHICS_RENDER-060`); two cites whose `FUN_` has **no decompiled body**
(`ANIMATION_SKELETON-029`, `OPERATORS-058`) -- both `ABSENT FROM CORPUS`, recovered with `bdis.py`
(`006D3750 push ebx`, `00694F20 jmp 0x74a3e0`).

**Follow-up queued:** repair or downgrade the 29 FAIL rows (add an address where derivable, otherwise mark
`UNVERIFIED`), so the ledger has no silent gaps.

## C1b result (2026-10-27) -- 29/29 repaired, ledger now clean

| outcome | n |
|---|--:|
| anchor added, command resolves | 26 |
| left `UNVERIFIED` + `check:` command in evidence | 2 (`CROWD-018`, `OTHER-020`) |
| claim corrected | 1 (`MISSION_DOMINO-241`) |

After regeneration: **1860 of 1860 parsed, 0 rows with `command = NONE`, 0 unreproducible**, and both the
old 92-id sample and a new 93-id sample still reproduce.

**C-005**: `0xBB638CCE` *is* a `.text` immediate -- `FUN_0128DDC0` does `cmp [edi+0xC], 0xbb638cce` at
`0x0128DDE4` (corpus prints it as `-0x449c7332`). The earlier "exists nowhere in the image" negative came
from an **aligned-dword-only** scan; the operand starts at `VA mod 4 = 3`. Lesson in E11: an "exists nowhere"
result from a raw dword scan is not a negative.

## A3c result (2026-10-27) -- the 13 records are named; the entity list is a different vector

* **13 of 13** append sites re-derived (same offsets as A3b). `0x017CC7F0` was a function-boundary
  artefact; the `+0x18` append is the 7-instruction stub **`0x017CC870`**, and that class's ctor is
  `0x017CC7D0` (vtable `0x026F6628`).
* **13 of 13 owner classes** identified by the ctor's slot-14 position in its vtable, cross-checked
  by class-record size (`size >= offset+0x10`, which rejects `CheatManagerDLCAddon` and
  `GcLConcreteMilitaryTrap`). 9 named; 4 heads (`0x026B6058`, `0x026F6628`, `0x026F96A4`,
  `0x026CE5B0`) have no name record — ABSENT FROM CORPUS.
* **Correction to A3b:** `record+8` is **`{owner self-pointer | 2 flag bits}`**, not flags. The
  handler is entered with `ecx = owner`, so every handler is a plain member function.
* **7 of 13 handlers** extracted (`0x0061A3A0`, `0x006E3BA0`, `0x01712240` x3, `0x0151F2C0`,
  `0x014E56F0`). The other **6 have no writer anywhere in the image** (C7 / 89 / 8D raw scans +
  corpus `CONCAT44(FUN_011a3180,…)` = 0) — a zero record would `call 0`, so they are either never
  constructed in SP or patched at load; probe given.
* **0 of 7 handlers iterate entities.** The only container loop is `0x01712240`→`0x1037000`, which
  walks `PlayModeComponentManager+0x08` (count `+0x0E`) — a **component** array, element = vtable
  object, not entities.
* **Entity path:** `Universe+0x18` (count `+0x1E`) = registered objects as weak handles;
  add = **`0x006608A0`** (1 caller `0x0072262C`), remove = **`0x006609A0`** (1 caller `0x007184B7`),
  each broadcasting to `Universe+0x08` via `vtbl+0x54`/`+0x58`. Per-frame tick = 5 phases over
  `Universe+0x08` (`0x657BE0/10/40/70/CA0` → `vtbl+0x3C/40/44/48/4C`). **A spawned entity registers
  with `call 0x006608A0`, never by appending to `+0x10`.**

Oracle: `py bf-coop\subsystem-re\runtime\a3c_verify.py` → `ALL CHECKS PASS` (exit 0).

## A1 / A2 / A5 results (2026-10-27)

**A1 -- the node at `outer+0xE0`.** The owning base class (vtable `0x1E47678`, ctor `0x73BEC0`, dtor
`0x734080`) has **no class record**: a full record rescan reproduces 6,342/6,342 and **0** reference that
vtable/ctor/dtor; **0** dword refs to the vtable exist in `.rdata`/`.data`. So it is `ABSENT FROM CORPUS` as a
record and is identified by vtable only. Derived classes found: `0x4BAD00`->`0x1E46FA0`,
`0x4ED990`->`0x1E49230`, `0x79B490`->`0x1E47770`.

Node = a **0x128 struct at `outer+0xE0`** (ctor `0x681720`):
`+0x114` = target **Entity-interface pointer**, `+0x118` = **owner back-pointer** (the outer writes `this` at
`0x734103`; note the alias `0xE0+0x118 = 0x1F8`).
Writers: ctor `0x681792/0x681798` = 0; copy-assign `0x4C8D92/0x4C8D9E`; adopt-target `0x693CF8`;
**clear `0x68571E` = 0**; owner alias `0x734103`.
**What clears it:** construction zeroes both; at runtime **only `+0x114` is cleared**, at `0x68571E` (tail of
node method `0x685360`, *after* the detach vcalls); **`+0x118` is never cleared**, and the node dtor
`0x678220` touches neither -- it frees only `+0x104/108/10C/110`.
Oracle: **3603 of 3603** (blind resync sweep vs per-function scan, delta 0).

**A2 -- `0xFFFFFFFF` at `[obj+0]` is a sentinel.** 2,456 `C7 /0 FFFFFFFF` stores total; 358 at `disp==0`
(309 plain object-slot, 49 array fill); **0 of 309** lie inside a deleting dtor. The two functions that both
free and store `-1` are an array fill (`0x7260F0`) and a boundary artifact (`0x1470DC8`, inside the
corpus-missing body `0x1470DB0`, *after* the dtor's `ret`). Verdict: **sentinel, not destruction** --
destruction writes a vtable at `+0` then `call 0xF177AA`, and never writes `-1` to `[obj+0]`.
Oracle: **2456 of 2456**, delta 0.

**A5 -- drive-only movement is NOT sufficient.** `+0x40`'s only consumer feeds the `+0xA0` accumulator via
`007C84A2 xorps` -> `+0x190`; `+0x50`'s only consumer calls `[vtbl+0x174]`, which in table `01E6EE10` is
**slot 93 = `0x00F17A13` = the shared stub (no-op)** and in `01E470F0`-family siblings is a notify/flag
setter -- never a transform write; `+0xA0`'s only consumer is a mask store. Keep the warp+interpolate stack.

## A3 result (2026-10-27, A3b) -- the AI driver is a component list, and spawning does not enter it

* `[0x02AC1F70]` is a BSS pointer to a heap **Universe** (vtable `0x01E5C6E8`, class id `0x98435A63`, size
  `0x20`), allocated at `0066E672 call 0x5F1700`, stored at `0066E677`.
* The vector behind task #8 is #2 at `+0x10`: **base u32 `+0x10`**, cap **u16 14-bit (`&0x3fff`) `+0x14`**,
  count **u16 `+0x16`**. Widths proven by `00651040 movzx eax,word [ecx+0x16]`, `00651045 mov esi,[ecx+0x10]`,
  `0065C5D1 mov word [esi+6],ax`.
* **Stride 4 bytes**, element = **one 32-bit pointer** to a **16-byte record**
  `{handler@0, 0@4, flags@8, thunk 0x011A3180@0xC}`; the dispatcher does `call [e+0xC]` @ `00651061`.
* **C-006 trap handled:** in `FUN_00651040` `in_ECX` is a scalar `int`, so `+0x10` is a *byte* offset; had it
  been `int*` the field would have been `+0x40`.
* **Writers: 5 of 5 accounted for** (0 unexplained) across 3 functions: `FUN_00A062A0` (ctor zero-init /
  dword covering `+0x14..+0x17`), `FUN_0065C570` (append), `FUN_00A09AB0` (realloc + restore).
  Dtor frees but writes neither field.
* **Site reconciliation:** 44 `mov ecx,[0x2AC1F70]` -> call sites = 13 append + 19 find + 5 vector#1 + 3 no-call
  + 4 other. `44 = 13+19+5+3+4`.

**VERDICT: a runtime-spawned entity does NOT become a member by spawning.** The container is live and
appendable (u16 count, `&0x3fff` cap, realloc path), but membership is **component-granular and
constructor-time**: all 13 appends are ctor prologues of the identical shape
`*(u64*)(this+OFF)=handler; *(u64*)(this+OFF+8)={flags,0x011A3180}; FUN_0065C570(this+OFF)`, and the appended
pointer is `&this->OFF` -- a 16-byte record **embedded in a long-lived subsystem object** (offsets `0x0C,0x10,
0x14,0x18,0x3C,0x70,0x90,0x124,0x22C,0x58C,0x980,0xBA8,0xD80`). No entity-spawn path calls the appender.

**To add one:** `mov ecx,[0x02AC1F70]; push <record_ptr>; call 0x0065C570` -- it exists (21 call sites, 13
rooted at the singleton), and it dedups, grows and `count++`.

**Falsifier:** *possible* = a BP on `0x65C570` with `ecx==[0x2AC1F70]` firing from a spawn-path function, or
`[0x2AC1F70]+0x16` rising during gameplay after load; *disallowed* = the count staying equal to the number of
subsystem ctors, which is the static result.

**Next question this opens (A3c):** which of the 13 records is the AI/entity one, and does that handler
iterate entity/NPC lists? That is where a spawned puppet would have to be registered instead.

## B2 result (2026-10-27) -- the co-op reads position from the wrong object

Wire audited: `bf-coop/ref/AC4Coop/src/netstate.h` (`PlayerState`/`EntityState`, 560 B (measured; the earlier 545 was wrong — `align(16)` members are not packed), `NET_PROTO_VER 9`).
**32 of 32 fields classified.** 3 re-sourced, 6 removed/downgraded, 1 mod-owned, 22 kept.

**The bug:** the mod reads `player->m_GlobalMatrix` = `Entity+0x40..0x48` / `+0x10..0x3C`, whose only named
writers are the ctor `FUN_00637AB0` and `SetGlobalMatrixInternal` (`FUN_0063c2d0` / `0x528200`) -- **no per-frame
writer**. The live transform is on the **CharacterController**, not the Entity.

**Corrected sources** (re-derived from `FUN_007c7da0`): position **`CC+0x1A0`** (vec4, `007C7FC7 movaps`),
heading **`CC+0x1C0`** (quat, `007C7E88 movaps`), mode **`CC+0x5A0`** -- all written into `[[CC+0x510]+0x18]`
at `007C8089..98`; writers `FUN_007c8c40` / `FUN_007c8cb0`.

**Remove from the wire:** `matrix` (64 B -> 28 B as pos+quat), `ctx` 128 B reserve (**23.5% of the packet**,
zero outside swim), `curSpeed` (mod log says it reads 0), `sceneCellId` (never read), `isTransitionAction`,
`blendCount` (derivable). `builder id` is mod-owned (ini/`m_ObjectID`) and must stay **off** the wire.

**Falsifier output:** `runtime/b2_wire.py fields` -> `+0x40/+0x50` r/w = 14/2; `+0x1A0/+0x1C0` r/w = 2/0;
0 of 3 pair functions touch `+0x1A0/+0x1C0`, and `FUN_007c7da0` touches `+0x40/+0x50` **0 times**.
`+0xA0` writes 12 of 12 accounted (9/1/1/1).

**Unproven (probe given):** whether `Entity+0x10` is refreshed per frame from the node matrix -- 4-byte HW
write BP on `Entity+0x40`; a corpus sweep returns 561 candidate writers, so static attribution cannot settle it.

**Net effect if applied:** ~185 B of 560 removed (~33%), and position/heading become correct instead of stale.

## C2 result (2026-10-27) -- 6 of 6 settled, and the method ranking is the real finding

| class | settled | proof |
|---|--:|---|
| `SoundPlayClip` | **37** | `0x004EFBFA mov [esi],0x1E496F4` |
| `CrowdEntitySelector` | **8** | `0x010C5A79`; record size `0x1C`; the `+0x20` head is a neighbour installed by `0x010C5AE9` |
| `NavalManager` | **25** | `0x010A5123` installs `UIMinigamesContext`'s `0x026927A8` after the zero pad at `+0x64` |
| `ParticleSystem` | **24** | `0x0091C05D` installs `ParticleSystemInstanceData`; **both 48 and 53 over-read a non-table at `0x02594CB0`** |
| `CinematicStreamingOperator` | **19** | `0x006B6196`; the "7" was the record-API prefix |
| `GcLComplexCrowdLife` | **29** | `0x01091FF8`; the journal's head `0x0269231C` was a typo for `0x0269233C` |

**Method ranking (the reusable result):** installing dtor/ctor **6/6**; descriptor-getter hint **4/6**;
zero-dword stop **0/6** and it produced *every* wrong value. Falsifier applied per row: the next head would
have to be a sub-object of the same class (its installer re-running the same base-ctor chain) -- "no" for all six.

## D1 result (2026-10-27) -- 18 objects protected, and two semantic corrections

Oracle: **18 of 18** objects have both a static and a dynamic invariant; **18 of 18** static expectations were
re-read out of the exe (`runtime/d1_verify.py` -> PASS).

**Strongest three:**

1. **Block alias set.** `blk = *(u32*)0x02ABECBC`, `rd32(blk) == 0x01E445A8`, then 11 cells must equal `blk+off`
   (`0x02ABE4D0 == blk+8`, ...). This catches the exact mistake of rebinding a "synced copy" -- they are members
   of one 0x770 allocation (C-007a: the global is a *pointer*, the naive one-step check never passes).
2. **CharacterController matrix.** The writer null-checks `cc+0x510` but **not** `[[cc+0x510]+0x18]`, and four
   `movaps` fault there. Also **`+0x53D == 1` at the `0x7C8C02` epilogue means the transform was REJECTED**
   (sanity gate `FUN_00BAA790`; two exits skip the clear at `0x7C8BFB`) -- so dirty-gating on that flag can ship
   a rejected transform (C-007b).
3. **Dispatcher.** From the task-22 body: count u16 `+0x46`, base `+0x40`, stride `0x30`,
   `count <= (cap & 0x3FFF)`, and every entry's two refcounts `> 0`; a duplicated/non-incref'd packet is a
   use-after-free on the next `lock xadd`.

**Could not protect (stated, not invented):** `0x02AC3FB0` fire manager (descriptor not size-shaped, no
vtable/fingerprint), `0x02AC08C0` online manager (no vptr, table unnamed), `0x04DD992C` LCG (every value legal).

## B1 result (2026-10-27) -- the dirty gate is unusable as a task-boundary sampler

* **22 of 22 accesses attributed** across 17 functions: ops = set 16, read 4, clear 2; same-object yes 16 / no 6
  (6 belong to a foreign struct that collides on the same offset -- check the base object, not just the offset).
* **Producer = task #8** (`Engine::UniverseComponentStep`): `0x4351F0` -> `0x7C9CF0` -> `0x7C9970` sets at
  `007C9CAC`, re-set in `0x7C7DA0` (`007C809C`) and `0x7C8100` (`007C85C5`).
* **Consumer = task #8** (`FUN_007C88C0`): read `007C89AA`, clear `007C8BFB`, vtable `+0x74`.
* **No observer task between them:** #8's dispatch is a single call that completes the whole component array;
  a BFS from all 26 resolved task bodies reaches **neither side** (0 of 26, depth 5), and there are **0**
  `call/jmp [reg+0x244]` sites.
* **Droppable: YES.** Every tick-set is cleared before task #9 begins, so a sampler at any task boundary sees
  **0 on all ordinary movement frames**. Only the 12 non-tick setters survive to a boundary.

**Rule for the wire:** latch your own dirty byte at the setter (`007C9CAC` / `007C809C` / `007C85C5`) and clear
it after your snapshot, **or** read `+0x53D` inside task #8 before `007C8BFB`. **Never sample it from #20/#28.**

**Second trap on the same flag (C-007b):** at the `0x7C8C02` epilogue `+0x53D == 1` can mean the transform was
**rejected** by the `FUN_00BAA790` sanity gate, not that new position is pending. So the flag is both
(i) cleared too early to sample at a boundary and (ii) ambiguous when observed set. The latch-at-setter approach
is the only safe one.

## A3d result (2026-10-27) -- registration is not ticking; the tick vector is `Universe+0x08`

**Element anatomy (`Universe+0x18`):** `{base u32 @0x18, cap u16 &0x3FFF @0x1C, count u16 @0x1E}`,
**stride 4** (`006609D4 add ecx,4`); the element is a **4-byte pointer** to an **interned, refcounted 0x14-byte
node** `{obj@0, strong refcount@4, weak count bits 0..23 + dead bit31 @8, 8-byte pool key @0xC}`.
Store: `01401C19 mov [eax],ecx` (`eax = base + (count+1)*4 - 4`) then `01401C1B add ecx,4` /
`01401C23 lock xadd [ecx],1`. One node per object (pool key `{obj,0}` in pool `0x4DD5FA0`).

**Correction to A3c:** `+0x18` holds **strong** handles (bump `+4`); `+0x08` holds **weak** ones
(`0x0A0BE50`, bump `+8`). The two vectors are different strengths of the same interning scheme.

**The five phases** (`0x657BE0/10/40/70/CA0` -> slots `0x3C/40/44/48/4C`) are 22-instruction **nullary fan-outs
over `Universe+0x08`**, and **all 5 are reached from frame task #2 `Engine::BeginFrame`**
(`0x467D38 / 0x467D87 / 0x467F7E / 0x467CCA / 0x467D2D`, all `ecx=[0x2AC1F70]`, via `0x4700CC`/`0x4700D5`).
**None is NOT FRAME-DRIVEN.** `0x657C70` has a second entry from scheduler callback `0x407A90`.

**Iteration / AI:** **0 of 5 iterate `+0x18`** (0 hits for `+0x18]` / `+0x1e]`); **all 5 iterate `+0x08`**
(`mov esi,[ecx+8]` ... `add esi,4`). **0 of 5 is an AI/perception update** -- no compile-time callee and no
pushed argument, only `call [obj->vtable+slot]`.

### Eligibility -- the T3 answer, refined again

**Registration alone does NOT tick.** `FUN_006608A0` appends to `+0x18` and broadcasts `vtbl+0x54`, but the
phases **never read `+0x18`**. Ticking requires membership in **`Universe+0x08`** (slots 14-19/21/22), whose
**only insertion path is `0x66F630` <- `0x6DED70` <- script binding `0x6E6C64`**.

**No component is required:** 0 of 5 phases dereference `obj+disp` (only `[obj]` -> vptr). The only field gate
on registration is `[obj+0x880] in {0,1}`.

**Falsifier run:** phase-body scan for `+0x18`/`obj+disp` -> `refs=0, derefs=0` in 5/5; `0x66F630` has 1 caller;
41/41 generic-append sites checked, **0** target `&Universe+8`. Oracle: element size from `006609D4 add ecx,4`;
5 of 5 phases attributed; `ALL CHECKS PASS`.

**Why this matters:** the tick insertion is **script-driven** (`0x6E6C64`). That is the first evidence that a
co-op mod could put an object into the per-frame tick by using the same path the game's scripts use -- rather
than by re-implementing a manager.

## Guardrail before H1 (owner, 2026-10-27)

**Do not register the puppet before `runtime/H1-hierarchy-gate.md` lands.** H1 is not only a T3 question:
if the engine starts ticking the puppet it may begin writing `Entity+0x10`, which would fight our
`SetGlobalMatrixInternal` writes. The gate result (`+0x50` bit `0x20000` x `+0x66` child count) decides whether
registration helps the drive path or destabilises it. Until then: read-only observation, no `0x66F630` calls.

## H1 result (2026-10-27) -- the bit is a transform-dirty flag, not a tick gate (and it explains flicker)

**Readers of `+0x50` bit `0x20000`: 4 of 4.** Note the compiled form: the reader is a **64-bit
`shrd r,r,0x11 / test al,1`** over the `+0x50/+0x54` pair -- a `test ...,0x20000` is `ABSENT FROM CORPUS` and
from `.text`, so a naive pattern scan misses all of it.

| site | function | effect |
|---|---|---|
| `0x51D2FA` | `FUN_0051D2F0`, **vtable slot 0x40 = phase 2** | if set: rebuild transform via `0x512FD0`, then walk children **unconditionally** |
| `0x51D36E` | `FUN_0051D340`, **vtable slot 0x44 = phase 3** | walk children first, then rebuild via `0x637B40` and **clear** the bit (`and [dx+0x50],0xFFFDFFFF`) |
| `0x52ACE0` | -- | copies the bit, no branch |
| `0x528217` | `FUN_00528200` = `SetGlobalMatrixInternal` | **sets** it: `in_ECX[0x14] |= 0x20000` (int* -> byte `+0x50`), immediately after `FUN_0063c2d0` writes the matrix |

**Child iterators: 177 of 177 loop heads across 95 functions.** 167 forward (`end = [+0x60] + u16[+0x66]*4`)
+ 10 backward-index. Only **4** sit at phase slots; the entity's are `0x51D2F0` / `0x51D340`.
**Recursion exists:** slot `0x58` = `0x513360` walks the child's own `+0x60/+0x66` and calls grandchild
`vtbl+0x94`.

**VERDICT:** the bit does **not** gate the tick. A puppet is reached per frame **iff its parent is in
`Universe+0x08` AND the parent's `+0x66` (child count) > 0**; with `+0x66 == 0` the loop is skipped
(`cmp base,end; je`) regardless of the bit.

### Why this matters more than T3 -- it is a flicker mechanism

`SetGlobalMatrixInternal` (`0x528200`) writes the matrix (`FUN_0063c2d0`) **and** sets the dirty bit; phase 2
then rebuilds and pushes to children; phase 3 rebuilds again and clears the bit. So **if the puppet is walked
as a child of a ticked parent, the engine rewrites its transform every frame from its own sources** -- which
fights our `SetGlobalMatrixInternal` writes. That is the signature of the reported flicker.

**Conclusions:**
1. **Do not register the puppet** (`0x66F630`) -- the guardrail now has a mechanism behind it, not just caution.
2. **Keep the puppet out of a ticked parent's child array**: attaching it to a live entity with `+0x66 > 0` is
   itself a tick route, independent of registration.
3. `+0x50` bit `0x20000` is the dirty flag to *watch* to detect the conflict: if it re-sets on the puppet
   between our writes, the engine is fighting us.

## IDA is available (2026-10-27) -- the corpus hole is fillable

`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64` (451 MB) opens clean:
session `33e3198a`, imagebase `0x400000`, `hexrays_ready: true`, `auto_analysis_ready: true`,
110,374 strings. It is a **second, independent analysis** (names are `sub_*`, not the corpus's `FUN_*`), so it
is a cross-check as well as a filler.

**First fill: the 13 body-less frame-task functions.** Dump in `runtime/ida/frame-tasks.txt`. Results:

* **11 of 14 task functions now have bodies**; `0x45F260` / `0x45F280` decompile to nothing (size-0 wrappers)
  and `0x45C130` is a thunk whose pump body lives at `0x455AC0` (still to dump).
* **Independent confirmation of A3/A3b/A3d** from `0x45BF40`:
  `count = u16[dword_2AC1F70+0x16]`, `base = [dword_2AC1F70+0x10]`, `i = &v1[count]`, `++v1` (stride 4),
  `(*v1) ? (*(result+12))(result, *(result+8) & 0xFFFFFFFC) : ...` -- i.e. **handler at element+0xC, owner arg
  masked with `&~3`**. That is exactly the static result, from a different disassembler.
* **G1's latch handshake confirmed**: `0x45BF50` writes `this+56/57` from `dword_2ABEC00+48/49`;
  `0x45BFA0` clears `*(this+28) = 0` (word at `+0x38`); `0x496AD0` returns `*(this+56)`;
  `0x45BED0` returns `*(dword_2ABEC00+48)`.
* Profiler strings now visible per task: `"::Engine::ExecuteEngineCommands"` (task #6),
  `"::Graphic::GraphicRefresh"` (task #4) -- markers the corpus could not show.

**Still to fill:** `0x455AC0` (the event pump body), `0x45C240` (EndGraphicFrame, large), the full
`0x45BFB0` (EngineLoop::Step). Then C3 proper: the 1,704 gap targets, prioritised by the 680 referenced by
2+ vtables.

## C3 priority 1 DONE (2026-10-27) -- the `Entity+0xE0` detach window, in real code

Bodies in `runtime/ida/A1-owner.txt`; namespace mapping in `runtime/ida/NAMESPACE.md`.

* **ctor `0x73BEC0`** constructs the node in place: `sub_681720((_BYTE *)this + 224)` -- **+0xE0**, exactly
  as A1 said. (It also shows the object's matrix-ish blocks at `+0x10` and `+0x90`.)
* **dtor `0x734080`** (`v1 = this + 56` in `_DWORD*` units = `+0xE0`) frees **only**
  `node+0x104 / +0x108 / +0x10C / +0x110`, then zeroes `node+0xE0` and calls `sub_560880(node+0xE8)`.
  It **never touches `node+0x114` or `node+0x118`.**
* **detach/rebind `0x685360`** (269 instructions), measured by disassembly:
  - `node+0x114`: **4 reads** (`68549a`, `6854e0`, `6855f0`, `685636`) then **one write** --
    `68571e  mov dword ptr [esi+114h], 0`, the **last instruction before the epilogue** (`retn 4` at `685730`).
  - `node+0x118`: **4 reads** (`685520`, `685566`, `68566a`, `6856b0`), **never written**.

**The window:** the target pointer stays live and is dereferenced (vtable `+0x1C`) at four points across the
whole method, and is nulled only at the very end. So anything that re-enters or observes the node during
`0x685360` sees a *live but detaching* target; after `0x68571E` it is null. The **owner back-pointer `+0x118`
is never cleared by anyone** -- after detach, and even after the dtor frees `+0x104..+0x110`, `+0x118` still
points at the owner. That is the shape of the UAF: a freed node whose back-pointer survives.

**Anomaly to check before quoting:** A1 cited "node dtor `0x678220`"; in this DB `0x678220` is **not a function
start** (it resolves into `sub_734080`). Verify with `list_funcs` before using that number anywhere.

## C3 ordering (owner, 2026-10-27) -- replaces "sort by reference count"

| # | target | state |
|--:|---|---|
| 1 | `Entity+0xE0` owner class (`0x73BEC0`/`0x734080`/`0x685360`) | **DONE** (above) |
| 2 | the six unmapped record handlers | next |
| 3 | `0x66F630` AddObserver + caller `0x6DED70` | queued |
| 4 | `CC+0x1A0/+0x1C0/+0x5A0` writers | queued (B2 capture source + L9) |
| 5 | `MenusAndSounds`, `AfterAIAndSkel` | queued (cheap) |
| -- | 1,704 gap targets by count | last; batch job, low decision value |

**Namespace rule:** every address in `runtime/ida/` carries `sub_XXXX` (this DB) <-> `FUN_XXXXXXXX` (corpus) on
one line. An address is the identity; the name belongs to one database. This is the C-005 failure class.

## C3 priority 3 DONE (2026-10-27) -- the AddObserver path, in code

`runtime/ida/A3-addobserver.txt`.

* **`0x66F630` AddObserver(Universe*, weak_handle*)** is fully readable:
  1. resolve the handle: `v3 = (*(int*)(*a2 + 8) >> 31) & *(_DWORD*)*a2` (dead-bit select);
  2. **call the object**: `(*(...)(*(_DWORD*)v3 + 56))(v3, this)` -- **vtable +0x38, with the Universe as
     argument**, at registration time (before any tick);
  3. grow check on the vector at **`Universe+0x08`**: cap `+0xC & 0x3FFF`, count u16 `+0x0E`;
     growth `cap >= 0x18 ? cap/3 + cap : cap + 4`, realloc `sub_A09AB0`;
  4. append the 4-byte node pointer and `lock xadd` its **weak count at node+8**;
  5. `sub_66D160` dedupes/normalises the vector;
  6. notifies every manager via `sub_554FA0`/`sub_554FB0`.
* **`0x6DED70`** is the wrapper to imitate: `intern({obj,0})` (`sub_A0BE50`) -> `AddObserver` ->
  `InterlockedDecrement` the local ref (freeing via `sub_A0C160` if it hits 0).
* **`0x6E6BB0` (contains `0x6E6C64`)** registers `0x6DED70` as a callback through `sub_5A8A60` -- this is why a
  caller search finds only the script binding and no gameplay path.
* **`0xE05060`** is `return *(this + 1)` -- a trivial accessor that supplies the *name* for task #13. It does not
  give `MenusAndSounds` a body; the task record at `engine+0x1208` still has no function pointer.

**New risk this exposes:** registering a puppet hands the engine a **callback into it** (`vtable+0x38`) at
registration time, before H1's tick question even applies. That strengthens the guardrail.

## C3 priority 4 (2026-10-27) -- where the transform actually goes (corrects B2/A5 wording)

Full detail in `runtime/ida/A4-cc-transform.txt`. Consumer proven by IDA:

* `0x7C7DA0` is a **CharacterController method** (`esi = ecx`) — it reads `[esi+0x510]`, `[esi+0x548]`,
  `[esi+0x9E]`, **`[esi+0x1A0]`** (`7C7FC7`) and **`[esi+0x1C0]`** (`7C7E88`).
* It **writes the node matrix at `[[CC+0x510]+0x00..0x3F]`** (`7C8089`, `7C8090`, `7C8094`, `7C8098`,
  `eax = [esi+0x510]` from `7C807C`). It also writes `CC+0x1D0` (`7C7DF5`) and `CC+0x170` (`7C7DFC`).
* Therefore **`+0x1A0`/`+0x1C0` are CC-relative SOURCE fields and they feed `[[CC+0x510]]`, not
  `Entity+0x10`.** `Entity+0x10` remains written only by the ctor and `SetGlobalMatrixInternal` (B2). So L9's
  source is the node matrix; `CC+0x1A0` is one step upstream of it.
* **Frame position:** xrefs to `0x7C7DA0` are exactly two sites, both inside `0x7C9970`, and B1 put that chain
  in **task #8** (`0x4351F0` -> `0x7C9CF0` -> `0x7C9970`). So the composition is a task-#8 path.

**Writers of `+0x1A0` (object-relative, all of `.text`):** seven stores in **six** functions --
`0x40BBD3` (`sub_40BBD0`), `0x40C7D4` (`sub_40C4C0`), `0x41C3CE` (`sub_41C2A0`), `0x42C245` + `0x42C2F1`
(`sub_42C040`), `0x43319F` (`sub_4330C0`), `0x4AEE6B` (`sub_4AEDD0`). **None of them references
`510h`/`53Dh`/`5A0h`, so CC membership is unproven for all six** -- they may be other classes with a vec4 at
`+0x1A0`. Candidate list, not a writer set.

**Still unproven (stated, not guessed):** (1) world vs parent/ship-local space for `+0x1A0`/`+0x1C0` -- the
composition masks the w component with constants `0x25DEBD0`/`0x1E6E360` (consistent with quat->matrix) but no
parent transform is applied in this function; (2) whether `0x7C7DA0` runs unconditionally -- its two call sites
in `0x7C9970` look branch-selected; (3) `+0x5A0` writers are still unenumerated (same `search_text "5A0h], "`
pass needed before any capture switch quotes it).

**Consequence for the wire:** the safe capture point is **`CC+0x1A0` (vec4) + `CC+0x1C0` (quat)** -- upstream of
the node matrix -- provided the space question is settled. That is a smaller, safer change than reading
`Entity+0x10`, which has no per-frame writer.
