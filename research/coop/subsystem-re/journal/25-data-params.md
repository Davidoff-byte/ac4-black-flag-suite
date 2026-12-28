# 25 -- Data/Params/Settings/Info/Descriptor (derived)

> Owner agent: `.opencode/agents/ac4bf-data-params.md`
> Derived from the `@ac4bf-other` triage cluster "Data/Params/Settings/Info/Descriptor" -- source `data/other.census.tsv`
> 142 classes -- full list: `../data/data-params.classes.txt`
> **STATUS: in progress 2026-10-27**

## What this subsystem actually does
> Fill in LAST from the claims.
>
> **Wave-2 interim (16/142 classes read):** every class read so far is a **reflection record class** — a
> static record (name/parent/id == crc32(name)/instance size/factory) plus a vtable that is a fixed
> template (dtor, base init, read-from-stream, clone, descriptor getter, no-op stubs) rather than a
> hand-written interface. They are **settings/data payloads**: post-processing parameter blocks
> (`AAFilterSettings`, `AssassinFilterSettings` — both `PostEffect`-derived), an array-of-0x70-byte-entries
> package (`AODataPackage`), region-cell type markers (`AmbienceRegionCellData`, and its 0x1E0-byte
> payload subclass `AssassinAmbienceRegionCellData`), an abstract rule base
> (`AbstractWorldUpgradeRuleSettings`) and an AI reaction node (`AvoidVehicleParams`, which tags itself
> with `crc32("CLAvoidVehicle")`). Nothing here is ticked directly; they are created through the record
> factory / the clone slot and consumed by their owning systems.
>
> **Wave 2 adds three genuinely different sub-shapes** on top of that template:
> 1. **AI reaction-params nodes** (`BerserkParams`) — 19-slot tables whose slot 16 is a bare
>    `mov eax,<crc32>; ret` naming the entity class the params apply to (`crc32("CLBerserk")`), the same
>    trick as `AvoidVehicleParams`. Two witnesses now, both overriding a `0x00F17A13` placeholder left by
>    `PushExclusiveReactionParams`.
> 2. **Save-game chunk classes** (`BuildingSaveData`, `BuildingsSaveData`) — root-parented, 8-slot tables
>    whose slot 1 *writes the save archive* and hard-codes its own class name + id
>    (`FUN_00a51370("BuildingSaveData",0,0x67d9ee97,this)`), slot 2 the loader, slot 3 the clone. This is
>    the strongest offline anchor in the bucket so far: the id in code equals the record id.
> 3. **Large settings components** (`BlobSettings`, 25 slots / 0xB0 bytes / 36 dwords; `BoardgameSharedData`,
>    14 slots / 0x3C; `BuyableBuildingUpgradeRuleParams`, 19 slots / 0x60) — real payloads with deep-clone
>    and deserialize slots, plus families whose five "pure virtual" slots are actually overridden.
>
> **Wave 3 interim (24/142):** the family keeps resolving into a small set of reusable **slot templates**
> whose length is the parent's length, not a hardcoded number — 8 slots (`COMData`, `CinematicLightSpawnInfo`,
> `ClueAnalysisSettings`, the save chunks), 11 slots (`PostEffect` and every post-effect child), 13 slots
> (`LeaderboardDisplayData`), 14 slots (`ClothSettings`, `BoardgameSharedData`), 17 slots (`RegionCellData`
> family), 19 slots (the `AbstractUpgradeRuleParams` rule nodes), 25 slots (`BlobSettings`). Two structural
> laws were confirmed and one is new:
> * **length is provable from a sibling ctor**, which is cheaper and safer than the zero-terminator probe:
>   `FUN_01C1D680` installs the base table and then `+0x34`, settling 13 slots; the next class's `slot 0`
>   installing the next head settles the rest (DATA_PARAMS-076, -089, -095, -100).
> * **the terminated-by-zero case is real but not the norm** — `CaravanUpgradeRuleParams` has an explicit
>   null at index 19 (DATA_PARAMS-072) while `ChallengeLeaderboardDisplayData`, `ClothSettings` and
>   `ClueAnalysisSettings` are followed immediately by other tables or by float/string constants.
> * **new: the save/serializer block header is machine-checkable.** Across the whole corpus there are 91
>   `FUN_00a51360/70(name, 0, id, this)` call sites and 90 of them state `id == crc32(name)`
>   (DATA_PARAMS-092, script `data/data-params.saveblocks.py`). That is the whole SP save layout, and there
>   is no central section table: each object's own slot 1 emits its header (DATA_PARAMS-094).
> Also new: `CityRegionCellData` shows the E3 caveat in the wild (its slot 0 installs the *parent* table),
> and `ClothSettings` shows that a 14-slot table can be the first of ~14 sibling tables packed with no
> nulls, which is why `vt.py` lists a dozen boundary candidates for it.
>
> **Wave 4 interim (32/142):** this wave adds two **cross-cutting structural results** and three new
> per-class facts.
> * **The registration path is named in code.** `FUN_0090CCA0` (part_00055.c:6336-6730) is a 333-entry
>   descriptor table whose every entry goes through `FUN_00A3F4C0` (plus a 27-entry table through
>   `FUN_00A3F420`), and it is called from `FUN_00467B40`, whose profiler scope string is literally
>   `::System::ObjectModel::RegisterClasses` (part_00005.c:4517). Six of this wave's eight descriptors are
>   entries of that list; the other two (`CreditsData`, `DebugSettings`) are in the big `FUN_01A66EA0`
>   table of E1. That answers seed question 2 for the whole bucket: these classes are registered by the
>   object-model startup pass, they are not ticked by an owner system (DATA_PARAMS-136).
> * **Every slot-5 getter resolves to the class record.** Eight for eight: the global each getter returns
>   points at exactly the record in `data-params.records.tsv` (DATA_PARAMS-135). So the getter slot is a
>   reliable class-identity witness that costs one `dword` read, and it can be used to name otherwise
>   anonymous tables.
> * **`vt.py` boundary candidates must be cross-checked in packed `.rdata`.** At `DecalInstanceData`
>   (0x01E80910) an interior slot read like a head and gave 26 slots; the real length is 29, ending before
>   an ASCII tag `GraphicsResourcesInit` with the next class at 0x01E809A0 (DATA_PARAMS-127, -137). Rule
>   used here: prefer "the highest index that is real code AND is reachable from the class's own slots"
>   over "distance to the next 4-aligned head".
> * **Composition inside the family is real.** `ClutterSettings` is embedded by value at `+0x30` of
>   `ClutterComponent` (0x02593C00), vtable pointer and all (DATA_PARAMS-109); `DebugSettings` allocates a
>   different class (vtable 0x026FA84C, size 0x14) from its own slot 33 (DATA_PARAMS-123), which is what
>   first made its 25-slot length provable.
> * New lengths: 10 (`ClutterSettings`), 11 (`ColorBalanceSettings`, `ColourControlSettings`,
>   `DeconstructionSettings`), 14 (`ClutterMeshData`, `CreditsData`), 25 (`DebugSettings`), 29
>   (`DecalInstanceData`).

### Seed questions
1. What is the shared base of this family and what does its vtable dispatch look like?
2. Who owns/ticks these objects (use `who.py`, not `callers`)?
3. Which of them are reachable from gameplay, and which are data-only descriptors?
4. What state do they hold that a mod or a co-op sync would need?

## Class inventory (142 classes)

| class | vtable | class id | slots dumped | slots read | status |
|---|---|---|--:|--:|---|
| `AAFilterSettings` | `0x01E7D770` | DC99D93F | 11 | 11 | read |
| `AODataPackage` | `0x01E83A54` | 489B9085 | 14 | 14 | read |
| `AbstractWorldUpgradeRuleSettings` | `0x027194F8` | DBC95C7F | 19 | 19 | read |
| `AccomplishmentManagerData` | `0x01E44AF0` | 0286EAC2 | 8 | 8 | read |
| `AmbienceRegionCellData` | `0x01E5AA98` | D9386B33 | 17 | 17 | read |
| `AssassinAmbienceRegionCellData` | `0x02708A70` | F02FBD93 | 17 | 17 | read |
| `AssassinFilterSettings` | `0x01E7FAA0` | 661A55D1 | 11 | 11 | read |
| `AvoidVehicleParams` | `0x026DC3C0` | 3B2DA276 | 19 | 19 | read |
| `BallJointCommonData` | `0x01E648A0` | 460DD209 | 14 | 14 | read |
| `BerserkParams` | `0x0270B1F8` | 91F44CAC | 19 | 19 | read |
| `BlobSettings` | `0x0269E348` | D62B00DA | 25 | 25 | read |
| `BlobStrategyParams` | `0x026D5F38` | 68882CCC | 20 | 20 | read |
| `BoardgameSharedData` | `0x0271A718` | F1ECA762 | 14 | 14 | read |
| `BuildingSaveData` | `0x026B58CC` | 67D9EE97 | 8 | 8 | read |
| `BuildingsSaveData` | `0x026B5FA8` | A28CBBAB | 8 | 8 | read |
| `BuyableBuildingUpgradeRuleParams` | `0x026AC5A0` | A066EAC4 | 19 | 19 | read |
| `COMData` | `0x01E3FF24` | 9A67179A | 8 | 8 | read |
| `CaravanUpgradeRuleParams` | `0x0271A410` | 7B5FE507 | 19 | 19 | read |
| `ChallengeLeaderboardDisplayData` | `0x02728840` | AE7302B7 | 13 | 12 | read |
| `ChromaticAberrationSettings` | `0x02598AE8` | 07390684 | 11 | 11 | read |
| `CinematicLightSpawnInfo` | `0x01E46DCC` | B667FDFB | 8 | 8 | read |
| `CityRegionCellData` | `0x01E56BF0` | 3970BD2D | 17 | 11 | read |
| `ClothSettings` | `0x01E69F78` | 804FE334 | 14 | 9 | read |
| `ClueAnalysisSettings` | `0x02694F80` | 5D36C7E7 | 8 | 8 | read |
| `ClutterMeshData` | `0x01E7700C` | EEED0831 | 14 | 6 | read |
| `ClutterSettings` | `0x02593730` | F49B6117 | 10 | 6 | read |
| `ColorBalanceSettings` | `0x01E7D79C` | A8820575 | 11 | 6 | read |
| `ColourControlSettings` | `0x01E7EFB0` | 583F4578 | 11 | 6 | read |
| `CreditsData` | `0x0268CF98` | 88AEAEB2 | 14 | 6 | read |
| `DebugSettings` | `0x026FA7E8` | 9B7A3615 | 25 | 7 | read |
| `DecalInstanceData` | `0x01E80910` | 59C7CC7F | 29 | 7 | read |
| `DeconstructionSettings` | `0x01E7EFDC` | 084BE53C | 11 | 6 | read |
| `DesynchronizationSettings` | `0x0271354C` | 8005BF23 |  |  | queued |
| `DistortionSettings` | `0x01E81A70` | 7F8BFBCB |  |  | queued |
| `DistrictProgressionData` | `0x026F7834` | 1641098D |  |  | queued |
| `EManualInfoPackage` | `0x01E5F798` | 16217E31 |  |  | queued |
| `EagleSenseFilterSettings` | `0x02597C10` | 0E090080 |  |  | queued |
| `ExplosionSettings` | `0x026A9274` | F0947CD8 |  |  | queued |
| `FightParams` | `0x026B1BF0` | 620344C7 |  |  | queued |
| `FireData` | `0x01E73360` | AF43CA83 |  |  | queued |
| `FireGlobalData` | `0x01E739D0` | 68687467 |  |  | queued |
| `FleetDestinationDescriptor` | `0x026FA274` | 15EC45B2 |  |  | queued |
| `FocusCameraTimingSettings` | `0x027126EC` | 321FF92F |  |  | queued |
| `FollowParams` | `0x026FCCA0` | 0F8FD61B |  |  | queued |
| `GSrvGroupFormationSettings` | `0x026B1F9C` | 850E0585 |  |  | queued |
| `GamePlaySettings` | `0x026956A8` | 91831427 |  |  | queued |
| `GenericRegionCellData` | `0x01E56C60` | 44F7C7A6 |  |  | queued |
| `GetSharkHPData` | `0x0270D41C` | 3972D70F |  |  | queued |
| `GrabMoneyParams` | `0x026ED9F0` | EBEE3146 |  |  | queued |
| `GroupManipulationNPCData` | `0x02724910` | 4E18776E |  |  | queued |
| `GroupManipulationSettings` | `0x02702F40` | 96AE1370 |  |  | queued |
| `HarpoonSettings` | `0x026A2EC0` | 33E1E8B6 |  |  | queued |
| `HarpooningWeatherSettings` | `0x027104FC` | DE9EC0FB |  |  | queued |
| `HuntingAnimalUIInfo` | `0x026B6308` | B09DA21D |  |  | queued |
| `HuntingManagerSaveData` | `0x026AF0F4` | 96D44411 |  |  | queued |
| `HuntingRegionUIInfo` | `0x026846A8` | 290A78F1 |  |  | queued |
| `InteriorSettings` | `0x026EEB0C` | 34ACA576 |  |  | queued |
| `InterlaceSettings` | `0x01E808D0` | 5B1DF2EF |  |  | queued |
| `InventoryItemQuestsData` | `0x026BBCB0` | 0A3D710D |  |  | queued |
| `InvestigateBaitParams` | `0x026CEF20` | D4E983E8 |  |  | queued |
| `InvestigateDeadBodyParams` | `0x02728040` | 79BB92D0 |  |  | queued |
| `InvestigateHurtNPCParams` | `0x026A5BB8` | E80F9451 |  |  | queued |
| `InvestigateParams` | `0x02724F68` | 7BF85A7E |  |  | queued |
| `LeaderboardDisplayData` | `0x0272836C` | 232C6D16 |  |  | queued |
| `LocalizationPackage` | `0x01E5F4EC` | 6E3C9C6F |  |  | queued |
| `LowMoraleFleeParams` | `0x026EDA40` | 96B0D491 |  |  | queued |
| `MapElementExtendedData` | `0x026A2430` | 773FE42A |  |  | queued |
| `MapIconFactionExtendedData` | `0x0271BF24` | 48825BE0 |  |  | queued |
| `MapIconFastTravelExtendedData` | `0x026F98E8` | 768EF78D |  |  | queued |
| `MapIconFortExtendedData` | `0x026C34D8` | 0AD7F45C |  |  | queued |
| `MapIconGuardsExtendedData` | `0x02697268` | 683112CE |  |  | queued |
| `MapIconHarbourMasterExtendedData` | `0x026A9158` | 71AD9DFE |  |  | queued |
| `MapIconLocationExtendedData` | `0x0272B954` | 21764254 |  |  | queued |
| `MapIconLocationUnderwaterExtendedData` | `0x02721590` | FA9F295B |  |  | queued |
| `MapIconMajorLocationExtendedData` | `0x0271ED14` | E43408C4 |  |  | queued |
| `MapIconMetaData` | `0x026F6DA0` | E9C346CB |  |  | queued |
| `MapIconSettingsExtendedData` | `0x026D6284` | 58560AE6 |  |  | queued |
| `MapIconSupershipExtendedData` | `0x0269E980` | 930F8BB4 |  |  | queued |
| `MapIconWorldGateExtendedData` | `0x026F6DEC` | 21CCF388 |  |  | queued |
| `MapWorldInfo` | `0x02698248` | 8F7EBC62 |  |  | queued |
| `MeshInstanceData` | `0x02596100` | 536E963B |  |  | queued |
| `MessagingDatabaseData` | `0x026C8EE0` | 88D664F4 |  |  | queued |
| `MotionBlurSettings` | `0x02597C3C` | BBAFC1DB |  |  | queued |
| `NPCProcessBoardingFightChangeStateData` | `0x026EE388` | 7584610E |  |  | queued |
| `NPCProcessChangeStateData` | `0x026ED438` | 522F9BA4 |  |  | queued |
| `ObjectActorGroundData` | `0x026F89F0` | 40A2D8E7 |  |  | queued |
| `OutOfBoundsSettings` | `0x027284B0` | 71CD9E46 |  |  | queued |
| `PickableObjectData` | `0x0272C468` | 35B562B3 |  |  | queued |
| `PitchYawActivationData` | `0x026D9084` | 9C2FF25C |  |  | queued |
| `PlayerCrewSailingData` | `0x026E3BE8` | 408892E3 |  |  | queued |
| `PlayerSettings` | `0x027136A8` | C4EBA473 |  |  | queued |
| `PresentDayHackingData` | `0x02692574` | 3C588FD3 |  |  | queued |
| `PresentEmailsSaveData` | `0x026B5D7C` | DF5700B3 |  |  | queued |
| `PushConcurrentReactionParams` | `0x026A7DD0` | 6EC67D59 |  |  | queued |
| `PushCustomExclusiveReactionParams` | `0x026FE7D0` | DA9BE933 |  |  | queued |
| `PushExclusiveReactionParams` | `0x0270B0F8` | 4F4D2620 |  |  | queued |
| `PushStateChartParams` | `0x0268E288` | 951B2BBA |  |  | queued |
| `PushTargetParams` | `0x02712068` | 0ED21979 |  |  | queued |
| `RawExternalPackageFile` | `0x01E68E40` | 13F4039D |  |  | queued |
| `ReactionData` | `0x026953BC` | 14CC8B17 |  |  | queued |
| `ReactionParams` | `0x026CB760` | 9A43F230 |  |  | queued |
| `RebuildableBuildingUpgradeRuleParams` | `0x02695550` | D78835F7 |  |  | queued |
| `RegionCellData` | `0x01E56BA8` | B6F1472B |  |  | queued |
| `RegionCellUserData` | `0x01E56C34` | 8F18A95C |  |  | queued |
| `RegisteredAnimateSettings` | `0x0271A2D8` | 1C2BBDDF |  |  | queued |
| `SSAOSettings` | `0x025921B0` | D82E4804 |  |  | queued |
| `SSLRSettings` | `0x02595B38` | 705F6692 |  |  | queued |
| `ScatterParams` | `0x0268E238` | FD1398BD |  |  | queued |
| `ScoldParams` | `0x026EF2C0` | F2CC8CAB |  |  | queued |
| `ScreenshotOverlaySettings` | `0x01E83800` | 06D21465 |  |  | queued |
| `SelfOverlaySettings` | `0x02593F84` | BE81DF9F |  |  | queued |
| `ShadeConstantWeatherInfo` | `0x01E82BF8` | DCB359CA |  |  | queued |
| `ShootReactionParams` | `0x0270B148` | 129A44E6 |  |  | queued |
| `ShopUpgradeRuleParams` | `0x0269AD20` | DC57FA84 |  |  | queued |
| `SoloBoardingParams` | `0x02707680` | 22F08CAE |  |  | queued |
| `SpawnAbstractAcquisitionParams` | `0x01E6F638` | B906E397 |  |  | queued |
| `SpawnCharacterParams` | `0x026FD4F0` | FB7FF6A5 |  |  | queued |
| `SpawnGroupParams` | `0x01E40EA8` | A32DB4FF |  |  | queued |
| `SpawnNPCParams` | `0x026FD610` | 94D05600 |  |  | queued |
| `SpawnObjectParams` | `0x026976F0` | 6AEB1AE5 |  |  | queued |
| `SpawnPlayerParams` | `0x026FD580` | 51BA3541 |  |  | queued |
| `SpawnPositionStaticParams` | `0x01E5F428` | 3DC5EFD6 |  |  | queued |
| `SpawnShipParams` | `0x0270A538` | 8CB9375D |  |  | queued |
| `SpawnVehicleParams` | `0x026DE710` | ECCA89EF |  |  | queued |
| `SpawnedPlayerInfo` | `0x026AD1FC` | 28ACE77D |  |  | queued |
| `SpawningSpecParams` | `0x01E60F58` | B8AAA369 |  |  | queued |
| `SubMeshInstanceData` | `0x01E82FC4` | 128A77EC |  |  | queued |
| `SuperShipOneEscalationSettings` | `0x026C7F24` | DDBB95DB |  |  | queued |
| `SurrenderParams` | `0x026FE820` | 015C9D8A |  |  | queued |
| `SwivelGunSettings` | `0x0268B8D4` | E83BFA1B |  |  | queued |
| `TemporalBlurSettings` | `0x01E81478` | 1C8CBC36 |  |  | queued |
| `TextureOverlaySettings` | `0x01E7D7C8` | 720F4B4E |  |  | queued |
| `UiTutorialPageInfo` | `0x026E0B40` | E7CE1AE5 |  |  | queued |
| `UnderwaterSettings` | `0x026E6114` | 18C7229D |  |  | queued |
| `VRMissionGroupInfo` | `0x026CEDC0` | 9969AA46 |  |  | queued |
| `VRMissionInfo` | `0x0271CE18` | 26F5446C |  |  | queued |
| `VRMissionMissionInfo` | `0x02728700` | 5409E91B |  |  | queued |
| `VideoData` | `0x01E3FEBC` | 38C20200 |  |  | queued |
| `VolumetricFogSettings` | `0x02597910` | D1BA1FBA |  |  | queued |
| `WakeUpSleepingNPCParams` | `0x026D4FD8` | 0A317EA9 |  |  | queued |
| `WatchFightParams` | `0x027053F8` | 45FE805C |  |  | queued |
| `WaterDistortionSettings` | `0x01E7FACC` | 7F083B6F |  |  | queued |

