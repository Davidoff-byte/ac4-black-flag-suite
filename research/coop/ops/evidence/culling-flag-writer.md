# Entity culling-flag path — writer / per-frame status (F1 follow-up, 2026-11-08)

Build: `AC4BFSP.exe` (Steam), IDB `AC4BFSP.exe.i64`, IDA 9.3 via `ida` MCP (idalib).
Method this session: `get_bytes` (raw scan for prologues), `define_func`, `decompile`,
`xrefs_to`, `find_regex`, `lookup_funcs`. Session `9a76d37e`, closed with `saved: true` after the two
functions below were defined.

**One-line result: the "could not decompile" blocker is resolved (both enclosing functions are now
named and decompilable), but no per-entity cull flag, no writer and no reader were found. Verdict:
NOT USABLE as a hide on today's evidence — the names are task-graph *node labels*, not a flag API,
and no code outside the two graph constructors references them.**

---

## 1. Enclosing functions — the prior failure was missing function definitions

`lookup_funcs` on the six registration sites returned `"fn": null, "error": "Not a function"` — i.e. the
code region had never been defined as a function. Scanning backwards for `55 8B EC` preceded by `CC`
padding located two prologues, and `define_func` accepted both:

| site (data ref) | enclosing function | extent |
|---|---|---|
| `0x585716` `PrepareUpdateEntitiesCullingFlags` | `sub_5853B0` | `0x5853B0`–`0x58581C` (size `0x46C`) |
| `0x58572E` `Graphic::UpdateEntitiesCullingFlags` | `sub_5853B0` | same |
| `0x5857F4` `UpdateEntitiesCullingFlags` | `sub_5853B0` | same |
| `0x585800` `Graphic::UpdateEntitiesCullingFlags` | `sub_5853B0` | same |
| `0x586C38` `UpdateCullFlagsWorldIsPausedBranch` | `sub_5863D0` | `0x5863D0`–`0x587F67` (size `0x1B97`) |
| `0x586C4F` `UpdateCullFlagsEndNode` | `sub_5863D0` | same |

After `define_func`, `xrefs_to` now attributes them (`fn` populated, `type: "data"`, `xref_count` 1–2 per
string, **no other xrefs anywhere in the binary**):

```
0x1E51518 -> 0x58572E (sub_5853B0), 0x585800 (sub_5853B0)      xref_count 2
0x1E5153C -> 0x585716 (sub_5853B0)                             xref_count 1
0x1E51C94 -> 0x586C38 (sub_5863D0)                             xref_count 1
```

So the earlier `"No function at 0x58572e"` / `"Decompilation failed"` was a **missing function
definition**, not a Hex-Rays limitation. `decompile 0x5853B0` succeeds (111 lines) and
`decompile 0x5863D0` succeeds (774 lines).

## 2. What the registration sites actually are: task-graph node construction

### 2.1 Raw instruction pattern (verified bytes, `get_bytes 0x585600`)

```
0x585608: 68 8C 15 E5 01            push 1E5158Ch            ; a node label
0x58560D: 8D 8E A8 06 00 00         lea  ecx,[esi+6A8h]      ; node object
0x585613: 66 0F D6 86 50 07 00 00   movq [esi+750h],xmm0
0x58561B: C7 86 7C 07 00 00 D0 A4 56 00   mov dword [esi+77Ch],56A4D0h
0x585625: E8 26 AC 48 00            call sub_A10250          ; = 0x58562A + 0x48AC26
0x58562A: 68 60 15 E5 01            push 1E51560h            ; second label
0x58562F: 8D 8E A8 06 00 00         lea  ecx,[esi+6A8h]
0x585635: E8 96 90 48 00            call sub_A0E6D0          ; = 0x58563A + 0x489096
0x58563A: 6A 00                     push 0
0x58563C: 8D 8E A8 06 00 00         lea  ecx,[esi+6A8h]
0x585642: E8 79 90 48 00            call sub_A0E6C0          ; = 0x585647 + 0x489079
```

The same trio repeats at every site, including the culling ones (`[esi+354h]` at `0x58571B/0x58572E`,
`esi` at `0x5857F4/0x585800`). Hex-Rays shows it as:

```
sub_A10250(a1 + 852);   /*0x585729*/   // 852 == 0x354, builder object
sub_A0E6D0(a1 + 852);   /*0x585739*/
sub_A0E6C0(a1 + 852);   /*0x585746*/
```

