# G3 — what a co-op sync has to carry (tick-centric)

**Question.** Which object fields are *written every frame* vs *once at spawn*? That split is the sync
payload. Method: start from the 28 frame tasks of G1, keep the 8 that touch game state, and follow their
call graph (depth 0 = the tick body, depth 1–2 = direct callees). Bodies come from the corpus; the three
ticks with no corpus body (#12, #18, #21) were disassembled from the PE (`tools/tick_dis.py`). Every row in
`data/perframe_state.tsv` names the writing instruction, so a claim can be re-checked without re-running
the scan.

Machine-readable output: **`data/perframe_state.tsv`** (81 rows, 8 columns).

---

## 1. What each tick actually writes

| # | task | tick fn | writes of its own | real writers | verdict |
|---|---|---|---|---|---|
| 8 | UniverseComponentStep | `0x45BF40`→`0x651040` | **none** (17-line body) | each `Universe+0x10` callback through the *inline* fn ptr at `comp+0xC` | pure dispatcher — this is where gameplay ticks live, but the set is runtime data |
| 9 | DominoStep | `0x6476E0` | `DominoManager+0x11C` countdown | element objects `+0x6/+0xE/+0x28/+0x2C/+0x31` | scripted-event bookkeeping |
| 12 | Engine::Step | `0x45BF70` | none (disasm: 0x2B bytes, 0 stores) | `0x520600`→`FUN_0050F220` (`+0x18/+0x4/+0xC`), `0x447E50`→`FUN_0043DAB0` (`+0x234` flag, `+0x238`) | world/state selection bookkeeping |
| 14 | Fire::FireStep | `0x807CB0` | `Fire+0x180` = 1 **or** 0 every frame | `FUN_00807920` (`+0x1A0/+0x1A4/+0x1A8/+0x54`), free list, refcount | derived latch + local object state |
| 17 | Ai::UpdateCamera | `0x63BBB0` | none (10 calls, 0 stores) | `+0x30..0x3C` vec4, 0x5062E0 `+0x130/+0x1E`, CameraProxy block `+0x24/+0x40`, Camera2 `+0x8AC/+0x8C8`, pose matrix, time `+0x290..0x29C` | hottest writer set of the 8 — **and all local-only** |
| 18 | AdjustCameraAfterPhysics | `0x636390` | none (disasm: `0x53A420`, `jmp 0x4F75C0`) | unresolved, `0x2ABE588` member has no corpus body | unproven |
| 20 | EngineLoop::Step | `0x45BFB0` | **12 dwords** `Engine+0x1118..+0x1144` | — | run order rebuilt from scratch each frame |
| 21 | StepPreWorlds | `0x45F1B0` | none (disasm) | CameraFX `0x45F060`, `0x2AC1E90`→`0x6AD3A0`, streaming `0x4DD0210` chain (9 fns) | world streaming budgets/counters |

**Clusters**

* **transform/position** — `CharacterController +0xA0` accumulator, `+0x160` second accumulator,
  `+0x40`/`+0x50` lerped pairs, `+0x53D` dirty byte (oracle-a). The Entity 4x4 at `+0x10` is
  *not* in this cluster at runtime: it is written once by the ctor (oracle-c) and the push targets the
  scene node at `+0x510`.
* **AI state** — *none of the 8 ticks writes `Entity+0xA0` (`AIActivity*`) or `+0xAC` (`AICondition*`)*.
  There is no top-level AI/entity task in the 28; AI must run behind the `#8` Universe component
  callbacks (§4, unresolved). This is a **negative** result and it is the biggest hole in the payload.
* **health/damage** — no per-frame writer found in the tick closure. `DamageData` / `ShipHealthData`
  are reached from event paths, not from a tick.
* **animation** — `CharacterController+0x168` is the only anim/mode gate the ticks touch; the real
  animation tick is `#25 Anim::ActionManagerUpdate` (separate task, not scanned here).
* **UI/camera** — camera is the densest cluster (`#17`, 8 field groups) and is entirely machine-local.
* **pure bookkeeping** — Engine run order (`#20`), Domino counter, Fire/streaming counters, free lists,
  refcounts, profiler scope enter/leave, TLS scratch.

---

## 2. Ranked payload table

### Per frame (must carry, small, changes every frame)

| rank | field | class | evidence | size | note |
|---|---|---|---|---|---|
| 1 | `+0xA0/+0xA4/+0xA8` | CharacterController | `FUN_007C88C0` (`*(u32*)(in_ECX+0xa0)=uVar5`, L1) | 12 B | accumulated position offset pushed to the node — the single most important replicated value |
| 2 | `+0x40/+0x44/+0x48` | CharacterController | `FUN_007C9970` `in_ECX[0x10..0x13]` (int\*, = byte +0x40..+0x4C), 16 stores | 12 B | producer half of the offset pair the pusher consumes (oracle-a) |
| 3 | `+0x50/+0x54/+0x58` | CharacterController | `FUN_007C9970` `in_ECX[0x14..0x17]` | 12 B | second lerped vector (endpoint pair) |
| 4 | `+0x53D` | CharacterController | set in `FUN_007C9970` when `movmskps != 0xF`, cleared in `FUN_007C88C0` | 1 B | dirty gate: lets you send 1–3 only when the character actually moved > 0.0005 |
| 5 | `+0x168` | CharacterController | `*(char*)(in_ECX+0x168)=(char)uVar4` (L1) | 1 B | mode gate; written every frame but changes on transitions |

### Per event (changes rarely — send on transition)

| rank | field | class | why per-event |
|---|---|---|---|
| 6 | health / damage | `ShipHealthData`, `DamageData` | no tick writes them; damage is an event, the tick closure only reads |
| 7 | `+0x180` latch | Fire | derived from engine/cold state each frame → replicate *ignite/extinguish*, never the byte |
| 8 | anim action / clip state | `Anim::ActionManagerUpdate` (#25) | task is a one-shot action manager, not a per-frame state writer (not scanned here) |
| 9 | AI condition (`Entity+0xAC`), possession, weapon | — | no tick write found; must be event-driven (unproven, see §4) |
| 10 | spawn/despawn, `Entity+0x10` matrix seed | Entity | construction-time value |

### Never (write-once, or machine-local)

| rank | field | class | reason |
|---|---|---|---|
| 11 | `+0x1118..+0x1144` (12 dwords) | Engine | run order rebuilt every frame from local task pointers |
| 12 | everything in the camera cluster | CameraProxy / Camera2 / shake / pose / time | each client owns its camera; replicating it would fight local input |
| 13 | `+0x10..+0x4C` 4×4 identity | Entity | ctor only (`FUN_00637AB0`, 16 floats from `0x02ABE5A0`) — derived downstream |
| 14 | `+0x11C` countdown | DominoManager | derived from the shared timeline |
| 15 | counters, free lists, refcounts, TLS, profiler | Fire / streaming / Domino | never read by gameplay peers |

**Smallest sufficient payload I can justify from evidence:** per replicated character per tick,
`12 B position offset (+0xA0) + 12 B heading pair (+0x40) + 1 B mode (+0x168) + 1 B dirty (+0x53D)`
= **26 bytes**, sent only when `+0x53D` is set (add `+0x50` vec3 → 38 B if the second pair turns out to
drive an animation the peer must play). Everything else in the tick set is either derived (matrix,
camera, latches, counters) or event-driven (health, damage).

---

## 3. Oracle check

| oracle | reproduced? | evidence in this scan |
|---|---|---|
| (a) Character transform push `FUN_007C88C0` consumes the pair produced in `FUN_007C9970` | **PASS** | producer rows `+0x40..0x4C` / `+0x50..0x5C` / `+0x53D` (set) in `FUN_007C9970`; consumer rows `+0xA0..0xAC` / `+0x160..0x17C` / `+0x53D` (clear) in `FUN_007C88C0` |
| (b) CameraProxy `0x02ABE4D0`: `+0x04 → +0x1C` frame delta | **PASS (read side only)** | `fVar1 = *(float *)(*(int *)(DAT_02abe4d0 + 4) + 0x1c)` in `FUN_00737300` (CAMERA-050) is in the `#17` closure; the *writer* of block `+0x1C` was not found through the DAT literal (only `+0x24`/`+0x40` are written that way) → flagged UNVERIFIED |
| (c) Entity 4×4 at `+0x10`, written at construction | **PASS** | `FUN_00637AB0` `in_ECX[4..0x13] = DAT_02abe5a0..dc` (16 floats, `undefined4*` base ⇒ byte `+0x10..+0x4C`); no tick in the scan rewrites them |

Caveat on (b): the delta is real and per-frame (it is read by velocity integrators), but the store site is
reached through the block pointer, not through `DAT_02ABE4D0`, so my literal scan cannot name it. That does
not weaken the pass — it is a "changes every frame, writer unidentified" row, not a guess.

---

## 4. What I could NOT determine, and the probe that settles it

1. **The Universe component set (`#8`).** `0x651040` is a 17-line loop over a runtime vector
   (`Universe+0x10`, u16 count `+0x16`) calling the inline function pointer at `comp+0xC`. Every
   gameplay tick that is not one of the 28 named tasks hides behind it — including the AI tick.
   *Probe:* breakpoint at `0x651040`, dump `[0x2AC1F70]+0x10` and `+0x16`, then log `comp+0xC` for each
   entry; map each pointer back to a corpus function.
2. **Which frame task drives `CharacterController` slots 45/29** (`FUN_007C9970` / `FUN_007C88C0`).
   They are vtable slots (journal CHARACTER-012/013: "called from the owning scene-node update"), so
   there is no static call edge; my scan contains their fields but cannot attribute them to `#8` vs `#3/4`.
   *Probe:* break the two functions, walk one frame up the stack to the frame task; or dump the owner's
   vtable to find the slot and then the caller's dispatch offset.
3. **Writer of the CameraProxy frame delta** (`[[0x2ABE4D0]+4]+0x1C`).
   *Probe:* hardware write breakpoint on that address for one frame.
4. **Whether `Entity+0xA0/+0xAC` change per frame.** No tick in the closure writes them, but the AI
   tick is inside (1), so the negative is only proven for the 8 named tasks.
   *Probe:* after (1), set a write BP on a live NPC's `+0xA0/+0xAC`, count writes per second.
5. **Identity of `0x02AC1E90`** (`#21` second dispatch) and **`0x04DD0210`** (the streaming chain).
   Neither is in `singletons.tsv`; both take 4–9 calls every frame. *Probe:* read the ctor global store,
   or dump the object's vtable and look it up in `data/vt_*`.
6. **`#18`'s callee `0x4F75C0`** (owner `0x02ABE588`, the composite member at `+0x60`) has no corpus
   body. *Probe:* `py bdis.py 0x4F75C0` with a larger byte count / decompile that region.
7. **`#12`'s chain receivers** (`0x507F90`→`0x520600`, `0x61EDC0`→`0x633480`). The stores found
   (`+0x18`, `+0x4/+0xC`, `+0x234`, `+0x238`) are real but their types are unresolved, so they are marked
   `unknown` rather than guessed.

**Method limits (stated up front):** depth is 2; virtual/inline-fn dispatches are not followed (that is how
(1) hides); `changes_every_frame` is decided from static guard depth — `L1` stores in a function that the
tick calls unconditionally are `yes`, stores inside an `if` are `unknown` unless the branch is clearly the
same-frame complement (Fire `+0x180` is the only such case I promoted to `yes`).

---

## CORRECTION 2026-10-27 (A5): three readings in this document are wrong

1. **mode byte is `+0x5A0`, not `+0x168`** -- `in_ECX` is `int*`, so `in_ECX[0x168]` = byte `+0x5A0`
   (proved at `007C99B7`/`007C99C7`/`007C9CB3`). The `+0x168` in the table is lane 2 of
   `movaps [esi+0x160],xmm0` @ `007C8977`.
2. **`+0xA0` is procedural sway, not a position of record** -- it is scaled by `sin([+0x608]*dt)` in the
   wrapper `007C9CF0` and sampled into a 32 B history ring; it never writes the node matrix.
3. **`+0x40` is read 0 times by `FUN_007c9970`/`FUN_007C88C0`**; `+0x50` once, as a delta test that only
   fires a `[vtbl+0x174]` notify.

The live transform is `[[CC+0x510]+0x18]` with translation `+0x1A0` and basis `+0x1C0`, written by
`FUN_007c7da0`. **The 26 B payload figure is withdrawn** -- re-derive it from those fields. See
`CORRECTIONS.md` C-006 and `runtime/A5-drive-vs-warp.md`.

**Re-derived (B2, 2026-10-27):** the payload audit against the mod's actual wire is
`runtime/B2-wire-audit.md` + `data/b2_wire_fields.tsv` (32 fields). Corrected source fields are
`CC+0x1A0` (translation) and `CC+0x1C0` (quat); mode, if added, is `CC+0x5A0`. The 26 B figure is
replaced by 28 B of transform (12 B position + 16 B quat) plus per-event action/context bundles.