## Findings -- claim table
Every row needs an anchor.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| DATA_PARAMS-138 | E13 sweep for this wave is negative: ClutterMeshData slot 1 and CreditsData slot 1 are FUN_009F0AB0 the ManagedObject write hook so both serialize inside the single ManagedObject save block already listed in data-params.saveblocks.py rather than emitting their own block name and no function read in this wave contains a FUN_00A51360 or FUN_00A51370 call or returns a bare crc32 constant | part_00064.c:16320 + part_00048.c:17442 + part_00118.c:22275 | VERIFIED-DECOMP |
| DATA_PARAMS-137 | vt.py boundary detection must be cross-checked on packed .rdata runs: at 0x01E80910 the interior slot 26 (0x01E80978) reads like a table head and gave 26 slots but the real table is 29 slots ending before the ASCII tag GraphicsResourcesInit - the settle came from the code up to index 28 plus ProbeLightArea at 0x01E809A0 | vt.py --class DecalInstanceData + bdis 0x4A0FC0 | VERIFIED-DECOMP |
| DATA_PARAMS-136 | The descriptor registry for this bucket is FUN_0090CCA0 (333 entries + 27 pairs registered with FUN_00A3F4C0/FUN_00A3F420) and it is called from FUN_00467B40 whose profiler scope string is ::System::ObjectModel::RegisterClasses; six of this wave's eight descriptors are entries of that list | part_00055.c:6336-6730 + part_00005.c:4512-4556 | VERIFIED-DECOMP |
| DATA_PARAMS-135 | All eight classes in this wave have a slot-5 descriptor getter that returns a global which resolves exactly to the static class record: 0x27BF888->0x27C02D0 ClutterMeshData 0x27E22F8->0x27E2A90 ClutterSettings 0x27C2364->0x27CD998 ColorBalanceSettings 0x27CE6C0->0x27CE890 ColourControlSettings 0x28A4434->0x28A76A8 CreditsData 0x2A09634->0x2A0BCD8 DebugSettings 0x27D6DFC->0x27D73C8 DecalInstanceData 0x27CE808->0x27CE8F0 DeconstructionSettings | data-params.pe.py dword on each global: 0x027BF888 -> 0x027C02D0 ClutterMeshData; 0x027E22F8 -> 0x027E2A90 ClutterSettings; data-params.records.tsv | VERIFIED-DECOMP |
| DATA_PARAMS-134 | DeconstructionSettings keeps the inherited PostEffect accessors at slots 9 and 10 (0x0064C230 and 0x00848760) and has no dirty byte while its two immediate siblings ColorBalanceSettings and ColourControlSettings override slot 9 to raise one | vt.py --class DeconstructionSettings + part_00050.c:18619 + bdis 0x46CF10 | VERIFIED-DECOMP |
| DATA_PARAMS-133 | DeconstructionSettings slot 2 FUN_0086D730 constructs the two sub-objects from PTR_PTR_027CE6C4 and PTR_PTR_027CE6DC between the two read groups +0x08..+0x18 (bounds 0x14) and +0x1C/+0x20 (bounds 8) and slot 3 FUN_0086D7F0 clones them with FUN_00A275A0 through PTR_PTR_027CE808 | part_00050.c:18569-18633 | VERIFIED-DECOMP |
| DATA_PARAMS-132 | DeconstructionSettings ctor FUN_0086E170 chains PostEffect FUN_00903B40 and writes +0x08 = 1.0f +0x0C = 0 +0x10 = 100.0f +0x14 = 0 +0x18 = 1.0f +0x1C = 1.0f +0x20 = 1.0f +0x24 = DAT_0274308C +0x28 = DAT_027430E8 where the last two are sub-object bases | part_00050.c:19280-19295 | VERIFIED-DECOMP |
| DATA_PARAMS-131 | DeconstructionSettings vtable 0x01E7EFDC is 11 slots: index 11 holds 0x000002C7 which is not code and the table is the one 0x0086D420 installs right after ColourControlSettings 0x01E7EFB0 | bdis 0x46D420 + data-params.pe.py dword 0x01E7EFDC 14 | VERIFIED-DECOMP |
| DATA_PARAMS-130 | DecalInstanceData slot 15 FUN_008A01F0 dispatches through vt+0x4C (index 19 FUN_008A0240) only when +0x08 is null and DAT_04DCF108 is set and slot 19 then rewrites bits of +0x0C which is why the table must be at least 20 slots long | part_00051.c:26373 + bdis 0x4A0240 | VERIFIED-DECOMP |
| DATA_PARAMS-129 | DecalInstanceData slot 2 FUN_008A00C0 interns the +0x20 name handle with FUN_009FDBB0(PTR_PTR_027D6DE0) and then reads +0x24/+0x28/+0x2C bytes +0x38/+0x39 dwords +0x30/+0x34 and the float4 +0x10..+0x1C under a 0x26-byte bounds check | part_00051.c:26311-26351 | VERIFIED-DECOMP |
| DATA_PARAMS-128 | DecalInstanceData ctor FUN_008A1D30 chains FUN_00927D40 and seeds +0x10..+0x1C from DAT_027430E8..EB divided by 255 sets +0x24 +0x28 +0x2C = 1.0f +0x30 = 0.125f +0x34 = 0 and bytes +0x38/+0x39 = 0 | part_00052.c:512-550 | VERIFIED-DECOMP |
| DATA_PARAMS-127 | DecalInstanceData vtable 0x01E80910 is 29 slots: code runs through index 28 0x00928BF0 then index 29 is the ASCII tag GraphicsResourcesInit and ProbeLightArea heads the next table at 0x01E809A0 | vt.py --class DecalInstanceData + bdis 0x4A0FC0 + data-params.pe.py dword 0x01E80910 40 | VERIFIED-DECOMP |
| DATA_PARAMS-126 | DebugSettings slot 7 FUN_0180D7E0 broadcasts vt+0x1C to +0x10 +0xFC and every element of the five arrays and slots 15/16 FUN_01800EB0 and FUN_01800F00 write the rect +0x228..+0x240 and read the source pointer +0x244 so +0x244 is the record last field of size 0x248 | part_00206.c:1084-1131 + part_00205.c:3221-3238 | VERIFIED-DECOMP |
| DATA_PARAMS-125 | DebugSettings slot 2 FUN_01826C30 constructs sub-objects at +0x10 and +0xFC then rebuilds five growable arrays at +0xF4 +0x1E0 +0x1E8 +0x1F0 +0x1F8 with their u16 counts at +0xFA +0x1E6 +0x1EE +0x1F6 +0x1FE and finally reads bytes +0x219/+0x21A/+0x21B and dword +0x200 with a 7-byte bounds check | part_00207.c:10134-10224 | VERIFIED-DECOMP |
| DATA_PARAMS-124 | DebugSettings ctor FUN_0185F2A0 chains FUN_005D3840 installs 0x026FA7E8 runs six FUN_00A062A0 header inits and builds the callback record at +0x21C with +0x21C = and PTR_LAB_026FA198 +0x220 = this +0x224 = FUN_018197A0 registered by FUN_00796370 | part_00208.c:26373-26404 | VERIFIED-DECOMP |
| DATA_PARAMS-123 | DebugSettings vtable 0x026FA7E8 is 25 slots: FUN_0185F7E0 installs 0x026FA84C which is exactly base+0x64 and DebugSettings slot 33 FUN_01873C80 allocates a 0x14-byte object with that same second vtable so it is a different class | part_00208.c:26542 + part_00209.c:12994 + data-params.pe.py dword 0x026FA7E8 46 | VERIFIED-DECOMP |
| DATA_PARAMS-122 | FUN_016922E0 which emits the setupCredits engine string reads a u16 at +0x0E of the object reached from +0x60 and passes it to FUN_01035100(L'setupCredits',1,count) - the same count offset CreditsData uses; object identity UNVERIFIED | part_00189.c:13327-13359 | VERIFIED-DECOMP |
| DATA_PARAMS-121 | CreditsData slot 2 FUN_01018D50 builds the element array with PTR_PTR_028A4430 and constructs every element with FUN_009F8900 up to the u16 count at +0x0E while slot 3 FUN_010349F0 clones through PTR_PTR_028A4434 and copies count dwords | part_00117.c:8781-8797 + part_00118.c:18203-18215 | VERIFIED-DECOMP |
| DATA_PARAMS-120 | CreditsData ctor FUN_01039C10 sets +0x04 = 0 and one 2-dword array header with FUN_00A062A0 at +0x08 giving a 0x10-byte record whose u16 element count sits at +0x0E | part_00118.c:22275 + part_00117.c:8790 | VERIFIED-DECOMP |
| DATA_PARAMS-119 | CreditsData vtable 0x0268CF98 is 14 slots: index 14 is the float constant 0x45FA0000 and the next unnamed table starts at 0x0268CFD4 repeating the same 14-slot template | vt.py --class CreditsData + data-params.pe.py dword 0x0268CF98 30 | VERIFIED-DECOMP |
| DATA_PARAMS-118 | ColourControlSettings slot 9 FUN_0086D400 duplicates ColorBalanceSettings' dirty-idiom override of the PostEffect enable setter and slot 5 0x0086CEB0 returns 0x027CE6C0 which resolves to the record 0x027CE890 | part_00050.c:18362 + bdis 0x46CEB0 | VERIFIED-DECOMP |
| DATA_PARAMS-117 | ColourControlSettings ctor FUN_0086D340 chains PostEffect sets +0x08 = 0 +0x0C +0x10 +0x14 = 1.0f and dirty byte +0x18 = 1 in a 0x1C-byte record while slot 2 FUN_0086D6D0 reads exactly 4 dwords into +0x08..+0x14 with a 0x10-byte bounds check | part_00050.c:18311 + part_00050.c:18545 | VERIFIED-DECOMP |
| DATA_PARAMS-116 | ColourControlSettings vtable 0x01E7EFB0 is 11 slots: the next head 0x01E7EFDC sits at index 11 and is installed by 0x0086D420 which is DeconstructionSettings slot 0 | vt.py --class ColourControlSettings + part_00050.c:18377 | VERIFIED-DECOMP |
| DATA_PARAMS-115 | ColorBalanceSettings slot 9 FUN_0084AF00 overrides the PostEffect enable setter and raises dirty +0x57 on change while slot 10 stays the inherited getter 0x00848760 and slot 5 0x00848790 returns 0x027C2364 which resolves to the record 0x027CD998 | part_00049.c:16492 + bdis 0x448790 | VERIFIED-DECOMP |
| DATA_PARAMS-114 | ColorBalanceSettings slot 2 FUN_0084CA30 reads PostEffect state then 13 dwords into +0x20..+0x50 3 bytes into +0x54..+0x56 4 dwords into +0x10..+0x1C and sets +0x57 with an 0x47-byte bounds check | part_00049.c:17899-17949 | VERIFIED-DECOMP |
| DATA_PARAMS-113 | ColorBalanceSettings ctor FUN_0084CB40 chains PostEffect FUN_00903B40 installs 0x01E7D79C zeroes +0x10..+0x50 sets +0x48 +0x4C +0x50 = 1.0f clears the u16 at +0x54 and byte +0x56 and sets dirty byte +0x57 = 1 | part_00049.c:17954-17984 | VERIFIED-DECOMP |
| DATA_PARAMS-112 | ColorBalanceSettings vtable 0x01E7D79C is 11 slots: the next head 0x01E7D7C8 sits at index 11 and is installed by 0x0084AFE0 which is TextureOverlaySettings slot 0 | vt.py --class ColorBalanceSettings + part_00049.c:16543 | VERIFIED-DECOMP |
| DATA_PARAMS-111 | ClutterSettings slot 8 0x00935D30 is if ecx return ecx+4 else 0 and slot 9 0x00903370 is mov eax,ecx ret - the same pair appears at DecalInstanceData slots 8 and 9 | bdis 0x535D30 + bdis 0x503370 + vt.py --class DecalInstanceData | VERIFIED-DECOMP |
| DATA_PARAMS-110 | ClutterSettings slot 2 FUN_00904750 reads 1 byte into +0x24 then 4 dwords into +0x10..+0x1C with an 0x11-byte bounds check and slot 3 FUN_00903950 clones through PTR_PTR_027E22F8 while slot 5 0x00903340 returns that global which resolves to the record 0x027E2A90 | part_00055.c:803-841 + bdis 0x503340 | VERIFIED-DECOMP |
| DATA_PARAMS-109 | ClutterSettings is embedded by value at +0x30 of ClutterComponent: FUN_0090B7A0 installs 0x02593C00 then writes &PTR_FUN_02593730 at +0x30 and the ClutterSettings defaults 1.0f at +0x40..+0x4C and byte +0x54 | part_00055.c:5921-5960 | VERIFIED-DECOMP |
| DATA_PARAMS-108 | ClutterSettings vtable 0x02593730 is 10 slots: the next head 0x02593758 sits at index 10 and is installed by that table's own slot 0 FUN_009039A0 | vt.py --class ClutterSettings + part_00054.c:26490 | VERIFIED-DECOMP |
| DATA_PARAMS-107 | ClutterMeshData dtor FUN_0082E7B0 frees +0x08 only when bit 30 of +0x10 is set and +0x14 only when bit 30 of +0x1C is set then calls the ManagedObject teardown FUN_009EE2A0 | part_00048.c:16462 | VERIFIED-DECOMP |
| DATA_PARAMS-106 | ClutterMeshData slot 2 FUN_0082E670 deserializes two arrays through the descriptor pairs PTR_PTR_027BF880 (stride 4) and PTR_PTR_027BF884 (stride 2) with counts at +0x0C and +0x18 and slot 5 0x0082A670 returns the class descriptor global 0x027BF888 | part_00048.c:16405 + bdis 0x42A670 | VERIFIED-DECOMP |
| DATA_PARAMS-105 | ClutterMeshData ctor FUN_0082FBE0 sets the vtable and +0x04 = 0 then initialises two 3-dword array headers with FUN_00A062C0 at +0x08 and +0x14 which is exactly the record size 0x20 | part_00048.c:17442 + part_00065.c:16589 | VERIFIED-DECOMP |
| DATA_PARAMS-104 | ClutterMeshData vtable 0x01E7700C is 14 slots: the next head 0x01E77044 sits at index 14 and is installed by that table's own slot 0 FUN_00830100 | vt.py --class ClutterMeshData + part_00048.c:17743 | VERIFIED-DECOMP |
| DATA_PARAMS-103 | ClueAnalysisSettings slot 3 FUN_010B7230 clones through PTR_PTR_028BED40 copying every field listed by the deserializer and slot 5 0x010AB6A0 returns the descriptor global 0x028BED40 | part_00124.c:11578 + bdis 0xCAB6A0 | VERIFIED-DECOMP |
| DATA_PARAMS-102 | ClueAnalysisSettings slot 2 FUN_010B70F0 is the layout witness: named sub-object +0x20 keyed 0x8B76B5DB list entry +0x40 byte +0x54 5-byte field +0x4C bytes +0x55/+0x56 dwords +0x10..+0x1C byte +0x57 dword +0x24 byte +0x58 block +0x28 and dwords +0x38/+0x3C with bounds checks of 9 1 0x18 and 8 bytes | part_00124.c:11519 | VERIFIED-DECOMP |
| DATA_PARAMS-101 | ClueAnalysisSettings ctor FUN_010C7E30 swaps +0x20 from DAT_04dd5f8c to the refcounted global PTR_DAT_027F3F90 builds the +0x28 block with FUN_0042A0F0 and defaults +0x38 = 1 +0x3C = 0x28 while its dtor FUN_010C7F10 tears down +0x28 and decrefs +0x20 | part_00126.c:1053 + part_00126.c:1110 | VERIFIED-DECOMP |
| DATA_PARAMS-100 | ClueAnalysisSettings vtable 0x02694F80 is 8 slots: the next head 0x02694FA0 at +0x20 is installed by slot 0 of that sibling (0x010C80C0) and the descriptor-getter boundary also lands on 8 | vt.py --class ClueAnalysisSettings + data-params.pe.py dword 0x02694F80 14 | VERIFIED-DECOMP |
| DATA_PARAMS-099 | ClothSettings inherits the ManagedObject write path: slot 1 is FUN_009F0AB0 which opens a ManagedObject block and slot 7 is 0x00408BA0 = jmp 0x005B1390 the ManagedObject release hook | part_00064.c:16320 + bdis 0x8BA0 | VERIFIED-DECOMP |
| DATA_PARAMS-098 | ClothSettings slot 3 FUN_00753B00 clones through PTR_PTR_027A77C4 merges the two +0x70 bits explicitly and copies the 12 dwords +0x40..+0x6C while slot 5 FUN_007527D0 returns that same descriptor pointer global | part_00039.c:7392 + part_00039.c:6003 | VERIFIED-DECOMP |
| DATA_PARAMS-097 | ClothSettings slot 2 FUN_007539E0 runs base deserializer FUN_005B4490 then reads 2 bytes into bits 0 and 1 of the +0x70 bitfield and 12 dwords into +0x40..+0x6C which is exactly the 0x32 bytes its own bounds check enforces | part_00039.c:7318 | VERIFIED-DECOMP |
| DATA_PARAMS-096 | ClothSettings ctor FUN_007527E0 chains FUN_005BB850 and sets +0x40 = -1 +0x44 = 1.0f +0x48 = -1 +0x4C = 10.0f +0x50 = 10.0f +0x54 = 0.1f +0x58 = 0 +0x5C = 1.0f +0x60 = -2.0f +0x64 = 5.0f +0x68 = 1 +0x6C = 0 with the enum byte +0x70 = 0 and +0x3E = 1 | part_00039.c:6012 | VERIFIED-DECOMP |
| DATA_PARAMS-095 | ClothSettings vtable 0x01E69F78 is 14 slots: the next head 0x01E69FB0 at +0x38 is installed by slot 14 0x00753E10 and the descriptor-getter boundary also lands on 14 (the 12 later boundary candidates are the ~14 sibling tables packed right after it) | vt.py --class ClothSettings | VERIFIED-DECOMP |
| DATA_PARAMS-094 | There is no central save section table: the block name is emitted by the writing object's own slot 1, so a base sub-object writes the base class name (CityRegionCellData slot 1 FUN_009F0AB0 writes ManagedObject / 0xBB96607D, not CityRegionCellData) | part_00064.c:16320 | VERIFIED-DECOMP |
| DATA_PARAMS-093 | The two block-header wrappers are FUN_00a51360 -> FUN_00a50db0 (5 call sites) and FUN_00a51370 -> FUN_00a50e80 (86 call sites), near-identical bodies that differ only in the third argument to FUN_00A200D0 and both tail into FUN_00A4F710(name,0,id,ctx,ctx_hi,0,0,0) | part_00068.c:16770 + part_00068.c:16800 | VERIFIED-DECOMP |
| DATA_PARAMS-092 | E13 promoted: across the whole corpus 91 save/serializer block headers of the form FUN_00a51360/70(name,0,id,this) exist and 90 state an id equal to crc32(name); the only exception is AssassinAbilitySet stating 0x3A1A8407 instead of 0xBA317DB0 | FUN_00a51360 (part_00068.c:17018-17023) and FUN_00a51370 (part_00068.c:17028-17033) are the header forms; data/data-params.saveblocks.py over sp_src part_*.c -> 91 headers, 90 ids equal crc32(name), exception AssassinAbilitySet 0x3A1A8407 vs 0xBA317DB0 | VERIFIED-PROBE |
| DATA_PARAMS-091 | CityRegionCellData slot 2 FUN_01246310 reads exactly one dword into +0x08 and slot 3 FUN_005F13C0 clones through PTR_PTR_02778648 copying only +0x08 so +0x04 is non-serialized runtime state | part_00140.c:9273 + part_00022.c:8946 | VERIFIED-DECOMP |
| DATA_PARAMS-090 | CityRegionCellData ctor FUN_005F13A0 is only vtable + zero +0x04 + zero +0x08 and its slot 0 FUN_005F1370 installs the parent table 0x01E56BA8 so this leaf inherits the RegionCellData destructor instead of owning one | part_00022.c:8934 + part_00022.c:8918 | VERIFIED-DECOMP |
| DATA_PARAMS-089 | CityRegionCellData vtable 0x01E56BF0 is 17 slots: both the head of the next table (0x01E56C34 at +0x44, installed by slot 17 0x005F1400) and the descriptor-getter boundary land on 17 | vt.py --class CityRegionCellData | VERIFIED-DECOMP |
| DATA_PARAMS-088 | CinematicLightSpawnInfo slot 3 FUN_004B9D20 clones through PTR_PTR_0275403C copying +0x04 +0x0C +0x10 +0x14 and deep-copying the +0x08 handle with FUN_00411870 and slot 5 0x004972B0 returns the descriptor global 0x0275403C | part_00008.c:17906 + bdis 0x972B0 | VERIFIED-DECOMP |
| DATA_PARAMS-087 | CinematicLightSpawnInfo slot 2 FUN_004B9C80 reads one dword into +0x04 three dwords into +0x0C..+0x14 and one handle into +0x08 then FUN_004AC5C0 interns that handle with FUN_00A0BE50 and swaps the result into the refcounted field +0x18 | part_00008.c:17875 + part_00008.c:7174 | VERIFIED-DECOMP |
| DATA_PARAMS-086 | CinematicLightSpawnInfo ctor FUN_004AC540 sets +0x04 = 1 +0x08 = 0 +0x0C = 60.0f +0x10 = 45.0f +0x14 = 2.0f +0x18 = DAT_04dd5f8c and its dtor FUN_004A0010 frees the object behind +0x08 and decrefs +0x18 | part_00008.c:7145 + part_00007.c:10034 | VERIFIED-DECOMP |
| DATA_PARAMS-085 | CinematicLightSpawnInfo vtable 0x01E46DCC is 8 slots because index 8 is the data constant 0x42340000 (45.0f) and index 9 60.0f rather than a code pointer | data-params.pe.py dword 0x01E46DCC 14 + vt.py | VERIFIED-PROBE |
| DATA_PARAMS-084 | ChromaticAberrationSettings descriptor getter slot 5 0x00970EF0 is mov eax,[0x27EFF5C];ret and the sibling getter at 0x00970F60 returns [0x27EFFCC] so each PostEffect child carries its own descriptor global | bdis 0x570EF0 | VERIFIED-DECOMP |
| DATA_PARAMS-083 | ChromaticAberrationSettings slot 2 FUN_00972030 runs the PostEffect deserializer FUN_009049D0 then reads exactly 7 dwords into +0x08..+0x20 while slot 3 FUN_009714B0 clones through PTR_PTR_027EFF5C and copies 8 dwords +0x08..+0x24 so +0x24 is runtime-only state | part_00058.c:22439 + part_00058.c:21750 | VERIFIED-DECOMP |
| DATA_PARAMS-082 | ChromaticAberrationSettings ctor FUN_00971430 chains PostEffect FUN_00903B40 zeroes +0x08..+0x1C sets +0x20 = 1.0f and +0x24 = 0 before installing its own vtable and its dtor FUN_00971480 reinstalls it then calls FUN_009033A0 | part_00058.c:21715 + part_00058.c:21734 | VERIFIED-DECOMP |
| DATA_PARAMS-081 | ChromaticAberrationSettings vtable 0x02598AE8 is 11 slots (index 11 is the float constant 0x3F451EB8) and it copies the PostEffect template: it inherits slots 1 4 6 7 8 9 10 verbatim from 0x02593798 and overrides only 0 2 3 5 | vt.py + data-params.pe.py dword 0x02598AE8 16 | VERIFIED-PROBE |
| DATA_PARAMS-080 | PostEffect (record-less in the vtable registry, class id E3B2F767) does own a vtable 0x02593798 which its ctor FUN_00903B40 installs and its dtor FUN_009033A0 restores, and that table is 11 slots because index 11 0x00904380 is a dtor that installs the next PostEffect child table 0x025937C4 | part_00055.c:49 + part_00054.c:25948 + data-params.pe.py dword 0x02593798 18 | VERIFIED-DECOMP |
| DATA_PARAMS-079 | ChallengeLeaderboardDisplayData descriptor is 0x02AA8880 (slot 5 FUN_01C00160 returns PTR_DAT_02AA8880 and slot 3 clone FUN_01C0CA70 allocates through it) while its base LeaderboardDisplayData descriptor is 0x02AA8794 | part_00247.c:18103 + part_00248.c:9301 | VERIFIED-DECOMP |
| DATA_PARAMS-078 | ChallengeLeaderboardDisplayData ctor FUN_01C1D770 installs base 0x0272836C then 0x02728840 zeroes +0x04 sets +0x08 to DAT_04dd5f8c runs FUN_006C7EE0 three times (each writing a 5-byte -1/false record) and clears the byte at +0x24 | part_00249.c:14100 | VERIFIED-DECOMP |
| DATA_PARAMS-077 | ChallengeLeaderboardDisplayData vtable 0x02728840 keeps the 13-slot Leaderboard template (shares 0 1 4 6 7 8 9 verbatim with 0x0272836C and overrides 2 3 5 10 11 12) and its index 13 0x01C011E0 is a mov eax,0x16BAE37;ret id getter from the following packed table so vt.py over-reads to 22 | data-params.pe.py dword 0x02728840 26 + bdis 0x18011E0 | VERIFIED-PROBE |
| DATA_PARAMS-076 | LeaderboardDisplayData vtable 0x0272836C is 13 slots because the sibling derived ctor FUN_01C1D680 installs a second table at 0x027283A0 exactly 0x34 bytes later and the descriptor-getter boundary also lands at 13 | part_00249.c:14037 + vt.py --class LeaderboardDisplayData | VERIFIED-DECOMP |
| DATA_PARAMS-075 | The AbstractUpgradeRuleParams slots 14..18 are a repeated rule-query block realised a second time in CaravanUpgradeRuleParams: 14 0x01A7C5A0 returns sete of FUN_0163AEB0(+0x30,+0x10) 15 0x01A865D0 returns FUN_01684A70(array[0]) 17 0x01A86640 forwards to a +0x10 check 18 FUN_01A98B20 appends slot 15 and every element into a growable array the same shape as BuyableBuildingUpgradeRuleParams | bdis 0x167C5A0 + part_00233.c:11295 + part_00234.c:13798 | VERIFIED-DECOMP |
| DATA_PARAMS-074 | CaravanUpgradeRuleParams slot 2 FUN_01A920B0 reads one dword into +0x04 then resizes memsets and reconstructs the 4-byte-element pointer array at +0x08 whose u16 count is +0x0E and slot 3 FUN_01AAB050 clones +0x04 +0x08 +0x10 +0x30 through PTR_PTR_02A76FEC | part_00234.c:7827 and part_00234.c:30038 | VERIFIED-DECOMP |
| DATA_PARAMS-073 | CaravanUpgradeRuleParams ctor FUN_01AC5500 chains AbstractUpgradeRuleParams FUN_0169daa0 installs 0x0271A410 zeroes +0x04 and builds sub-objects at +0x10 and +0x30 which the dtor FUN_01AAB0E0 destroys with FUN_0165D010 and FUN_0164F190 before FUN_0169DAB0 | part_00235.c:19794 + part_00234.c:30059 | VERIFIED-DECOMP |
| DATA_PARAMS-072 | CaravanUpgradeRuleParams vtable 0x0271A410 is 19 slots with a literal zero dword at index 19 (0x0271A45C) and the next head 0x01ABF5F0 at index 20 | data-params.pe.py dword 0x0271A410 24 | VERIFIED-PROBE |
| DATA_PARAMS-071 | COMData slot 5 0x004095B0 is mov eax,[0x2743D50];ret so its descriptor getter returns the type descriptor held in the global slot 0x02743D50 | bdis 0x95B0 (RVA of VA 0x004095B0) | VERIFIED-DECOMP |
| DATA_PARAMS-070 | COMData slot 2 FUN_0040B9F0 deserializes exactly 0x20 bytes into +0x10..+0x2C as two 0x10-byte blocks and slot 3 FUN_0040BA60 clones by allocating a same-class object through PTR_PTR_02743D50 and copying those 0x20 bytes | part_00000.c:8280 and part_00000.c:8307 | VERIFIED-DECOMP |
| DATA_PARAMS-069 | COMData ctor FUN_0041C200 zeroes +0x10..+0x2C sets +0x30 to the shared null object DAT_04dd5f8c builds an owned array at +0x3C with FUN_00a062a0 and zeroes +0x34/+0x38 while the dtor FUN_004172D0 releases +0x3C and tests bit 15 of +0x40 | part_00001.c:6232 + bdis 0x1C200 | VERIFIED-DECOMP |
| DATA_PARAMS-068 | COMData vtable 0x01E3FF24 is 8 slots: slot 8 0x00417F40 installs the next head 0x01E3FF44 and slot 0 0x004198F0 tail-calls the dtor FUN_004172D0 which reinstalls 0x01E3FF24 | vt.py --class COMData + bdis 0x1C200 | VERIFIED-DECOMP |
| DATA_PARAMS-001 | AAFilterSettings is an 11-slot PostEffect-derived parameter block: dtor FUN_0084acc0 stores vtable 0x01E7D770 and chains FUN_009033a0 which installs the unregistered base table 0x02593798; record 0x027CD718 parent E3B2F767 = crc32(PostEffect) | part_00049.c:16343 + part_00054.c:25948 + data-params.pe.py rec | VERIFIED-DECOMP |
| DATA_PARAMS-002 | AAFilterSettings record 0x027CD718 carries id DC99D93F parent E3B2F767 size 0x3C factory 0x0084ACB0 and FUN_0084acb0 is a one-line forwarder to the default ctor FUN_008486b0 | data-params.pe.py rec AAFilterSettings + part_00049.c:16333 | VERIFIED-PROBE |
| DATA_PARAMS-003 | AAFilterSettings default ctor FUN_008486b0 sets int +0x08=3 and floats +0x0C 0.0005 +0x10 100.0 +0x14 0.0005 +0x18 1000.0 +0x1C 0.5 +0x20 0.25 +0x24 1.0 +0x28 1 +0x2C 0.0005 +0x30 0.2 +0x34 30.0 plus byte +0x38=1 | part_00049.c:14382-14405 | VERIFIED-DECOMP |
| DATA_PARAMS-004 | AAFilterSettings slot 2 FUN_0084c6c0 reads 11 dwords into +0x08..+0x30 from a reader whose cursor is +0x14 and end is +0x18 while slot 3 FUN_0084acf0 clones via FUN_00a38120(PTR_PTR_027c2360) | part_00049.c:17654 + part_00049.c:16359 | VERIFIED-DECOMP |
| DATA_PARAMS-005 | AODataPackage record 0x027DED98 has id 489B9085 parent BB96607D ManagedObject size 0x1C and factory 0x008EC030 which is its own ctor FUN_008ec030 | data-params.pe.py rec + part_00054.c:10441 | VERIFIED-PROBE |
| DATA_PARAMS-006 | AODataPackage vtable 0x01E83A54 is 14 slots because the walk ends on the ASCII string CompiledResource at 0x01E83A8C so the 14-slot bound is a real end not an over-read | data-params.pe.py dword 0x01E83A54 20 (706D6F43 64656C69 6F736552 65637275 after slot 13) | VERIFIED-PROBE |
| DATA_PARAMS-007 | AODataPackage owns a 0x70-byte-element vector at +0x10 (count +0x14 flags +0x18); dtor FUN_008ebe40 destroys base..base+count*0x70 when bit31 is set and returns the block to the DAT_02ac40f0 allocator when bit30 is set | part_00054.c:10311-10329 | VERIFIED-DECOMP |
| DATA_PARAMS-008 | AODataPackage slot 2 FUN_008ebeb0 rebuilds the sub-object at +0x0C and every element of the +0x10 array (descriptor PTR_PTR_027de348) and slot 3 FUN_008ec0f0 is a real clone allocating via PTR_PTR_027de3b8 and copying the array with FUN_00a275c0 stride 0x70 | part_00054.c:10334 + part_00054.c:10486 | VERIFIED-DECOMP |
| DATA_PARAMS-009 | AbstractWorldUpgradeRuleSettings record 0x02A7A0D8 has id DBC95C7F parent ManagedObject size 8 and factory 0 so it is abstract and never reflection-allocated | data-params.pe.py rec 0x02A7A0D8 (id DBC95C7F, size 8, factory 0) | VERIFIED-PROBE |
| DATA_PARAMS-010 | AbstractWorldUpgradeRuleSettings is 19 slots and its slots 14..18 are five identical copies of 0x00F17A13 (push [0x4de0320] then call [0x1e3a190]) i.e. placeholders its concrete UpgradeRule subclasses override | vt.py --class AbstractWorldUpgradeRuleSettings + bdis 0xB17A13 | VERIFIED-PROBE |
| DATA_PARAMS-011 | AbstractWorldUpgradeRuleSettings ctors FUN_01a66d00 (size-8 object +0x04=0) and FUN_01a66d10 (vptr + FUN_009ee2a0) plus deleting dtor FUN_01a7c520 are the only bodies of the class | part_00232.c:9062 + part_00232.c:9075 + part_00233.c:1792 | VERIFIED-DECOMP |
| DATA_PARAMS-012 | AccomplishmentManagerData is a root record: record 0x02750D38 id 0286EAC2 parent 0x00000002 (no parent) size 4 factory 0 | data-params.pe.py rec 0x02750D38 (id 0286EAC2, parent 0x00000002, size 4, factory 0) | VERIFIED-PROBE |
| DATA_PARAMS-013 | AccomplishmentManagerData is 8 slots and holds no state: dtor FUN_00481fe0, slots 1 2 4 7 are ret, slot 3 FUN_00678550 returns its argument, slot 5 is the getter 0x00480af0 returning 0x0274f7e0 and slot 6 returns 0 | vt.py --class AccomplishmentManagerData + part_00005.c:18239 | VERIFIED-DECOMP |
| DATA_PARAMS-014 | AccomplishmentManagerData has no static consumer: the only references to vtable 0x01E44AF0 are FUN_00481fd0 FUN_00480b00 and its own dtor | who.py --class AccomplishmentManagerData | VERIFIED-PROBE |
| DATA_PARAMS-015 | AmbienceRegionCellData is a fieldless type marker: record 0x027844C8 id D9386B33 parent RegionCellData (B6F1472B record 0x0277A178) size 8 factory 0 | data-params.pe.py rec 0x027844C8 (id D9386B33, parent 0x0277A178 RegionCellData, size 8, factory 0) | VERIFIED-PROBE |
| DATA_PARAMS-016 | AmbienceRegionCellData is 17 slots and its vtable body is identical slot-for-slot to the parent RegionCellData table 0x01E56BA8 except slots 2 3 and 5 | vt.py --class AmbienceRegionCellData + vt.py 0x01E56BA8 | VERIFIED-PROBE |
| DATA_PARAMS-017 | AmbienceRegionCellData slot 3 FUN_008c5c00 forwards to FUN_014e6c60 which calls FUN_009f0b10(obj,ctx) and allocates nothing, unlike a clone slot | part_00053.c:6102 + part_00171.c:13914 | VERIFIED-DECOMP |
| DATA_PARAMS-018 | The slot 7 shared by RegionCellData and AmbienceRegionCellData is FUN_005b1390 (jmp FUN_009f2eb0) the ManagedObject resource-release hook which branches on bits 0x10000000 and 0x3ffff of this+4 | part_00064.c:18478 + bdis 0x1B1390 | VERIFIED-DECOMP |
| DATA_PARAMS-019 | AssassinAmbienceRegionCellData record 0x02A41478 has id F02FBD93 parent AmbienceRegionCellData size 0x1E0 and factory 0x01964D90 which is the one-line forwarder FUN_01964d90 to ctor FUN_0195f900 | data-params.pe.py rec + part_00220.c:12719 | VERIFIED-PROBE |
| DATA_PARAMS-020 | AssassinAmbienceRegionCellData is 17 slots not 37: the walk crosses two unregistered tables at +0x44 and +0x6C whose slot-5 getters return 0x02A3BCEC and no registry class exists at 0x02708AB4 | vt.py --class AssassinAmbienceRegionCellData + grep of vt_class_map for 02708A | VERIFIED-PROBE |
| DATA_PARAMS-021 | AssassinAmbienceRegionCellData ctor FUN_0195f900 installs two refcounted shared handles at +0x180 and +0x1A0 (both &DAT_04dd5f8c) and an embedded delegate at +0x1D0 with vtable &PTR_LAB_0270894c owner +0x1D4 and callback FUN_01955350 | part_00220.c:8279-8319 | VERIFIED-DECOMP |
| DATA_PARAMS-022 | AssassinAmbienceRegionCellData stores an array at +0x164 with a u16 count at +0x16A and writes this into every element at +0x10 as a back-pointer | part_00220.c:8279-8319 | VERIFIED-DECOMP |
| DATA_PARAMS-023 | AssassinAmbienceRegionCellData dtor FUN_01958cb0 LOCK-decrements the +4 refcount of the handles at +0x1A0 and +0x180 and frees the array at +0x16C when bit15 of +0x170 is clear | part_00220.c:2650-2687 | VERIFIED-DECOMP |
| DATA_PARAMS-024 | AssassinAmbienceRegionCellData slot 16 FUN_019450f0 returns the max of the floats at +0x08 and +0x0C whereas the base implementation 0x004244b0 is fldz ret returning 0.0f | part_00218.c:20875 + bdis 0x244B0 | VERIFIED-DECOMP |
| DATA_PARAMS-025 | AssassinFilterSettings record 0x027D6CD8 has id 661A55D1 parent E3B2F767 PostEffect size 0x24 and factory 0x008846C0 which is ctor FUN_008846c0 | data-params.pe.py rec + part_00051.c:5422 | VERIFIED-PROBE |
| DATA_PARAMS-026 | AssassinFilterSettings defaults are +0x08 0.8f +0x0C 1.3f a vec4 at +0x10..+0x1C of 0.7019 0.7804 0.8868 1.0 and a dirty byte +0x20 = 1 | part_00051.c:5422-5439 | VERIFIED-DECOMP |
| DATA_PARAMS-027 | AssassinFilterSettings slot 3 FUN_00884790 clones via PTR_PTR_027d63fc and forces +0x20=1 while slot 9 FUN_008845a0 writes the inherited PostEffect enabled byte +0x04 and also marks +0x20=1 | part_00051.c:5461 + part_00051.c:5348 | VERIFIED-DECOMP |
| DATA_PARAMS-028 | AvoidVehicleParams record 0x029BBA50 has id 3B2DA276 size 0x64 factory 0x0162D220 = FUN_0162d220 and its chain is ReactionParams -> PushStateChartParams -> PushExclusiveReactionParams -> AvoidVehicleParams | data-params.pe.py rec + part_00185.c:1750 | VERIFIED-PROBE |
| DATA_PARAMS-029 | AvoidVehicleParams slot 16 0x0162a110 returns the constant 0xBBD924B5 which equals crc32 of CLAvoidVehicle i.e. the class id of the entity class the params block applies to | bdis 0x122A110 + zlib.crc32(CLAvoidVehicle) | VERIFIED-DECOMP |
| DATA_PARAMS-030 | AvoidVehicleParams ctor sets +0x4C=5 and +0x60=2.0f, slot 2 FUN_0162d1e0 reads one dword into +0x60 and slot 3 FUN_0162d290 clones via PTR_PTR_029b5b64 then copies +0x60 | part_00185.c:1750 + part_00185.c:1733 + part_00185.c:1781 | VERIFIED-DECOMP |
| DATA_PARAMS-031 | AvoidVehicleParams slot 8 FUN_0162a060 is the applicability predicate: FUN_014c3c90 then component vt[0x48] lookups for type 0x11 and type 0 and tests vt[0x89c] vt[0x8a4] vt[0x328] vt[0x32c] | part_00184.c:27072-27109 | VERIFIED-DECOMP |
| DATA_PARAMS-032 | The reflection-record vtable template in this bucket is slot 0 deleting dtor slot 1 base init slot 2 read-from-stream slot 3 clone slot 4 ret slot 5 type-descriptor getter slot 6 return 0 slot 7 release/propagate, witnessed by FUN_0084acc0 FUN_009f0ab0 FUN_0084c6c0 FUN_0084acf0 FUN_008486a0 FUN_006c7780 | vt.py dumps of all 8 wave-1 classes + the fn bodies listed: FUN_0084acc0 (part_00049.c:16343-16354) FUN_009f0ab0 FUN_0084c6c0 FUN_0084acf0 FUN_008486a0 FUN_006c7780 | VERIFIED-DECOMP |
| DATA_PARAMS-033 | Record field +0x2C is the constant 0x7FFF7FFF in all 8 wave-1 records and +0x1C does not track instance size (AAFilterSettings 0x20 vs size 0x3C, AccomplishmentManagerData 4 vs size 4, AssassinFilterSettings 0 vs size 0x24) so +0x1C is not a size field | data-params.pe.py rec for the 8 wave-1 classes, e.g. 0x027CD718 AAFilterSettings; +0x2C = 0x7FFF7FFF in all 8 | VERIFIED-PROBE |

