# 00 — The engine frame pipeline (G1)

Scope: **what runs every frame, in what order, and what each task calls.** No class blocks.
Output data: `data/frame_tasks.tsv` (28 rows). Init function: **`FUN_00470B00` @ `0x00470B00`**,
`part_00005.c:12176-12509`.

---

## 1. Result in one line

**28 frame-task registrations**, all in `FUN_00470B00`. **26 resolve to a function VA** (20 by a
plain constant, 4 through `FUN_016abf40` functors, 2 through `CONCAT44`), **2 are UNRESOLVED** (`MenusAndSounds`,
`AfterAIAndSkel` — no function pointer is written anywhere in the init).

**Completeness oracle: 28/28 `FUN_00a10250` calls accounted for.**
**`StepDispatchEvents` = `0x0045C130` — PASS.**

> The handoff table listed 26 rows; the true registration count is **28**. It counted
> `Engine::Step` once although it is registered twice, and it missed `MenusAndSounds`.

---

## 2. Method — why the decompiler alone was not enough

`FUN_00470B00` decompiles as 28 bare `FUN_00a10250("Name")` calls. The decompiler **drops the
`this` pointer** (`lea ecx,[esi+N]`) that selects the task *record* being named, and it renders the
function-pointer store as an unrelated-looking `*(undefined8 *)(in_ECX + 0x....) = 0x....;`.
Pairing store→name by source adjacency is wrong for 2 of 28 rows (it would give
`EngineStoppedPreStepBranch` the wrong body and would lose `CheckEngineStop` completely).

So the map was re-derived from the shipped binary (`AC4BFSP.exe`, image base `0x00400000`,
`.text` @ rva `0x1000`) with a linear disassembler, and the record layout was read off the
accessors the init itself calls:

| field | offset | proof |
|---|---|---|
| unqualified name | node`+0xB0` | `FUN_00a10250` writes `[ecx+0xb0]` — `part_00066.c:3165-3178` |
| phase/flag | node`+0xB4` | `FUN_00a0e6c0` writes `[ecx+0xb4]` — `part_00066.c:1560-1567` |
| qualified name | node`+0xB8` | `FUN_00a0e6d0` writes `[ecx+0xb8]` — `part_00066.c:1572-1582` |
| **task fn (8 bytes)** | **node`+0xC0`** | `movq [esi+N+0xC0], xmm0` (value loaded from `mov edx,0x470020`) |
| `{flag, 0x011A3180}` | node`+0xC8` | companion `movq [esi+N+0xC8], xmm0` |

Node stride = **0xD0**. Every registration therefore pairs `lea ecx,[esi+N]` with the store at
`[esi+N+0xC0]`. That model reproduces the two independently proven facts of the handoff
(`StepPreWorlds` @ `+0x15E8`, `StepDispatchEvents` @ `+0x16B8`) and the oracle below, so it is the
model used in `frame_tasks.tsv`. `storage_offset` in the TSV is the **fn slot** (the address the
pointer is written to), matching the handoff's `+0x15E8` convention.

The 16-byte bound form (`DominoStep`, `FireStep`, `UpdateCamera`, `AdjustCameraAfterPhysics`) is
built by `FUN_016abf40(&local_24, <ctx global>, &local_c)` (`part_00191.c:1563-1585`), which copies
8 payload bytes into slot`+0`, sets flags at `+8` and the manager `FUN_014ad9f0` at `+0xC`; the two
qwords are then copied to the record. The payload *is* the function VA — that is what `local`
in the `fn_source` column means.

---

## 3. The ordered pipeline (registration order in `FUN_00470B00`)

