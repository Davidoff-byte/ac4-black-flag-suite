# RUNTIME HANDOFF -- stop counting classes, start proving what runs

> **The hive is ~1,800 claims deep on what objects exist and still cannot say what ticks them.**
> That is the sentence this file exists to fix.

---

## Direction change (owner, 2026-10-27)

**Stop.** Finishing the remaining buckets (Operators, Data/Params, Events, Mission-sweep, Camera, Action/Anim,
UI/HUD, AI/Nav, Anim/Skeleton) has low marginal value for the co-op work: it sharpens facts we have already
decided, at ~10 classes per wave.

**Keep the journals, change their status:** they are a **lookup table**, not a source of truth about runtime.
Use them for "what is this class, what is its size, what does slot N do", and use `data/id_names.tsv`
(6,342 crc32-validated records) for "what is this id".

**Spend the next agent-hours on three runtime gaps.** They are the questions a co-op mod actually needs
answered, and no amount of further class-by-class reading will answer them by itself.

---

## The three gaps, defined so they can be closed

### G1 -- What ticks, in what order (the frame pipeline)  [CLOSED 2026-10-27]

**Answer:** `FUN_00470B00` (`0x470B00`, `part_00005.c:12176-12509`) registers **28 named frame tasks**. Full
table: **`data/frame_tasks.tsv`**; write-up: **`journal/00-frame-pipeline.md`**.

| metric | result |
|---|--:|
| `FUN_00a10250` calls in the init | **28** (completeness oracle: 28/28 accounted) |
| task → function VA resolved | **26** (20 plain const, 4 functor-built, 2 `CONCAT44`) |
| UNRESOLVED | 2 -- `MenusAndSounds`, `AfterAIAndSkel` (no pointer store exists in the init; both look like body-less container nodes) |
| oracle | `StepDispatchEvents` -> `0x0045C130` **PASS** (bytes `8B 0D C4 EA AB 02 E9 85 99 FF FF`) |

**Correction to this handoff's first draft:** it listed 26 tasks. The real count is **28** -- it counted
`Engine::Step` once although it is registered **twice**, and it missed `MenusAndSounds`.

**Shape of a frame (all from evidence):**

* the frame is **task-driven, not a central loop**: `Engine::EngineLoop::Step` (`0x0045BFB0`) **rebuilds the run
  order every frame** (`part_00004.c:6959-7005`), and `BeginGraphicFrame`/`EndGraphicFrame` run their own child
  nodes by `vtable[+8](1, self)`.
* heaviest tasks by call count: `EngineLoop::Step` (8), `Engine::BeginFrame` `0x470020` (8, walks the manager
  array via `FUN_00554fa0`/`FB0`), `Engine::DominoStep` `0x6476E0` (8), `Ai::UpdateCamera` `0x0063BBB0` (8).
* engine stop is a **three-task latch handshake**: `PreActionStep` latches `[0x2ABEC00+0x30]` into
  `task+0x38`, `EngineStoppedPreStepBranch` (`0x496AD0` = `mov al,[ecx+0x38]; ret`) reads it,
  `PreActionWorldStep` clears `word [ecx+0x38]`.
* **13 of the 26 resolved task functions have no corpus body** (E4) -- the whole `Engine::Step*` family was
  recovered from binary disassembly; ambiguous targets are marked `!nb` in the TSV.

**Still open inside G1:** `MenusAndSounds` and `AfterAIAndSkel` pointers (settle by dumping `+0x1208` /
`+0x1398` live, or decompiling `FUN_00E05060` and the `0x12D8` node ctor).

### G2 -- What is actually alive at runtime  [CLOSED 2026-10-27, first slice]

**Answer:** `data/singletons.tsv` + `journal/00-runtime-backbone.md`. Census: **9,186** globals have an
assignment; **63** match the singleton-ctor signature (vtable store + `DAT = this`); with alloc-init and
field-of-global stores the final table is **69 rows** -- **43 singleton, 10 manager-owned, 16 per-object
(dropped)**. **Oracle: PASS 5/5** (all calibration globals present; the four class-bearing ones named exactly).

**The discovery that changes the model:** `::Engine::Init` = **`FUN_0047F950`** builds a **0x770-byte component
block at `0x02ABECBC`** (vtable `0x01E445A8`) whose **14 members are constructed in place**
(`lea ecx,[esi+off]`, disassembly-verified): CameraProxy, ContentManager, DominoManager,
CinematicCameraManager, CinematicPostEffectsManager, CameraTransitionManager, GamerCollection, ...