| DATA_PARAMS-034 | BallJointCommonData record 0x02799FC8 id 460DD209 parent BB96607D ManagedObject size 0x30 factory 0x006E22D0 and FUN_006e22d0 is the ctor itself (installs PTR_FUN_01e648a0 and zeroes +0x04 +0x10 +0x14 +0x18 +0x1C) | data-params.pe.py rec + part_00034.c:2251-2268 | VERIFIED-DECOMP |
| DATA_PARAMS-035 | BallJointCommonData vtable 0x01E648A0 is 14 slots: the raw walk after slot13 0x017591A0 continues with 0x3F5E9BD4 0x3F933333 then the ASCII string AvoidanceSystemU so there is no next table head, it is a code-gap edge | data-params.pe.py dword 0x01E648A0 20 | VERIFIED-PROBE |
| DATA_PARAMS-036 | BallJointCommonData ctor defaults are +0x20 = &DAT_04dd5f8c (empty refcounted handle sentinel) +0x18 = 0xc11cf5c3 = -9.81f +0x24 = 0.25f +0x28 = -1.0f | part_00034.c:2256-2267 | VERIFIED-DECOMP |
| DATA_PARAMS-037 | BallJointCommonData slot 2 FUN_006e0280 loads exactly 0x18 bytes: four dwords into +0x10..+0x1C then +0x24 and +0x28 and it binds the handle at +0x20 with FUN_009fc0b0(0x891043d5,this+0x20,PTR_PTR_027989b0) so the object is a joint constraint record with one external resource | part_00034.c:528-550 | VERIFIED-DECOMP |
| DATA_PARAMS-038 | BallJointCommonData slot 0 FUN_006e0300 LOCK-decrements the counter at [handle+8] and frees via FUN_00a0c160 when it hits 0 then chains FUN_009ee2a0 while slot 7 FUN_006e0350 does the same release and restores &DAT_04dd5f8c before FUN_009f2eb0 | part_00034.c:555-578 + part_00034.c:583-603 | VERIFIED-DECOMP |
| DATA_PARAMS-039 | BerserkParams record 0x02A48E28 id 91F44CAC parent 4F4D2620 PushExclusiveReactionParams size 0x64 factory 0x01991380 and FUN_01991380 is a one-line forwarder to the real ctor FUN_0198be20 | data-params.pe.py rec + part_00222.c:5046-5051 + part_00222.c:790-811 | VERIFIED-DECOMP |
| DATA_PARAMS-040 | BerserkParams slot 16 0x0197A5B0 is mov eax,0x876410C5 ret and 0x876410C5 = crc32(CLBerserk) so it is the same params-to-entity-class tag pattern as AvoidVehicleParams slot 16 | bdis 0x197A5B0 + zlib.crc32(CLBerserk) | VERIFIED-DECOMP |
| DATA_PARAMS-041 | BerserkParams is 19 slots and its parent table 0x0270B0F8 holds 0x00F17A13 (the shared pure-virtual placeholder) in slot 16 so the class-id getter is filled in only by concrete reaction-params subclasses; the parent also owns slot 14 state accessor 0x0197A5F0 and slot 3 base clone 0x019913C0 which BerserkParams reuses chain-wise | data-params.pe.py dword 0x0270B1F8 22 + dword 0x0270B0F8 20 | VERIFIED-PROBE |
| DATA_PARAMS-042 | BerserkParams ctor FUN_0198be20 installs base head 0x0270b0f8 sets +0x44 = &DAT_04dd5f8c +0x48 = 0 +0x4C = 10 then overrides +0x4C = 8 byte +0x38 = 1 byte +0x3D = 1 byte +0x60 = 0 and creates two sub-objects with FUN_014b5f30 before installing its own head 0x0270b1f8 | part_00222.c:790-811 | VERIFIED-DECOMP |
| DATA_PARAMS-043 | BerserkParams carries exactly one own byte: slot 2 FUN_01986c80 reads a single byte into +0x60 after FUN_0197d160 and slot 3 FUN_01995110 clones via PTR_PTR_02a42070 then copies only +0x60 | part_00221.c:8848-8860 + part_00222.c:8548-8558 | VERIFIED-DECOMP |
| DATA_PARAMS-044 | BlobSettings record 0x028E2638 id D62B00DA parent DD4B9F35 WorldComponent size 0xB0 factory 0x011BF240 which is a one-line forwarder to ctor FUN_011b3240 | data-params.pe.py rec + part_00135.c:15577-15582 | VERIFIED-DECOMP |
| DATA_PARAMS-045 | BlobSettings vtable 0x0269E348 is 25 slots: the head at +0x64 (0x0269E3AC) is installed by its own slot0 FUN_011abb70 and its ctor FUN_011b3490 belongs to a different class so the walk past index 24 belongs to that class; the descriptor-getter boundary also lands at 25 | vt.py --class BlobSettings + data-params.pe.py dword 0x0269E348 30 + who.py 0x0269E3AC --all | VERIFIED-PROBE |
| DATA_PARAMS-046 | BlobSettings ctor FUN_011b3240 sets 30+ tuning values the first of which are +0x10 = 100 +0x14 = 10 +0x18 = 12.0f +0x1C = 0.5f +0x20 = 20.0f +0x24 = 20 +0x28 = 10 +0x34 = 5 and it also writes the global _DAT_0275a480 = 10 | part_00135.c:5249-5304 | VERIFIED-DECOMP |
| DATA_PARAMS-047 | BlobSettings slot 2 FUN_011ab300 deserializes a fixed 0x70-byte record (it bounds-checks remaining against 0x70) into +0x10..+0x9C with a packed bitfield at +0x6C (bit0 bit1 then a u16 width) and bytes at +0xA0..+0xA4 | part_00134.c:8573-8650 | VERIFIED-DECOMP |
| DATA_PARAMS-048 | BlobSettings slot 3 FUN_011ab4f0 is a field-by-field deep clone allocating via FUN_00a38120(PTR_PTR_028debac) and copying every dword up to +0x9C plus bytes +0xA0..+0xA4 and item +0x18 last; it also re-copies the global byte DAT_02abe4c8+0x3b4 | part_00134.c:8671-8728 | VERIFIED-DECOMP |
| DATA_PARAMS-049 | BlobStrategyParams record 0x029A8520 id 68882CCC parent SpawnStrategyParams 9CC95FE9 (record 0x0277D070 size 0xC) which chains to SpawningSpecParams B8AAA369 and EntitySpecificationParam 8486CA8E; size 0x1C factory 0x01591D50 = the ctor | data-params.pe.py rec BlobStrategyParams + part_00178.c:10744-10754 | VERIFIED-DECOMP |
| DATA_PARAMS-050 | BlobStrategyParams vtable 0x026D5F38 is 20 slots: the next head 0x026D5F88 sits at +0x50 and its slot0 dtor FUN_01591ea0 installs it while this class's own dtor is 0x01591d80 | vt.py --class BlobStrategyParams + part_00178.c:10831-10842 | VERIFIED-PROBE |
| DATA_PARAMS-051 | BlobStrategyParams holds three dwords +0x0C = 0 +0x10 = 4 +0x14 = 1 +0x18 = 0; slot 2 FUN_01591d00 reads two dwords into +0x10 and +0x14 and slot 3 FUN_01591db0 clones via PTR_PTR_029a4e68 copying +0x10 +0x14 +0x18 | part_00178.c:10744-10754 + 10725-10739 + 10775-10787 | VERIFIED-DECOMP |
| DATA_PARAMS-052 | BlobStrategyParams slot 5 FUN_015881c0 returns the descriptor PTR_PTR_029a4e68 which is the same descriptor its clone slot allocates from - no crc32 class-id slot in this class | part_00178.c:3691-3695 | VERIFIED-DECOMP |
| DATA_PARAMS-053 | BoardgameSharedData record 0x02A79338 id F1ECA762 parent BB96607D ManagedObject size 0x3C factory 0x01AE67D0 | data-params.pe.py rec 0x02A79338 (id F1ECA762, parent BB96607D, size 0x3C, factory 0x01AE67D0) | VERIFIED-PROBE |
| DATA_PARAMS-054 | BoardgameSharedData vtable 0x0271A718 is 14 slots - identical in shape to BallJointCommonData including the ret-1 tail slot 13 0x017591a0 - and the walk ends on the ASCII string ::Engine::DL at +0x38 | data-params.pe.py dword 0x0271A718 17 | VERIFIED-PROBE |
| DATA_PARAMS-055 | BoardgameSharedData ctor FUN_01ad7c80 defaults +0x18 = 4 +0x1C = 10.0f +0x20 = 2 +0x24 = 6 +0x28 = 1.0f +0x2C = 0.8f +0x30 = 5.0f and pre-sizes the element array at +0x10 to 4 entries of 0x24 bytes (u16 count at +0x16) via FUN_01ad3c80 | part_00235.c:33988-34016 | VERIFIED-DECOMP |
| DATA_PARAMS-056 | BoardgameSharedData dtor FUN_01ad27e0 destroys elements [base,+0x16*0x24) with FUN_01ac98e0 and returns the block to the DAT_02ac40f0 allocator under flag bits of +0x14 (bit30) and +0x38 (bit31), plus the same treatment for the pointer at +0x34 | part_00235.c:29858-29880 | VERIFIED-DECOMP |
| DATA_PARAMS-057 | BoardgameSharedData slot 3 FUN_01ad7d60 is a real deep clone (alloc PTR_PTR_02a757e0, copy +0x08 sub-object with FUN_00a275a0, resize the array with FUN_01ad3c80, then copy 0x24-stride elements with FUN_00a275c0) | part_00235.c:34021-34052 | VERIFIED-DECOMP |
| DATA_PARAMS-058 | BuildingSaveData record 0x02939868 id 67D9EE97 has parent 0x00000002 (root, no parent) size 0xC factory 0x0136A550 and its record +0x1C word is 0x00100000 not a size (cf DATA_PARAMS-033); BuildingsSaveData 0x029398C8 has the same +0x1C = 0x00100000 | data-params.pe.py rec BuildingSaveData 0x02939868 and BuildingsSaveData 0x029398C8 (both +0x1C = 0x00100000) | VERIFIED-PROBE |
| DATA_PARAMS-059 | BuildingSaveData slot 1 FUN_0134ceb0 is the save writer and it names its own chunk: FUN_00a51370(BuildingSaveData,0,0x67d9ee97,this) then writes the +0x04 handle under key 0x1ebe2539 and the byte +0x08 - the literal string and id in code match the record id | part_00152.c:2412-2426 | VERIFIED-DECOMP |
| DATA_PARAMS-060 | BuildingSaveData layout is vtable +0x04 refcounted handle (default &DAT_04dd5f8c) +0x08 byte; slot 2 FUN_013596a0 is the loader (bounds-check 10 bytes, FUN_009f55c0(0x1ebe2539,this+4,PTR_PTR_02932f10) then one byte) and slot 3 FUN_013596f0 the clone | part_00153.c:2462-2474 + 2479-2491 + part_00154.c:1654-1661 | VERIFIED-DECOMP |
| DATA_PARAMS-061 | BuildingSaveData vtable 0x026B58CC is 8 slots - the head 0x026B58EC at +0x20 is a second save-chunk class whose slot0 FUN_01362590 installs it - so all save-chunk classes in this region use an 8-slot load/save/clone template | vt.py --class BuildingSaveData + part_00153.c:10308-10331 | VERIFIED-PROBE |
| DATA_PARAMS-062 | BuildingsSaveData record 0x029398C8 id A28CBBAB parent root size 0x14 factory 0x01383CF0 and slot 1 FUN_0136f780 writes chunk FUN_00a51370(BuildingsSaveData,0,0xa28cbbab,this) - again the class id literal matches the record id | data-params.pe.py rec + part_00154.c:5392-5508 + part_00155.c:2565-2572 | VERIFIED-DECOMP |
| DATA_PARAMS-063 | BuildingsSaveData holds two parallel 4-byte-element arrays: base +0x04 with u16 count at +0x0A and base +0x0C with u16 count at +0x12; slot 2 FUN_0136a570 grows and zero-fills both (FUN_0040e330) then rebuilds each element (FUN_009fdb00) | part_00154.c:1666-1701 | VERIFIED-DECOMP |
| DATA_PARAMS-064 | BuyableBuildingUpgradeRuleParams record 0x0291A380 id A066EAC4 parent B7FBBCF8 AbstractUpgradeRuleParams (record 0x029D70F0 size 4 factory 0 whose +0x0C is the ASCII name string 0x026E1D20) size 0x60 factory 0x012C2F60 = ctor FUN_012c2f60 which chains FUN_0169daa0 and builds three sub-objects | data-params.pe.py rec + str 0x026E1D20 + part_00146.c:1376-1385 | VERIFIED-DECOMP |
| DATA_PARAMS-065 | BuyableBuildingUpgradeRuleParams vtable 0x026AC5A0 is 19 slots (head 0x026AC5EC at +0x4C) and unlike the AbstractWorldUpgradeRuleSettings family its slots 14..18 are five real overrides 0x011567E0 0x010AA190 0x012B4120 0x012B40F0 0x012DE120: slot 17 forwards to vt[14] slot 16 returns vt[15] only when vt[14] is false and slot 18 appends vt[15] to an array | vt.py --class BuyableBuildingUpgradeRuleParams + bdis 0x12b40f0 and 0x12b4120 + part_00147.c:14028-14056 | VERIFIED-DECOMP |
| DATA_PARAMS-066 | BuyableBuildingUpgradeRuleParams stores two sub-objects at +0x04 and +0x24 (descriptors 0x029161C8 and 0x029161CC) plus a third copied block at +0x44: slot 2 FUN_012b4070 resets the first two via FUN_009fba00 and slot 3 FUN_012c2fe0 clones via PTR_PTR_029161D4 copying +0x04 +0x24 +0x44 | part_00145.c:3081-3090 + part_00146.c:1409-1421 | VERIFIED-DECOMP |
| DATA_PARAMS-067 | BlobSettings slot 14 FUN_011AB6B0 is the apply-to-globals hook: it writes DAT_0275A47C = this+0x10 and DAT_0275A480 = (this+0xAC == -1 ? this+0x14 : this+0xAC) then returns 4, so the crowd-blob runtime reads its two tuning values from those globals and the ctor write _DAT_0275a480 = 10 restates the +0x14 default | bdis 0x11AB6B0 + part_00135.c:5300 | VERIFIED-DECOMP |

