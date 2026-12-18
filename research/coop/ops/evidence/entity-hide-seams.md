# Entity hide seams — can one ship be made to stop drawing? (F1, 2026-11-08)

Build: `AC4BFSP.exe` (Steam, `D:\SteamLibrary\...`), IDB `AC4BFSP.exe.i64`.
Method: IDA `find_regex` string sweeps + `xrefs_to` + `get_bytes` on the registration sites, run this session.
**Result in one line: no usable hide seam was found. F1 stands as mitigation-only.** One concrete lead
(`Graphic::UpdateEntitiesCullingFlags`) was located but **not** resolved to an implementation — see the
UNPROVEN list. Nothing here is inferred: every claim below is tied to a string/byte I actually read.

Already ruled out by prior work and **not** re-checked here: `entity+0x54C` "Naval Invisible"
(`naval-invisible-flag.md` — zero renderer readers, save/restore only), `0x14AD0D0` (UI/cursor event),
`0x1693E10` (UI visibility pair), `0x4FBAE0` (world-transform compose).

---

## 1. String sweeps run this session

`tools.ida.find_regex`, case-insensitive, over the whole string cache (110,371 strings):

| pattern | n | outcome |
|---|---|---|
| `(?i)addtoscene\|removefromscene\|attach.*scene\|detach.*scene` | **0** | no scene-attach API by that name |
| `(?i)scenenode\|SceneNode` | **0** | — |
| `(?i)setenabled` | **0** | the obvious enable seam does not exist as a string |
| `(?i)GcScene` | **0** | — |
| `(?i)unregister.*entit\|register.*entit` | **0** | — |
| `(?i)dither` | **0** | no dither alpha path |
| `(?i)streamout\|streamOut\|streamedOut` | **0** | no stream-out by that name |
| `(?i)invisible` | 2 | `"Naval Invisible:"` `@0x26BC8EC`, `"Invisible :"` `@0x26BC9EC` — both the debug menu, already ruled out |
| `(?i)cullflag\|cullingflag\|nocull\|cullingdist\|visibledist\|drawdist` | 5 | see §2 — **the only live lead** |
| `(?i)lod` | 40+ | class/type names only: `LODSelectorInstance` `@0x1E7E960`, `LODSelector` `@0x1E7E974`, `LODDescriptor` `@0x1E7E980`, `BulkMeshLodInfo` `@0x1E7F7C4`, `BulkMeshLod` `@0x1E7F7D4`, plus shader globals `g_LODBlendFactor` |
| `(?i)opacity` | 40 | `MistOpacity` (per-world-cell fog), `WaterOpacity`, `g_TintOpacity`, `g_AssassinFilterTintOpacity` — **no entity-shaped one** |

So: the whole "visibility API" family that a mod would normally reach for (`SetEnabled`, `AddToScene`,
`RemoveFromScene`, scene-node attach/detach, stream-out, dither) **does not exist as a named seam** in
this binary. That does not prove entities cannot be hidden — the engine can do it internally with an
offset write and no string at all — but it does mean there is no script/XML-facing toggle to call.

## 2. Direction 1 — streaming / visibility list

### 2.1 What exists (verified)

A single family of five strings, all in the class/type-name region `0x1E5xxxx`:

| VA | string |
|---|---|
| `0x1E514FC` | `UpdateEntitiesCullingFlags` |
| `0x1E51518` | `Graphic::UpdateEntitiesCullingFlags` |
| `0x1E5153C` | `PrepareUpdateEntitiesCullingFlags` |
| `0x1E51C7C` | `UpdateCullFlagsEndNode` |
| `0x1E51C94` | `UpdateCullFlagsWorldIsPausedBranch` |

The naming shape (`…EndNode`, `…WorldIsPausedBranch`) is the graph-node vocabulary already seen elsewhere
in this binary, i.e. these read as **nodes of an entity culling-flag update**, with a prepare step, a
paused-world branch and an end node. If that reading is right, the engine *does* carry a per-entity
culling flag and *does* have a code path that writes it — which is exactly the seam F1 needs.

### 2.2 Where they are referenced (verified, raw bytes)

`xrefs_to` — every reference is **data**, i.e. the string address is loaded as an immediate, and IDA
attributes none of them to a function (`"fn": null`):