and elsewhere, with the label surviving as a stack slot:

```
savedregs = "AfterUpdateEndNode";   /*0x586d12*/
sub_A10250(a1 + 18080);            /*0x586d1d*/
```

**Reading, restricted to what is quoted:** the pushed immediate is a *label argument* to a node-builder
routine (`sub_A10250` = set label, `sub_A0E6D0` = second label/param, `sub_A0E6C0` = finalise with `0`).
Hex-Rays drops the pushed string because the prototype takes the object in `ecx` only. Nothing here
loads a *function address from the name*; the node's behaviour therefore comes from the **object type /
function pointer stored in the node**, not from the label.

Node objects are visibly pointer-bearing: `mov dword [esi+77Ch], 56A4D0h` and, throughout `sub_5853B0`,
`{func, deleter}` qword pairs such as

```
*(_QWORD *)(a1 + 1472) = 5776192;      /*0x585479*/  // 0x581C80
HIDWORD(v16) = sub_11A3180;            /*0x585481*/
*(_QWORD *)(a1 + 1480) = v16;          /*0x585494*/
```

i.e. `{ vtable/func @ +0, sub_11A3180 @ +4 }` — a per-node vtable slot plus a shared deleter/dtor
helper. This is an object-graph build, not a flag write.

### 2.2 The string table says which family this belongs to

`find_regex "(?i)cull"` → 15 hits. Neighbouring strings in the **same block**, read with `get_bytes`:

```
0x1E514xx block:  UpdateAIMultiThreaded / Ai::UpdateAIMultiThreaded
                  UpdateAISingleThreaded / Ai::UpdateAISingleThreaded
                  Ai::UpdateLimitCountLOD / UpdateLimitCountLOD
                  Ai::UpdateAIGatherForMultiThread / UpdateAIGatherForMultiThread
                  Ai::UpdateAISetup / UpdateAISetup
                  UpdateEntitiesCullingFlags / Graphic::UpdateEntitiesCullingFlags
                  PrepareUpdateEntitiesCullingFlags
0x1E51Cxx block:  ...PhysicWorldIsPausedBranch
                  UpdateAIEndNode / UpdateAIWorldIsPausedBranch
                  UpdatePreAIEndNode / UpdatePreAIWorldIsPausedBranch
                  UpdateCullFlagsEndNode / UpdateCullFlagsWorldIsPausedBranch / UpdateWo...
```

The culling names sit **inside the AI/update task-graph name table**, with the identical suffix grammar
(`…EndNode`, `…WorldIsPausedBranch`) as the AI update jobs. That is the strongest static statement about
periodicity: the family is `Prepare → Update → EndNode` plus a world-paused branch, i.e. a *pass* in a
job graph, not a per-entity property a mod can set once. `Graphic::ProjectorCulling`,
`Graphic::VisualsCulling`, `Graphic::LightsCulling`, `Graphic::Render::BulkTraversal`, `"Culling End"`
(`0x1E7DE64`–`0x1E7DF34`) confirm the same graph vocabulary on the render side.

## 3. Flag location — NOT FOUND

Searched for any cull-flag *field* or *reader*: the 15 `cull` strings are all node labels; there is no
`CullFlags`, `ForceCull`, `bCulled`, `IsCulled`, `Hidden`, `SetVisible` symbol. The only per-entity
visibility-ish field previously proven in this project is `entity+0x54C` ("Naval Invisible"), which is
save/restore only (`naval-invisible-flag.md`). **No entity offset, width or bit for a cull flag could be
identified this session.** Any statement that the flag is "at entity+X" would be invention.

What I could check and what it shows:

- `*(_DWORD *)(a1 + 1272) = sub_5256C0;  /*0x5857e1*/` and
  `*(_DWORD *)(a1 + 1276) = v10 + 2528;   /*0x5857eb*/`
  are written **immediately before** the two `0x5857F4` / `0x585800` label pushes — a
  `{function pointer, context}` pair in the same object. Tempting as "the culling node's body", but the
  attribution is adjacency only and is **not proven**.