## Data layouts (evidence only)
| type | offset | field | size | write site | read site | grade |
|---|---|--:|---|---|---|---|
| `AAFilterSettings` | +0x04 | PostEffect enabled byte | 1 | `FUN_0064c230` (slot 9) part_00027.c:1355 | `FUN_00848760` (`mov al,[ecx+4]`) | DECOMP |
| `AAFilterSettings` | +0x08 | int mode, default 3 | 4 | `FUN_008486b0` part_00049.c:14382 | `FUN_0084c6c0` (slot 2) | DECOMP |
| `AAFilterSettings` | +0x0C..+0x34 | 11 float/dword tuning values, ctor defaults 0.0005 100.0 0.0005 1000.0 0.5 0.25 1.0 1 0.0005 0.2 30.0 | 0x2C | `FUN_008486b0` | slot 2 reads all 11 | DECOMP |
| `AAFilterSettings` | +0x38..+0x3b | 4 bytes, +0x38 default 1 | 4 | `FUN_008486b0` | clone copies them | DECOMP |
| `AODataPackage` | +0x08 | dword copied by clone via `FUN_00a2b6c0` | 4 | clone `FUN_008ec0f0` | - | DECOMP |
| `AODataPackage` | +0x0C | sub-object (descriptor `PTR_PTR_027de34c`) | ? | slot 2 `FUN_008ebeb0` | dtor/read | DECOMP |
| `AODataPackage` | +0x10 / +0x14 / +0x18 | array base / count / flag word of 0x70-byte elements | 0xC | ctor `FUN_008ec030` zeroes +0x04/+0x08 only | dtor `FUN_008ebe40` | DECOMP |
| `AssassinAmbienceRegionCellData` | +0x08 / +0x0C | two floats, slot 16 returns the max | 8 | slot 2 `FUN_0194bb10` (sub-object `+0x08`) | `FUN_019450f0` | DECOMP |
| `AssassinAmbienceRegionCellData` | +0x164 / +0x16A | element array base / u16 count; each element's +0x10 gets `this` | 4 + 2 | ctor `FUN_0195f900` | dtor `FUN_01958cb0` | DECOMP |
| `AssassinAmbienceRegionCellData` | +0x180 / +0x1A0 | two refcounted shared handles (&DAT_04dd5f8c), refcount at +4 | 4 each | ctor `FUN_0195f900` | dtor LOCK-dec | DECOMP |
| `AssassinAmbienceRegionCellData` | +0x16C / +0x170 | array base / flag word (bit15 = do not free) | 8 | dtor reads | dtor `FUN_01958cb0` | DECOMP |
| `AssassinAmbienceRegionCellData` | +0x1D0 | embedded delegate: vtable &PTR_LAB_0270894c, owner +0x1D4, callback FUN_01955350 +0x1D8 | 0xC | ctor + `FUN_00796370` | slot 7 `FUN_01958d70` | DECOMP |
| `AssassinFilterSettings` | +0x04 | PostEffect enabled byte | 1 | `FUN_008845a0` (slot 9) | `FUN_00848760` | DECOMP |
| `AssassinFilterSettings` | +0x08 / +0x0C | floats 0.8f / 1.3f | 8 | ctor `FUN_008846c0` part_00051.c:5422 | slot 2 `FUN_00884650` | DECOMP |
| `AssassinFilterSettings` | +0x10..+0x1C | vec4 RGBA tint (0.7019 0.7804 0.8868 1.0), descriptor `PTR_PTR_027d63f4` | 0x10 | ctor | slot 2 / clone | DECOMP |
| `AssassinFilterSettings` | +0x20 | dirty flag, set by ctor clone and the +0x04 setter | 1 | `FUN_008845a0` | - | DECOMP |
| `AvoidVehicleParams` | +0x4C / +0x50 | state/mode words; +0x4C default 5, 10 is the sentinel meaning use +0x4C | 8 | ctor `FUN_0162d220` | slot 14 `FUN_0197a5f0` | DECOMP |
| `AvoidVehicleParams` | +0x60 | float 2.0f, the only own field beyond the 0x60-byte parent | 4 | ctor / slot 2 | slot 3 clone copies it | DECOMP |
| `BallJointCommonData` | +0x10..+0x1C | four dwords (vec4); default only +0x18 = -9.81f | 0x10 | ctor `FUN_006e22d0` | slot 2 / slot 3 | DECOMP |
| `BallJointCommonData` | +0x20 | refcounted handle, default `&DAT_04dd5f8c`, refcount at +8; resource key `0x891043d5` | 4 | slot 2 `FUN_006e0280` (`FUN_009fc0b0`) | slot 0 dtor / slot 7 | DECOMP |
| `BallJointCommonData` | +0x24 / +0x28 | 0.25f / -1.0f tuning dwords | 8 | ctor | slot 3 clone | DECOMP |
| `BerserkParams` | +0x4C | state/mode word, base sets 10, this class 8 (10 = "use +0x4C" per the shared accessor `FUN_0197a5f0`) | 4 | `FUN_0198be20` part_00222.c:790 | slot 14 (inherited) | DECOMP |
| `BerserkParams` | +0x60 | one own byte (0 default), the class's only added field | 1 | ctor / slot 2 | slot 3 clone | DECOMP |
| `BlobSettings` | +0x10..+0x9C | 36 settings dwords (100, 10, 12.0f, 0.5f, 20.0f, 20, 10, ... 0x7f7fffff, -1) | 0x90 | ctor `FUN_011b3240` | slot 2 / slot 3 | DECOMP |
| `BlobSettings` | +0x6C | packed bitfield: bit0, bit1, then u16 widened <<2 | 4 | slot 2 `FUN_011ab300` | slot 3 | DECOMP |
| `BlobSettings` | +0xA0..+0xA4 | 5 bytes copied verbatim by the clone (+0xA2 is a u16 in the ctor) | 5 | ctor / slot 2 | slot 3 | DECOMP |
| `BlobStrategyParams` | +0x0C / +0x10 / +0x14 / +0x18 | 0 / 4 / 1 / 0; +0x10,+0x14 come from the stream | 0x10 | ctor `FUN_01591d50` | slot 2 / slot 3 | DECOMP |
| `BoardgameSharedData` | +0x08 | sub-object (descriptor `PTR_PTR_02a75774`) | ? | slot 2 `FUN_01ac8940` | slot 3 clone | DECOMP |
| `BoardgameSharedData` | +0x10 / +0x14 / +0x16 | element array base / flag word / u16 count, stride 0x24 | 0xA | ctor pre-sizes 4 | dtor `FUN_01ad27e0` | DECOMP |
| `BoardgameSharedData` | +0x18..+0x30 | 4 / 10.0f / 2 / 6 / 1.0f / 0.8f / 5.0f board rule tuning | 0x1C | ctor `FUN_01ad7c80` | - | DECOMP |
| `BoardgameSharedData` | +0x34 / +0x38 | second owned pointer / flag word (bit31 = free) | 8 | - | dtor | DECOMP |
| `BuildingSaveData` | +0x04 | refcounted handle under key `0x1ebe2539`, default `&DAT_04dd5f8c` | 4 | ctor `FUN_0136a550` | slot 1 save / dtor | DECOMP |
| `BuildingSaveData` | +0x08 | one byte of per-building state | 1 | ctor | slot 1 save / slot 2 load | DECOMP |
| `BuildingsSaveData` | +0x04 / +0x0A | array base / u16 count of 4-byte ids | 6 | slot 2 `FUN_0136a570` | slot 1 save | DECOMP |
| `BuildingsSaveData` | +0x0C / +0x12 | second array base / u16 count | 6 | slot 2 | slot 1 save | DECOMP |
| `BuyableBuildingUpgradeRuleParams` | +0x04 / +0x24 / +0x44 | three sub-objects (descriptors 0x029161C8, 0x029161CC, and the +0x44 block) | 0x60 | slot 2 resets the first two | slot 3 clone | DECOMP |

