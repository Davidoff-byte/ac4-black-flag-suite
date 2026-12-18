# SQ03 "Edward" data decode — AC4 Black Flag (single-player)

Date: 2026-10-09
Scope: decode the game-data records relating to **Edward** in `edward_pirate_body.bin`
(SQ03M30 `DataBlock_SQ03M30_Edward_the_Pirate_Body`), and find where Edward's character
bundle is referenced in the global bootstrap container (`Game Bootstrap Settings` in `DataPC.forge`).

All work done on copies under `D:\ac4work\work\`. The game install was **not** modified and
the game was **not** run.

---

## 0. Tooling changes (`bf-coop/tools/atkbf/Program.cs`)

Added two commands, built with `dotnet build -c Release` (1 pre-existing warning, 0 errors):

### `resolve64 <hexU64...>` — resolved path for a 64-bit game-file id
Calls ATK's `GameFileList.GetFileReference(ulong)`. Smoke test (verified):

```
atkbf.exe resolve64 0x00000002C0A3FCE0
  0x00000002C0A3FCE0 -> DataPC_extra_chr\CHR_P_EdwardKenway_Default\CHR_P_EdwardKenway_Default.EntityBuilder
```
Also resolves `0x...` back to its decimal string when the id is absent from the list.

### `classname <hexU32...>` — reverse-lookup a Scimitar class hash
Uses `ScimitarClassRegistry.Exists/GetType` plus `uint.GetHashedString()`. Verified:

```
0x0984415E: exists=False type=null name=Entity
0xF29157B2: exists=False type=null name=ObjectPack
0x22ECBE63: exists=True  type=AnvilToolkit.FileTypes.AnvilNext.Tables.BuildTable name=BuildTable
```
So it works for registered classes; for AC4 `Entity`/`ObjectPack` ATK ships **no** registered
class (see §4) — the name still comes from the string table.

## 0b. Scripts added (`bf-coop/tools/`)
- `decode_edward_records.py` — parses the target records, collects every LE-u64 window with the
  high 3 bytes zero (game-file ids are <2^40), batch-resolves them via `atkbf resolve64`, and
  reports hits with offsets/context.
- `extract_records_raw.py` — writes target records as `.raw` (header+payload) for `atkbf dump`.
- `dump_edward_raw.py` — hex/string dump of the target records.
- `extract_bootstrap.py` — pulls `Game Bootstrap Settings` out of the forge → `bootstrap.bin`.
- `scan_bootstrap.py` — scans the bootstrap container for Edward's bundle ids (u64 + u32 low half)
  and resolves adjacent ids.
- Artifacts (in `D:\ac4work\work\`): `edward_decode.txt`, `edward_raw_dump.txt`,
  `bootstrap.bin`, `bootstrap_scan.txt`, `recs\*.raw`.

---

## 1. Record/container facts

`edward_pirate_body.bin` = SQ03M30 Edward body mission block, **368 records**.
Records are `[u32 type][u32 len][u32 nameLen][name][FileHeader][payload]`; entity-class payloads
start `01 | u64 recordId | u32 classHash`. The pointer tag byte matches ATK's `PointerType`
enum (`Inlined=0, External=1, Link=2, Null=3, InlinedManaged=4, LinkLocal=5`).

Three distinct "Edward" records were requested; note **there are two DominoSpawner records**:

| record | type | class | payload |
|---|---|---|---|
| `EdwardBlackFlag` | 0xF29157B2 | ObjectPack | 41 B |
| `SQ03_M030_SC010_GEN_CIN_EdwardBlackFlag_01A` | 0x0984415E | Entity | 747 B |
| `SQ03_M30_HornigoldOnJackdaw_DominoSpawner` @0x4ECF | 0x0984415E | Entity | **1309 B** (the one the dispatch meant) |
| `SQ03_M30_HornigoldOnJackdaw_DominoSpawner` @0x379D4 | 0xE802B9DA | DominoScriptDefinition | 74203 B |

---

## 2. Decoded records

### 2a. `EdwardBlackFlag` (ObjectPack, 41 B)
Payload: `01 | u64 0x08E3CEE35B | u32 0xF29157B2 | u32 count=2 | [u16=1,u64] × 2 | u32 0`

| offset | ref | resolves to |
|---|---|---|
| 0x01 | 0x08E3CEE35B | `DataBlock_SQ03M30_Edward_the_Pirate_Body\EdwardBlackFlag.ObjectPack` (self) |
| 0x13 | **0x08E3CEE35E** | `...\GEN_CIN_EdwardBlackFlag_01B_cloth.Entity` |
| 0x1D | **0x07A95A2E29** | `...\GEN_CIN_EdwardBlackFlag_01A_Rope.Entity` |

→ The ObjectPack groups the two cinematic Edward entities (cloth + rope).

### 2b. `SQ03_M030_SC010_GEN_CIN_EdwardBlackFlag_01A` (Entity, 747 B)
Head: `01 | u64 0x07DF20DCF3 | u32 0x0984415E(Entity)`.

References that resolve in the file list (offset → id → path):

| offset | ref | resolves to |
|---|---|---|
| 0x00001 | 0x07DF20DCF3 | `...\SQ03_M030_SC010_GEN_CIN_EdwardBlackFlag_01A.Entity` (self) |
| 0x00063 | 0x07A95A2E2A | `...\GEN_CIN_EdwardBlackFlag_01A_rope_LOD0.Mesh` |
| 0x00079 | 0x07A95A2E2A | `...\GEN_CIN_EdwardBlackFlag_01A_rope_LOD0.Mesh` |
| 0x000C8 | 0x757B75D88 | `DataPC\Game Bootstrap Settings\GEN_PropsDivers_2S.Material` |
| 0x000D2 | 0x757B75D88 | `DataPC\Game Bootstrap Settings\GEN_PropsDivers_2S.Material` |
| 0x00210 | 0x671C30F0B | `DataPC\Game Bootstrap Settings\SQ03M30_Edward_the_Pirate_Body.DataLayer` |
| 0x00237 | 0x07DF20DCF3 | self |
| 0x0028B | 0x07DF20DCF3 | self |

There is a repeated element motif `[u16 tag][u64 ref][u32 x]`. E.g. at 0x4E a `u32 count = 3`,
then at 0x52: `tag=4 (InlinedManaged), ref=0x07DF20DCF4, x=0xEC658D29`. The sub-ids
`0x07DF20DCF4..DCF9` and `0x090E563F26` are **not** in the global file list — they are internal
sub-objects of this data block, not cross-file references. `0xEC658D29` matches neither a
registered class nor CRC32 of the obvious type names.

### 2c. `SQ03_M30_HornigoldOnJackdaw_DominoSpawner` @0x4ECF (Entity, 1309 B)
Head: `01 | u64 0x84B22453F | u32 0x0984415E(Entity)`.

| offset | ref | resolves to |
|---|---|---|
| 0x00001 | 0x84B22453F | `...\SQ03_M30_HornigoldOnJackdaw_DominoSpawner.Entity` (self) |
| 0x00072 | 0x84B8AA956 | `...\SQ03_M30_HornigoldOnJackdaw_DominoSpawner.DominoScriptDefinition` |
| 0x0022C | 0x38379A1F7 | `DataPC_extra_chr\CHR_U_Benjamin_Ornigold\CHR_U_Benjamin_Ornigold.EntityBuilder` |
| 0x00235 | 0x38379A1F7 | same (Hornigold EntityBuilder) |
| 0x0034E | 0x84EFDC6BC | `DataBlock_SQ02M60_Spanish_Wreck_Body\ACGA_NAV_Mission_Crew_ReactsOnlyToCollision_ReactionPack.ReactionPack` |
| 0x0046B | 0x671C30F0B | `DataPC\Game Bootstrap Settings\SQ03M30_Edward_the_Pirate_Body.DataLayer` |
| 0x00484 | 0x84B224558 | `DataPC\Game Bootstrap Settings\SQ03M30_HornigoldOnBoat.DataLayer` |
| 0x004AB / 0x004C7 | 0x84B22453F | self |

→ This spawner instance drives **Hornigold's** EntityBuilder and hooks the Edward body DataLayer;
it is not Edward's own actor.

### 2d. `SQ03_M30_HornigoldOnJackdaw_DominoSpawner` @0x379D4 (DominoScriptDefinition, 74203 B)
Head: `01 | u64 0x84B8AA956 | u32 0xE802B9DA(DominoScriptDefinition)`.
The body is a script program. Repeating resolved references include:

- self `0x84B8AA956` (many times, with varying trailing counters)
- `0x669E09E2F` → `DataPC\AssassinsCreed_BlackFlag\SQ03M30_Edward_the_Pirate.Mission` (many)
- `0x7E5895A2F` → `...\SQ03_M030_SC040_ClearWantedLevel.Entity`
- `0xC2295C2EE` → `...\SQ03_M30_Trigger_FSUSpyglass.Entity`
- `0x8060F4A16` → `DataBlock_SQ06M30_Defend_Blackbeard_Body\SQ06_M30_NAV_FRG_BFleet_Rank02_QAR_001.Entity`
- `0xC376912AC` → `...\SQ03_M30_SpottedBrig_AssassinAbilitySet.AssassinAbilitySet`
- `0xA647F47A9..BF` → a run of `ACGA-MAIN-SQ03-M030-...-{BENJAMIN HORNIGOLD|EDWARD KENWAY|ADEWALE}-N_Pack.CustomActionPack`
  covering SC020 (How to Attract the Military), SC030 (Brig Sighted) and SC045 (Post battle)
- `0xB78B89832` → `...\ACGA_CWL_NAV_MissionCrew_CasualLoops_Pack.CustomActionPack`
- `0x891430AAC` → `DataBlock_SQ03M20_HornigoldOnJackdaw_AttachableDataLayer\SQ03_M20_Refpos_HornigoldPosition.Entity`
- `0xB632F4D25` → `DataPC_CaribbeanSea\ACGA_CWL_MissionCrew_AnimSet\ACGA_CWL_MissionCrew_AnimSet.ActionBlock`
- `0xC0F5BB1F9/1FC/200` → `ACGA_VO_SQ03_M30_SC020/SC030/SC045.ActionBlock`
- `0x8099A` → `DataPC\Game Fix\Human_ActionKit.ActionKit`

Full offsets/hex in `D:\ac4work\work\edward_decode.txt`.

---

## 3. Bootstrap container scan

`Game Bootstrap Settings` extracted from the `DataPC.forge` copy (entry idx 51, offset 0x39F799,
size 45,580,977 B) → `D:\ac4work\work\bootstrap.bin`.
Container parses to **13,458 records** (~72.9 MB of payload), first record is
`Game Bootstrap Settings` (type 0xE5A83560).

Searched all 13,458 records for the 8 requested ids as LE u64 (and as u32 low halves):

| target id | path | bootstrap hits |
|---|---|---|
| 0x2C0A3FCE0 | `CHR_P_EdwardKenway_Default.EntityBuilder` | **7** |
| 0x38379871A | `CHR_P_EdwardKenway_Default_VisualMaster.BuildTable` | 0 |
| 0x1917A360 | `CHR_P_BaseEntity_Male.Entity` | 0 |
| 0x13F4FA9B1 | `Player_Faction.BuildTable` | 0 |
| 0x11D04E70B | `CAS_Connor.CharacterActionSet` | 0 |
| 0x805C130D7 | `DataAI_ReactionHandler-PLY-Edward.BuildTable` | 0 |
| 0x617CAB64F | `CHR_P_EdwardKenway_Default_Body.BuildTable` | 0 |
| 0x64AA806FE | `CHR_P_EdwardKenway_Default_Head.BuildTable` | 0 |

**Every hit is in one record: `PlayerProgressionManager_ACGA` (record @0x2CFA46 in the container).**
The 7 offsets (all the EntityBuilder id, stored as u64):

| offset in record | surrounding context (resolved) |
|---|---|
| 0x00050 | `ACGA_Outfit_Default.InventoryItemSettings` (−9) · **Edward EntityBuilder** (0) · `ACGA_Outfit_Walpole.InventoryItemSettings` (+22) |
| 0x0AA29 | **Edward EntityBuilder** alone (followed by `0x0E3CE19BB5`…) |
| 0x0AF78 | **Edward EntityBuilder** alone |
| 0x0B2A7 | **Edward EntityBuilder** alone |
| 0x15826 | **Edward EntityBuilder** alone |
| 0x183EA | `DataPC_TitleScreen\TitleScreen\TitleScreen.World` (−9) · **Edward EntityBuilder** (0) |
| 0x19310 | **Edward EntityBuilder** alone |

Surrounding hex and the adjacent ids are in `D:\ac4work\work\bootstrap_scan.txt`.

### Conclusion
The only global-bootstrap system that references Edward-as-a-character is
**`PlayerProgressionManager_ACGA`**, and the only Edward bundle id it names is
`CHR_P_EdwardKenway_Default.EntityBuilder` (0x2C0A3FCE0). The most telling occurrence is the
first: it sits in an outfit cluster, between `ACGA_Outfit_Default` and `ACGA_Outfit_Walpole`
`InventoryItemSettings`, i.e. the progression/outfit manager maps the default Edward character
bundle to the starting outfit. None of the other Edward bundle pieces (VisualMaster, Body/Head
BuildTables, Player_Faction, CAS_Connor, DataAI_ReactionHandler-PLY-Edward, BaseEntity_Male)
are referenced from bootstrap — those are pulled in transitively through the EntityBuilder.

---

## 4. Caveats / observations

- The dispatch's DominoSpawner size (1309 B "Entity") matches the record at 0x4ECF; there is a
  second, larger (74203 B) `DominoScriptDefinition` record of the same name in the same block.
- ATK ships **no registered class** for AC4 `Entity` (0x0984415E) or `ObjectPack` (0xF29157B2),
  so `atkbf dump` returns `registryType=null` / "not XML-supported" for these records — the
  decode above is from the raw bytes + `GetFileReference` resolution, not ATK XML.
- `classname` reverse-lookup only returns a type for classes present in
  `ScimitarClassRegistry` (e.g. `BuildTable`); AC4 `Entity` is absent though its name resolves
  from the string table.
- The bootstrap scan timeboxed comfortably: extraction + full 13,458-record scan completed in
  well under the 10-minute budget.
