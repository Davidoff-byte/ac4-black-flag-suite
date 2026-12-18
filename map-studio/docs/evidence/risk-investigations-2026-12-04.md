# Risk investigations — 2026-12-04

Two zero-code investigations requested before phase 0, because both could remove large pieces of
planned work:

- **A — is there an override path, so we never have to repack a forge?**
- **B — is navmesh authored data, or generated from collision?**

This file records the **static** half (IDA, `AC4BFSP.exe.i64`), which was run first per rule 7.
The web/prior-art and symbol-name halves are appended below when they land.

Target: `AC4BFSP.exe`, imagebase `0x400000`, IDA session opened headless on `D:\AC4-RE\ida\AC4BFSP.exe.i64`
(110,374 strings cached, Hex-Rays ready).

---

## A — the forge loading path

### A1. The engine *enumerates* `*.forge` on disk

**Finding (`VERIFIED-BINARY`).** The string `*.forge` at `0x1E423EC` has exactly **one**
cross-reference, a data xref at `0x455819` inside `sub_4557B0` (`0x4557B0`–`0x4558BB`, size `0x30B`).
At `0x45581E` that function calls:

```
sub_6F2C30("*.forge", v37);        // 0x45581E — enumerate into list v37
```

`sub_6F2C30` (`0x6F2C30`) is a genuine **Win32 directory enumeration**, not a lookup:

- base directory taken from the object member at `this+0x28` (`*((const char**)v4 + 10)`),
- `sub_A00000` → `FindFirstFileA` (thunk at `0xA00000`, call site `0xA00076`),
- loop: `sub_426CF0` fetches the next entry, full path built by `sub_A2A8D0("%s%s", …)`,
- **`GetFileAttributesA(path) & 0x10` skips directories** (`FILE_ATTRIBUTE_DIRECTORY`),
- `sub_9ED160` → `FindNextFileA` (call site `0x9ED174`),
- terminates with `FindClose`.

Each accepted (non-directory) hit is appended to a caller-owned list: a 18-byte record is allocated
by `sub_4061F0(18, 1, …)` with initial fields `1, 0, 2`, and `sub_407A00` writes the string.

`sub_457BA0` (`0x457BA0`) is the only caller of `sub_4557B0` (at `0x457BDB`). It iterates a list at
`this+332` (pointer) / `this+338` (`u16` count) and calls `sub_4557B0` per entry, then ends with a
**virtual dispatch** at `0x457C5E`:

```
(**(int (__thiscall***)dword_2AC40F0 + 20))( ... , v6, v7);
```

which is registration/mount-shaped — the enumerated names are handed to a virtual call, not merely
counted.

### A2. Forge names are *also* constructed

Two more string sites show names being built rather than only globbed:

| Address | String | Used by |
|---|---|---|
| `0x25A5FD0` | `Data%s.%sforge` | `sub_A11950` (`0xA11950`) — truncates the input at `"("`, then builds the name via `sub_A2A8D0` |
| `0x25A5170` | `ASSASSIN2.FORGE` | `sub_A02AD0` (`0xA02AD0`) — forwards the literal name through a virtual call (`(*(this+12))(this, name, a2)`) |

`ASSASSIN2.FORGE` is a legacy name carried from an earlier title in the same engine family; it is a
name-based load path, not a modern mechanism.

**How many enumeration sites are there?** `FindFirstFileA` is called from 5 functions:
`sub_828B20`, `sub_828EF0`, `sub_82A020`, `sub_A00000` (the wrapper used above), `sub_BB30E0`.
`FindNextFileA` additionally appears in `sub_829EF0` (loop only). So there are several independent
directory walks in the binary; only one is proven to consume `*.forge`.

### A3. There is no forge-level override mechanism

**Finding (`VERIFIED-BINARY`, with `METHOD`/`COVERED`/`NAMES`).**
`METHOD`: regex search of the 110,374-string cache for `override|Override|OVER`, then reading all
matches. `COVERED`: every string in `AC4BFSP.exe` matching that pattern (40 returned, list read).
`NAMES`: `override`, `Override`, `OVER`.
**Result:** all 40 hits are unrelated engine class names — camera and modifier overrides
(`CameraOverride`, `CameraParameterOverride`, `CameraTargetModifierOverride`, `PolarControlsModifierOverride`,
`RollModifierOverride`, `ITargetDampingOverride`, `MainTargetDampingModifierOverride`,
`FreeRoamingCollisionModifierOverride`, `FreeRoamingModifierOverride`), FX/texture/screenshot
overlays (`FXMaterialOverlay*`, `TextureOverlaySettings`, `ScreenshotOverlaySettings`),
`CinematicSceneClipOverrideEntitySettings`, `EntityBuilderTemplateOverride`, `SpaceReferenceOverrideClip`,
and `g_SelectionOverlay*` debug globals. **No archive-, forge- or priority-override symbol exists.**

`Priority` was checked separately: `METHOD` regex `[Pp]riority`. `COVERED` all strings.
`NAMES`: `priority`. **Result:** 8 hits, none archive-related (`SubtitlePriorityEntry`,
`messagepriority`, `EventTypePriority`, `FortTowerPriorityStruct`, `SetPriorityClass`,
`SetThreadPriority`, `SetThreadPriorityBoost`).

### A4. DLC is the only patch-like layer