## Class notes (wave 1)

Record dumps: `py "bf-coop\subsystem-re\data\data-params.pe.py" rec <Class>` (static PE read; the record's
`+0x0C` name pointer must hash to the id at `+0x14`, so a hit is self-validating — ENGINE-FACTS E7).
Full registry dump: `recs` -> `data/data-params.records.tsv` (2,335 records).

**Family-wide slot template found in wave 1** (holds for all 8 classes read so far):
`[0]` deleting dtor (stores own head, chains the base dtor) · `[1]` base-class init (`FUN_009f0ab0` for
ManagedObject-derived, `0x01243a70` = `ret` for root/PostEffect ones) · `[2]` read-from-stream (reader ctx:
cursor at `+0x14`, end at `+0x18`, bounds-checked with `FUN_009f0990`) · `[3]` clone/alloc
(`FUN_00a38120(PTR_PTR_<descriptor>, ctx)`) · `[4]` `ret` · `[5]` **type-descriptor getter**
(`mov eax,[global]; ret`) · `[6]` `return 0` · `[7]` resource-release/propagate · `[8]`,`[9]` `ret` ·
`[10]` `return 0` · `[11]` `ret` · `[12]` `return 0` · `[13]` `return 1` · `[14]`,`[15]` `ret` ·
`[16]` float/enum accessor. The recurring stubs are `FUN_01243a70` (ret), `FUN_006c7780` (ret 0),
`FUN_0169eb60` (ret 0), `FUN_017591a0` (ret 1), `FUN_01426100`/`FUN_01426140` (ret), `FUN_006dda60`
(`jmp 0x1426100`), `FUN_00848760` (`mov al,[ecx+4]; ret`).

### Class AAFilterSettings
An anti-aliasing filter **parameter block** (PostEffect-derived post-processing settings), not an operator.
- record `0x027CD718`: id `DC99D93F`, parent `E3B2F767` = crc32("PostEffect") (record `0x027E2DD0`,
  size 8, **no parent** — root), size `0x3C`, factory `0x0084ACB0` -> `FUN_0084acb0` = `FUN_008486b0`.
- vtable `0x01E7D770`, **11 slots** (descriptor-getter boundary 11 AND the next head `0x01E7D79C` whose
  slot0 `FUN_0084ae30` installs it agree).
- owner/ctors: `FUN_008486b0` (part_00049.c:14382) default ctor, `FUN_00848780` (14420) vptr-only ctor,
  `FUN_0084acc0` (16343) deleting dtor (chains `FUN_009033a0` = PostEffect dtor, which installs the
  unregistered base table `0x02593798`). No static consumers: reached only through the record factory.
- state: `+0x04` PostEffect enabled byte · `+0x08` int mode = 3 · floats `+0x0C` 0.0005, `+0x10` 100.0,
  `+0x14` 0.0005, `+0x18` 1000.0, `+0x1C` 0.5, `+0x20` 0.25, `+0x24` 1.0, `+0x2C` 0.0005, `+0x30` 0.2,
  `+0x34` 30.0 · `+0x28` dword 1 · bytes `+0x38` 1, `+0x39`/`+0x3a`/`+0x3b` 0.
- slots: [2] `FUN_0084c6c0` (17654) reads 11 dwords into `+0x08..+0x30`; [3] `FUN_0084acf0` (16359)
  clones via `FUN_00a38120(PTR_PTR_027c2360)` and copies `+0x08..+0x3b`; [5] `0x008486a0`
  `mov eax,[0x27c2360]; ret`; [9] `FUN_0064c230` = setter of keyed-managed-object byte at `+0x04`;
  [10] `FUN_00848760` = getter of the same byte.

### Class AODataPackage
A **package of ambient-occlusion data entries**: a vector of 0x70-byte elements plus one sub-object.
- record `0x027DED98`: id `489B9085`, parent `BB96607D` = ManagedObject (record `0x027F3220`, size 8),
  size `0x1C`, factory `0x008EC030` = `FUN_008ec030` (part_00054.c:10441), i.e. the ctor *is* the factory.
- vtable `0x01E83A54`, **14 slots** — walk ends on the ASCII string `CompiledResource` at `0x01E83A8C`
  (`706D6F43 64656C69 6F736552 65637275`), so this is a real end, not an over-read.
- state: `+0x04` 0 · `+0x08` dword (clone slot copies it via `FUN_00a2b6c0`) · `+0x0C` sub-object
  (descriptor `PTR_PTR_027de34c`) · `+0x10` element base / `+0x14` count / `+0x18` flag word of a
  0x70-stride array (descriptor `PTR_PTR_027de348`).
- slots: [0] `FUN_008ebe40` (10311) frees `[base, base+count*0x70)` when `+0x18` bit31 is set and returns
  the block to the allocator behind `DAT_02ac40f0` when bit30 is set (classic refcounted vector);
  [2] `FUN_008ebeb0` (10334) rebuilds sub-object + every element; [3] `FUN_008ec0f0` (10486) real clone
  (`FUN_00a38120(PTR_PTR_027de3b8)`, array copy `FUN_00a275c0` stride 0x70); [5] `0x008e7430`
  `mov eax,[0x27de3b8]; ret`.

### Class AbstractWorldUpgradeRuleSettings
**Abstract base of the upgrade-rule params family** (children `BuyableBuildingUpgradeRuleParams`,
`CaravanUpgradeRuleParams` are in this same bucket).
- record `0x02A7A0D8`: id `DBC95C7F`, parent `BB96607D` ManagedObject, size `8` (vptr + `+0x04` dword),
  factory `0` -> abstract, never allocated by reflection.
- vtable `0x027194F8`, **19 slots** (getter boundary 19 + head `0x02719544` slot0 `FUN_01a7c620` agree).
- only non-template slots: [0] dtor `FUN_01a7c520` (part_00233.c:1792); [14]..[18] are **five identical
  copies of `0x00F17A13`** (`push [0x4de0320]; call [0x1e3a190]; ...`) — five pure-virtual placeholders
  the concrete subclasses fill in; [35] `FUN_01a92210` (part_00234.c:7888) tests `[this+0xc]+0xb4` flags
  and posts `DAT_04e37764`.
- ctors: `FUN_01a66d00` (part_00232.c:9062) `+0x04=0` + install head; `FUN_01a66d10` (9075) vptr-only /
  base-dtor chain `FUN_009ee2a0`.

### Class AccomplishmentManagerData
An **empty root record** — a name registered for reflection, no data, no factory.
- record `0x02750D38`: id `0286EAC2`, **parent `0x00000002` = no parent**, size `4` (vptr only),
  factory `0` .
- vtable `0x01E44AF0`, **8 slots** (getter boundary 8 + head `0x01E44B10` slot0 `FUN_004820d0` agree).
  [0] `FUN_00481fe0` dtor · [1],[2],[4],[7] no-ops · [3] `FUN_00678550` returns its own argument ·
  [5] `0x00480af0` `mov eax,[0x274f7e0]; ret` · [6] `return 0`.
- the only static references are `FUN_00481fd0` (part_00005.c:18222, vptr-only ctor), `FUN_00480b00`
  (16866, vptr + `FUN_00a1c980` dtor chain) and the dtor → data-only, nothing in gameplay touches it.
  This is the smallest possible shape of the family (8 slots) and a good "what a record class looks like
  with zero fields" specimen.

### Class AmbienceRegionCellData
A **type marker for ambience region cells**: a RegionCellData subclass that adds no fields and only
switches the serialization/descriptor slots.
- record `0x027844C8`: id `D9386B33`, parent `B6F1472B` RegionCellData (record `0x0277A178`, size 8)
  -> `BB96607D` ManagedObject. size `8`, factory `0`.
- vtable `0x01E5AA98`, **17 non-null slots**, then a null dword at index 17 and the next head
  `0x01E5AAE0` at index 18 (slot0 `0x0063A160`, slot1 `0x009f0ab0` = ManagedObject init).
- the parent table `0x01E56BA8` (RegionCellData, also 17 non-null + null, next head `0x01E56BF0`
  CityRegionCellData) has the **identical 17-slot body**, so this class overrides only [2],[3],[5]:
  [2] `FUN_01a75160` -> `FUN_01426140` (ret: nothing to read) · [3] `FUN_008c5c00` -> `FUN_014e6c60` ->
  `FUN_009f0b10(obj,ctx)` (base init only, **no allocation**, unlike a real clone) · [5] `0x00635510`
  `mov eax,[0x27828c0]; ret`.
- inherited non-template slots: [7] `FUN_005b1390` -> `FUN_009f2eb0` = the ManagedObject resource-release
  hook (tests `this+4` against `0x10000000` and `0x3ffff`, part_00064.c:18478); [16] `0x004244b0`
  `fldz; ret` -> returns 0.0f.
- owners: `FUN_00635520` (part_00025.c:14150) ctor = `FUN_005efbe0` (RegionCellData ctor, sets `+0x04=0`
  and installs `0x01E56BA8`) + own head; `FUN_00635540` (14163) and `FUN_00638300` (part_00026.c:413)
  dtors. Registered for streaming/descriptor lookup only.

### Class AssassinAmbienceRegionCellData
The **real payload** of the ambience-cell family: a 0x1E0-byte object with refcounted shared handles,
a back-pointer array and an embedded callback delegate.
- record `0x02A41478`: id `F02FBD93`, parent `D9386B33` AmbienceRegionCellData -> RegionCellData ->
  ManagedObject, size `0x1E0`, factory `0x01964D90` (`FUN_01964d90` part_00220.c:12719 = just
  `FUN_0195f900`).