- I decompiled that candidate anyway (`sub_5256C0`, 125 lines): SSE/matrix work on **one object**
  (`a1+80`, `a1+84`, `a1+124`, `a1+148`; calls `sub_5BA510`/`sub_5BA410` on `a1+124`), including this
  bit re-derivation:
  ```
  *(_DWORD *)(a1 + 80) = *(_DWORD *)(a1 + 80) & 0xFFFFFFEF
                        | (16 * ((*(_DWORD *)(a1 + 80) & 8) != 0));
  ```
  That clears bit `0x10` and re-derives it from bit `0x08`, on the object itself. **There is no entity
  iteration and no per-entity array walk in it**, so even in the best case it is a per-frame *derived
  flag*, not a writer over the entity list.
- `sub_70E7F0` (the other function pointer written next to this block, `*(_QWORD *)(a1+1204) = sub_70E7F0`)
  decompiles to **nothing** (empty body — thin/`__declspec(naked)`-style tail), so it yields no evidence
  either way.

## 4. Decisive question — per-frame or one-shot?

**Settled at the structural level, not at the field level.**

- The names are members of a task-graph family that has an explicit `Prepare…`, an `…EndNode` and a
  `…WorldIsPausedBranch` — the same shape as the AI update jobs in the adjacent string block. A graph
  that carries a "world is paused" branch and an end node is **re-entered on every graph execution**, so
  the flag(s) it produces are recomputed on each pass, not owned by the entity.
- Consequence for a mod: a one-shot write to any field this pass derives is **re-derived on the next
  execution of the graph** (that is what §2.2 shows about the pass; it is why this cannot be a
  "set once and forget" seam).
- What the pass *reads* to decide culling (distance / frustum / a per-entity "force culled" input) is
  **not visible** — the node body is attached at build time inside the builder objects
  (`sub_A10250`/`sub_A0E6D0`/`sub_A0E6C0`), and the only candidate body I could open
  (`sub_5256C0`) contains no entity traversal. So there is **no evidence of an input a mod could set**
  ("force culled") rather than the flag itself.

## 5. Verdict

**NOT USABLE via culling, on today's evidence.** Reasons, in order of weight:

1. No mod-addressable field: the cull flag's offset/width on the entity or on the render/entity-graph
   object was **not found**; there is no writer and no reader, and no symbol names one.
2. The five names are **graph node labels**, resolved by object construction, not by name lookup — the
   only code in the binary that mentions them is the two graph builders `sub_5853B0` / `sub_5863D0`.
   There is nothing to call and nothing to patch by name.
3. The family is a `Prepare → Update → EndNode` pass with a world-paused branch (adjacent to the AI
   update jobs), so its output is per-frame state — a one-shot external write would be overwritten even
   if the field were found.
4. The one candidate node body that decompiled (`sub_5256C0`) does no per-entity work, so it does not
   even demonstrate the "writer over entities" the lead assumed.

This does not prove hiding is impossible. It proves that the one surviving lead cannot be converted to a
field write by static reading alone: the node bodies are attached as function pointers at graph-build
time, so the next step is a **runtime** one (§7), not another static pass.

## 6. UNPROVEN (explicit)

1. The per-entity cull-flag field: offset, width, bitfield-ness, owning object. **Unknown.**
2. The writer that sets "culled" — no function identified.
3. Whether any renderer path **reads** such a flag to skip a draw.
4. Which function pointer belongs to `Graphic::UpdateEntitiesCullingFlags` —
   `sub_5256C0` is an adjacency guess only (it is written next to the labels in the same object).
5. Thread affinity of the pass (graph worker vs. main) — no evidence.
6. Whether `UpdateCullFlagsWorldIsPausedBranch` short-circuits the whole pass when the world is paused
   (only the label exists).
7. Whether a "force culled" input exists at all.
8. `sub_70E7F0` semantics (decompiles empty).
9. `sub_A10250` / `sub_A0E6D0` / `sub_A0E6C0` — callees were identified by call-target arithmetic and by
   their call pattern, but their bodies were **not** decompiled this session.

## 7. Next step (runtime, single experiment)

With the graph constructed, dump the builder object at `[system+0x354]` (the object the culling labels are
registered into) and the node objects around it; take the function pointers stored at node `+0` / `+4`.
Breakpoint those (read-only) during a frame and capture the object/args. Two outcomes:

- the body walks an entity array and writes a byte → read the offset off the instruction operand
  (`mov [reg+off], al`); then the per-frame overwrite question is answered by construction;
- the body reads a flag and never writes an entity field → the flag is an *input*; that is a candidate
  for a one-shot write and this lead reopens.

Either way the field offset comes from a live instruction operand, not from a static guess — consistent
with the project rule: no offset ships without a decompile/probe pair.