| Address | String |
|---|---|
| `0x1E54BA8` | `..\..\dlc_%d\%s` |
| `0x1E54BC0` | `_dlc_` |
| `0x1E459F0` | `dlc_*` |
| `0x1E3E3C8` | `_dlc_cn_patch` |
| `0x1E48084` | `DLC%08X` |
| `0x1E423F4` | `dlc_10` |
| `0x1E54BA8` region | `..\..\dlc_%d\` — DLC content lives *two levels up*, outside the main data directory |

Paired with DLC add-on classes throughout the binary — `DataLayerManagerDLCAddon`,
`BuildTableDLCAddon`, `GameBootstrapDLCAddon`, `LoadOnDemandManagerDLCAddon`,
`AnimSetLayerDLCAddon`, `DLCWorldComponent`, `DLCUniverseComponent`, `DataLayerGroupDLCInfo` — this
is a real content-extension mechanism, and it is **DLC-shaped, not mod-shaped**: driven by package
numbers, not by arbitrary files.

Note that `sub_4557B0` opens with `if (!strstr(v3, "dlc_10") || (flag & 0x200) == 0) …` — the
`*.forge` scan sits behind a `dlc_10` test and a flag read from `dword_2ABE4D4+560`. **So the scan
may be DLC-scoped.** This is the main open question in A1.

### A5 — Verdict on A

| Statement | Status |
|---|---|
| The engine performs a Win32 directory enumeration of `*.forge` on a live code path, feeding the names to a registration-style virtual call | `VERIFIED-BINARY` |
| Forge names are also constructed as `Data%s.%sforge`; an `ASSASSIN2.FORGE` legacy path exists | `VERIFIED-BINARY` |
| There is no archive/forge override or priority mechanism | `VERIFIED-BINARY` |
| **A new `.forge` placed in the scanned directory would be loaded by the game** | `HYPOTHESIS` — unproven |
| The `*.forge` scan is the mechanism that populates the *playable* forge set (rather than a DLC-specific walk) | `HYPOTHESIS` — unproven |

**The important nuance.** If the engine loads *every* `*.forge` it finds, then **adding new content
may require no override at all** — a mod forge that *adds* new resources (new cells, entities,
objects) can coexist with retail forges, and no resource is shadowed. Override priority only matters
when *replacing* something retail already defines. That distinction decides how much of the repack
work is on the critical path.

**What would settle it (cheap, contained):**

1. Static: identify the base path fed to the scan (the object's `+0x28`) and determine whether
   `sub_457BA0`'s list is the world-content package list or a DLC list. Read
   `sub_459CF0` (the only caller of `sub_457BA0`, at `0x459D1C`) and follow `dword_2AC40F0`.
2. Empirical: copy an existing retail forge to a **new name** in the game data directory, launch,
   and observe whether it is enumerated/registered. This is a live test, so it is a last resort —
   but it is contained, reversible, and would settle the question outright.

---

## B — navmesh: authored or generated?

### B1. The exe contains a full navmesh *data* class family

**Finding (`VERIFIED-BINARY`).** Regex search of the string cache for
`NavMesh|Navmesh|navmesh|NAVMESH` returns **24 hits**, all in the class-name region around
`0x1E4xxxx`, plus one runtime error string:

| Address | Name |
|---|---|
| `0x1E6FED4` | `NavMesh` |
| `0x1E5B5F8` | `SingleStateNavMeshData` |
| `0x1E5B5E0` | `MultiStateNavMeshData` |
| `0x1E6FEDC` | `NavZoneNavMeshData` |
| `0x1E5B610` | `NavMeshLinkedEntityData` |
| `0x1E6D0C0` | `LadderNavMeshLinkedEntityData` |
| `0x1E40844` | `NavMeshLinkingData` |
| `0x1E40858` | `NavMeshLinkingPoint` |
| `0x1E4086C` | `NavMeshLinkingComponent` |
| `0x1E6D138` | `NavMeshLinkingManager` |
| `0x1E5B628` | `NavMeshManager` |
| `0x1E42924` | `NavMeshManagerTemplate` |
| `0x1E4294C` | `MovingNavMeshComponent` |
| `0x1E4EEDC` | `UnderwaterLayerNavMeshComponent` |
| `0x1E65204` | `NavMeshTriangle` |
| `0x1E5A2BC` | `NavMeshTriangleRef` |
| `0x1E6BD58` | `NavMeshRef` |
| `0x1E6FEF0` | `NavMeshElementRange` |
| `0x1E5B5C8` | `NavMeshDynamicNeighbor` |
| `0x1E4EEFC` | `NavMeshMetaLink` |
| `0x1E6EBFC` | `NavMeshExternalATGRef` |
| `0x1E500AC` | `MultiStateNavMeshDataLayerCombination` |
| `0x1E500D4` | `MultiStateNavMeshCombination` |
| `0x26958E8` | *(debug)* `No NavMesh Triangles in the Zone!` |

Plus, from the navigation-manager search: `GlobalNavigationManager` (`0x1E48E5C`),
`NavigationManager` (`0x1E48E74`), `TtPathfinding Jobs` (`0x25D525C`),
`NavalPathFindingSettings` (`0x26A742C`).

### B2. Class hashes (computed, `zlib.crc32`)

Ready for the phase-0 forge check — list the class hashes present in the world's forges and look
for these:

| Class | CRC-32 | Class | CRC-32 |
|---|---|---|---|
| `NavMesh` | `0x5C7B52BE` | `NavMeshManager` | `0x0B4CE0E0` |
| `SingleStateNavMeshData` | `0xACC4041A` | `NavMeshManagerTemplate` | `0xE12C05A5` |
| `MultiStateNavMeshData` | `0x4EB0A4E0` | `NavMeshLinkingManager` | `0xE71B6847` |
| `NavZoneNavMeshData` | `0x91F1173D` | `NavMeshLinkingData` | `0x682304D4` |
| `NavMeshLinkedEntityData` | `0xA0C63E86` | `NavMeshLinkingComponent` | `0xCBAC4D76` |
| `LadderNavMeshLinkedEntityData` | `0x39BB3026` | `NavMeshLinkingPoint` | `0xE26505FC` |
| `NavMeshTriangle` | `0xCDD1EC12` | `MovingNavMeshComponent` | `0xC91C5F38` |
| `NavMeshTriangleRef` | `0x309F5132` | `UnderwaterLayerNavMeshComponent` | `0x7A09F580` |
| `NavMeshRef` | `0xACB83C67` | `NavigationManager` | `0x09B9C3F3` |
| `NavMeshElementRange` | `0x73AEDD45` | `GlobalNavigationManager` | `0xEB1C5938` |
| `NavMeshDynamicNeighbor` | `0x82769D9C` | `NavMeshMetaLink` | `0x663F702D` |
| `NavMeshExternalATGRef` | `0xB5702186` | `MultiStateNavMeshCombination` | `0xADE51EC0` |
| `MultiStateNavMeshDataLayerCombination` | `0x74E813A3` | | |

**Self-validation of the hash method:** `zlib.crc32("NavigationManager")` = **`0x09B9C3F3`**, which is
exactly the value documented independently in `AC4TWEAKER.md` §8 (`09B9C3F3 NavigationManager`). Two
sources agree, so the CRC-32 method and this name list are both corroborated.

### B3. The name strings have no static cross-references

`xrefs_to` returns **0** for `NavMesh` (`0x1E6FED4`), `MultiStateNavMeshData` (`0x1E5B5E0`),
`SingleStateNavMeshData` (`0x1E5B5F8`), `NavZoneNavMeshData` (`0x1E6FEDC`) and `NavMeshManager`
(`0x1E5B628`).

This is **not** evidence that the classes are unused. It is consistent with the class-descriptor
tables being populated at runtime — the co-op project documents class-info being reached through
`vtable+0x14` with the name at `+0x0C`. So the absence of static xrefs tells us nothing either way
about whether navmesh data is stored in a forge, and must not be read as a negative.

### B4 — Verdict on B

| Statement | Status |
|---|---|
| The exe contains a navmesh class family including *data* classes (`SingleStateNavMeshData`, `MultiStateNavMeshData`, `NavZoneNavMeshData`) and reference/triangle structures | `VERIFIED-BINARY` |
| `crc32("NavigationManager")` = `0x09B9C3F3`, matching `AC4TWEAKER.md` | `VERIFIED-BINARY` |
| Those classes are instantiated from **forge** resources (i.e. navmesh is authored) | `HYPOTHESIS`, leaning **yes** |
| Navmesh is generated purely at runtime from collision | `HYPOTHESIS`, leaning **no** |

**Reasoning for the lean.** The naming pattern is authored-data shaped: `SingleStateNavMeshData` /
`MultiStateNavMeshData` / `NavZoneNavMeshData` are *data* classes with states, `NavMeshManagerTemplate`
follows the `*Template` convention used elsewhere for authored tables (compare `EntityBuilder`
templates), and there are explicit link/neighbour structures (`NavMeshLinkingData`,
`NavMeshDynamicNeighbor`, `NavMeshExternalATGRef`) that only make sense if navmesh is a persisted
asset with cross-references. A purely runtime-built navmesh would more likely present as a
builder/generator symbol set. Confidence: **medium** — a name is a lead, not evidence (rule 5).

**What would settle it.** List the class hashes actually present in `DataPC_CaribbeanSea` and the
per-island forges and check for the hashes in B2. That is **phase-0 work** with the forge reader —
it costs nothing extra and closes the question.

**Why it matters.** If navmesh is authored, phase 7 (terrain authoring) must also author navmesh,
or new terrain will be unwalkable — a whole extra subsystem. If it is generated from collision,
new terrain is walkable for free once collision is right. This is the difference between terrain
authoring being one subsystem and being two.

---

## Evidence block

```
METHOD:    IDA Pro 9.3 headless session on D:\AC4-RE\ida\AC4BFSP.exe.i64 (session 6b7feff4);
           string regex search over the 110,374-entry string cache; xrefs_to on string and
           function addresses; Hex-Rays decompilation of sub_4557B0, sub_6F2C30, sub_457BA0,
           sub_A11950, sub_A02AD0; CRC-32 computed with py -3.14 zlib.crc32.