- vtable `0x02708A70`, **17 slots**: `vt.py` walks 37 because two *unregistered* tables sit immediately
  after it at `+0x44` and `+0x6C` (heads `0x02708AB4` / `0x02708ADC`, getters return `0x02A3BCEC`);
  the descriptor-getter boundary at 17 is the length, and slot17's slot0 `0x01960a50` is another class's
  dtor, so there is no null terminator here (unlike the parent's table).
- ctor `FUN_0195f900` (part_00220.c:8279): calls `FUN_00635520`, installs own head, then
  `+0x180` and `+0x1A0` = `&DAT_04dd5f8c` (two refcounted shared handles, zeroed counts around them),
  `+0x164` = array base with a **u16 count at `+0x16A`**, and every element's `+0x10` is written with
  `this` (**back-pointers**); `+0x1D0` = embedded delegate (vtable `&PTR_LAB_0270894c`, owner `+0x1D4`,
  callback `FUN_01955350` at `+0x1D8`) registered by `FUN_00796370`.
- dtor `FUN_01958cb0` (2650): LOCK-dec `+4` refcount of the handles at `+0x1A0` and `+0x180`, frees the
  array at `+0x16C` when bit15 of `+0x170` is clear, then `FUN_00635540` (base dtor).
- slots: [2] `FUN_0194bb10` (part_00219.c:5228) reads sub-object `+0x08` (descriptor `PTR_PTR_02a3fac8`);
  [3] `FUN_0194bb80` (5251) real clone (`FUN_00a38120(PTR_PTR_02a3faf0)`, `FUN_008c5c00` base init,
  `FUN_00a275a0` copy of `+0x08`); [5] `0x019450e0` getter; [7] `FUN_01958d70` (2692) notifies children
  via `vt[7]` of `+0x10`, `+0x30`, `+0x1C0`, then `FUN_0078c570(+0x1D0)`; [16] `FUN_019450f0`
  (part_00218.c:20875) returns **max(float `+0x08`, float `+0x0C`)** — the family's only float accessor.

### Class AssassinFilterSettings
The **Assassin-vision / Eagle-vision colour filter settings** (PostEffect-derived), sibling of
AAFilterSettings.
- record `0x027D6CD8`: id `661A55D1`, parent `E3B2F767` crc32("PostEffect"), size `0x24`,
  factory `0x008846C0` = `FUN_008846c0` (part_00051.c:5422) — ctor *is* factory.
- vtable `0x01E7FAA0`, **11 slots** (getter boundary 11 + head `0x01E7FACC` slot0 `FUN_008848e0` agree).
- ctor defaults: `+0x04` enabled byte 0 · `+0x08` 0.8f (`0x3f4ccccd`) · `+0x0C` 1.3f (`0x3fa66666`) ·
  **vec4 at `+0x10..+0x1C`** = (0.7019, 0.7804, 0.8868, 1.0) — reads as an RGBA tint · byte `+0x20` = 1
  (**dirty flag**: set again by the slot-9 setter and by clone).
- slots: [2] `FUN_00884650` (5393) reads `+0x08`, sub-object `+0x10` (descriptor `PTR_PTR_027d63f4`),
  `+0x0C`; [3] `FUN_00884790` (5461) clones (`FUN_00a38120(PTR_PTR_027d63fc)`) and forces `+0x20=1`;
  [5] `0x008831e0` `mov eax,[0x27d63fc]; ret`; [9] `FUN_008845a0` (5348) sets the inherited PostEffect
  enabled byte `+0x04` and marks `+0x20=1`; [10] `FUN_00848760` reads `+0x04`.
- owners: `FUN_008846c0` (factory), `FUN_008831f0` (part_00051.c:4195, identical default body),
  `FUN_00883270` (4219, vptr + base dtor `FUN_009033a0`), dtor `FUN_00884750` (5444).

### Class AvoidVehicleParams
A **reaction-params node**: "avoid a vehicle" — the AI reaction that makes a character dodge a moving
carriage/ship, expressed as params + a class-id tag, not as code.
- record `0x029BBA50`: id `3B2DA276`, parent `4F4D2620` PushExclusiveReactionParams (record `0x02A48FA8`,
  size `0x60`), size `0x64`, factory `0x0162D220` = `FUN_0162d220` (part_00185.c:1750).
  Full chain: `ReactionParams` `9A43F230` (`0x026CB760`) -> `PushStateChartParams` `951B2BBA`
  (`0x0268E288`) -> `PushExclusiveReactionParams` (`0x0270B0F8`) -> **AvoidVehicleParams**.
- vtable `0x026DC3C0`, **19 non-null slots** + null at 19, next head `0x0162D350` at index 20 — exactly
  the parent's 19-slot shape, so this class mostly overrides behaviour, not layout.
- ctor `FUN_0162d220`: base ctor `FUN_01986d70`, `+0x4C = 5`, `+0x60 = 2.0f` (after `FUN_010edfd0`).
  dtor `FUN_0162d260` (part_00185.c:1765).
- slots: [2] `FUN_0162d1e0` (1733) reads one dword into `+0x60`; [3] `FUN_0162d290` (1781) real clone
  (`FUN_00a38120(PTR_PTR_029b5b64)`, base clone `FUN_019913c0`, copy `+0x60`); [5] `0x0162a050`
  `mov eax,[0x29b5b64]; ret`; **[16] `0x0162a110` `mov eax,0xBBD924B5; ret` = crc32("CLAvoidVehicle")**
  — the params block names the entity class it applies to by class id (ENGINE-FACTS E7); [14]
  `FUN_0197a5f0` returns `+0x50` unless it is 10, then `+0x4C` (default 5) — a state/mode selector;
  [8] `FUN_0162a060` (part_00184.c:27072) the applicability predicate: `FUN_014c3c90` then component
  lookups `vt[0x48]` for type `0x11` and type `0`, testing `vt[0x89c]/[0x8a4]/[0x328]/[0x32c]`;
  [9] `FUN_01638200` (part_00185.c:10471) allocates a 0x60-byte params object, copies `+0x60 -> +0x5C`
  and pushes it through `FUN_0197d230`; [11] `FUN_0170f780` (part_00193.c:28446) calls own `vt[0x34]`
  then `FUN_006f5f70` and posts `DAT_02ac0c1c`.

## Class notes (wave 2)

### Class BallJointCommonData
**A physics ball-joint constraint record** (ManagedObject-derived, 0x30 bytes) that carries one external
resource handle.
- record `0x02799FC8`: id `460DD209`, parent `BB96607D` ManagedObject, size `0x30`, factory `0x006E22D0`
  = the ctor itself (`FUN_006e22d0`, part_00034.c:2251).
- vtable `0x01E648A0`, **14 slots**: after slot 13 (`0x017591A0`) the walk hits `0x3F5E9BD4` (0.87f),
  `0x3F933333` (1.15f) and then the ASCII string `AvoidanceSystemU`, so 14 is the real end (a code-gap
  edge, not a table head).
- fields: `+0x10..+0x1C` vec4 (default only `+0x18 = -9.81f`), `+0x20` refcounted handle
  (`&DAT_04dd5f8c` empty sentinel, refcount at `handle+8`), `+0x24 = 0.25f`, `+0x28 = -1.0f`.
- slots: [0] `FUN_006e0300` (555) dec-and-free of the handle then base dtor `FUN_009ee2a0`; [2]
  `FUN_006e0280` (528) reads 0x18 bytes and binds the handle with
  `FUN_009fc0b0(0x891043d5, this+0x20, PTR_PTR_027989b0)`; [3] `FUN_006de480` (part_00033.c:13161)
  clone via `PTR_PTR_027989c0`, handle copy `FUN_00a2d870`; [5] `0x006DD170` `mov eax,[0x27989c0]`; [7]
  `FUN_006e0350` (583) release + restore sentinel. No crc32 class-id slot.
- owners: ctor-as-factory plus `FUN_006e91d0` (part_00034.c:7490) which allocates a 0x30-byte copy
  (`FUN_004061f0(0x30,0x10,...)`) and walks scene nodes to produce one.

### Class BerserkParams
**The "go berserk" AI reaction params** — sibling of `AvoidVehicleParams`, same 0x64-byte shape.
- record `0x02A48E28`: id `91F44CAC`, parent `4F4D2620` PushExclusiveReactionParams (0x60), size `0x64`,
  chain `ReactionParams` -> `PushStateChartParams` -> `PushExclusiveReactionParams` -> **BerserkParams**.
- vtable `0x0270B1F8`, **19 slots** (slot 19 onward is UTF-16 text). Parent table `0x0270B0F8` is also 19,
  so this class only overrides [0],[2],[3],[16].
- **[16] `0x0197A5B0` `mov eax,0x876410C5; ret` = crc32("CLBerserk")** — the same
  "params block names its entity class by id" pattern as `AvoidVehicleParams` (E7). The base keeps
  `0x00F17A13` (shared pure-virtual placeholder) in that slot.
- ctor `FUN_0198be20` (part_00222.c:790): base `FUN_010433b0` -> `0x0270b0f8`, `+0x44 = &DAT_04dd5f8c`,
  `+0x48 = 0`, `+0x4C = 10` -> later **8**, bytes `+0x38 = 1`, `+0x3D = 1`, `+0x60 = 0`, own head last.
- state: only `+0x60` (1 byte) — slot 2 `FUN_01986c80` reads it; slot 3 `FUN_01995110` clones
  (`PTR_PTR_02a42070`, base clone `FUN_019913c0`) and copies it.

### Class BlobSettings
**The crowd-blob tuning block** (WorldComponent-derived, 0xB0 = 176 bytes, 36 settings dwords) — the
largest and most field-dense class read so far.
- record `0x028E2638`: id `D62B00DA`, parent `DD4B9F35` WorldComponent (0x10) -> ManagedObject, size
  `0xB0`, factory `0x011BF240` = `FUN_011b3240`.
- vtable `0x0269E348`, **25 slots** — the next head `0x0269E3AC` at `+0x64` is a *different* class
  (its own slot0 `FUN_011abb70` installs it, its ctor is `FUN_011b3490`), and the descriptor-getter
  boundary also lands at 25. `vt.py` walks 200 because the following tables are packed with no nulls.
- ctor `FUN_011b3240` (part_00135.c:5249) defaults: `+0x10 = 100`, `+0x14 = 10`, `+0x18 = 12.0f`,
  `+0x1C = 0.5f`, `+0x20 = 20.0f`, `+0x24 = 20`, `+0x28 = 10`, `+0x2C = 0.34f`, ... `+0x6C` bitfield,
  `+0x94 = 0x7f7fffff`, `+0xAC = -1`, and it writes the global `_DAT_0275a480 = 10`.
- slots: [2] `FUN_011ab300` (8573) deserializes a fixed **0x70-byte** record into `+0x10..+0x9C`
  (bounds-check `+0x70`); [3] `FUN_011ab4f0` (8671) field-by-field clone (`PTR_PTR_028debac`, also
  re-copies global `DAT_02abe4c8+0x3b4`); [5] `0x011A26A0` returns descriptor `0x028DEBAC` (same
  descriptor as the clone); **[14] `0x011AB6B0` is the "apply to globals" slot**: `DAT_0275A47C =
  this+0x10` and `DAT_0275A480 = (this+0xAC != -1) ? this+0xAC : this+0x14`, then `ret 4` — i.e. the crowd
  blob system reads its two tuning values out of these two globals, and the ctor's own write of
  `_DAT_0275A480 = 10` is the same value as its `+0x14` default.

### Class BlobStrategyParams
**The blob spawn-strategy params** — four dwords, one of the thinnest classes in the bucket.
- record `0x029A8520`: id `68882CCC`, parent `9CC95FE9` SpawnStrategyParams (0xC) -> `B8AAA369`
  SpawningSpecParams -> `8486CA8E` EntitySpecificationParam. size `0x1C`, factory `0x01591D50` = ctor.
- vtable `0x026D5F38`, **20 slots** (next head `0x026D5F88` at `+0x50`, dtor `FUN_01591ea0`).
- ctor `FUN_01591d50` (part_00178.c:10744): base `FUN_00609240`, `+0x0C = 0`, `+0x10 = 4`, `+0x14 = 1`,
  `+0x18 = 0`.
- slots: [2] `FUN_01591d00` reads `+0x10`,`+0x14`; [3] `FUN_01591db0` clones (`PTR_PTR_029a4e68`,
  base clone `FUN_0060a6e0`) and copies all three; [5] `FUN_015881c0` returns descriptor
  `PTR_PTR_029a4e68` (no crc32 slot).

### Class BoardgameSharedData
**Shared rule data for the tavern board game** — a 0x3C-byte record with a 0x24-stride element array.
- record `0x02A79338`: id `F1ECA762`, parent `BB96607D` ManagedObject, size `0x3C`, factory `0x01AE67D0`.
- vtable `0x0271A718`, **14 slots** — the exact same 14-slot shape as `BallJointCommonData` (ending
  `0x017591a0`, then the ASCII string `::Engine::DL`), a good second witness for the 14-slot template.
- ctor `FUN_01ad7c80` (part_00235.c:33988): `+0x04 = 0`, `+0x18 = 4`, `+0x1C = 10.0f`, `+0x20 = 2`,
  `+0x24 = 6`, `+0x28 = 1.0f`, `+0x2C = 0.8f`, `+0x30 = 5.0f`, array at `+0x10` pre-sized to 4 x 0x24.
- slots: [0] `FUN_01ad76a0` -> dtor `FUN_01ad27e0` (29858) frees elements `[base,base+count*0x24)` and
  the block at `+0x34`; [2] `FUN_01ac8940` (part_00235.c:22410) rebuilds `+0x08` and every element; [3]
  `FUN_01ad7d60` (34021) real deep clone; [5] `0x01A66970` returns descriptor `0x02A757E0`.

### Class BuildingSaveData
**The per-building save-game chunk** — the first class in this bucket whose slot 1 writes the save file
and whose own name/id appear as literals inside the code.
- record `0x02939868`: id `67D9EE97`, **parent `0x00000002` (root)**, size `0xC`, factory `0x0136A550`
  = ctor (`FUN_0136a550`: vtable + `+0x04 = &DAT_04dd5f8c` + `+0x08 = 0`). Record `+0x1C` is `0x00100000`
  here and in `BuildingsSaveData` — not a size (cf DATA_PARAMS-033).
- vtable `0x026B58CC`, **8 slots**; the head `0x026B58EC` at `+0x20` is a *second* save-chunk class.
- slots: [1] `FUN_0134ceb0` (part_00152.c:2412) **save**: `FUN_00a51370("BuildingSaveData",0,0x67d9ee97,
  this)` then the handle under key `0x1ebe2539` and the byte; [2] `FUN_013596a0` (part_00153.c:2462)
  **load** (bounds-check 10 bytes); [3] `FUN_013596f0` clone; [5] `0x0134CF20` -> descriptor `0x02932F18`;
  [0] `FUN_01362540` dec-refcount + `FUN_00a1c980`.
- owner: `FUN_0136fbf0` (part_00154.c:5615) is the inline "append one entry" helper — allocates 0xC,
  installs the vtable, refcounts the handle.

### Class BuildingsSaveData
**The container chunk: two parallel arrays of building ids.**
- record `0x029398C8`: id `A28CBBAB`, parent root, size `0x14`, factory `0x01383CF0` (vtable + two
  zeroed arrays via `FUN_00a062a0`).
- vtable `0x026B5FA8`, **8 slots** (next head `0x026B5FC8`).
- slots: [1] `FUN_0136f780` (part_00154.c:5392) **save**: `FUN_00a51370("BuildingsSaveData",0,
  0xa28cbbab,this)` — again the id literal equals the record id; [2] `FUN_0136a570` (part_00154.c:1666)
  grows/zero-fills both arrays (`FUN_0040e330`) and rebuilds each element; [3] `FUN_0137ac10` clone;
  [5] `0x0134CF30` -> descriptor `0x02932F1C`.
- layout: `+0x04` array / `+0x0A` u16 count, `+0x0C` array / `+0x12` u16 count, 4-byte elements.

### Class BuyableBuildingUpgradeRuleParams
**The "buyable building upgrade" rule params** — the concrete subclass that fills the five virtual
placeholders its abstract parent leaves open.
- record `0x0291A380`: id `A066EAC4`, parent `B7FBBCF8` **AbstractUpgradeRuleParams** (record
  `0x029D70F0`, size **4**, factory 0; its name pointer is the string `0x026E1D20`; the name does *not*
  appear in `logs/ai/vt_class_map.txt`, so the abstract base has no registered vtable), size `0x60`,
  factory `0x012C2F60` = ctor `FUN_012c2f60` (part_00146.c:1376) which chains `FUN_0169daa0` and builds
  three sub-objects (`FUN_01655450` x2, `FUN_0165ea20`).
- vtable `0x026AC5A0`, **19 slots** (next head `0x026AC5EC` at `+0x4C`).
- **slots 14..18 are five real overrides** (`0x011567E0`, `0x010AA190`, `0x012B4120`, `0x012B40F0`,
  `0x012DE120`) — this answers the wave-1 probe on the placeholder-by-five pattern, though for
  `AbstractUpgradeRuleParams` rather than `AbstractWorldUpgradeRuleSettings`. Semantics read from code:
  `[17]` `FUN_012b40f0` just calls `vt[0x38]` (=slot 14); `[16]` `FUN_012b4120` returns `vt[15]` only
  when `vt[14]` returns 0 (a fallback predicate chain); `[18]` `FUN_012de120` calls `vt[15]` and appends
  a non-null result to a growable array (`FUN_00a09ab0`, stride 4).
- fields: `+0x04` and `+0x24` sub-objects (descriptors `0x029161C8` / `0x029161CC`) reset by slot 2
  `FUN_012b4070`; clone slot 3 `FUN_012c2fe0` (`PTR_PTR_029161D4`) copies `+0x04`, `+0x24`, `+0x44`.

## Class notes (wave 3)

### Class COMData
**Root-parented 0x50-byte value block with one owned array** -- 8 slots (the smallest template seen in this bucket alongside the save chunks).
- record 0x027456D0: id 9A67179A, parent root, size 0x50, factory 0x0041C200 (the ctor itself; the gamedb index starts this function late, so fn.py reports it as mid-function but bdis 0x1C200 shows the full body).
- vtable 0x01E3FF24, **8 slots**: slot 8 is 0x00417F40 which installs the next head 0x01E3FF44, so the table ends at index 7. Slot 0 0x004198F0 tail-calls the dtor FUN_004172D0.
- ctor FUN_0041C200 (bdis 0x1C200): installs the vtable, zeroes +0x10..+0x2C, +0x30 = &DAT_04dd5f8c (the shared empty-name/refcounted null object), builds an **owned array at +0x3C** with FUN_00a062a0, then +0x34 = 0.0f, +0x38 = 0.0f. The dtor reads +0x3C (release through FUN_0080AC30) and the bitfield at +0x40 (bit 15) -- so the record size 0x50 covers 8 payload dwords + name + array + two floats + flags.
- slots: [2] FUN_0040B9F0 deserializes **0x20 bytes** into +0x10..+0x2C (bounds check +0x20); [3] FUN_0040BA60 clones by allocating a same-class object via PTR_PTR_02743D50 and copying the same 0x20 bytes; [5] 0x004095B0 is mov eax,[0x2743D50]; ret (descriptor getter -> global 0x02743D50); [6] FUN_006C7780 returns 0; [1],[4] FUN_01243A70 and [7] FUN_01426100 are empty stubs.

### Class CaravanUpgradeRuleParams
**The second concrete AbstractUpgradeRuleParams subclass, and the witness that the five-slot rule-query block repeats across subclasses.**
- record 0x02A7A1B8: id 7B5FE507, parent B7FBBCF8 AbstractUpgradeRuleParams, size 0x4C, factory 0x01AC5500 (= ctor FUN_01ac5500, part_00235.c:19794).
- vtable 0x0271A410, **19 slots** with a literal 0x00000000 terminator at index 19 (0x0271A45C) and the next head 0x01ABF5F0 at index 20 -- a rare case where the zero sentinel is unambiguous.
- layout: +0x04 dword, +0x08 pointer array with u16 count at +0x0E (stride 4), sub-object at +0x10 (0x20 bytes, back-pointer stored at +0x34 by slot 9), sub-object at +0x30, reset dword +0x2C.
- slots: [0] FUN_01ABF360 -> dtor FUN_01AAB0E0 (FUN_0165D010/FUN_0164F190 tear down +0x10/+0x30, then base dtor FUN_0169DAB0); [2] FUN_01A920B0 reads one dword into +0x04 then resizes/memsets/reconstructs the array; [3] FUN_01AAB050 deep clone through PTR_PTR_02A76FEC; [5] 0x01A66D20 = mov eax,[0x2A76FEC];ret; [7] FUN_01A7C550 walks the array calling element vt+0x1C then the same on +0x10 and +0x30 (a create/init pass); [9] FUN_01A86530 sets +0x34 = this+0x10 and registers every element, [11] FUN_01A86580 is its exact inverse (clears +0x34 and +0x2C); [10]/[12] are add-ecx-0x30 thunks into the +0x30 sub-object.
- the five-slot block: [14] 0x01A7C5A0 = sete(FUN_0163AEB0(+0x30,+0x10)); [15] 0x01A865D0 = FUN_01684A70(array[0]) or 0; [16] FUN_01A92160 tests slot 17 then +0x10 and returns FUN_01684A70 of array[0] or array[local_8+1]; [17] FUN_01A86640 rejects when +0x10 is empty and local_8 is the last index; [18] FUN_01A98B20 appends slot 15 and every element FUN_01684A70 into a caller-supplied growable array (u16 count at +6).

### Class ChallengeLeaderboardDisplayData
**A 13-slot display-data subclass of LeaderboardDisplayData; useful because it exposes the 13-slot Leaderboard template and the sibling that proves it.**
- record 0x02AACBA8: id AE7302B7, parent 232C6D16 LeaderboardDisplayData (record 0x02AAC908, size 0x28), size 0x28, factory 0x01C1D770.
- **length proof for the base**: sibling ctor FUN_01C1D680 (part_00249.c:14037) installs base 0x0272836C and then 0x027283A0 -- exactly 0x34 bytes later, i.e. 13 dwords -- so LeaderboardDisplayData is a **13-slot** class. vt.py independently places the descriptor-getter boundary at 13 for 0x0272836C, and its index 13 (0x01C15600) is the base dtor wrapper, not a method. ChallengeLeaderboardDisplayData keeps the same 13-slot template (shares slots 0,1,4,6,7,8,9 verbatim with the base, overrides 2,3,5,10,11,12); index 13 (0x01C011E0) is a mov eax,const;ret id getter belonging to a following packed table, so the walk over-reads to 22.
- ctor FUN_01C1D770 (part_00249.c:14100): installs 0x0272836C then 0x02728840, +0x04 = 0, +0x08 = &DAT_04dd5f8c, calls FUN_006C7EE0 three times (each writes {-1,false} = 5 bytes) and clears the byte at +0x24.
- descriptors: base = 0x02AA8794, derived = 0x02AA8880 (slot 5 FUN_01C00160 returns PTR_DAT_02AA8880; slot 3 clone FUN_01C0CA70 allocates via PTR_DAT_02AA8880).
- [2] FUN_01C0CA60 wraps the base deserializer FUN_01C0C7D0; [3] FUN_01C0CA70 wraps the base clone body FUN_01C0C890; [8] FUN_01C2FCD0 resets an array and frees through FUN_0059A8D0; [9] FUN_01C000D0 is a match predicate on +0x04; [12] FUN_0076BF10 returns 1; [10] 0x01C1D7B0 and [11] 0x01C1D7F0 are twin formatters that fetch a singleton with FUN_014E5470, guard the u16 at +0x186 and push the dword at +0x180 into FUN_009AB620 resp FUN_009ADE30.

### Class ChromaticAberrationSettings
**A PostEffect child: 11 slots, all but four inherited from the PostEffect table.** This class also settles the long-open question of what PostEffect is, because its ctor/dtor name the base directly.
- record 0x027F0468: id 07390684, parent E3B2F767 (PostEffect, which has a record but no registry entry), size 0x28, factory 0x00971430.
- **PostEffect itself** is vtable **0x02593798** (ENGINE-FACTS said reachable only through FUN_009033a0/FUN_00903b40 and that is exactly right): FUN_00903B40 is the PostEffect ctor (installs 0x02593798, byte +0x04 = 0, calls the +0x04 setter FUN_0064C230) and FUN_009033A0 is its dtor. Its table is **11 slots** (0x02593798..0x025937C4): [0] 0x00903B60 dtor, [2] FUN_009049D0 deserialize, [3] FUN_00903B90 clone, [5] 0x00903390 descriptor getter, [8] 0x0169EB60 ret 0, [9] FUN_0064C230 writes the enable byte +0x04, [10] 0x00848760 returns that byte; index 11 is 0x00904380 which installs 0x025937C4, i.e. the next PostEffect child.
- vtable 0x02598AE8, **11 slots**; index 11 is the float constant 0x3F451EB8 (0.77f) so the walk stops there. Shares slots 1,4,6,7,8,9,10 with PostEffect and overrides 0,2,3,5.
- ctor FUN_00971430 (part_00058.c:21715) chains PostEffect FUN_00903B40, zeroes +0x08..+0x1C (six floats), +0x20 = 1.0f, +0x24 = 0, then installs 0x02598AE8 -- note the vtable store comes *after* the base call, so the base ctor briefly installs 0x02593798. FUN_00970F00 is the same ctor with the object returned in eax.
- dtor: slot 0 FUN_00971480 installs 0x02598AE8 then calls PostEffect dtor FUN_009033A0 and conditionally frees; FUN_00970F50 is the non-deleting body.
- slots: [2] FUN_00972030 calls the PostEffect deserializer FUN_009049D0 then reads **7 dwords** into +0x08..+0x20 (bounds check 0x1C); [3] FUN_009714B0 clones through PTR_PTR_027EFF5C, calls PostEffect copy FUN_00903B90 and copies **8 dwords** +0x08..+0x24 (so +0x24 is runtime-only, not serialized); [5] 0x00970EF0 = mov eax,[0x27EFF5C];ret (descriptor global 0x027EFF5C); [7] 0x006DDA60 = jmp FUN_01426100 (no-op); [9] FUN_0064C230 and [10] 0x00848760 are the inherited PostEffect +0x04 enable-byte setter/getter.

### Class CinematicLightSpawnInfo
**A root-parented 0x1C-byte cinematic-light spawn record: one id, three floats and one interned name handle.** 8 slots -- the same tiny template as COMData.
- record 0x027561D8: id B667FDFB, parent root, size 0x1C, factory 0x004AC540 (the ctor).
- vtable 0x01E46DCC, **8 slots**; index 8 is the float constant 0x42340000 (45.0f) and index 9 is 60.0f, so the table ends after slot 7.
- ctor FUN_004AC540 (part_00008.c:7145): +0x04 = 1, +0x08 = 0, +0x0C = 60.0f, +0x10 = 45.0f, +0x14 = 2.0f, +0x18 = &DAT_04dd5f8c (the empty interned handle). Those three floats are the defaults; the identity field is +0x04.
- dtor slot 0 FUN_004AC590 -> FUN_004A0010 (part_00007.c:10034): releases the object behind +0x08 through FUN_0080AC30 and the refcounted handle at +0x18.
- slots: [2] FUN_004B9C80 reads a dword into +0x04, constructs the +0x08 handle with FUN_009FDBB0, reads three dwords into +0x0C/+0x10/+0x14 (bounds check 0xC) and then calls the post-read hook FUN_004AC5C0; [3] FUN_004B9D20 clones through PTR_PTR_0275403C copying +0x04, cloning +0x08 with FUN_00411870 and copying +0x0C..+0x14; [5] 0x004972B0 = mov eax,[0x275403C];ret; [7] FUN_004A0080 clears: releases +0x08, rewinds +0x18 to DAT_04dd5f8c and zeroes +0x08.
- **the interesting op is FUN_004AC5C0** (part_00008.c:7174, called at the end of slot 2): if +0x08 is non-null it interns it with FUN_00A0BE50(0,0,+0x08) and swaps the result into +0x18 with refcounts, i.e. +0x08 is the serialized handle/id and +0x18 the resolved interned object -- the same DAT_04dd5f8c default the name fields of other classes use.

### Class CityRegionCellData
**A 0xC-byte leaf of RegionCellData that adds exactly one dword, plus a clean example of the inherited-base-dtor trap and of the ManagedObject write path.**
- record 0x0277A1D8: id 3970BD2D, parent B6F1472B RegionCellData, size **0xC** (vtable + two dwords), factory 0x005F13A0.
- vtable 0x01E56BF0, **17 slots** -- two independent signals agree: the next head 0x01E56C34 sits at +0x44 and slot 17 0x005F1400 installs it, and the descriptor-getter boundary also lands at 17.
- ctor FUN_005F13A0 (part_00022.c:8934) is three stores: vtable, +0x04 = 0, +0x08 = 0. It does **not** chain the parent ctor.
- slot 0 FUN_005F1370 installs the **parent** table 0x01E56BA8 (RegionCellData) and calls FUN_009EE2A0 -- i.e. CityRegionCellData inherits the base destructor, the ENGINE-FACTS E3 caveat in the wild.
- slots: [1] FUN_009F0AB0 is the ManagedObject write hook: stores this into the serializer at +0x30 and, when the flag byte is clear, opens a block with FUN_00A51360(" ManagedObject\,0,0xBB96607D,this); [2] FUN_01246310 calls FUN_01426140 then reads one dword into +0x08; [3] FUN_005F13C0 clones through PTR_PTR_02778648, calls FUN_014E6C60 and copies **only +0x08** (so +0x04 is not serialized state); [5] 0x005EFC00 descriptor getter; [7] 0x005B1390 the ManagedObject resource-release hook; [16] 0x004244B0 the fldz base implementation returning 0.0f.
- the rest of the 17-slot template is empty stubs (FUN_01243A70, FUN_006C7780, FUN_0169EB60, FUN_017591A0).

### Cross-cutting: SAVEBLOCKS (E13 witness sweep, not a class)
**ENGINE-FACTS E13 witness sweep: the block-name literal plus crc32 id is not incidental, it is the format.** New script data/data-params.saveblocks.py scans the whole corpus for the two serializer wrappers and checks every stated id against crc32 of the stated name.
- **91 witnesses, 90 match crc32(name) exactly, 1 mismatch.** Variant A FUN_00a51360 -> FUN_00a50db0 has 5 witnesses, variant B FUN_00a51370 -> FUN_00a50e80 has 86.
- the two wrappers are near-identical (part_00068.c:16770 and :16800); they differ only in the third argument to FUN_00A200D0 (1 vs 0) and both end in FUN_00A4F710(name, 0, id, ctx, ctx_hi, 0,0,0) -- i.e. they are two entry points of the same named-block write, one taking a pre-made handle.
- the witness list is effectively the single-player save layout: SaveGame, SaveGameObject, SaveGameDataObject, MissionSaveData, MissionStepSaveData, MissionGroup/Constraint/ConditionSaveData, MissionHistory, WorldUpgradeSaveData, WorldNotorietyValue(s), PlayerProgressionSaveData, PlayerCharacterData(+ItemsDelta), AssassinSaveGameData, AssassinSingle/Global/MultiProfileData, ProgressionCharacter(Data/Selector), InventoryItemDescriptor/List/ListEntry, PhysicalInventoryItem, LogicalInventory, MapFogInfo/MapFogSaveData, MapIconSaveData(+Item/WorldItem), NavalConvoySaveData(+Item), CapturedBoatData, FleetSaveGameData, HuntingManagerSaveData, HuntingContextSaveData(+Item), PresentDayManagerSaveData, PresentEmailsSaveData, PresentRewardSaveData(+Item), KillItem/KillInfoSaveData, GameStatsSaveData(+Entry), AnimusDatabaseSavegameData, MessagingDatabaseSaveGameData(+MessageData), CommunityChallengeSaveData(+Entry), AccomplishmentEntrySavegame, AccomplishmentManagerSavegameData, Building(S)/BuildingRuleSaveData, SeasonWeatherSaveData, SnapshotPlayerProgressionSaveDataDelta, PlayerOptionsSaveData, SinglePlayerOptionsSaveData, QuickSlotItem, ArmorState, WeaponAmmoCountData, RangedWeaponLoadedAmmoCountData, AssassinReplaySaveData, AFSTutorialInfo, UITutorialSavegameData, OnlineGameplaySaveData, NetChallengeEventData, DiscoverySharingItemData, ProductViewingInfo, MaterialPropertyPathNodeSolver, PropertyPath(+Node), ShaderDebugInfo(+Pack), SceneOutputWrapper, Mask16, VirtualizedSnareData, SnareData, BonusEntityBuilderSkin, CharacterAttributesBuilderData, PlayerAttributesBuilderData, AssassinAbilitySet, ManagedObject.
- **there is no central section list** to find: the orchestrator drives each object's slot 1 and *that* slot writes the header. The name is the class whose fields are being written, so a base sub-object writes the base name (CityRegionCellData's slot 1 writes " ManagedObject\", not \CityRegionCellData\").
- **wave-4 sweep (8 classes) is negative**: ClutterMeshData and CreditsData both put FUN_009F0AB0 (the ManagedObject write hook) in slot 1, so their state rides inside the single `ManagedObject` block; none of the functions read in this wave calls FUN_00A51360/70 and no slot returns a bare crc32 class id (DATA_PARAMS-138). The `0002` (root) parented settings blocks in `.rdata` (ClutterSettings, ColorBalanceSettings, ...) are plain attribute payloads with no save header of their own.
- **the one mismatch** is FUN_00a50db0's caller in part_00114.c:7183: FUN_00a51360(\AssassinAbilitySet\,0,0x3A1A8407,...) while crc32(\AssassinAbilitySet\) = 0xBA317DB0. It is not crc32 of AssassinAbilitySetData/Params/Entry/SaveData/CLAssassinAbilitySet either, and 0x3A1A8407 names no registered class -- open probe.

### Class ClothSettings
**The cloth-simulation tuning block: 12 dword parameters (six of them floats with real defaults) plus a 2-bit enum.** 14 slots -- one of the ~14 near-identical sibling tables packed into .rdata at 0x01E69F78..0x01E6A2A0, which is why vt.py reports 12 boundary candidates for it.
- record 0x027A8CF0: id 804FE334, parent F7A7E4DF (**no registered parent name**, so the parent chain is not walkable), size 0x74, factory 0x00753AC0 (a one-line thunk to the real ctor FUN_007527E0).
- vtable 0x01E69F78, **14 slots**: the next head 0x01E69FB0 at +0x38 is installed by slot 14 0x00753E10 and the descriptor-getter boundary also lands on 14.
- ctor FUN_007527E0 (part_00039.c:6012) chains base ctor FUN_005BB850 and writes the defaults: +0x40 = -1, +0x44 = 1.0f, +0x48 = -1, +0x4C = 10.0f, +0x50 = 10.0f, +0x54 = 0.1f, +0x58 = 0, +0x5C = 1.0f, +0x60 = -2.0f, +0x64 = 5.0f, +0x68 = 1, +0x6C = 0, bitfield byte +0x70 = 0, and byte +0x3E = 1. Several fields are written twice (0/+0x6C byte) so the last store wins.
- slots: [0] FUN_00753AD0 dtor (installs 0x01E69F78 then base dtor FUN_005B1020); [1] FUN_009F0AB0 -- the ManagedObject write hook, so this class writes its state inside a **ManagedObject** block; [2] FUN_007539E0 calls base deserializer FUN_005B4490, consumes 2 bytes into bits 0/1 of +0x70 and 12 dwords into +0x40..+0x6C -- exactly the 0x32 bytes its bounds check demands; [3] FUN_00753B00 clones through PTR_PTR_027A77C4, calls base copy FUN_005BB960, merges the two +0x70 bits explicitly and copies +0x40..+0x6C; [5] FUN_007527D0 returns the descriptor pointer global PTR_PTR_027A77C4; [7] 0x00408BA0 = jmp 0x005B1390 (the ManagedObject resource-release hook); [10] ret 0, [13] FUN_017591A0, the rest empty stubs.
- patch note: the whole tuning surface is the contiguous block +0x40..+0x6C, so a mod that wants different cloth behaviour can write any of the 12 dwords in place once it has found a ClothSettings instance.

### Class ClueAnalysisSettings
**The clue-analysis tuning block: 0x60 bytes of mixed scalars, one named sub-object at +0x20, one growable list at +0x40 and a 5-byte field at +0x4C.** 8 slots, and its neighbour at 0x02694FA0 is a near-identical sibling whose slot 0 0x010C80C0 is what terminates this table.
- record 0x028C24B8: id 5D36C7E7, **parent root**, size 0x60, factory 0x010D9FA0 (which the corpus does not index; the ctor the vtable names is FUN_010C7E30, part_00126.c:1053).
- vtable 0x02694F80, **8 slots**: the next head 0x02694FA0 at +0x20 is installed by its own slot 0 (0x010C80C0) and the descriptor-getter boundary also lands on 8.
- ctor FUN_010C7E30 zeroes +0x10..+0x1C, points +0x20 at the refcounted global PTR_DAT_027F3F90 (with a proper incref/decref swap away from DAT_04dd5f8c), builds the +0x28 block with FUN_0042A0F0, runs FUN_0040EFC0 and the 5-byte init FUN_006C7EE0 at +0x4C, then sets the defaults **+0x38 = 1, +0x3C = 0x28 (40)** and clears bytes +0x54..+0x58.
- dtor slot 0 FUN_010C7F10 releases +0x28 (FUN_01426100), the +0x2C-ish state (FUN_01BBCC60), FUN_00425210, then decrefs +0x20.
- slot 2 FUN_010B70F0 is the field-by-field deserializer, and its sequence is the layout: a **named sub-object at +0x20 keyed by 0x8B76B5DB** (FUN_009F55C0), a list entry at +0x40, byte +0x54, the 5-byte field +0x4C, bytes +0x55/+0x56, four dwords +0x10..+0x1C, byte +0x57, dword +0x24, byte +0x58, the +0x28 block and finally dwords +0x38/+0x3C. Bounds checks are 9, 1, 0x18 and 8 bytes.
- slot 3 FUN_010B7230 clones through PTR_PTR_028BED40 and copies every one of those fields (FUN_00A2B760 for +0x20, FUN_00A275A0 for +0x40 and +0x4C, FUN_00A27530 for +0x28).
- slot 5 0x010AB6A0 = mov eax,[0x28BED40];ret; slot 7 FUN_010AB6B0 calls vt+0x1C on the object at +0x28 (a forward to the +0x28 block).

### Class ClutterMeshData
**A ManagedObject that owns two parallel growable arrays of mesh-instance records (4-byte and 2-byte elements), sized 0x20 - the smallest concrete 'mesh data' node read so far.** 14 slots.
- record 0x027C02D0: id EEED0831, parent BB96607D ManagedObject, size 0x20, factory 0x0082FBE0 (the ctor).
- vtable 0x01E7700C, **14 slots**: the next head 0x01E77044 sits at +0x38 (index 14) and is installed by that table's own slot 0 (FUN_00830100, part_00048.c:17743); the descriptor-getter boundary also lands on 14.
- ctor FUN_0082FBE0 (part_00048.c:17442): vtable, +0x04 = 0, then two array headers initialised with FUN_00A062C0 (part_00065.c:16589) at +0x08 and +0x14; each header is 3 dwords (ptr, count, 0xC0000000 flag word) so +0x08/+0x0C/+0x10 and +0x14/+0x18/+0x1C are exactly the record's 0x20 bytes.
- slot 2 FUN_0082E670 (part_00048.c:16405) is the layout witness: FUN_01243A70 base read, then array +0x08 built with FUN_0040E400(..., PTR_PTR_027BF880, 4, 4) and read with FUN_009F09F0(ptr, 4, 1, count, 1); then array +0x14 built with PTR_PTR_027BF884, stride 2. So +0x08 holds 4-byte and +0x14 2-byte elements, counts in +0x0C and +0x18.
- slot 3 FUN_0082E6F0 clones through PTR_PTR_027BF888, re-allocates both arrays with FUN_00A09BC0 and copies count x 4 and count x 2 bytes.
- slot 5 0x0082A670 = mov eax,[0x27BF888]; ret (descriptor global, verified by bdis) and 0x27BF888 -> 0x027C02D0, i.e. the record itself.
- dtor slot 0 FUN_0082FC10 -> FUN_0082E7B0 (part_00048.c:16462): frees +0x14 only when bit 30 of +0x1C is set and +0x08 only when bit 30 of +0x10 is set, then calls ManagedObject teardown FUN_009EE2A0; slot 1 is the ManagedObject write hook FUN_009F0AB0 and slot 7 is its release hook 0x005B1390.
- owner: the descriptor is entry local_5ac[0x23] of the registration table FUN_0090CCA0 (part_00055.c:6393).

### Class ClutterSettings
**A 0x30-byte root-parented settings block that is *embedded by value* inside ClutterComponent - the first class in this bucket proven to be a member sub-object rather than a standalone instance.** 10 slots.
- record 0x027E2A90: id F49B6117, parent 00000002 (root), size 0x30, factory 0x009047A0 (the ctor).
- vtable 0x02593730, **10 slots**: the next head 0x02593758 sits at +0x28 (index 10) and is installed by its own slot 0 (FUN_009039A0, part_00054.c:26490); the descriptor-getter boundary also lands on 10.
- ctor FUN_009047A0 (part_00055.c:826): vtable, zeroes +0x10..+0x20, byte +0x24 = 1, then overwrites +0x10,+0x14,+0x18,+0x1C with 1.0f each. It writes **nothing** at +0x04..+0x0C.
- **embedded use**: ClutterComponent's ctor FUN_0090B7A0 (which installs 0x02593C00) stores &PTR_FUN_02593730 at +0x30 and then writes exactly the ClutterSettings defaults at +0x40/+0x44/+0x48/+0x4C (1.0f) and byte +0x54 - i.e. a ClutterSettings sub-object based at outer+0x30. FUN_0090ACC0 (ClutterComponent dtor) restores 0x02593C00 and tears the outer object down; these two functions are the only non-ctor/dtor references to 0x02593730.
- slot 2 FUN_00904750 (part_00055.c:803) reads 1 byte into +0x24 then 4 dwords into +0x10..+0x1C; its bounds check is 0x11 bytes - the smallest in the bucket.
- slot 3 FUN_00903950 clones through PTR_PTR_027E22F8, copies +0x10..+0x1C and +0x24; slot 5 0x00903340 = mov eax,[0x27E22F8]; ret, and the global resolves to 0x027E2A90 (the record).
- slot 8 0x00935D30 (in .text, verified by bdis; not a FUN_ start) is "if (ecx) return ecx+4 else return 0"; slot 9 0x00903370 is "mov eax,ecx; ret". The same helper pair sits at DecalInstanceData slots 8 and 9. The rest are the empty stubs FUN_01243A70 / FUN_006C7780.
- owner/registration: local_5ac[0x26] of FUN_0090CCA0.

### Class ColorBalanceSettings
**A 0x60-byte PostEffect child: 13 serialized dwords, 3 bytes and a dirty flag - the biggest colour-grading block in the bucket, and the first PostEffect child whose enable setter is overridden to raise a dirty bit.** 11 slots.
- record 0x027CD998: id A8820575, parent E3B2F767 PostEffect, size 0x60, factory 0x0084CB40 (the ctor).
- vtable 0x01E7D79C, **11 slots**: the next head 0x01E7D7C8 sits at +0x2C (index 11), is installed by 0x0084AFE0 which is TextureOverlaySettings' slot 0, and the descriptor-getter boundary also lands on 11.
- ctor FUN_0084CB40 (part_00049.c:17954) chains the PostEffect ctor FUN_00903B40, installs 0x01E7D79C, zeroes +0x10..+0x50, sets +0x48/+0x4C/+0x50 = 1.0f, clears the u16 at +0x54 and the byte at +0x56, and sets the dirty byte **+0x57 = 1**.
- slot 2 FUN_0084CA30 (part_00049.c:17899) is the layout witness in serialization order: PostEffect read FUN_009049D0, then 13 dwords into +0x20..+0x50, 3 bytes into +0x54/+0x55/+0x56, then 4 dwords into +0x10..+0x1C, finally dirty +0x57 = 1. Bounds check 0x47 bytes = 13*4 + 3 + 16 = 71.
- slot 3 FUN_0084AE60 clones through PTR_PTR_027C2364 (FUN_00A38120 allocation), calls PostEffect copy FUN_00903B90, copies +0x20..+0x50, +0x54/+0x55/+0x56, +0x10..+0x1C, then forces +0x57 = 1 (so the dirty flag is runtime-only).
- slot 9 FUN_0084AF00 overrides the PostEffect enable-byte setter: if +0x04 changed it stores it and raises +0x57. The base setter is FUN_0064C230 (PostEffect slot 9); slot 10 0x00848760 is the inherited getter returning +0x04.
- slot 5 0x00848790 = mov eax,[0x27C2364]; ret; that global resolves to the record 0x027CD998. Slot 7 is 0x006DDA60 = jmp FUN_01426100 (no-op).
- dirty flag: none of the 11 slots reads +0x57 (checked all non-stub slots), so the reader is outside the class - UNVERIFIED (probe: who tests ColorBalanceSettings+0x57). Practical consequence for a mod: write the 13 dwords at +0x20..+0x50 and set +0x57 = 1 rather than re-creating the object.
- owner/registration: local_5ac[0x28] of FUN_0090CCA0.

### Class ColourControlSettings
**The American-spelling twin of ColorBalanceSettings: same 11-slot PostEffect template and the same dirty-flag idiom, but only a 4-float payload in 0x1C bytes - the minimal concrete PostEffect child found so far.** 11 slots.
- record 0x027CE890: id 583F4578, parent E3B2F767 PostEffect, size 0x1C, factory 0x0086D340 (the ctor).
- vtable 0x01E7EFB0, **11 slots**: the next head 0x01E7EFDC sits at +0x2C (index 11) and is installed by 0x0086D420, which is DeconstructionSettings' slot 0 - so the two .rdata tables are adjacent and both exactly 11 slots.
- ctor FUN_0086D340 (part_00050.c:18311) chains PostEffect FUN_00903B40, clears +0x08, installs 0x01E7EFB0, writes 1.0f to +0x0C/+0x10/+0x14 and byte 1 to +0x18. So the payload is +0x08 (0 by default) plus three 1.0f weights at +0x0C..+0x14, and +0x18 is the dirty byte.
- slot 2 FUN_0086D6D0 reads the PostEffect prefix then exactly 4 dwords into +0x08..+0x14 and sets dirty +0x18 = 1 (bounds 0x10).
- slot 3 FUN_0086D3B0 clones through PTR_PTR_027CE6C0, copies the 4 dwords and forces +0x18 = 1.
- slot 9 FUN_0086D400 is the same override pattern as ColorBalanceSettings: enable byte +0x04 changed -> +0x18 = 1. Slot 10 is the inherited getter 0x00848760.
- slot 5 0x0086CEB0 = mov eax,[0x27CE6C0]; ret (verified by bdis); the global resolves to the record 0x027CE890.
- contrast with DeconstructionSettings (next record, same 11 slots): that class keeps the base setter FUN_0064C230 at slot 9 and has no dirty byte, so 'has dirty flag' is a per-class decision inside the same template.
- owner/registration: local_5ac[0x29] of FUN_0090CCA0.

### Class CreditsData
**The credits roll: a ManagedObject whose whole payload is one growable array of 4-byte entries with a 16-bit count at +0x0E, 0x10 bytes total. 14 slots - the second class proving the ManagedObject 14-slot template is a family, not a coincidence.** 14 slots.
- record 0x028A76A8: id 88AEAEB2, parent BB96607D ManagedObject, size 0x10, factory 0x01039C10 (the ctor).
- vtable 0x0268CF98, **14 slots**: index 14 holds the float constant 0x45FA0000 (8000.0f) so the walk stops there; the 14-slot length also matches the neighbouring unnamed table at 0x0268CFD4, which repeats the identical 14-slot template (slot 0 0x010394E0, slot 1 0x009F0AB0, slot 2 0x01017490, slot 3 0x010269F0, slot 5 0x00FFE1B0) and is followed by UTF-16 text at index 29.
- ctor FUN_01039C10 (part_00118.c:22275): +0x04 = 0, vtable, then one 2-dword array header FUN_00A062A0 at +0x08 - exactly 0x10 bytes with the element count occupying the u16 at +0x0E.
- slot 2 FUN_01018D50 (part_00117.c:8781) calls the base read FUN_01243A70, builds the array with FUN_005F9880(..., PTR_PTR_028A4430) and then constructs every element with FUN_009F8900(element, PTR_PTR_028A4430) looping to the u16 at +0x0E. So +0x08 is the element pointer array, +0x0E the count, stride 4.
- slot 3 FUN_010349F0 clones through PTR_PTR_028A4434 (FUN_00A38120), sizes the array with FUN_006DA7D0(count) and copies count dwords with FUN_005FBFC0.
- dtor FUN_01034A50 frees each element with FUN_00A169D0 then the array, then ManagedObject teardown FUN_009EE2A0; slot 7 is the ManagedObject release hook 0x005B1390.
- slot 5 0x00FFF560 = mov eax,[0x28A4434]; ret; the global resolves to the record 0x028A76A8.
- **consumer**: FUN_016922E0 (part_00189.c:13327) - the function that emits the 'setupCredits' engine string - reads a u16 at +0x0E of the object reachable from +0x60 and passes it as the third argument to FUN_01035100(L'setupCredits',1,count). +0x0E is exactly CreditsData's element-count offset; that FUN_016922E0's object is a CreditsData instance is UNVERIFIED (probe: resolve the holder at +0x60 in the credits-screen object).
- **element type unresolved**: the array descriptor pair is PTR_PTR_028A4430 -> 0x028A4410, whose +0x04 id is 52BBE363 and which matches no registered class id and is not a static class record. UNVERIFIED (probe: read 0x028A4410 as an attribute list and compare with the FUN_00A3F4C0 entry format).

### Class DebugSettings
**The debug/developer overlay settings manager: a 0x248-byte object holding five growable arrays of debug entries plus a live callback record, and the only class in this wave that allocates a second, different class (vtable 0x026FA84C) from its own slot 33.** 25 slots.
- record 0x02A0BCD8: id 9B7A3615, parent DD4B9F35 (**unnamed** in the registry, so the parent chain is not walkable), size 0x248, factory 0x01865E60 (thunk to ctor FUN_0185F2A0).
- vtable 0x026FA7E8, **25 slots** - settled twice: (a) FUN_0185F7E0, the dtor body of the *next* class, installs 0x026FA84C, and 0x026FA84C - 0x026FA7E8 = 0x64 = index 25; (b) DebugSettings' own slot 33 FUN_01873C80 allocates a 0x14-byte object and installs that same 0x026FA84C, so it is a separate class and not a continuation of this table. vt.py's descriptor-getter boundary agrees (25).
- ctor FUN_0185F2A0 (part_00208.c:26373) chains FUN_005D3840, installs 0x026FA7E8, runs six FUN_00A062A0 header initialisations and two FUN_0189E010 calls, then builds the callback record at +0x21C: +0x21C = &PTR_LAB_026FA198, +0x220 = this, +0x224 = FUN_018197A0, registered with FUN_00796370.
- slot 2 FUN_01826C30 (part_00207.c:10134) is the layout witness: a single sub-object at +0x10 (FUN_009FBA00, PTR_PTR_02A095F0), then two sub-objects constructed from descriptors (FUN_009FBA00 at +0x10 with PTR_PTR_02A095F0 and at +0xFC with PTR_PTR_02A095F8) and five growable arrays - +0xF4 (count u16 at +0xFA, descriptor PTR_PTR_02A095F4), +0x1E0 (+0x1E6, PTR_PTR_02A09600), +0x1E8 (+0x1EE, PTR_PTR_02A09604), +0x1F0 (+0x1F6, PTR_PTR_02A09608), +0x1F8 (+0x1FE, PTR_PTR_02A0960C) - then bytes +0x219/+0x21A/+0x21B and dword +0x200 with a 7-byte bounds check.
- slot 7 FUN_0180D7E0 (part_00206.c:1084) is an init broadcast: calls vt+0x1C on the objects at +0x10 and +0xFC and on every element of the five arrays +0xF4, +0x1E0, +0x1E8, +0x1F0, +0x1F8 (elements reached as *(element) for +0xF4 and *(element+4) for the four 0x1Ex arrays).
- slots 15/16 FUN_01800EB0 / FUN_01800F00 set a rect at +0x228/+0x22C/+0x230/+0x234 from the source pair at +0x888 of an argument and advance it, writing +0x238/+0x23C/+0x240 and reading the source pointer at +0x244 - so the record's last field is +0x244 and size 0x248 fits exactly.
- the callback FUN_018197A0 (part_00206.c:12274) switches on the dword at +0x08 of its argument and dispatches cases 1/3/6/8 to FUN_0180D940 / FUN_0180D9C0 / FUN_0180DA40 / FUN_0180DAC0 - a notification handler, i.e. this class is a live manager, not a passive payload.
- slot 5 FUN_01800EA0 returns PTR_PTR_02A09634 which resolves to the record 0x02A0BCD8.

### Class DecalInstanceData
**A 0x40-byte decal/render-node instance record: an RGBA colour seeded from the engine's global decal tint, a name handle, a scale/rotation triple, two bytes and one more float. 29 slots - and the table proves why vt.py's boundary heuristic fails on these .rdata runs: the walk's 'next head' at 0x01E80978 is an interior slot.** 29 slots.
- record 0x027D73C8: id 59C7CC7F, parent 3A1CD4D3 (**unnamed** in the registry), size 0x40, factory 0x008A2B20 (thunk to FUN_008A1D30).
- vtable 0x01E80910, **29 slots**: dword sequence runs 0x01E80910..0x01E80980 with real code up to index 28 (0x00928BF0); index 29 is the ASCII tag 'Grap' followed by 'hicR','esou','rces','Init' and two zero dwords, and ProbeLightArea's table starts at 0x01E809A0 (index 36) where its ctor FUN_008A0FC0 installs 0x01E809A0. So 0x01E80978 (index 26) is an interior address and the class-map row at 0x01E80978 is one of the 727 id-0 pseudo-vtables.
- length cross-check inside the class: slot 15 FUN_008A01F0 lazy-initialises by calling vt+0x4C, i.e. index 19 = FUN_008A0240, which must exist inside the table.
- ctor FUN_008A1D30 (part_00052.c:512) chains FUN_00927D40, installs 0x01E80910, writes +0x10..+0x1C from DAT_027430E8..DAT_027430EB scaled by 0.003921569 (byte/255 - the engine's global decal tint), +0x20 = 0 (name handle, later interned), +0x24/+0x28/+0x2C = 1.0f, +0x30 = 0.125f, +0x34 = 0, bytes +0x38 and +0x39 = 0.
- slot 2 FUN_008A00C0 (part_00051.c:26311) interns the +0x20 handle with FUN_009FDBB0(PTR_PTR_027D6DE0) then reads +0x24/+0x28/+0x2C, bytes +0x38/+0x39, dwords +0x30/+0x34 and finally the float4 +0x10..+0x1C; bounds check 0x26 = 12+1+1+4+4+16.
- slot 3 clone (0x008A1E40, entered mid-function so the index does not resolve it) allocates through PTR_PTR_027D6DFC, calls FUN_00678550 and FUN_00A2B6C0 for the +0x20 handle, then copies every serialized field in the same order.
- slot 5 FUN_0089EF10 returns PTR_PTR_027D6DFC which resolves to the record 0x027D73C8; slot 19 FUN_008A0240 sets bits of the dword at +0x0C (and clears 0x20FC, sets 0x1E02) and ORs bit 2 when the render-object at *(this+0x20) is pending - a pre-render flush hook; slot 15 only runs it when +0x08 is null and a global DAT_04DCF108 is set, then calls FUN_00921FA0(4).
- slots 7 and 23 are jmps (0x0089EF20 -> 0x00926110, 0x0089EF30 -> 0x008ECE10); slot 8 0x00935D30 and slot 9 0x00903370 are the same helper pair ClutterSettings carries.
- owner/registration: local_5ac[0x37] of FUN_0090CCA0.

### Class DeconstructionSettings
**A 0x2C-byte PostEffect child whose payload is mostly two sub-objects: five scalars plus a sub-object at +0x24 and another at +0x28. 11 slots, and it is the control case that shows the dirty-byte idiom of its two siblings is optional.** 11 slots.
- record 0x027CE8F0: id 084BE53C, parent E3B2F767 PostEffect, size 0x2C, factory 0x0086E170 (the ctor).
- vtable 0x01E7EFDC, **11 slots**: index 11 holds 0x000002C7 (711, not code) so the table stops after index 10; it is the table 0x0086D420 installs, immediately after ColourControlSettings' 0x01E7EFB0.
- ctor FUN_0086E170 (part_00050.c:19280) chains PostEffect FUN_00903B40 then installs 0x01E7EFDC and writes +0x08 = 1.0f, +0x0C = 0, +0x10 = 100.0f, +0x14 = 0, +0x18 = 1.0f, +0x1C = 1.0f, +0x20 = 1.0f, +0x24 = DAT_0274308C, +0x28 = _DAT_027430E8. The last two are sub-object bases, not scalars.
- slot 2 FUN_0086D730 (part_00050.c:18569) is the layout witness: PostEffect read FUN_009049D0, then construct the +0x24 sub-object from the descriptor pair PTR_PTR_027CE6C4, then read 5 dwords into +0x08..+0x18 (bounds 0x14), then construct +0x28 from PTR_PTR_027CE6DC and read +0x1C/+0x20 (bounds 8). The construct calls go through FUN_008EC200 (which returns PTR_PTR_027DF2E4) and FUN_009FBBE0 - the same builder-of-subobject idiom the class uses for its stream objects.
- slot 3 FUN_0086D7F0 clones through PTR_PTR_027CE808 with FUN_00A38120, calls PostEffect copy FUN_00903B90, copies the two sub-objects with FUN_00A275A0 and the 5+2 dwords.
- slot 5 0x0086CF10 = mov eax,[0x27CE808]; ret (verified by bdis); that global resolves to the record 0x027CE8F0.
- **contrast**: slot 9 is the inherited PostEffect enable setter FUN_0064C230 and slot 10 the inherited getter 0x00848760 - there is no dirty byte in this class, unlike ColorBalanceSettings (+0x57) and ColourControlSettings (+0x18). So 'recompute/has-changed' is a per-class choice, not part of the PostEffect base.
- owner/registration: local_5ac[0x38] of FUN_0090CCA0.

## Open questions / next probes
- [x] wave 3 read (62..69): COMData, CaravanUpgradeRuleParams, ChallengeLeaderboardDisplayData, ChromaticAberrationSettings, CinematicLightSpawnInfo, CityRegionCellData, ClothSettings, ClueAnalysisSettings - 24/142. Next wave: `queue data-params 8`.
- [x] wave 4 read (70..77): ClutterMeshData, ClutterSettings, ColorBalanceSettings, ColourControlSettings, CreditsData, DebugSettings, DecalInstanceData, DeconstructionSettings - 32/142. Next wave: `queue data-params 8`.
- [ ] `ClutterSettings` leaves `+0x04..+0x0C` unwritten in its own ctor (record 0x027E2A90, root parent) while `ClutterComponent` embeds it at `+0x30` and also does not write those three dwords - probe whether they are always zero (read a live ClutterComponent) or whether slot 8 (return `this+4`) is meant to expose a parent pointer.
- [ ] `CreditsData`'s element type: the array descriptor pair `PTR_PTR_028A4430` resolves to 0x028A4410, whose `+0x04` id 0x52BBE363 matches no registered class. Probe: dump 0x028A4410 with the `FUN_00A3F4C0` attribute-entry layout and compare with a known entry list.
- [ ] Confirm whether the object `FUN_016922E0` reads its `+0x0E` u16 from really is a `CreditsData` (probe: resolve the holder at `+0x60` of the credits-screen object, or breakpoint `FUN_01035100` with the 'setupCredits' string).
- [ ] `DebugSettings` parent id `DD4B9F35` is unnamed; its base ctor is `FUN_005D3840`. Probe: dump the id-0xDD4B9F35 record to get the parent's size and name the chain.
- [x] `CaravanUpgradeRuleParams` diffed against `BuyableBuildingUpgradeRuleParams` (DATA_PARAMS-075): the same five-slot rule-query block 14..18 is re-implemented with the same shape (14 = predicate, 15 = primary value, 16 = fallback, 17 = forward to 14, 18 = collect into array). Still open: `RebuildableBuildingUpgradeRuleParams` (0x02695550), and **who calls `vt[18]`** (the collector) — probe `gamedb.py callers 0x01A98B20`.
- [x] PostEffect answered (DATA_PARAMS-080): it *does* own vtable `0x02593798`, 11 slots, installed by ctor `FUN_00903B40` and restored by dtor `FUN_009033A0`; the registry simply never lists it. 19 PostEffect children (AAFilterSettings, ColorBalanceSettings, ChromaticAberrationSettings, SSAOSettings, VolumetricFogSettings, ...) all have parent id E3B2F767 and reuse that 11-slot template. Open: why the registry omits it (its record has size 8 and a vtable, so the omission is in `vt_class_map.txt`, not in the binary).
- [ ] **AssassinAbilitySet block id mismatch**: part_00114.c:7183 writes `FUN_00a51360("AssassinAbilitySet",0,0x3A1A8407,...)` but crc32("AssassinAbilitySet") = 0xBA317DB0 and 0x3A1A8407 is not crc32 of any plausible variant. Probe: search `.rdata`/`.data` for other uses of 0x3A1A8407 and check whether the same function's `0xB19D90BE` is a property key of the same object.
- [ ] `data-params.saveblocks.py` finds 91 block headers; 86 go through `FUN_00a51370`->`FUN_00a50e80` and 5 through `FUN_00a51360`->`FUN_00a50db0`. The split is not explained yet (the two bodies differ only in the 3rd arg of `FUN_00A200D0`); probe a caller of each to see whether variant A is the "object already has a handle" path.
- [ ] What is record field `+0x1C`? It is 0x20 for AAFilterSettings/AssassinAmbience, 4 for Accomplishment/Ambience, 0 for AssassinFilter/AvoidVehicle — NOT the size (DATA_PARAMS-033). Probe: dump the descriptor pointed to by the slot-5 getter (e.g. `0x027C2360`) and compare its attribute count with `+0x1C`.
- [ ] Is the record's trailing null dword a terminator or padding? RegionCellData (0x01E56BA8) and AmbienceRegionCellData (0x01E5AA98) both end with a null at index 17 with the next head at 18, but AssassinAmbienceRegionCellData at +0x44 packs the next table with no null. Probe: count null-terminated vs packed heads in `data-params.records.tsv` for all 142.
- [ ] Who reads `AssassinAmbienceRegionCellData`'s back-pointer array (`+0x164`, elements write `this` at `+0x10`)? Probe: `who.py 0x01955350` for the registered callback and `vt.py --class AmbienceRegionCellData*` for consumers of the array.
- [ ] Unexplained: `PostEffect` (class id E3B2F767) has a record (0x027E2DD0, size 8, no parent) but **no vtable in the registry**; its base table `0x02593798` is only reachable through `FUN_009033a0`/`FUN_00903b40`. Probe: `vt.py 0x02593798` then check whether any registered class stores it.
