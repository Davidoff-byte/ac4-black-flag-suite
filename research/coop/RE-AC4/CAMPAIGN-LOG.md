# RE campaign log — AC4 SP (Black Flag, `sp_src`)

Facts about this campaign, with the numbers it is built on. Every figure below is either
**measured** (I can point at a file, a line or an arithmetic identity in this workspace) or
**reported** (it came from an earlier worker and was not re-derived in the consolidation pass
of 2026-10-25). Nothing is estimated.

- **Start date:** 2026-10-25 (all 29 findings records carry `ts: 2026-10-25`).
- **Consolidation pass:** 2026-10-25.

## 1. Assets inventoried

| Asset | Count | Status |
|---|---:|---|
| SP functions (BF4/AC4 SP binary, `sp_src`) | 134,020 gamedb rows / **135,108** starts | row count reported; start count **measured** |
| MP functions (`mp_src`) | 106,269 | reported |
| SP decompiled corpus files (`part_NNNNN.c`) | 271 | **measured** — `part_00000.c` … `part_00270.c`, present in `C:\Users\Administrator\bf4_re\sp_src` |
| MP decompiled corpus files | 214 | reported |
| IDB (`AC4BFSP.exe.i64`) | 450 MB | reported |
| Function-start ground truth | **135,108** | **measured** — distinct `// ==== NAME @ addr ====` headers across the 271 files, 0 duplicates, all inside `.text` |
| vtables recovered | 3,246 | reported |
| Symbolized entries, v1 (`symbols\functions.jsonl`) | 33,760 written / **24,128 real** | **measured** — 9,632 of the 33,760 are not function starts |
| v1 real-function coverage | **17.86%** | derived: 24,128 / 135,108 |
| Symbolized entries, v2 (`symbols\functions_v2.jsonl`) | **36,232, all real** | **measured** — 26.82% of 135,108 |

### Correction — 2026-10-25 (v2 symbolizer)

An earlier revision of this table claimed **33,760 named functions = 25.19% of 134,020**, and
called that coverage "internally consistent". That claim is retired; the arithmetic was
self-consistent but both inputs were wrong for the purpose.

Measured facts, reproducible with `bf-coop\tools\symbolize_vtables_v2.py`
(details in `symbols\v2-validation.md`):

* The function-start ground truth is **135,108** distinct corpus header addresses. 134,020 is
  the `.gamedb` `functions` row count, which omits 1,088 header blocks — a different quantity.
* `functions.jsonl` holds **33,760 entries, of which only 24,128 are real function starts**
  (17.86%). The other **9,632 entries point at addresses that are not function starts** — they
  are mid-function pointers, so they are not functions at all.
* The 33,760 file was produced by a **128-slot cap** on every vtable walk. Capping a registry
  walk at 128 reproduces it *set-identically* (symmetric difference 0). **332 vtables exceed
  that cap and 4,610 real function starts were dropped** by it.
* `symbolize_vtables_v2.py` removes the cap, uses function starts as the junk filter, and
  emits **36,232 real function starts = 26.82%** of 135,108 — **+12,104 real functions over
  v1**, with all 24,128 v1 functions retained (0 lost). No entry in `functions_v2.jsonl` is
  anything other than a corpus function start.
* 36,232 is not a guess at the ceiling: the v2 *structural* path alone reproduces the measured
  junk-filtered ceiling of **35,816** exactly, and the remaining 416 come from registry-attested
  tables shorter than the 4-slot run detector can see.

Within the IDB, 127,332 of 128,611 SP functions are unnamed (AC4-F-1000 / AC4-F-1012), i.e.
~99.0% of the analysed build is address-only. The 128,611 figure is the IDB function count and
should not be mixed with either corpus figure in a single ratio.

## 2. Wave 1 — subsystem sweep