- `0x1E51518` → `0x58572E`, `0x585800`
- `0x1E5153C` → `0x585716`
- `0x1E514FC` → `0x5857F4`
- `0x1E51C7C` → `0x586C4F`
- `0x1E51C94` → `0x586C38`

`get_bytes` at `0x5856F0`…`0x585740` shows ordinary x86 (`0xF3 0x0F 0x7E` = `movq`, `0x66 0x0F 0xD6` =
`movq` store) with the registration pattern repeated:

```
0x585716: 68 3C 15 E5 01        push 1E5153Ch        ; "PrepareUpdateEntitiesCullingFlags"
0x58571C: 8D 8E 54 03 00 00     lea  ecx, [esi+354h]
0x585722: E8 92 8F 48 00        call +488F92h

0x58572E: 68 18 15 E5 01        push 1E51518h        ; "Graphic::UpdateEntitiesCullingFlags"
0x585734: 8D 8E 54 03 00 00     lea  ecx, [esi+354h]
0x58573A: E8 ...                call

0x5857F4: 68 FC 14 E5 01        push 1E514FCh        ; "UpdateEntitiesCullingFlags"
0x5857FA: 8B CE                mov  ecx, esi
0x5857FC: E8 50 AA 48 00        call +48AA50h

0x585800: 68 18 15 E5 01        push 1E51518h        ; "Graphic::UpdateEntitiesCullingFlags" again
0x585806: 8B CE                mov  ecx, esi
0x585808: E8 C4 8E 48 00        call +488EC4h
```

So the strings are pushed into a builder object (`[esi+0x354]` for two of them, `esi` for the other two)
inside one large constructor. **This proves the names are registered by engine code; it does not identify
what they register to.**

### 2.3 Why this is NOT yet a usable seam

- I could not decompile the enclosing function. `analyze_function @0x58572E` → `"No function at 0x58572e"`;
  `decompile @0x58572E` → `"Decompilation failed"`. The IDA session then dropped (`"Session not found"`)
  when I tried `disasm` at the same address, and was re-opened as a new session — the follow-up sweep
  never completed.
- Therefore: the culling-flag **field offset**, the **node implementation**, the **thread** it runs on,
  and whether the **renderer reads the flag** are all unknown.
- Safety call from the mod: **do not call.** These are graph nodes, not a stable API; the natural entry is
  the entity field they write, and that field is unidentified.

**Status: open lead, unproven, not callable.** This is the only direction that could produce a real hide.

## 3. Direction 2 — LOD / alpha

Verified negatives: no `dither` string, no entity-shaped `opacity`/`alpha` at all (the 40 `opacity` hits are
`MistOpacity`, `WaterOpacity`, `g_TintOpacity`, `g_AssassinFilterTintOpacity` — world fog / water / screen
filters).

Verified positives, all **class/type names**, not fields:

- `LODSelectorInstance` `@0x1E7E960`, `LODSelector` `@0x1E7E974`, `LODDescriptor` `@0x1E7E980`
- `BulkMeshLodInfo` `@0x1E7F7C4`, `BulkMeshLod` `@0x1E7F7D4`
- `UseLowShaderLOD` `@0x1E3E62C`, `ClothLOD*` / `SoftBodyLOD*`, and the per-view shader globals
  `g_LODBlendFactor` / `g_LODScale`-family repeats across the whole graphics-settings block.

Two consequences, stated as what they are:

1. `LODSelector*` implies an **instance-level** LOD selector — a component object, not a float on the ship
   entity. Reaching it means walking the component array (`+0x60` / count `+0x66`) to a class whose CRC is
   not in the live dump below.
2. The live component census of an at-sea ship (`ship-components-live.md`, 23 ids) contains **no
   render/LOD/visibility component** — no `RenderComponent`, no `LODSelector`, no `SceneComponent`. The
   ship's visual therefore hangs off the entity (or its sub-entities, `+0x146`), not off a component a mod
   can address by class id. That removes the cleanest "set alpha to 0" route.

**Status: no per-entity alpha/LOD control found; not usable.**

## 4. Direction 3 — scale / transform trick

The minimal write would be to zero the entity's transform scale or push its translation far below the sea
in the world-transform compose. Honest statement of the evidence: **the transform offset is not verified in
this session** — `0x4FBAE0` (compose) was excluded from scope by the dispatch, and I did not measure the
entity's matrix offset. So there is no quotable minimal write to give.