COVERED:   all strings in AC4BFSP.exe matching NavMesh|Navmesh|navmesh|NAVMESH (24),
           override|Override|OVER (40), [Pp]riority (8), [Ff]orge (3), DataPC (0),
           Archive|Mount (16); all xrefs to 0x1E423EC, 0x25A5FD0, 0x25A5170, 0x4557B0,
           0x457BA0, 0x1E6FED4, 0x1E5B5E0, 0x1E5B5F8, 0x1E6FEDC, 0x1E5B628; all call sites of
           FindFirstFileA (5 functions) and FindNextFileA (6 functions).
NAMES:     *.forge, Data%s.%sforge, ASSASSIN2.FORGE, dlc_10, dlc_*, _dlc_, ..\..\dlc_%d\%s,
           _dlc_cn_patch, DLC%08X, NavMesh, SingleStateNavMeshData, MultiStateNavMeshData,
           NavZoneNavMeshData, NavMeshManagerTemplate, NavigationManager, GlobalNavigationManager,
           override, priority, GetFileAttributesA, FindClose.
VERDICT:   A — forge enumeration by directory scan is VERIFIED-BINARY; the override-free route for
           ADDING content is a supported HYPOTHESIS worth one cheap test. B — navmesh is
           authored-data shaped, VERIFIED-BINARY that the classes exist, HYPOTHESIS (medium) that
           they come from forges; settle at phase 0 by listing forge class hashes.