| # | task | store | fn | src | name call |
|--:|---|---|---|---|---|
| 1 | `EngineStoppedPreStepBranch` | `0x6E8` | `0x00496AD0` | const | `part_00005.c:12247/12252` |
| 2 | `Engine::BeginFrame` | `0x108` | `0x00470020` | const | `:12261/12264` |
| 3 | `Graphic::BeginGraphicFrame` | `0x1D8` | `0x0046FF80` | const | `:12273/12276` |
| 4 | `Graphic::GraphicFrame` | `0x2A8` | `0x0045F930` | const | `:12284/12287` |
| 5 | `Graphic::EndGraphicFrame` | `0x378` | `0x0045C240` | const | `:12296/12298` |
| 6 | `Engine::BeginEngineFrame` | `0x448` | `0x00468030` | const | `:12303/12306` |
| 7 | `CheckEngineStop` | `0x5E8` | `0x0045BED0` | const | `:12212/12311` |
| 8 | `Engine::UniverseComponentStep` | `0x8E8` | `0x0045BF40` | const | `:12315/12318` |
| 9 | `Engine::DominoStep` | `0x9B8` | `0x006476E0` | local | `:12326/12328` |
| 10 | `Engine::PreActionStep` | `0xA88` | `0x0045BF50` | const | `:12336/12339` |
| 11 | `Engine::PreActionWorldStep` | `0xB58` | `0x0045BFA0` | const | `:12347/12350` |
| 12 | `Engine::Step` | `0xC28` | `0x0045BF70` | const | `:12358/12361` |
| 13 | `MenusAndSounds` | `0x1208` | **UNRESOLVED** | — | `:—/12368` |
| 14 | `Fire::FireStep` | `0x1038` | `0x00807CB0` | local | `:12372/12374` |
| 15 | `Online::UpdateOnline` | `0x1108` | `0x0045F260` | const | `:12382/12385` |
| 16 | `Ai::UpdateCinematicManager` | `0xCF8` | `0x005336C0` | const | `:12391/12394` |
| 17 | `Ai::UpdateCamera` | `0xDC8` | `0x0063BBB0` | local | `:12400/12402` |
| 18 | `Ai::UpdateCamera` (AdjustCameraAfterPhysics) | `0xE98` | `0x00636390` | local | `:12408/12410` |
| 19 | `Engine::EngineLoop::UpdateWhileEngineIsPaused` | `0xF68` | `0x0045F280` | const | `:12417/12420` |
| 20 | `Engine::EngineLoop::Step` | `0x1518` | `0x0045BFB0` | const | `:12427/12431` |
| 21 | `Engine::StepPreWorlds` | `0x15E8` | `0x0045F1B0` | const | `:12437/12440` |
| 22 | `Engine::StepDispatchEvents` | `0x16B8` | `0x0045C130` | const | `:12448/12451` |
| 23 | `AfterAIAndSkel` | `0x1398` | **UNRESOLVED** | — | `:—/12456` |
| 24 | `Sound::Update` (`SoundManagerUpdate`) | `0x1788` | `0x005A6120` | CONCAT | `:12462/12466` |
| 25 | `Anim::ActionManagerUpdate` | `0x1858` | `0x0045BE40` | const | `:12471/12475` |
| 26 | `Ai::AccomplishmentManagerUpdate` | `0x1928` | `0x0169EC00` | CONCAT | `:12482/12485` |
| 27 | `Graphic::EndEngineFrame` | `0x19F8` | `0x0045C200` | const | `:12491/12494` |
| 28 | `Engine::EndFrame` | `0x1AC8` | `0x0045C280` | const | `:12501/12503` |

All `part_00005.c` line numbers. `#12` and `#20` share the name string: `FUN_00a10250(&DAT_01E443CC)`
and the string at `0x01E443CC` is `"Step"` (read from the binary); their qualified names are
`Engine::Step` (`:12362`) and `Engine::EngineLoop::Step` (`:12430`).

### Non-plain pointers, spelled out

* **`DominoStep`/`FireStep`/`UpdateCamera`/`AdjustCameraAfterPhysics`** — `local_c`/`pcStack_8` are
  written, then `FUN_016abf40(&local_24, DAT_x, &local_c)` returns a pointer to a 16-byte temp whose
  two qwords are copied into the record (`*(undefined8*)(in_ECX+0x9B8)=*puVar5; ...=puVar5[1]`).
  The function VA is the payload written to `local_c` (`FUN_006476E0`, `FUN_00807CB0`, `FUN_0063BBB0`,
  `&LAB_00636390`); ctx globals are `DAT_02ac08a0`, `DAT_02ac3fb0`, `DAT_02abe4d0`, `DAT_02abe4d0`.
* **`SoundManagerUpdate` / `AccomplishmentManagerUpdate`** — `local_24 = 0; local_24 =
  CONCAT44(local_24._4_4_, &LAB_xxxx)` → an 8-byte store whose low dword is the VA and whose high
  dword is 0 (`:12457-12462`, `:12477-12482`). Both are **mid-function entries**, not function
  starts, which is why they read as `LAB_`.
* **`EngineStoppedPreStepBranch`** — plain const `0x00496AD0`, but that address is also a
  mid-function entry (`mov al,[ecx+0x38]; ret`), so the corpus has no body for it.
* **`MenusAndSounds`** — named at `0x47137A`: `lea ecx,[esi+0x1148]; call 0xE05060; mov ecx,eax;
  call 0xA10250`. `FUN_00E05060` returns the object that receives the name; **no `+0xC0` store
  exists anywhere in the function** (verified by scanning every `mov`/`movq` write to `[esi+off]` in
  `0x470B00-0x471A2B`).
* **`AfterAIAndSkel`** — node `0x12D8`, fn slot `0x1398`, never written in the init;
  `part_00004.c:10198` installs `&PTR_FUN_01E42FF0` at `+0x1398` and `part_00004.c:7001` links it as
  a vtable'd child, so it looks like a **body-less container node**. Not proven → UNRESOLVED.

---