Side effects, for the record (these are mechanical consequences of using transform as a hide, not measured
game behaviour): the same transform drives physics/collision and the AI/naval target position, so a
scaled-to-zero or submerged source ship would stop colliding, may fall through the world or trigger
navmesh/physics pathologies, and — because position is replicated — peers would either see the wrong place
or the engine would fight the mod every tick by re-composing the transform. It is a hack, and in a co-op
build it is a **desync** hack.

**Status: possible in principle, unverified offset, side-effect-heavy. Not recommended.**

## 5. Direction 4 — population / despawn

Removing the ship from the naval list via swap-and-pop stops its AI, drops its health/hostility state and
changes indices other systems hold. It also makes the peer-visible world differ from the host's. Destructive;
**reject**. The one thing worth keeping: if a *supported* despawn entry point exists (rather than a list
splice), it would be a true hide — but no such string surfaced in §1, and this session did not find one.

## 6. Direction 5 — pick a source that is already not visible

Not hiding, and must be described as such. The duplicate appears where the peer is; the source stays where
it was. The double is visible only when the player can see both — i.e. the approximation holds when the
source ship is outside the camera frustum or occluded (behind an island, over the horizon, in fog).

Mitigation quality: **good for distant/off-screen traffic, zero for the "duplicate the player's own ship"
case** (both copies are in frame by construction). This is the status quo, and the reason F1 does not kill
the proxy route.

---

## 7. Ranking

| # | option | (a) truly hides? | (b) risk | verdict |
|---|---|---|---|---|
| 1 | **Source selection** (§6) | no | none | current mitigation; keep |
| 2 | **`Graphic::UpdateEntitiesCullingFlags` flag, written directly** (§2) | **if** the renderer reads it — unproven | high (unknown field, unknown thread, unknown re-enable) | only real lead; needs one more RE pass |
| 3 | Scale / transform (§4) | visually yes, if renderer uses the transform | high — physics, collision, navmesh, replication desync | hack; not recommended |
| 4 | LOD / alpha (§3) | no seam located | — | no evidence |
| 5 | Population removal (§5) | yes | destroys AI/health/index integrity, desync | reject |

## 8. Verdict

**No usable hide exists today.** No supported, quotable call was found that makes one entity stop drawing:
the candidate names are absent (`SetEnabled`, `AddToScene`, `RemoveFromScene`, scene-node attach/detach,
stream-out, dither) and the live component census has no render component to address.

**F1 therefore stands as mitigation-only** (§6), which is enough for the proxy route as already documented.

It is *not* proven that hiding is impossible. The one unexhausted seam is the entity culling-flag family in
§2; it was located and its registration site is quoted, but its implementation was not reached before the
IDA session dropped.

## 9. UNPROVEN

1. What `Graphic::UpdateEntitiesCullingFlags` / `PrepareUpdateEntitiesCullingFlags` /
   `UpdateCullFlagsEndNode` / `UpdateCullFlagsWorldIsPausedBranch` actually register into, and what
   function runs.
2. The per-entity **culling-flag field offset** they write, its width, and whether it is a bitfield.
3. Whether the render traversal **reads** that flag to skip the entity, or whether it only feeds a
   distance/frustum heuristic (the name says "culling", not "hidden").
4. Whether the engine **re-derives** the flag every frame (if yes, an external write is overwritten and the
   seam is dead even if it exists).
5. Thread affinity of the culling update (render/graphics task vs. main) — needed before any write.
6. The entity **transform/matrix offset** required for §4.
7. Whether `LODSelector` exists as a component on ships at all — it is absent from the 23-id live census,
   but that census is one build / one moment.
8. Whether a *supported* despawn entry point exists (none found by string).

## 10. Next step (single cheap experiment)

At sea, with one ship targeted: breakpoint (read-only) on the four `0x5857xx`/`0x586Cxx` registration
call targets to recover the node vtables, then find the `+offset` the node's update reads/writes on the
entity. If that byte is then set to the "culled" value in a probe and the ship vanishes while remaining
hittable, §2 upgrades to a real seam; if the ship keeps drawing, F1 is permanent and §6 is the answer.
