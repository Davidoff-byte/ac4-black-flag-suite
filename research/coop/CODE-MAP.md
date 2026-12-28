# AC4BFSP.exe — systematic code map (class registry view)

Built from the class registry (`logs/ai/vt_class_map.txt`, 3,246 vtables → 2,380 named classes) plus the
prior RE. This is the class/subsystem layer; the function→subsystem mapping follows via the vtables.

## Subsystems (class counts from the name registry)

| Subsystem | # classes | Role |
|---|---|---|
| Action/Anim | 180 | the "Action*" runtime ops (statechart actions, AI actions, weather/conflict/mission actions) |
| UI/HUD | 138 | menus, HUD widgets, minigame UI |
| Mission/Domino | 89 | Domino scripting (conditions/operators), Mission* conditions |
| Gameplay/FSM | 89 | GameplayCoordinator* + Statechart* (the state machine) |
| AI/Navigation | 55 | AIActor, AIActivity, CSrv*Navigation, CLNav* |
| Animation/Skeleton | 52 | AnimTrack*, Animal* (animals), streamable anim data |
| Naval | 47 | NavalManager, NavalShip, Naval* combat/boarding/convoy |
| Graphics/Render | 29 | GraphicObject, Visual*, Shader*, Material* |
| World | 26 | WorldAmbiance/Fog/Portal/DataLayer/Upgrade |
| Ship | 25 | ShipAI, ShipPhysicComponent, ShipCannonBank, ShipHealthData, ShipProjectile |
| Audio | 24 | Sound*, AudioEvent |
| Crowd | 17 | CrowdActor, CrowdLife*, FakeCrowd*, CrowdEntitySelector |
| Entity | 15 | Entity, EntityGroup, EntitySpawnedActor, EntitySpecification |
| Behavior/AI | 15 | CSrv*BehaviorInteraction, MapIconBehavior* |
| FX/Particles | 14 | Particle*, FxOperator |
| Human | 14 | Human*Data (hang/swim/ship-role data) |
| Physics/Collision | 9 | RigidBody, RigidBodyComponent, PhysicComponent, PhysicWorkspace |
| Character | 9 | CharacterController, CharacterBehavior, CharacterTask |
| Net/MP | 8 | Online* (vestigial MP in SP) |
| Forge/Streaming | 5 | StreamableObject, StreamableAnimationData |
| Other | 1519 | generic/unclassified (Accomplishment*, AC2*, MapIcon*, target trackers, ...) |

## Key classes for the modding question (spawn/sync/NPC/ship)

- **Spawn**: `Entity`, `EntityGroup`, `EntityBuilder` (vt 0x1E57790), `EntityGroupBuilder` (0x1E577E0),
  `EntitySpawnedActor`, `DominoSpawningSpecification`, `SpawnCharacterParams`/`SpawnNPCParams`
  (embed `ProgressionCharacterSelector` 0x9F1F876B), `CrowdEntitySelector`.
- **Render/visual**: `GraphicObject`, `Visual`, `Visual*Component`, `Entity::addVisual` (0x528300).
- **Ship**: `Ship` (vt 0x1E4A128), `ShipAI`, `ShipPhysicComponent`, `ShipHealthData` (HP @ sub-object),
  `NavalManager` (classID AC23FDEE), `AbstractShipPhysicDriver`.
- **Character/anim**: `CharacterController`, `CharacterBehavior`, `ActionComponent`, `BoneHandle`,
  `SkeletonComponent` (vt 0x1E41E58), `Human*Data`, `CrowdActor`.
- **AI**: `AIEntityHelper`, `Human`, `AIActor`, `CharacterBehavior`, `BhvAssassin`/`BhvGenericNPC`.

## Function count
- Binary `.text` = 27,494,912 bytes; **135,109 function starts** (linear sweep of `.text`; a different metric from the decompiled corpus and from the IDB function table).
- Only **43** reference the spawn/render primitives (see AMBIENT-NPC-SYNC-PLAN.md §6.4).

## Function distribution (1 MB buckets over .text)
Evenly spread — no clean address clustering (the linker interleaves subsystems), so the class/vtable
registry (above) is the reliable subsystem view, not the address ranges:

```
0x0040xxxx 5753   0x0050 5850   0x0060 6076   0x0070 5742   0x0080 3987
0x0090 5279      0x00A0 4488   0x00B0 3573   0x00C0 3801   0x00D0 4229
0x00E0 3931      0x00F0 5276   0x0100 5881   0x0110 5337   0x0120 5155
0x0130 6593      0x0140 5719   0x0150 5181   0x0160 4962   0x0170 5857
0x0180 5330      0x0190 5912   0x01A0 4449   0x01B0 5600   0x01C0 6471
0x01D0 3985      0x01E0 692
```

## Honest scope note
This is the **class/subsystem layer** (2,380 named classes → 22 subsystems) + the function histogram.
It is **not** a per-function understanding of all 135,109 function starts — that would be a much larger effort.
The functions I understand *deeply* remain the ~50 on the spawn/ship/sync path; the rest are classified
only at the class/vtable level and by the one pattern-sweep (§6.4).

## The decompiled-function index (how to query any function)

A full decompiled corpus + `gamedb` index already exists (built by prior RE). Use it instead of re-running
Ghidra:

- **Corpus:** `C:\Users\Administrator\bf4_re\sp_src\` — 271 `.c` files (176.9 MB), all **134,020 decompiled functions** (corpus count; the IDB function table holds 128,612 — audit claim C-01).
- **Index:** `bf4_re\sp_src\.gamedb\index.sqlite` (37.8 MB) — `functions`, `symbols`, `strings`, `edges`
  (call graph), `files`.

Query from `bf-coop\tools\` (Python 3 via `py`):

```powershell
py gamedb.py func 00503600       # full decompile of a function (by name or address)
py gamedb.py callers 00528300    # who calls it (edges src->dst)
py gamedb.py callees 00503600    # what it calls
py gamedb.py str NavalManager    # functions referencing a string
```

- `func <q>` prints the decompiled C (resolves name/address → file + line range → extracts it).
- `callers`/`callees` use the `edges` table (src_id/dst_id = `functions.id`).
- `str` joins `strings` onto the enclosing function by (file_id, line range).
- The `strings` table is `.text` string refs only (12,845) — class *names* live in `.rdata` and are in
  `logs/ai/vt_class_map.txt` instead.

If a stored decompile looks wrong/noisy, re-decompile that one function fresh via Ghidra headless:

> **Tooling note (2026-10):** IDA Pro 9.3 via the `ida` MCP server is now the preferred tool for new
> analysis (see the project `AGENTS.md`); a one-off re-decompile via `decompile`/`disasm` on a reopened
> IDA session is usually faster. The Ghidra recipe below still applies to the existing pre-analysed projects.
```powershell
# add the address to a Decomp*.java, then:
cd C:\Users\Administrator\ghidra\ghidra_12.1.4_PUBLIC\support
.\analyzeHeadless.bat C:\Users\Administrator\ghidra-bf4sp BF4SP -process AC4BFSP.exe -noanalysis `
  -scriptPath C:\Users\Administrator\ghidra_scripts -postScript <ScriptName>.java
```