## 4. Oracle

1. **Completeness.** `FUN_00470B00` contains **28** `FUN_00a10250` calls
   (`12252,12264,12276,12287,12298,12306,12311,12318,12328,12339,12350,12361,12368,12374,12385,
   12394,12402,12410,12420,12431,12440,12451,12456,12466,12475,12485,12494,12503`). TSV has 28
   rows, one per call. **28/28.**
2. **`StepDispatchEvents`.** Store at `:12448` is `0x45c130`, and the binary at `0x0045C130` is
   `8B0DC4EAAB02 E98599FFFF` = `mov ecx,[0x2ABEAC4]; jmp 0x455AC0` — byte-for-byte the
   independently proven thunk. **PASS.**
3. **Independent cross-check.** `CheckEngineStop` came out as `0x0045BED0` @ `+0x5E8`; that function
   is `mov eax,[0x2ABEC00]; mov al,[eax+0x30]; ret` (`part_00004.c:6901-6905`) — a stop predicate,
   under the name *CheckEngineStop*. The adjacency-only parse would have assigned it
   `BeginEngineFrame`'s pointer and lost it; the node model gets it right.

---

## 5. Record model (what the init is actually building)

A task node is `0xD0` bytes: `+0xB0` name, `+0xB4` phase flag, `+0xB8` qualified name,
`+0xC0` body (8 bytes), `+0xC8` `{flag, 0x011A3180}`. `0x011A3180` is the shared manager/tag
written by every const-form record; `FUN_016abf40` writes `FUN_014ad9f0` in the same place for the
bound form.

The nodes are then linked with two virtual calls that appear throughout the init:

