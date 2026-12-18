# Skeleton attach recipe for a built body — verified statically, 2026-11-10

Status: **STATIC, VERIFIED IN IDA**. Not yet executed in game. Answers HANDOFF-2026-11-10 §5.1 (O4) and
**corrects** `skeleton-attach-model.md` §1.4.

```
BINARY : AC4BFSP.exe  (IDA input md5 2058342866688f780c8b34526a65bc35; image base 0x400000; pin exe sha256 bc11ad79…)
IDB    : ref/ida/AC4BFSP.exe.i64, opened headless (idat 9.3, Hex-Rays 9.3.0.260213) with DBFL_KILL (not modified)
TOOL   : ops/tools/ida_batch.py; jobs = disasm/getter/xrefs/bytes/decompile; xrefs UNPAGED (complete lists)
MP     : AC4BFMP.exe NOT opened in this pass - nothing here is a claim about the engine family
```

## 1. Correction: `addVisual` does NOT create the SkeletonComponent

`skeleton-attach-model.md` §1.4 annotated `sub_522060` as "CREATE the component if absent" and concluded
"`sub_528300` is the engine's own M1-M4". The full disassembly of `sub_522060` (0x522060..0x5220B1, 81 B):

```
00522067  mov     al, [esi+0F0h]        ; generation stamp
00522071  mov     [esi+0E1h], al        ; cache: stamp
00522077  call    sub_423310            ; -> *(0x274787C) = 0x02749420 = SkeletonComponent class-info
0052207F  call    sub_520020            ; lower_bound over entity+0x60 [count entity+0x66] by type range
00522084..0052209A                       ; cache: index byte at +0xE2 (0xFF = none)
```

No allocator, no constructor, no `sub_527CC0`. It **re-derives a cache**. In `addVisual`'s skeleton branch
(`005283A4..005283CD`) a second lookup failing jumps to `loc_5287D3` (return). **`addVisual` on an entity
with no SkeletonComponent is a no-op.** COVERED: every instruction of `sub_522060` and of the branch quoted.
Second xref of `sub_522060`: `0x681BD9` in `AnimNode_Dispatch` (`sub_681980`) - same cache use.

## 2. The four calls (each address + ABI read from the instructions)

| step | call | ABI (from the call site) | what it does (from the body) |
|---|---|---|---|
| M1 create | `sub_A38120(0x02749420, 0)` | `__cdecl`, 2 args | `alloc(desc+0x18 = 0x340 B, align desc+0x58 & 0x7F)` then `(desc+0x30)(obj)` = ctor `0x0044FEA0`. Desc bytes read: `+0x18 = 0x00000340`, `+0x30 = 0x0044FEA0`, `+0x2C/+0x2E = 7FFF/7FFF`. 6,064 callers (the generic class factory) |
| M4 attach | `sub_527CC0(entity, comp)` | **usercall**: `ecx = entity`, `edi = entity`, `esi = comp`, `push comp` (site `00528388: push esi / mov ecx, edi / call`) | grows `entity+0x60` (cap `+0x64 & 0x3FFF`), appends at `+0x66`, re-sorts (`sub_521280`), bumps the generation (`sub_527000`), calls `comp->vtbl[+0x4C](entity, edi, esi)` (OnAttach), and if `entity+0x5C` (world) is set, `comp->vtbl[+0x90](world)`. 16 callers incl. 6 inside `addVisual` |
| M2 model | `sub_45ABB0(comp, &model)` | `__thiscall`, 1 arg (`&model`) | clears `+0x24/+0x2A` list, `InterlockedExchange(comp+0x20, model)` with refcount `+8`, then **if `!(comp+0x335 & 4)` calls `sub_45A830(comp)`** |
| M3 build | `sub_45A830(comp)` (also reached from vtbl slot 21 `0x45AA90` "::Anim::SkeletonComponentInitialize" when mode 0/2) | `__thiscall` | sets `+0x335 \|= 4`; if the model at `+0x20` is valid: `+0x124 = *(comp+8)` (owning entity — **requires M4 first**), `+0x12C = *(entity+0x70)` (float), `+0x128 = sub_457490(comp)` (the bone-name map descriptor, cf. `ac4-bone-name-map.md`), and builds the pose buffers (`sub_43A940..sub_431B70`) |

`model` source options: (a) **the player's skeleton** `playerSkel+0x20` (a refcounted handle; M2 adds a ref)
— simplest, gives the guest Edward's rig; (b) `sub_A0BE50(byte_4DD5FA0, 0, visual)` for a visual resource of
class-info `0x027BAF78` (the `sub_515D10` branch predicate; name not in `class-info-map.tsv`).

## 3. Order and the one hazard

`M1 -> M4 -> M2 (=> M3)`. M2 before M4 builds with `+8 == 0`: `sub_45A830` writes `+0x124 = *(comp+8)` and
dereferences it (`*(float*)(v6+112)`) - a null owner faults. This settles the sequencing question left
UNPROVEN in `skeleton-attach-model.md` §1.3.

## 4. Not settled by static work (needs the live run, O5)

1. Whether the per-frame tick (`sub_453740`, slot 44) runs automatically once attached with `entity+0x5C` set
   (M4 calls `vtbl[+0x90](world)` - expected to register it; **UNPROVEN**).
2. Whether the render path picks the new rig up without re-adding the visual.
3. Live oracle (HANDOFF-PROTOCOL §4): `entdiff.py snap` of the ghost twice, 1 s apart, `diff` must show
   changing words inside the SkeletonComponent block (pose buffers); the player's skeleton is the positive control.

## 5. NAMES

Conclusions rest on instructions and xrefs, not names. Names used only as labels: `AnimNode_Dispatch`,
`SkeletonComponent` (class map), the string `"::Anim::SkeletonComponentInitialize"` inside `0x45AA90`.