**Their "singleton" globals are aliases into that block, not independent objects.** For any co-op rebinding
that is the difference between swapping a pointer and corrupting a live block. A second **0x94-byte block**
(vtable `0x0268AF20`) owns ProjectileFactory + DamageData.

**Only 6 of the 69 globals are ticked directly**, by task number in `data/frame_tasks.tsv`:

**Invariant caveat (C-007):** the 0x770-byte block at `0x02ABECBC` is a **pointer to a heap allocation**, not
an in-place block -- read `blk = *(u32*)0x02ABECBC` first, then check `rd32(blk) == 0x01E445A8` and the alias
set (`0x02ABE4D0 == blk+8`, ...).

| global | owner | task |
|---|---|---|
| `0x02AC1F70` | Universe | #8 `UniverseComponentStep` |
| `0x02AC08A0` | Domino | #9 `DominoStep` |
| `0x02AC3FB0` | Fire | #14 `Fire::FireStep` |
| `0x02AC08C0` | Online | #15 `UpdateOnline` |
| `0x02ABE4D0` | CameraProxy | #17/18 `Ai::UpdateCamera` |
| `0x02ABEAC4` | event dispatcher (no class; raw 0x48 alloc) | #22 `StepDispatchEvents` |

Everything else is reached *through* one of those six. Sound (#24) and Accomplishment (#26) owners are still
unknown.

**Most load-bearing by reader count:** `0x02AC40F0` (**8,759** readers -- scope-timer/allocation accounting,
unnamed), `GamePlaySettings` (862), `PlayerProgressionManager` (254), `MapIconManager` (94),
`UiInfoRepository` (92), `NavalManager` (90).

### G3 -- What state a co-op sync would have to carry  [CLOSED 2026-10-27, first slice]

**Answer:** `data/perframe_state.tsv` (81 rows) + `journal/00-sync-payload.md`.

| class of field | rows | examples |
|---|--:|---|
| **per-frame** | 50 | CharacterController transform (`+0xA0` accumulator, `+0x40`/`+0x50` lerped pairs, `+0x53D` dirty), camera stack (8 field groups), engine run order (`+0x1118..+0x1144`, 12 stores), Fire latch (`+0x180`) |
| **guarded / unknown** | 18 | health/damage, Fire ignition, anim actions, AI/possession |
| **never** (write-once) | 13 | camera, run order, `Entity+0x10` matrix, free lists, refcounts, TLS |

**Oracles: 3/3 PASS.**

1. **Character transform**: producer `FUN_007C9970` fills `+0x40..+0x5C` and sets `+0x53D`; consumer
   `FUN_007C88C0` accumulates into `+0xA0` and clears `+0x53D`.
2. **CameraProxy frame delta**: `*(DAT_02ABE4D0+4)+0x1C` is read as the frame delta in `FUN_00737300` --
   but the **writer is not reachable through the DAT literal**, so it is flagged UNVERIFIED with a write-BP probe.
3. **Entity matrix**: `FUN_00637AB0` writes 16 floats at `+0x10..+0x4C` from `0x02ABE5A0` **once**, never again.

**Payload figure WITHDRAWN (C-006, found by A5).** The 26 B estimate was built on three wrong readings:
mode is **`+0x5A0`** (not `+0x168`; `int*` scaling), `+0xA0` is **procedural sway** (`sin([+0x608]*dt)`), not
position, and `+0x40` is read **0 times** by the producer/consumer pair. The live transform is written by
`FUN_007c7da0` into `[[CC+0x510]+0x18]`, translation **`+0x1A0`**, basis **`+0x1C0`** -- re-derive the payload
from those plus `+0x53D` before quoting a byte count.

**The biggest hole this opened:** there is **no top-level AI/entity task**. Task #8
`UniverseComponentStep` is a **17-line dispatcher over a runtime vector** (`comp+0x10` / count `+0x16`,
calling the inline function pointer at `comp+0xC`), and **no tick writes `Entity+0xA0`/`+0xAC`**. So the
entity/AI update path is dynamic, not static -- the next probe is a breakpoint on `0x651040` with a dump of
that component list.

---

## Rules for the runtime phase

1. **Do not add class blocks.** A wave that only reads classes is now out of scope.
2. Every claim answers "what runs / what changes", and carries the frame-task (or tick) it hangs from.
3. `id_names.tsv` is the lookup; journals are secondary.
4. Static first, probe second: a live read is only needed where the static picture is genuinely ambiguous
   (e.g. which of two factories a runtime object came from).
5. Record **negatives** (what never runs) -- for co-op they are as valuable as positives.