Deliverable: `RE-AC4\00-targets\` — **10 files measured on disk**:

- eight subsystem files: `ai-targeting.md`, `anim-action.md`, `entity-identity.md`,
  `input.md`, `mission-save.md`, `mp-netcode.md`, `physics-char.md`, `world-streaming.md`
- `SUMMARY.md`
- `hot-functions.md` (the call-graph anchor list, rebuilt in this pass)

Result: every subsystem had at least one usable anchor address, and no subsystem was closed.
The recurring defect found in this wave was **address-unit confusion** (RVA vs VA), not missing
targets — see §5.

## 3. Wave 2 — identity, address audit, input merge

Deliverables: `RE-AC4\10-core\` (4 files measured: `address-unit-audit.md`,
`ground-truth-register.md`, `identity-check.md`, `player-vs-npc.md`) and `RE-AC4\20-input\`
(1 file measured: `input-merge-verdict.md`, 23,397 bytes).

Results:

- Identity of the IDB against the deployed binary established by four independent byte
  signatures (AC4-F-1001..1004), image base `0x400000`, `.text 0x401000-0x1E3A000`.
- Address-unit audit resolved two register entries as RVAs (§5).
- Input merge located and proved to be a single global buffer (§6, M2 verdict).
- Negative result: no entity-local "is player" flag could be proven (AC4-F-1014,
  confidence `hypothesis`).

## 4. Findings database — consolidation

The campaign's memory is `RE-AC4\findings.jsonl`. Before this pass there were **two** copies:

| Original path | Records | Bytes |
|---|---:|---:|
| `projects\assassins-creed\findings.jsonl` (workspace root) | 16 | 8,718 |
| `bf-coop\RE-AC4\findings.jsonl` | 13 | 8,224 |

Merged result: **29 records**, `AC4-F-1000` … `AC4-F-2012`, **18,201 bytes**.

Merge audit (all measured after writing):

- 29 lines, **29 parse** with `ConvertFrom-Json`, **0 errors**
- **0 duplicate `id` values**, **0 blank lines**, **0 trailing commas**
- sorted by id (verified `ids == sort(ids)`), one object per line
- **0 records with `confidence: verified` and empty `evidence`** — no policy violations
- 0 records missing `id`, `claim` or `confidence`

Two source schemas were preserved rather than rewritten (the records are byte-identical apart
from two added fields):

- root copy used `subsystem` / `addr` / `method` / `supersedes` / `notes`
- `RE-AC4` copy used `topic` / `address` / `source` / `doc`

To make the file queryable, every record that had `topic` but no `subsystem` received
`"subsystem": "<topic>"`, and every record received `"_src"` naming the file it came from.
No existing field was modified. **The per-subsystem counts below therefore mix the two
vocabularies** — `core`/`anim`/`script`/`input` are wave-1 bucket names, `input-merge`,
`input-register`, `pad-layout` etc. are wave-2 topic names.

Per subsystem (29 total):

| Subsystem | Records |
|---|---:|
| core | 11 |
| input-merge | 5 |
| anim | 3 |
| input-register | 2 |
| input | 1 |
| input-consumer | 1 |
| input-function | 1 |
| input-verdict | 1 |
| input-hypothesis | 1 |
| address-units | 1 |
| pad-layout | 1 |
| script | 1 |

Per source: 16 from the workspace root, 13 from `RE-AC4`.
Per confidence: `verified` 15, `high` 11, `hypothesis` 2, one composite
`"high for layout / unknown for slot target"`.

**Content-level near-duplicates (not id duplicates):** `AC4-F-1005`+`AC4-F-1006` (wave 1, RVA
proof for `0x344CF0`/`0x39B8D0`) restate the same conclusion as `AC4-F-2010` (wave 2). Both
were kept: the wave-1 records carry the per-address byte evidence, the wave-2 record carries
the hook-failure-mode explanation. `AC4-F-2008` and `AC4-F-2010` likewise overlap on
`0x744CF0`.

**Removed path:** `projects\assassins-creed\findings.jsonl` (the workspace-root copy) was
deleted after the merge verified. `bf-coop\RE-AC4\findings.jsonl` was replaced in place by the
merged file, so it is the only copy and the only path any tool should read. No other file was
deleted, and `RE-AC4\README.md` already points at `findings.jsonl` relative to `RE-AC4`, so no
reference needed changing.

## 5. Corrected misidentifications

| # | Before | After | Evidence |
|---:|---|---|---|
| 1 | `0x006626C0` is the AI perception tick | It is the **AI global-update registrar**. No loop, no sample read: it fills vtable slots and registers named steps (`Ai::UpdatePathManager`, `Ai::UpdatePerceptionManager`, `AIEngineGlobalUpdateStep1..3`, `Ai::CoordinatorUpdate`), and stores the perception step body at `[ecx+0x16c] = &LAB_01712270` | body of `FUN_006626c0` (part_00028.c:5325) |
| 2 | `0x00344CF0` is a function VA | It is an **RVA**. As written it is 12 zero bytes and not a function; the VA is `0x00744CF0` (`GetUnusedPadID`), prologue `55 8B EC 83 EC 08 53 56 57` | AC4-F-1005; re-confirmed AC4-F-2010 |
| 3 | `0x0039B8D0` is a function VA | **RVA**; the VA is `0x0079B8D0`, prologue `56 8B F1 8B 06 8B 10 FF D2` | AC4-F-1006; AC4-F-2010 |
| 4 | The merged pad input commits to `PadManager+0x1D9` | Refuted. The winner index goes to `+0x764` (`0xA080B5`), qword copies land at `+0x1D0`/`+0x1D8`, and `+0x1D9` is simply byte 9 of the 16-byte button block | AC4-F-2003 |
| 5 | The `pad→entity` map is the seam for a second player | The map is **write-only in SP**: `RegisterPlayer` (`0x734500`) has exactly one caller (`0x183199A`), and its array's only reader is `GetUnusedPadID`'s free-slot test | AC4-F-2006, AC4-F-2008 |
| 6 | Targeting state is one field on the actor | **Per-class offsets on the owning object**, each written by its own resolver: FightManagerv2 `+0x8dc`, EagleVisionManager `+0x8e0`, TargetingManager `+0x90c` | `0x0071b8f0` body (component scan of `+0x28`/`+0x2e`) |
| 7 | Named symbols can lead to `World::GetPlayer` | No symbol for `World::GetPlayer`, `Human`, `AIActor` or any player accessor exists; `g_MainPlayerPosition` (`0x2004037`) has zero xrefs and is resolved by hash at runtime | AC4-F-1012, AC4-F-1013 |

## 6. M2 verdict

**FAILED — the "engine-native second player via virtual pad" route is closed** (AC4-F-2008,
AC4-F-2011, AC4-F-2012; full argument in `20-input\input-merge-verdict.md`).

The gate asked for the actual merge call site rather than the pad map. It was found:
`0x00A07F20` is the pad manager's per-sample merge, reached only through vtable slot 30
(`+0x78`) of the table at `0x25A57C0`. Its behaviour defeats the plan:

- it loops every pad slot and keeps the **lowest-index active pad** (loop runs downward, last
  write wins), so pad count does not translate into player count;
- it commits a **single global buffer** inside the manager, overwritten every sample;
- the first consumer (`0xA31EE0`) writes event records with **no pad id and no entity id**, so
  per-pad identity is destroyed at the first hop;
- `sub_76BF10()` **returns the constant 1**, so pad enumeration can only ever yield one id;
- `RegisterPlayer` (`0x734500`, a 9-byte `mov [ecx+eax*4],edx`) has one caller, and
  `GetPadCount` has five callers, all inside the input module — no gameplay system asks how
  many pads exist.

One unresolved detail, recorded honestly: pad vtable slot `+0x38` is called once per pad per
sample with the raw sample pointer (or 0), but **its per-object target was not resolved**
(AC4-F-2012). It does not affect the verdict, because the identity loss happens downstream of
the merge regardless of what that slot does.

## 7. What changed in our beliefs

| Belief before | Belief after | Why |
|---|---|---|
| The second player is one virtual pad away; the engine already polls pads 1–3 | Injecting pads cannot work. A pad produces no second command stream at all | merge keeps one pad, commit is one buffer, events carry no pad id (AC4-F-2002/2003/2005) |
| `RegisterPlayer` is the missing link — call it with pad 1 | It is called exactly once, from local-player creation, and the map it writes is never read | xref count 1; array's only reader is a free-slot test (AC4-F-2006/2008) |
| The perception tick is `0x6626C0`, so hooking it observes AI | `0x6626C0` runs once and only registers steps; the live step body is `LAB_01712270` stored at `[+0x16c]` | body of `0x6626C0` |
| AI targeting reads a single "current target" pointer | Three per-class manager pointers on the owner, each resolved by class-name hash through the component array | `0x0071b8f0`; `0x0071d340` call order |
| "Invisible to AI" would be an entity flag we could set | Nothing in the chain reads a visibility flag: the gates are manager presence, handle validity, a 500.0 unit radius, and a per-thread conflict bitmask | `0x0133cac0`, `0x01013ba0`, `0x0153d710` |
| Register addresses in the notes are VAs | Two of them are RVAs; a hook installed there patches an unrelated address | AC4-F-1005/1006, AC4-F-2010 |

**Product consequence.** The puppet route (M1) is the product, not a stepping stone to M2.
A true second player would have to synthesize commands at the controller level — a different
and larger project.

## 8. Open questions carried forward

1. Which address is the entry point of the perception step body `LAB_01712270`? It is a label
   inside some function; `0x006626c0` only stores its address.
2. What does pad vtable slot `+0x38` do, and on which object (AC4-F-2012)?
3. Does `Ai::UpdateLimitCountLOD` exist as a per-frame budget? If it does, it is a *rate*
   filter and would explain "never noticed" without any single gate failing. Not located in
   the consolidation pass.
4. Is `IsActionLineClear` a real predicate? No symbol or string found under that name.
5. Does the returned enum of `0x013dd550` map 1:1 onto the four registered strings, and in
   which order? Only the string registration was read.
6. `0x1E47678`'s first four vtable slots are no-ops, leaving open that the table start is
   `+0x10` earlier (AC4-F-1009, `notes`).