```

---

## C — web / prior-art half

### C1. A patch-forge mechanism exists in the Anvil engine

**Claimed by source.** Forge layering is real: `DataPC_boot.forge` (base) ←
`DataPC_boot_patch_01.forge` ← `DataPC_boot_patch_02.forge`, and *"the head forge (the highest
numbered patch present) is special: the engine treats it as the authority for the cumulative view
of the chain"* (AnvilToolkit-Resources wiki, "Creating a New Patch Forge"). AnvilToolkit **1.3.7+**
can build one: `Game Explorer → right-click → New → Patch Forge`. Even where supported, *"simply
dropping in a new patch forge, even an empty one, crashes the game during boot"* unless
`PrefetchInfoOverrides` is carried forward; five metadata resources must be maintained —
`0x10` GlobalMetaFile, `0x91` PrefetchingFileInfos, `0xFF8` PrefetchInfoOverrides,
`0xFFA` DeletedFilesManifest, `0xC1` PrefetchingManifest.

**Two caveats.** (a) The wiki says it was written and tested for **Assassin's Creed Shadows** and
**Black Flag Resynced (BFR)** and is *"not tested on other Anvil titles"*. (b) This investigation
half repeatedly references **"Black Flag Resynced"**, described as a 2026 remaster with an
"October 28, 2026 game update". **That needs independent confirmation** — if it is real, it is a
different product from our target. Our target is confirmed to be the 2013 original (§D).

**But the caveat about "AC4 doesn't have it" is wrong — see §D.** The retail 2013 install ships
`DataPC_patch.forge`.

### C2. No native loose-file loading; repack is the canonical route

No loose-file priority, mod directory or debug path was found for AC4 or BFR. The documented
AnvilToolkit AC workflow is unpack → drop `.data` into `Extracted` → **Repack**.

### C3. `AssetOverrides-ACUnity` — how it really works

Read from source (`NameTaken3125/AssetOverrides-ACUnity`). It is **not** a `CreateFileW`/`ReadFile`
interception layer. It is **in-memory forge-list manipulation plus internal function hooking**:

- `MakeNewForgeFileEntry(handle, absoluteFilepath)` — *"Inserts a new `ForgeFileEntry*` into the
  `ForgeManager->forges` at position 0 (**topmost priority when looking up datapacks by handle**)."*
- `ApplyCustomForgeOrder()` removes the modded entries and re-inserts them at the front
  (`SmallArrayInsert(fm.forges, forgeEntry, 0)`).
- Hooked via **hardware breakpoints + a VEH handler** at two hardcoded ACU 1.5.0 addresses,
  `0x1426F0CF7` ("DeserializeSingleManagedObject_Full") and `0x14272F794`
  ("WhenGameForgesJustOpened"); the latter triggers reordering under
  `ForgeManager->criticalSection_forgeEntries`.
- It "steals" prefetch info from the original entry into the virtual one
  (`StealPrefetchingInfoIntoVirtualForge`), because the engine consults prefetch graphs.
- Loose (non-`.data`) files are handled by hooking the deserialize path and feeding bytes it reads
  itself with `std::ifstream`.

**Transferability:** the *technique* transfers; the *implementation* does not (hardcoded ACU
`ForgeManager` layout and absolute addresses). An AC4 port needs its own RE of the equivalent forge
manager, plus the engine integrity check disabled.

### C4. The strongest positive for AC4: API-level interception is demonstrably feasible

Two working AC4 projects show that AC4's forge I/O is interceptable:

- **`leonel-mona/ACBlackFlagDS`** ships `dstorage_proxy.cpp` — a `dstorage.dll` proxy using
  **MinHook**, resolving the real `NtReadFile` (`g_RealNtReadFile`) and rewriting open flags on
  paths where `IsForgeFile()` is true (`FILE_RANDOM_ACCESS 0x800` +
  `FILE_NO_INTERMEDIATE_BUFFERING 0x8` → `FILE_SEQUENTIAL_ONLY 0x4`), forwarding everything else.
- **`acbf_hdd_optimizer.cpp`** — a `version.dll` proxy (Ultimate ASI Loader) whose header states it
  *"intercept[s] I/O on `.forge` files … Uses **IAT hooking for CreateThreadpoolIo and ReadFile**"*,
  with a read-ahead cache.

So AC4's forge reads are reachable at `CreateFileW` / `ReadFile` / `CreateThreadpoolIo`, and a
redirect layer for the 2013 original is not speculative — it is already shipping in other mods.
A virtual-filesystem or filter-driver layer for AC4 was **not** found.

Also **not found**: `DataPC_extra_chr.forge` appears in no web source; whether it is a mod slot or
an ordinary forge mods overwrite remains unverified.

---

## D — the install on disk (decisive for several questions)

`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag`

**Target confirmed as the 2013 original.** `AC4BFSP.exe` = **45,056,040 bytes** and
`AC4BFMP.exe` = 30,269,344 bytes — the SP size matches the sha256-pinned build in the co-op
project's `AGENTS.md` exactly. This is **not** the remaster referenced in §C1.

**27 forges**, all in the game root: `DataPC.forge`, `DataPC_CaribbeanSea.forge`, and per-area
forges (`Abstergo`, `Charleston`, `Cozumel`, `Delirium`, `Havana`, `Hideout`, `Intro`, `Kingston`,
`MayanTemple`, `Nassau`, `NorthCarolina`, `Observatory`, `Principe`, `ProvidenciaIsland`,
`TitleScreen`, `WhiteRoom`, `ULC_Black`, `ULC_Mystery`, `ULC_Sacrifice`), plus five that matter here:

| Forge | Size | Why it matters |
|---|---|---|
| **`DataPC_patch.forge`** | 17,170,432 | **a patch forge exists in the 2013 original** — contradicts §C1's "BFR only" |
| `DataPC_extra.forge` | 320,438,272 | an "extra" layer |
| `DataPC_extra_chr.forge` | 1,529,413,632 | the co-op project's usual build target |
| `DataPC_dlc_cn_patch.forge` | 3,178,496 | matches the `_dlc_cn_patch` string found in the exe |
| **`_DataPC_Havana_preP9.forge`** | 768,344,064 | underscore-prefixed versioned variant |
| **`_DataPC_Havana_prev.forge`** | 770,228,384 | underscore-prefixed versioned variant |

**DLC layout**: directories `dlc_1` … `dlc_10`. `dlc_10` holds `DataPC_10_dlc.forge` (706,674,688)
and `DataPC_DLC_CN_CaribbeanSea_10_dlc.forge` / `DataPC_DLC_CN_PortAuPrince_10_dlc.forge`, plus
localisation `.pck` files. This is what the exe's `dlc_%d` / `dlc_*` / `dlc_10` strings address —
so the `*.forge` scan in §A1 sits behind a `dlc_10` test because it is walking **DLC directories**,
which sharpens rather than settles the open question.

**Timestamps are informative.** Every retail forge reads `10/4/2026 6:16:18 PM` (the install).
`_DataPC_Havana_prev.forge` reads **`10/10/2026 5:17:28 PM`** — six days later, so it was **created
locally**, not shipped. `_DataPC_Havana_preP9.forge` carries the install timestamp, which a
`Copy-Item` backup would explain (PowerShell's `Copy-Item` preserves `LastWriteTime`). A check of
the co-op project's own scripts and docs for these filenames is in flight.

**Net effect on investigation A.** The picture is no longer "no override exists". It is: forges are
discovered by directory scan (C25), ordered by an `HDDFileManager` version/branch sorter, rebuilt via
`RebuildForges`, and the retail set includes a `DataPC_patch.forge` **and** underscore-prefixed
versioned variants. That is a **layering system that ships in the original**, and it is now the most
promising route to avoid repacking.

---

## E — symbol-name sweep (AC4-specific sources)

Sources: `ps3_pubnames.txt` (467,566 demangled AC4 symbols), `crc_all.txt` (166,368 AC4 CRC names).
`Hashes.hl` was used only as supporting evidence, per its multi-game caveat (C5'').

### E1. Navmesh — **authored** (H1), confidence ~85%

Class registration and serialization surface, which is what makes a class a loadable resource:

- `scimitar::NavMeshManager::{GetStaticClassDescriptor, GetClassDescriptor, Destruct,
  NavMeshManagerPreSerialization}`, plus `NavMeshManagerPostSerialization`; registry symbols
  `g_NavMeshManagerClassDescriptor`, `g_NavMeshManagerPropertyDescriptors`
- `scimitar::NavMesh::{GetStaticClassDescriptor, ApplyZoneData, ModifyTriangleRanges,
  ModifySingleStateStatus, BuildMopp, InverseTriangleWinding}`; `g_NavMeshPropertyDescriptors`
- `NavMeshElementRange`, `NavZoneNavMeshData`, `NavMeshExternalATGRef`, `NavMeshLinkingData`,
  `NavMeshLinkingManager`, `NavMeshLinkedEntityData`, `NavMeshManagerTemplate`,
  `NavMeshDynamicNeighbor`, `MultiStateNavMeshCombination`,
  `MultiStateNavMeshDataLayerCombination` — **all with `GetStaticClassDescriptor`**
- `SingleStateNavMeshData` and `MultiStateNavMeshData`, both `GetStaticClassDescriptor`

Streamed per-cell rather than derived on the fly:

- `NavInfoManager::{CheckForData, ShutdownManager, GetStaticManagerIndexAtPosition,
  GetStaticManagerAtPosition, GetNavMeshesInBV, GetNavMeshTrianglesInBV,
  IsSomeNavMeshLoadedNearPosition, GetDefaultNavMeshType, ValidateNavMeshType}`
- `RegisterNavMeshManager` / `UnregisterNavMeshManager`; `NavMeshManager::{RegisterData,
  UnregisterData, NeedDataBlockActivation}`
- Typed navmesh switching: `PathEngine::SetNavMeshType`, `Get/SetNavMeshTypesToDisplay`, and
  `MultiStateNavMeshDataLayerCombination` per DataLayer — world-state variants are **precomputed**
- Pathfinding core exists as expected: `SearchHeuristicAStar`, `PathFindingList::OpenNode`,
  `GetBestOpenNode`, `PathEngine::PathFindingIteration`, `AreTrianglesAdjacent*`

Why H2 (runtime generation) is only partly true:

- `NavMeshGenerationComponent`, `NavMeshGenerationDebugTask`, `NavMeshHelperEngine::IsNavMeshGenerating`
  exist — so generation code exists (editor bake, moving-entity navmesh, e.g. `MovingNavMeshComponent`).
- But **no runtime-from-collision builder**: `navbuild` = **0 hits in all three sources**, and
  `nav_mesh`, `nav_graph`, `NavQuery`, `NavAgent` are **0 everywhere**. No `NavMeshBuilder`,
  `NavmeshGenerator`, `NavMeshCompiler`, `Recast`, `Detour`, `rcPolyMesh`, `BakeNavMesh`.

**Consequence:** new terrain does **not** get walkability for free. Phase 7 needs either an authoring
path emitting the `NavMeshManager`/`NavMesh` object graph with correct property descriptors, or a way
to invoke `NavMeshGenerationComponent` and re-run `BuildMopp`. This is a **second subsystem**, and the
roadmap's phase 7 must budget for it.

**What would settle the residual 15%:** (a) find callers of `NavMeshGenerationComponent::OnAddToWorld`
/ `UpdateInternal` — if they fire from geometry at level load, H2 rises; (b) dump
`g_NavMeshManagerPropertyDescriptors` from the PS3 ELF to see whether it names an on-disk resource;
(c) check `HDDFileManager::FindFile` patterns for navmesh-bearing filenames.

### E2. Forge discovery and loading — AC4's actual names

There is **no virtual filesystem or archive-manager abstraction** in AC4:

| Term | ps3_pubnames | crc_all |
|---|---|---|
| `datapc` | **0** | **0** |
| `vfs` | **0** | **0** |
| `filesystem` | **0** | **0** |
| `loadarchive` | **0** | **0** |
| `archive` | **0** | — |

All 519 `mount` hits are gameplay (`MountLadder`, `MountBoatEvent`, `DismountVehicle`) — not archive
mounting.

The real forge access path:

- **`scimitar::DataAccess::OpenPendingForgeFile`** — the forge open path
- **`scimitar::DataAccess::ReopenCachedForgeFiles`** — cached re-open
- **`RebuildForges`**
- **`scimitar::ContentLoadingThread::LoadPackagesFromForge`** — async package load out of a forge
- **`scimitar::World::GetWorldForgeName`** ← the **world's** forge name; ties directly to the
  per-area forge naming (`DataPC_CaribbeanSea.forge`, `DataPC_Havana.forge`, …)
- **`scimitar::HDDFileManager::*`** — the data-source layer that resolves root/branch/version/cache:
  `GetGameDataPath`, `GetDataPath`, `SetLeadSkuDataPath`, `GetLeadSkuGameDataPath`, `GetGameBranch`,
  `GetDataVersion`/`SetDataVersion`, **`VersionSorter`/`BranchVersion`**, `SetCachePath`/`GetCachePath`/
  `SetCacheLocation`, `OpenDir`/`CloseDir`/`FindDir`/`FindFile`/`FileExist`/`GetFileSizeFilename`,
  `DumpDir`, `UpdateDataList`, `SetGameLocation`
- Override-adjacent: **`SetSavingInAlternateForge`**, `SetSavedObjectsExceptFromAlternateForgeSet`,
  `SetFilesToNeedAMount`, `ReopenUnmountedFile`

**This corroborates §A1/C25 independently and from AC4-specific symbols.** The "priority list" is
expressed as: (a) `DataAccess`'s pending-file queue plus a rebuilt forge list, (b)
`HDDFileManager`'s `VersionSorter`/`BranchVersion` ordering with lead-SKU and cache path layering,
and (c) the alternate-forge / mount-on-demand helpers. `HDDFileManager::OpenDir`/`FindDir`/`FindFile`
is the layer the `*.forge` glob in §A1 belongs to.

### E3. Corrected evidence block for this round

```
METHOD:    ps3_pubnames.txt (467,566 demangled AC4 symbols), crc_all.txt (166,368 AC4 CRC names),
           Hashes.hl parsed as the uncompressed record list; GitHub/web source reading for the
           tooling half; direct on-disk inventory of the retail install.