* `(**(code **)(*(int *)(in_ECX + P) + 4))(in_ECX + C)` → **append C to P's list** (slot `+4`).
  `FUN_0054d510` shows the same slot used against the loop's list: `(**(code **)(*param_1 + 4))
  (DAT_02ac1630 + 0xa8)` (`part_00015.c:5890-5898`).
* `(**(code **)(*(int *)(in_ECX + P) + 8))(1, in_ECX + P)` → **run P once** (slot `+8`); only
  `FUN_0046FF80` uses it, on its own node `0x118` (`part_00005.c:11515-11542`).

Links built in the init (all `part_00005.c`), i.e. the graph shape:

* `0x48 → 0x118 → 0x1E8 → 0x2B8 → 0x1A08` (`:12203-12206`)
* `0x388 → 0x8F8 → 0x528` (`:12207-12208`); `0x828 → 0x9C8 → 0xB68 → 0x728` (`:12218-12221`)
* `0xA98 → 0x1528`, `0x1528 → 0x1938`, `0x1528 → 0x1458`, `0x1458 → 0x1938`,
  `0x15F8 → 0x1938`, `0x12D8 → 0x1938` (`:12234-12239`)
* `0x1150 → 0x628` (`ESPSB` is a child of an unnamed node) (`:12242`)
* `0x1218 → 0x1938`, `0x1938 → 0x1048`, `0x1048 → 0x1A08`, then `FUN_00a0b7a0(0x1A08)` (`:12253-12256`)
* `0xEA8 → 0x1938` (`:12210`)

`0x728` and `0x528` are unnamed nodes with bodies `0x00496AD0` and `0x0045BED0`; they are branch
helpers, not named tasks, and are deliberately **not** in the TSV.

---

## 6. How a frame actually flows (evidence order)

1. **Boot, once:** `FUN_00470B00` creates the 28 nodes above, names them, writes the bodies, links
   the graph, and sets a completion byte `[this+0x43]=1` (`part_00005.c:12507`).
2. **Every frame, `Engine::EngineLoop::Step` (`0x45BFB0`) rebuilds the run order** when
   `[this+0x44]!=0`: it appends nodes `0x15F8`(StepDispatchEvents), `0xC38`(UpdateCinematicManager),
   `0xD08`(UpdateCamera), `0xDD8`(AdjustCamera), `0x1798`(ActionManager), `0x1868`(Accomplishment),
   `0x12D8`/`0x1398`(AfterAIAndSkel) into the loop list at `DAT_02ac1630+0xa8`, then fires the
   subtree with `(**(code **)(*(int *)(in_ECX + 0x1458) + 8))(1, in_ECX + 0x1458)`
   (`part_00004.c:6959-7005`).
3. **`BeginFrame` (`0x470020`)** bumps the frame counter `[this+8]`, stamps the timer
   (`FUN_00a034d0`) into `this+0x28`, ticks `FUN_00a04ab0`/`FUN_01426100`, then walks the manager
   array with `FUN_00554fa0`/`FUN_00554fb0` (begin/end, both `[DAT_02ac1630+0x3c]`,
   `part_00015.c:12928-12932`) calling `FUN_005ece30` per entry (`part_00005.c:11547-11599`).
4. **`BeginGraphicFrame` (`0x46FF80`)** stamps its own timer, calls `FUN_008ecc20(1)`,
   `FUN_00925d60`, and finally **runs its child node itself** — `vtable[2](1, this+0x118)`
   (`part_00005.c:11515-11542`). So the frame graph is executed *by the tasks*, not by one central
   loop.
5. **`GraphicFrame`/`EndGraphicFrame`** are graphic-side; bodies are absent from the corpus (E4).
   Binary shows `FUN_009f0990`,`FUN_009f55c0` and `FUN_01426100`,`FUN_00a193f0`,`FUN_00f177aa`.
6. **`BeginEngineFrame` (`0x468030`)** re-uses the same manager iteration helpers
   (`FUN_00554fa0`/`FUN_00554fb0`) plus `FUN_005a8b00`/`FUN_005ec120` — so the manager array is
   walked at least twice per frame (graphic phase and engine phase).
7. **Stop latch is a three-task handshake, all in this list:** `PreActionStep` (#10) copies
   `[0x2ABEC00+0x30]`→`task+0x38`, `[+0x31]`→`task+0x39`; `EngineStoppedPreStepBranch` (#1) returns
   `[task+0x38]` as its *body result* (`0x00496AD0` = `mov al,[ecx+0x38]; ret`); `PreActionWorldStep`
   (#11) zeroes `word [task+0x38]` (`0x0045BFA0` = `mov word [ecx+0x38],0`). `CheckEngineStop` (#7)
   reads the live flag `[0x2ABEC00+0x30]`.
8. **`UniverseComponentStep` (`0x45BF40`)** is a thunk to `0x651040` on singleton `[0x2AC1F70]` — the
   universe/component tick; `StepDispatchEvents` (`0x45C130`) thunks to `0x455AC0` on `[0x2ABEAC4]`;
   `ActionManagerUpdate` (`0x45BE40`) thunks to `0x61EBF0`; `AccomplishmentManagerUpdate`
   (`0x169EC00`) is `jmp [eax+0x38]`.
9. **`UpdateWhileEngineIsPaused` (`0x45F280`)** is *not* a separate pause path: if `[ecx+0x32]!=0`
   it returns, else it tail-jumps into `Ai::UpdateCamera` (`0x63BBB0`) — so the camera still updates
   while paused.
10. **`EndEngineFrame`/`EndFrame`** drain and advance: `EndEngineFrame` loops `FUN_008162c0(1)` while
    `[this+0x1a50]!=0`; `EndFrame` calls `FUN_01243a70(this+0x1a08)`, `FUN_00883170`,
    `FUN_00590a80`, `FUN_01426100`, `FUN_0045bc30`, then either `FUN_00a114f0` (frame++ on
    `DAT_04dd9688`) or `FUN_008175a0` (`part_00004.c:7074-7128`).

---

## 7. Negatives and open items

* **E4 is real and it hits the core:** 13 of the 26 resolved VAs have **no corpus definition** at all
  (no `==== FUN_xxx ====` anywhere in `part_*.c`): `0x0045F930`, `0x0045C240`, `0x00468030`,
  `0x0045BF40`, `0x0045BF50`, `0x0045BFA0`, `0x0045BF70`, `0x0045F260`, `0x0045F280`, `0x0045BE40`,
  `0x0045F1B0`, `0x0045C130`, `0x00496AD0`; three more (`0x005A6120`, `0x00636390`, `0x0169EC00`)
  have no function start at that VA and are referenced as mid-function `LAB_` entries. Those rows in
  `frame_tasks.tsv` therefore carry
  disassembly-derived call lists: a bare `0xXXXXXXXX!nb` entry means *the call target itself* has no
  corpus body either. Re-run `gaps.py` against this list — the decompiler dropped the entire
  `Engine::Step*` family, which is exactly the family G3 needs.
* **`MenusAndSounds`** (#13) and **`AfterAIAndSkel`** (#23) have no body. Do **not** treat them as
  ticking managers. Settle by (a) decompiling `FUN_00E05060` for #13 and (b) reading `[eng+0x1398]`
  at runtime (or finding the ctor that writes `PTR_FUN_01E42FF0`) for #23.
* **Order caveat:** the table is *registration* order, which is also the order the links are built,
  but the executed order is rebuilt each frame by `EngineLoop::Step` (§6.2). To promote "registration
  order" to "run order", read the loop list at `DAT_02ac1630+0x168` (returned by `FUN_0054d510`) once
  the game is running — that is the one live read this journal needs.
* **Not tasks:** `0x48`/`0x1150`/`0x1218`/`0x1938`-adjacent unnamed nodes are graph plumbing; `0x528`
  and `0x728` hold the branch predicates `0x45BED0`/`0x496AD0` and never appear in a
  `FUN_00a10250` call.