COVERED:   hit counts for navmesh(914/199), navigation(9706/3065), navbuild(0/0), nav_mesh(0/0),
           nav_graph(0/0), navquery(0/0), navagent(0/0), astar(206/74), pathfind(315/125),
           forge(17/14), datapc(0/0), vfs(0/0), filesystem(0/0), archive(0/—), mount(519/—);
           every class carrying GetStaticClassDescriptor in the navmesh family; all 27 `.forge`
           files in the retail install with size and mtime; dlc_1..dlc_10 contents.
NAMES:     NavMeshManager, NavMesh, NavMeshElementRange, NavZoneNavMeshData, SingleStateNavMeshData,
           MultiStateNavMeshData, NavMeshLinkingData, NavMeshManagerTemplate, NavMesh::BuildMopp,
           NavInfoManager::CheckForData, NavMeshGenerationComponent, DataAccess::OpenPendingForgeFile,
           DataAccess::ReopenCachedForgeFiles, RebuildForges, LoadPackagesFromForge,
           World::GetWorldForgeName, HDDFileManager::VersionSorter, SetSavingInAlternateForge,
           DataPC_patch.forge, _DataPC_Havana_preP9.forge, _DataPC_Havana_prev.forge.
VERDICT:   (1) Hashes.hl was mis-documented by us — DISPROVEN, it is an uncompressed 820,037-record
           list and is multi-game, so it is not an AC4 oracle (C5', C5''). (2) Navmesh is authored
           serialized data, ~85% — new terrain must be given a navmesh authoring path (C31).
           (3) Forge discovery is directory-scan based with version/branch sorting and a patch
           forge layer that ships in the 2013 original (C32-C34). (4) Avoiding repack is plausible
           via the native patch-forge layer OR API interception, both now evidenced (C34, C36).
```

---

## F — `AC4-FORGE.md` read in full, and the Havana variant test

`D:\AC4-RE\ac4tweaker\related\AC4-FORGE.md` (330 lines) was read end to end. It is more detailed than
the summary passed around earlier, and two things in it change the plan.

### F1. The prior art has **already run phase 0's core oracles** — and they passed

This is the most consequential finding of the round. The document reports these verifications as
already done against retail bytes:

| Oracle | Reported result | Cite |
|---|---|---|
| The two containers end **exactly** at `size_on_disk` | verified on **all 264** DataPC datafiles | `:107` |
| Body `file_id` == header-table `file_id` | **29234 / 29234** | `:157` |
| Body `class_hash` == record `class_hash` | **29234 / 29234** | `:158` |
| LZO1X + Adler-32 block round-trip | `lzo1x.py` round-trips **every block** in DataPC, extra, extra_chr, **patch** and CaribbeanSea "with exact sizes" | `:125-126` |
| Class hash == `crc32(name)` | **all 391** naval class IDs re-verify | `:173` |
| Name dictionary resolves type hashes | 276,086 names → `tools/out/class_names.txt`; "nearly every type in the scans resolves" | `:175-177` |

Also reported: a full Python scan of the 1.5 GB `extra_chr` takes ~47 s and CaribbeanSea ~108 s
(`:129-130`), so the whole read path is cheap to re-run.

**Consequence:** phase 0 is **no longer a first derivation — it is an independent re-run.** That is
better than it sounds: the project rule says an implementer's claim must be checked by a *different*
agent, and these are someone else's claims about our target files. Re-running them is exactly the
right independent check, and it is now known-passable rather than speculative. It should take
minutes, not a day.

### F2. The class census for the open world — the real scale of the problem

From the per-class table (`:182-221`), **`DataPC_CaribbeanSea`** contains:

| Class | CRC-32 | Count in CaribbeanSea |
|---|---|---|
| `Entity` | `0x0984415E` | **70,948** |
| `Animation` | `0x0FA3067F` | 40,001 |
| `LODSelector` | `0x51DC6B80` | **16,883** |
| `MeshShape` (collision) | `0xB22B3E61` | **14,695** |
| `Material` | `0x85C817C3` | 14,100 |
| `DynamicMesh` | `0xF4BBBB9E` | 10,354 |
| `TextureSet` | `0xD70E6670` | 9,061 |
| `EntityGroup` | `0x3F742D26` | 8,017 |
| `GridCellDataBlock` | `0xAC2BBF68` | **6,531** |
| `Mesh` | `0x415D9568` | 4,634 |
| `ClutterMeshData` | `0xEEED0831` | 1,215 |
| `World` | `0xFBB63E47` | **1** |
| `OceanTopology` / `OceanMesh` | `0xCC8E6FD5` / `0xE57B43C5` | **1 / 1** |

Plus `TerrainChunkMesh` and `StreamableAnimationDataBlock` (1,248) as root types. `DataLayer`
(2,174) lives in `DataPC.forge`.

**Implications.** (a) The open world is **~71,000 entity records** — the document model, the
viewport and every save path must be built for that scale from the start, not retrofitted. (b)
Collision is abundant and directly readable (14,695 `MeshShape`), which is good news for
"walk on the thing I placed". (c) **There is exactly one `World`, one `OceanTopology` and one
`OceanMesh`** — these are singular, so writing them is a high-consequence edit; they deserve their
own validation before any terrain work. (d) `TerrainChunkMesh` has **no count in the table** — its
population in CaribbeanSea is unknown and is a phase-0/2 item.

### F3. The patch forge: what it actually contains, and the honest limit

`AC4-FORGE.md:231-232`: **"patch / dlc_cn_patch: only UI overrides (FireData, UIKit, TextureMap).
Presumably they override the same `file_id`s at load time (UNVERIFIED load order)."**
And `:321`: *"To load an asset, find its root `file_id` in the index (**patch forge first,
assumed**)."*

The per-forge counts back this up exactly — in the `patch` column only three classes are non-zero:
`TextureMap` 236, `TextureMapSpec` 235, `FX` 2 (`:186-187`, `:216`).

**So the override mechanism is `file_id`-keyed, and the load order is a prior-art assumption, not a
verified fact.** Two consequences that must not be glossed:

1. **It has never been demonstrated on world data.** Every resource the patch forge has ever
   overridden is a texture or UI object. Extending it to `Entity`/`GridCellDataBlock`/`TerrainChunkMesh`
   is untested, and "patch first" is explicitly marked *assumed*.
2. It is nonetheless the **strongest lead we have**, because it means the override key is the
   `file_id` we already know how to read — the editor would not need to invent a mechanism, only to
   reuse one.

### F4. Tooling gap — **resolved**: the tools exist, in a project we had not searched

`AC4-FORGE.md` references, as its own working tools and outputs: `tools/lzo1x.py` (to be ported,
`:326`), `forge_probe.py` (`:167`), `tools/out/class_names.txt` (`:177`),
`out/DataPC_extra_chr.forge.index.csv` (`:299`), `<forge>.resources.csv`,
`df_EdwardKenway_Default.txt` (`:245`), and `find_jackdaw_edward.txt` (`:239`).

They are **not** under `D:\AC4-RE` (searched recursively — only `hashes.rs`, `hash_name.rs`, the
`related\*.md` docs, and an unrelated `messenger/req09-locomotion-havok-forge.md` about Havok
physics). A wider search found them in a **separate project we had not looked at at all**:

| Path | Size |
|---|---|
| `C:\Users\Administrator\Documents\BF-RW\tools\forge_probe.py` | 15,171 |
| `C:\Users\Administrator\Documents\BF-RW\tools\lzo1x.py` | 3,949 |
| `C:\Users\Administrator\Documents\BF-RW\crates\bf_assets\examples\forge_ls.rs` | 1,238 |
| `…\Documents\BF-RW-scratch-t020\…` | identical copies |
| `…\Documents\BF-RW-scratch-t023\target\debug\examples\forge_ls.exe` | **249,344 — built** |

So there is a **Rust workspace** (`bf_assets` crate plus a `forge_ls` example) that already implements
a forge reader, alongside the Python reference tools. `BF-RW` is being inventoried separately; it may
be the single most important piece of prior art for this project.

**Correcting our own negative.** The first recon pass searched `D:\AC4-RE` and the co-op worktrees but
**not** `C:\Users\Administrator\Documents`, and therefore implied no forge tooling existed. It does.
The corrected statement:

```
METHOD:    filesystem enumeration for filenames matching forge_probe*, lzo1x*, forge_ls*,
           class_names*, *.index.csv, *.resources.csv, *forge*.py, *lzo*.py.
COVERED:   D:\AC4-RE recursively; every *.py under ac4tweaker; then C:\Users\Administrator\Documents,
           Downloads and Desktop recursively.
NAMES:     forge_probe, lzo1x, forge_ls, class_names, .index.csv, .resources.csv.
RESULT:    absent from D:\AC4-RE and the co-op trees; PRESENT in C:\Users\Administrator\Documents\BF-RW.
```

**Lesson recorded for the project:** prior-art search scope must include the user's own source trees,
not just the game-mod asset directory. This near-miss is the reason `BF-RW` is now a required
reading item in `docs/PRIOR-ART.md`.

### F5. Open items the prior art itself leaves unresolved

Carried forward so we do not mistake them for solved: the semantics of the `0x01` prefix block, the
`PrefetchFileInfo` layout, and the **`Mesh`, `Skeleton` and `TextureMap` body layouts** (`:329-330`).
Those three body layouts are exactly what a viewport needs, so they are phase-1 work, not phase-0.

### F6. The Havana variant test — a repack artifact in the install

Applying the padding invariant from `:38-47`/`AC4-FORGE.md` (every forge is padded to a 32 KiB
multiple) to the four Havana files:

| File | Size | `size mod 32768` | Δ vs retail |
|---|---|---|---|
| `DataPC_Havana.forge` | 768,344,064 | **0** | 0 |
| `DataPC_Havana.forge.pristine` | 768,344,064 | **0** | 0 |
| `_DataPC_Havana_preP9.forge` | 768,344,064 | **0** | 0 |
| `_DataPC_Havana_prev.forge` | 770,228,384 | **16544** | **+1,884,320** |
| *controls:* `DataPC.forge` / `DataPC_patch.forge` / `DataPC_extra.forge` / `DataPC_CaribbeanSea.forge` | — | **0 / 0 / 0 / 0** | — |

**Every retail forge tested — including all four controls and three of the four Havana files — is an
exact 32 KiB multiple. `_DataPC_Havana_prev.forge` is not, and is 1,884,320 bytes larger.**

Combined with `:140` — *"Retail files have no trailing LZMA metadata block. That block,
`MetaData.EndMagic`, is added only by AnvilToolkit repacks"* — this makes
`_DataPC_Havana_prev.forge` a **repack artifact**, not a retail file.

Two further facts: there is a **`DataPC_Havana.forge.pristine`** which **no document anywhere on this
machine mentions** (a pre-repack backup by naming convention), and the search of both co-op worktrees
and `D:\AC4-RE` found **zero** references to `preP9`, `DataPC_patch`, `_DataPC_Havana*`,
`forge backup` or `backup forge` — and **no script anywhere touches a `.forge` path**. So the
backup/repack was done **manually**, and by whom is not recorded.

**Hashes settle what actually happened:**

| File | SHA256 |
|---|---|
| `DataPC_Havana.forge` | `49F5A1C0ED49877238EF508D4B9192E45C2A1352AB72BC291DADCC5D4E4DA725` |
| `DataPC_Havana.forge.pristine` | **identical** |
| `_DataPC_Havana_preP9.forge` | **identical** |
| `_DataPC_Havana_prev.forge` | `A9B0370AA506D403235924E24B63D1BF34159CC1CD8DF07E9E305EFC2127B508` |

**The live Havana is untouched retail** — byte-identical to both backups. The modified artifact
(`_prev`) exists but was **never left in place**. So the sequence was: back up, produce a repack,
then **revert or never deploy**.

Consequences, stated carefully:

- **We have no evidence the repack loaded.** It is *not* a proof-of-concept, and it must not be
  cited as one. Whether `_DataPC_Havana_prev.forge` is a valid forge is **untested**.
- The duplicate files are still a live confound, though: `_DataPC_Havana_preP9.forge` (a byte-identical
  copy of Havana) and `_DataPC_Havana_prev.forge` (a modified Havana) both **end in `.forge` and sit in
  the game directory**. If the `*.forge` scan (`§A1`) feeds the playable set, then two or three copies
  of Havana's world resources are being loaded simultaneously. The owner does not recall running the
  game in this state.
- **Recommendation: quarantine all four stray files** out of the game directory before any testing.
  They are unknown-provenance artifacts whose presence confounds every future measurement, and since
  the live Havana is byte-identical to retail, moving them cannot change the shipped game.
  Provenance is also unresolved: the owner did not create them knowingly, no script in the co-op trees
  or `D:\AC4-RE` touches a `.forge`, and the `_prev`/`.pristine` naming is exactly the convention a
  previous *agent* session would use before a repack attempt. `BF-RW-ops\MODLOG.md` (351 KB) is the
  most likely place the experiment was recorded, and has not been read yet.

---

## G — evidence block for this round

```
METHOD:    full read of D:\AC4-RE\ac4tweaker\related\AC4-FORGE.md (330 lines); filesystem
           enumeration of D:\AC4-RE for the referenced tool names; size/invariant arithmetic on the
           four Havana variants plus four retail control forges; prior-art search of both co-op
           worktrees and D:\AC4-RE for the four forge filenames and for any script touching .forge.
COVERED:   every line of AC4-FORGE.md; every *.py under ac4tweaker; all *.forge in the install (27);
           the four Havana variants with mtime and size; grep for preP9, DataPC_patch,
           _DataPC_Havana, repacka, forge backup, backup forge, DataPC_extra_chr.
NAMES:     forge_probe.py, lzo1x.py, forge_ls, class_names.txt, .index.csv, .resources.csv,
           DataPC_Havana.forge.pristine, _DataPC_Havana_preP9.forge, _DataPC_Havana_prev.forge,
           DataPC_patch.forge, MetaData.EndMagic, file_id.
VERDICT:   (1) Phase 0's oracles are already known-passable — our job is an independent re-run,
           which is exactly what the rules require (C40). (2) CaribbeanSea holds ~71k Entity records;
           World/OceanTopology/OceanMesh are singular (C43). (3) The patch forge is a file_id-keyed
           override layer, but only ever exercised on textures/UI (C41). (4) The prior art's tools
           and CSVs are not on this disk (C42). (5) A non-retail repack artifact
           (_DataPC_Havana_prev.forge) is already sitting in the game directory (C39).
```


