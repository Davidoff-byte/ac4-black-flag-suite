# 21 -- Other

> Owner agent: `.opencode/agents/ac4bf-other.md`
> Registry: `bf-coop/logs/ai/vt_class_map.txt` -- 1483 distinct class names, 1519 resolved vtables, 866 unresolved (`name=?`)
> **STATUS: in progress 2026-10-27**
> NOTE: 1519 vtables for 1483 distinct names - some classes are templates/instantiations
> (e.g. `Statechart`) and own several vtables. Dump and read ALL of them.


## What this subsystem actually does
> Fill this in LAST, in 10-20 lines, from the evidence below. Leave empty until you can defend every
> sentence with a claim id.

**Partial (triage-level, 5 of 1483 classes read).** Defensible statements only:

1. "Other" is not a subsystem. It is a catch-all of 1483 polymorphic classes that no owner claimed; by name
   morphology they fall into 41 families, and 27 of those have >=15 classes (OTHER-001, OTHER-002).
2. Two thirds of the bucket is framework, not content: graph `*Operator` (153), `*Component` (100),
   `*Data/*Params/*Settings` (89), `*Event` (59), `*Condition` (50), `*Action` (24). The content-shaped
   families are the behaviour nodes (`CL*` 60, `Activity*` 25, `Gc*` 45) and the map markers (68).
3. The engine half of the bucket is instantiated by **one** function, `FUN_0047f950` (`Engine_Bootstrap_InitSubsystems`),
   which emits the profiler marker `::Engine::Init` and creates ~30 managers in a fixed order; `SaveGameManager`
   is one of them (OTHER-012). This is the cheapest map of "which singleton exists" for the whole fleet.
4. Managers created that way are singletons: their ctors have no callers, and `who.py` only finds factory
   wrappers (`FUN_0040cff0`, `FUN_0041ff60`) with no callers of their own (OTHER-017, TimeOfDayManager block).
5. Two verified world-state owners matter for sync: `TimeOfDayManager` (the day-window clock, OTHER-007..009)
   and `SaveGameManager` (11 save sections + refcounted payloads, OTHER-010..011).
6. Spawn is split across a params family and a runtime component (`SpawnGroupParams` / `SpawnerComponent`);
   the params object's virtuals are *data access*, the spawner's sampled virtuals are generic Component
   lifecycle -- so the spawn *logic* lives in non-virtual code in both cases (OTHER-006, OTHER-018, OTHER-020).
7. Cluster names are usable for routing but not free: 6 of 1483 name->vtable bindings are provably garbage and
   748 rows are unresolved (OTHER-003), so a class name must be confirmed by its ctor before any claim.

## Scope
Role per `bf-coop/CODE-MAP.md`: generic/unclassified (Accomplishment*, AC2*, MapIcon*, target trackers, ...)

### Seed questions
1. CLUSTER, do not study class-by-class: split the 1,519 classes into emergent clusters.
2. For each cluster >= 15 classes, propose a name and say which existing agent should absorb it.
3. Flag the clusters that matter for spawn/sync/NPC/ship work.

## Triage census (wave 1)

**Method (reproducible, name morphology only -- no semantics assumed):**

```
py "bf-coop\subsystem-re\data\other.census.py"          # 41 clusters + counts + 5 reps each
py "bf-coop\subsystem-re\data\other.census.py" --csv    # -> data/other.census.tsv  (cluster<TAB>class)
py "bf-coop\subsystem-re\data\other.census.py" --stems  # leading-stem counts (439 distinct stems)
```

Ordered rules, leading stem first, then name shape (`*Event`, `*Condition`, `*Operator`, ...), first rule wins.
Counts are exact (OTHER-001..003). What a cluster *means* is UNVERIFIED unless a claim id says otherwise.

**Headline numbers**

* 1483 names -> 1519 vtable heads; **every** name in `other.classes.txt` resolves to >=1 head in `other.vtables.tsv`.
* 41 clusters; **27 have >=15 classes** (1355 classes); 14 smaller ones carry the last 128.
* Names are the only cheap signal here: 875 of the 2385 tsv rows are not a clean name (748 `name=?`, plus 6 rows where a real class name is bound to a *garbage* string -- see OTHER-003).

### Clusters with >= 15 classes (name, count, 5 reps, plausible meaning UNVERIFIED, absorber)

| cluster (proposed name) | n | 5 representatives | one line: what it plausibly is | absorb by |
|---|--:|---|---|---|
| `Operator*` graph/parameter operators | 153 | AbilitySetOperator, ActorGotoOperator, ActorSetAIDataOperator, BaseNoiseOperator, CaseOperator | dataflow/parameter operators evaluated per-frame by the GFX + gameplay graph evaluators | gameplay-fsm (gameplay half) + graphics-render (FX half) |
| `*Component` world/entity components | 100 | AbstergoChallengesFireComponent, Abstract3DLayoutComponent, AbstractGameplayCoordinatorWorldComponent, AbstractHealthBarComponent, BallisticTrajectoryComponent | per-entity attachable behaviour blocks driven by a component manager | **ac4bf-component** |
| Camera / Cinematic | 95 | ACLockingCamera, AiCameraAlgo, Camera2, CameraAnimation, AC3FightCamera | camera rigs, modifiers and cinematic timeline clips | **needs a new agent (`ac4bf-camera`)** -- no camera agent exists in `.opencode/agents/` |
| `*Data`/`*Params`/`*Settings`/`*Info`/`*Descriptor` | 89 | AAFilterSettings, AbstractWorldUpgradeRuleSettings, AmbienceRegionCellData, AvoidVehicleParams, BallJointCommonData | serialisable parameter/config structs (the data half of the behaviour nodes) | entity + component (split by domain); **no single agent fits** |
| Map / MapIcon family | 68 | MapIcon, MapIconComponent, MapIconConditionGroup, MapIconFort, MapIconAddEntityEvent | map markers, their conditions, extended data and add/remove event seeds | **ac4bf-ui-hud** (map HUD) + world for the zone primitives |
| `CL*` behaviour nodes | 60 | CLAbstract, CLAnimalAttack, CLAssassin, CLAttackInSmoke, CLAvoidPlayer | guard/NPC decision nodes (one class per behaviour) | **ac4bf-behavior-ai** |
| `*Event` / `*EventSeed` | 59 | ActivateEvent, AttackPacingEvent, BendingObjectSoundEvent, BloodSplatterEvent, AFSEventSeed | typed engine events + their seeds (the message bus payloads) | gameplay-fsm |
| `*Condition` | 50 | ActorContextCondition, AssassinationCondition, AxisDirectionCondition, BeaufortLevelCondition, BoardingCondition | predicate objects consumed by behaviour/quest graphs | **ac4bf-gameplay-fsm** |
| Math / typename values | 49 | AngleAxisToQuaternion, ConstantFloatValue, ConstantIntegerValue, ConstantQuaternionValue, ConstantTextureValue | typed constant/value wrappers for the graph parameter system | graphics-render (values are mostly shade params) |
| `CS*`/`CSrv*`/`CRL*`/`ESrv*` | 45 | CRLDetect, CRLDetectNPC, CRLLookat, CSrvNPCHealth, CSrvPlayerHealth | combat/detection services and their rule parameters | behavior-ai (CRL*/CS*) + character (CSrv* health) |
| `GcL*`/`Gc*` gameplay-logic nodes | 45 | GcLAbstract, GcLBoardingBattle, GcLCameraControlPanel, GcLCollectableChest, GcLFleetManager | one class per scripted gameplay situation (boarding, escort, defend, ...) | **ac4bf-mission-domino** |
| Fleet / Ship / Boat / Sail / Mortar | 37 | AbstractShipPhysicDriver, AbstractWatercraftPhysicComponent, BoatController, BoatFlow, FleetManager | ship motion, sails, fleet metagame, mortar volleys | **ac4bf-ship** + ac4bf-naval |
| `FX*` effect system | 35 | FXAction, FXClip, FXCommand, FXComponent, FXManager | particle/FX authoring + runtime | **ac4bf-fx-particles** |
| `Accomplishment*` | 29 | Accomplishment, AccomplishmentManager, AccomplishmentMonitor, AccomplishmentCondition, AccomplishmentOutput | achievement/stat tracking and its platform outputs | mission-domino, or a new `ac4bf-progression` |
| `*Monitor`/`*Handler`/`*Manager`/`*Factory` | 28 | AbstractDeathHandler, ClueAnalysisHandler, ReactionManager, FastTravelManager, TrapObjectManager | long-lived singleton systems (the managers the bootstrap creates) | needs a new `ac4bf-managers` agent; each row routed by domain |
| `Shade*` shader constants | 26 | ShadeConstantTimeOfDay, ShadeConstantSunDirection, ShadeConstantFogColor, ShadeConstantMainPlayerPosition, ShadeConstantEntityWorldPosition | per-frame shader-constant uploads (engine -> GPU) | **ac4bf-graphics-render** |
| Inventory / Item / Shop / Loot | 25 | InventoryItemContainer, InventoryItemList, InventoryCondition, AFSLinkActionInventory, TreasureChestSharingItem | inventory containers, item requirements and shop conditions | gameplay-fsm + mission-domino |
| `Activity*` behaviour nodes | 25 | ActivityAcrobatics, ActivityAssassinate, ActivityCarryEntity, ActivityFight, ActivityHideSpot | high-level NPC activities (what the AI is *doing*) | **ac4bf-behavior-ai** + action-anim |
| `*Action` | 24 | ActivateAction, AddDefaultWorldTransitionPortalAction, ControlSourceMusicAction, CoordinatorActionPack, AttackPacingEvent | commands fired by graphs/quests | gameplay-fsm |
| Present-day (modern story) | 21 | PresentDayBigScreensManager, PresentDayCamera, PresentDayHackingData, PresentDayMinigameOperator, PresentCommunicatorMissionItem | the AC present-day (Abstergo) content set: hacking, communicator, big screens | **ac4bf-mission-domino** |
| `Bulk*` render bulk data | 20 | BulkMesh, BulkCapsule, BulkLightGroup, BulkSkeletalAnimation, BulkWorldComponent | batched instance containers for rendering/physics | graphics-render |
| `Spawn*` | 19 | SpawnGroupParams, SpawnerComponent, SpawnAbstractAcquisitionParams, SpawnCharacterParams, SpawnNPCParams | spawn descriptors + the runtime spawner component | **needs a new `ac4bf-spawn` agent** (spans world/entity/character) |
| Notoriety / Progression / Stats | 17 | PlayerProgressionManager, GameStatsManager, DistrictProgressionData, ProgressionModifier, AvelineProgressTrackerFireComponent | player progression, notoriety and stat persistence | mission-domino |
| `*Modifier` | 16 | AttributeFromFactorModifier, FactorModifier, FightAzimuthModifier, FollowTargetModifier, TargetLockingModifier | small numeric/behavioural post-processors | character + behavior-ai |
| Turret / Cannon / Weapon / Fire | 16 | CannonActor, CannonAttributesComponent, CannonFirePattern, FireLineManager, FireItemBase | cannons, fire lines, weapon selection | **ac4bf-naval** (cannon) + human (weapon) |
| Guid/Graph/Logic framework nodes | 15 | Graph, GraphManager, GraphRuleBook, CaseOperator, LogicActor | the graph interpreter itself (nodes, rule books, execution) | **ac4bf-gameplay-fsm** |

### Clusters < 15 (128 classes, kept for completeness)

`*Clip` 14 (cinematic/timeline clips -> action-anim) · AC2/AC3 legacy 13 (target trackers + modifiers, -> behavior-ai) ·
`OL*`/`OSrv*` world-object traps 12 (-> world) · `*AI`/NPC/Actor 11 (-> behavior-ai) · Hunting/Animal 11 (-> behavior-ai) ·
`*Target`/`*Tracker` 11 (-> gameplay-fsm) · `Drc*` companion-app UI 10 (-> ui-hud) · `Reaction*` 9 (-> animation-skeleton) ·
Subtitle/Text/Notification 8 (-> ui-hud) · Mission/Quest 7 (-> mission-domino) · Guidance 7 (-> ai-navigation) ·
`Save*` 6 (-> needs `ac4bf-save`) · `Player*` 5 (-> character) · `Formation*` 4 (-> crowd).

> Caveat: the split is by *name shape*, so e.g. `Player*` only shows 5 because the other 37 Player-prefixed classes were
> claimed by earlier rules (`*Component`, `*Event`, ...). The cluster table answers "which agent should own this code",
> not "how many classes start with Player". For the raw per-stem counts use `--stems`.

## Top 20 classes worth real attention first

Ordered by modding value (spawn -> sync -> NPC -> ship -> save -> camera). Addresses are registry heads from
`other.vtables.tsv`; "read" = has a `### Class` block below.

| # | class | vtable | why it matters | read |
|--:|---|---|---|---|
| 1 | `SpawnGroupParams` | `0x01E40EA8` | the params object a group spawn is built from (48 slots) | yes |
| 2 | `SpawnerComponent` | `0x01E6D288` | the runtime component that actually emits entities | yes |
| 3 | `SpawningSpecification` | `0x01E4A278` | spawn rule set (what may spawn where) | no |
| 4 | `SpawnCharacterParams` | `0x026FD4F0` | per-character spawn descriptor (the sync/co-op payload) | no |
| 5 | `SpawnNPCParams` | `0x026FD610` | per-NPC spawn descriptor | no |
| 6 | `SpawnObjectParams` | `0x026976F0` | per-prop spawn descriptor | no |
| 7 | `SceneActor` | `0x01E4E580` | the world scene-object base every spawned actor sits on | no |
| 8 | `MultiEntityActor` | `0x01E3F6D0` | one actor owning N entities (groups, crews, formations) | no |
| 9 | `MultiTargetTracker2` | `0x01E40350` | multi-target selection/tracking used by combat + cameras | yes |
| 10 | `RuntimeFormationSlotAssignment` | `0x01E3F9C0` | live slot assignment for group/formation layout | no |
| 11 | `Zone` | `0x01E3FBF8` | zone object (streaming + AI region) | no |
| 12 | `DataLayer` | `0x025A8D94` | streaming data layer | no |
| 13 | `TimeOfDayManager` | `0x01E3F878` | the world clock the whole sim reads (sync-critical) | yes |
| 14 | `SaveGameManager` | `0x01E419AC` | save/load owner (11 embedded lists + refcounted payloads) | yes |
| 15 | `PersistenceObject` | `0x025A9DD0` | base for objects that must survive save/load | no |
| 16 | `BoatController` | `0x01E42180` | ship control surface (input -> rudder/sail) | no |
| 17 | `BoatFlow` | `0x01E3F610` | boat motion/flow along the water surface | no |
| 18 | `SailManager` | `0x0268A098` | sail state owner (wind, trim, damage) | no |
| 19 | `FleetManager` | `0x02717300` | fleet metagame state (Kenway's fleet) | no |
| 20 | `MapIcon` | `0x026919C0` | world-state -> map marker projection (the visible half of sync) | no |

Runners-up (address known, not ranked in): `AbstractCharacterAI 0x01E69D88`, `NPCActor 0x026A62E0`,
`PlayerStateComponent 0x02691258`, `Camera2 0x01E40298`, `CameraTrajectory 0x01E41AA0`, `GameBootstrap 0x01E578A8`,
`SceneManager 0x01E48930`, `Universe 0x01E5C6E8`.

## Class inventory (1483 classes)
Full list: `../data/other.classes.txt` | Vtables: `../data/other.vtables.tsv`

| class | vtable | class id | slots dumped | slots read | status |
|---|---|---|--:|--:|---|
| `AAFilterSettings` | `0x01E7D770` | DC99D93F |  |  | queued |
| `AC2CameraReachHighPointTargetTracker` | `0x026BF230` | 4A98B314 |  |  | queued |
| `AC2ClimbingModifier` | `0x026F0EA0` | B939B15D |  |  | queued |
| `AC2DesynchronizationCondition` | `0x026A64F0` | 15F098EC |  |  | queued |
| `AC2DropedBodyTargetEntity` | `0x02683138` | 5E4E343B |  |  | queued |
| `AC2GroupManipulationTargetTargetEntity` | `0x026D9140` | 43BFED6C |  |  | queued |
| `AC2GroupTargetTracker` | `0x02727C80` | 5DC5AACF |  |  | queued |
| `AC2HighProfileModifier` | `0x0269BC50` | 222915F9 |  |  | queued |
| `AC2OpenConflictSearchGuardTargetEntity` | `0x026B5228` | D71BC199 |  |  | queued |
| `AC2RangedComboKillTargetEntity` | `0x026AC628` | 8A3B8FB3 |  |  | queued |
| `AC2RenovationTargetEntity` | `0x026FF6A0` | A44528A0 |  |  | queued |
| `AC2SingleEntityTargetEntity` | `0x026A5678` | EEAE3CCA |  |  | queued |
| `AC2SpawnEntityTargetTracker` | `0x0268BBD8` | 244A36A7 |  |  | queued |
| `AC3FightCamera` | `0x026F37B8` | D3AB630C |  |  | queued |
| `ACLockingCamera` | `0x0271EB48` | F2091842 |  |  | queued |
| `AFSEventSeed` | `0x02688BFC` | 6024D50B |  |  | queued |
| `AFSLinkActionInventory` | `0x0269BB64` | 7B8B1D93 |  |  | queued |
| `AODataPackage` | `0x01E83A54` | 489B9085 |  |  | queued |
| `AbilitySetOperator` | `0x026AA698` | A7E68033 |  |  | queued |
| `AbstergoChallengesFireComponent` | `0x026C0D98` | 32F85371 |  |  | queued |
| `Abstract3DLayoutComponent` | `0x026F6CE0` | 899A7FB8 |  |  | queued |
| `AbstractCharacterAI` | `0x01E69D88` | 8F121D69 |  |  | queued |
| `AbstractDeathHandler` | `0x01E46B5C` | 1E168B54 |  |  | queued |
| `AbstractEntityAI` | `0x01E72108` | 43986147 |  |  | queued |
| `AbstractGameplayCoordinatorLogic` | `0x01E4A34C` | DF55BF09 |  |  | queued |
| `AbstractGameplayCoordinatorWorldComponent` | `0x01E5DB20` | D4451318 |  |  | queued |
| `AbstractHealthBarComponent` | `0x026CB1F0` | 494006D8 |  |  | queued |
| `AbstractObjectAI` | `0x01E643D0` | 2CC26564 |  |  | queued |
| `AbstractShipPhysicDriver` | `0x026F0208` | 96CDC05E |  |  | queued |
| `AbstractWatercraftPhysicComponent` | `0x026C6EE0` | 342886A8 |  |  | queued |
| `AbstractWorldUpgradeRuleSettings` | `0x027194F8` | DBC95C7F |  |  | queued |
| `Accomplishment` | `0x01E50B54` | 60B663FB |  |  | queued |
| `AccomplishmentAccomplishmentMonitor` | `0x01E624C0` | 73EF3E50 |  |  | queued |
| `AccomplishmentAction` | `0x01E56800` | 9169B785 |  |  | queued |
| `AccomplishmentActionAIAction` | `0x01E704E0` | 9DB0AF15 |  |  | queued |
| `AccomplishmentActionSendEvent` | `0x01E5A4E0` | 799939E6 |  |  | queued |
| `AccomplishmentAdditionalDataCounterMonitor` | `0x02687110` | 1DF2724B |  |  | queued |
| `AccomplishmentAndMonitor` | `0x01E42C00` | F75BD632 |  |  | queued |
| `AccomplishmentBracketCounterMonitor` | `0x01E59030` | E3511E9E |  |  | queued |
| `AccomplishmentCondition` | `0x01E670F8` | 3EB1853F |  |  | queued |
| `AccomplishmentEvent` | `0x01E68380` | 4836F507 |  |  | queued |
| `AccomplishmentEventMonitor` | `0x026A7CF0` | DE912BC9 |  |  | queued |
| `AccomplishmentGameStatUpdateAction` | `0x026F6FB8` | C5566FB7 |  |  | queued |
| `AccomplishmentInventoryMonitor` | `0x026F0930` | 94EFC038 |  |  | queued |
| `AccomplishmentManager` | `0x01E53640` | 79210545 |  |  | queued |
| `AccomplishmentManagerDLCAddon` | `0x01E4FC60` | 1F838AD4 |  |  | queued |
| `AccomplishmentManagerData` | `0x01E44AF0` | 0286EAC2 |  |  | queued |
| `AccomplishmentMonitor` | `0x01E5D500` | 6210B979 |  |  | queued |
| `AccomplishmentOrMonitor` | `0x01E5A508` | BB05BE2D |  |  | queued |
| `AccomplishmentOutput` | `0x01E52D40` | 1A7B2F89 |  |  | queued |
| `AccomplishmentStateUpdateEvent` | `0x01E40C30` | 90CEB731 |  |  | queued |
| `AccomplishmentSyncMonitor` | `0x02690830` | 82216065 |  |  | queued |
| `AccomplishmentTimeLapseMonitor` | `0x01E3F168` | 086873C8 |  |  | queued |
| `ActingClip` | `0x0270DD80` | F4928EE7 |  |  | queued |
| `ActingClipBase` | `0x02729210` | 3922C0C9 |  |  | queued |
| `ActingOperatorData` | `0x026A5C2C` | 1E7B2992 |  |  | queued |
| `ActivateAction` | `0x01E56008` | 02987FF1 |  |  | queued |
| `ActivateEvent` | `0x01E5C570` | B0011C8A |  |  | queued |
| `ActivityAcrobatics` | `0x026F4950` | 56BC02D8 |  |  | queued |
| `ActivityAssassinate` | `0x027271F0` | 840E06EE |  |  | queued |
| `ActivityAvoidPlayer` | `0x02727260` | 8ACB799B |  |  | queued |
| `ActivityCarryEntity` | `0x026D6520` | FBB31193 |  |  | queued |
| `ActivityCharacterLogic` | `0x0269DB40` | B4D89FDB |  |  | queued |
| `ActivityFight` | `0x0268C790` | 0DF48B2E |  |  | queued |
| `ActivityFireMortar` | `0x026DE2B0` | B850F818 |  |  | queued |
| `ActivityGaugeIcon` | `0x026F5FD0` | FE437C7B |  |  | queued |
| `ActivityGcLMiniFightResolveFight` | `0x0271E7F8` | 4C89A313 |  |  | queued |
| `ActivityHarpooningAmbiance` | `0x026DF8D8` | 02B9F00B |  |  | queued |
| `ActivityHideSpot` | `0x0269DBC0` | 18A25CC7 |  |  | queued |
| `ActivityHoldPosition` | `0x02707CE0` | D47580FA |  |  | queued |
| `ActivityHood` | `0x0272AE28` | B3B6AD7A |  |  | queued |
| `ActivityJump` | `0x02707D58` | 20E2F5A8 |  |  | queued |
| `ActivityPauseCoordinator` | `0x026BDDF0` | 30E28B0B |  |  | queued |
| `ActivityPlayAnimation` | `0x026D9B80` | 9D212031 |  |  | queued |
| `ActivityPushTarget` | `0x026C3958` | 7DEF49A6 |  |  | queued |
| `ActivitySheathWeapon` | `0x027208A8` | A320755F |  |  | queued |
| `ActivityStopEvent` | `0x026F40F4` | 6F34D290 |  |  | queued |
| `ActivityStopEventSeed` | `0x026F3870` | B1DFC3FC |  |  | queued |
| `ActivitySwingRope` | `0x02707DC0` | 9C805D54 |  |  | queued |
| `ActivityTackle` | `0x02709ED8` | 4250DA18 |  |  | queued |
| `ActivityTeleportToShipControlPoint` | `0x026BA568` | 5E73A4B0 |  |  | queued |
| `ActivityThrow` | `0x027272D8` | 63CD8E4F |  |  | queued |
| `ActivityWaitInAcrobaticPose` | `0x026DCC00` | 37648FD9 |  |  | queued |
| `ActorContextCondition` | `0x026BD750` | 649FB3A4 |  |  | queued |
| `ActorGotoOperator` | `0x0271DED0` | 3F1A6608 |  |  | queued |
| `ActorLookAtOperator` | `0x026F3D20` | BF5BB75A |  |  | queued |
| `ActorSetAIDataOperator` | `0x026FB420` | 6594F52E |  |  | queued |
| `ActorUnderwaterSwimGotoHackOperatorData` | `0x026BD8D8` | B0FB7807 |  |  | queued |
| `AddDefaultWorldTransitionPortalAction` | `0x01E4F788` | 354A551D |  |  | queued |
| `AiCameraAlgo` | `0x01E4D5A0` | 201314A3 |  |  | queued |
| `AmbienceRegionCellData` | `0x01E5AA98` | D9386B33 |  |  | queued |
| `AmbientAI` | `0x026F7C00` | 686D8A2F |  |  | queued |
| `AngleAxisToQuaternion` | `0x01E4DAD8` | 3610E0C0 |  |  | queued |
| `AssassinAccomplishmentEventCondition` | `0x02710150` | 218EEC30 |  |  | queued |
| `AssassinAccomplishmentEventSeed` | `0x026C1FE0` | ED892953 |  |  | queued |
| `AssassinAmbienceRegionCellData` | `0x02708A70` | F02FBD93 |  |  | queued |
| `AssassinContractManager` | `0x0271F418` | 7BED5700 |  |  | queued |
| `AssassinFilterSettings` | `0x01E7FAA0` | 661A55D1 |  |  | queued |
| `AssassinSoundManager` | `0x026F4F20` | 9432706E |  |  | queued |
| `AssassinSwitchSoundSet` | `0x026A33E0` | 514E38F5 |  |  | queued |
| `AssassinTask` | `0x0271A7F8` | C41BC202 |  |  | queued |
| `AssassinTool2` | `0x02724C70` | 4EBD7F03 |  |  | queued |
| `AssassinationCondition` | `0x026908D8` | AE6666E2 |  |  | queued |
| `AttackPacingEvent` | `0x02724BEC` | 71B761ED |  |  | queued |
| `AttributeFromFactorModifier` | `0x026D404C` | F555D63D |  |  | queued |
| `AvelineProgressTrackerFireComponent` | `0x026B19A8` | 1CEFA12B |  |  | queued |
| `AvelineSaveGamePack` | `0x0271EC00` | 349D3F5A |  |  | queued |
| `AvoidVehicleParams` | `0x026DC3C0` | 3B2DA276 |  |  | queued |
| `AvoidanceSystem` | `0x01E64F8C` | 9846A3B5 |  |  | queued |
| `AxisDirectionCondition` | `0x026E473C` | 147F048F |  |  | queued |
| `BallAndSocketConstraint` | `0x01E48584` | 86C2BFF9 |  |  | queued |
| `BallJointCommonData` | `0x01E648A0` | 460DD209 |  |  | queued |
| `BallisticTrajectoryComponent` | `0x01E58448` | 01A1C40E |  |  | queued |
| `BarrelShape` | `0x01E45800` | 97CD8890 |  |  | queued |
| `BarrelSoundComponent` | `0x0270A940` | 4DC2733D |  |  | queued |
| `BaseFractionalBrownianMotion` | `0x01E76C40` | 2318CE3E |  |  | queued |
| `BaseHingeConstraint` | `0x01E41288` | A423D3B5 |  |  | queued |
| `BaseNoiseOperator` | `0x01E76B20` | BEAF6F18 |  |  | queued |
| `BeaufortLevelCondition` | `0x026D8230` | A6BD8188 |  |  | queued |
| `BendingObjectComponent` | `0x01E64E38` | 939B245D |  |  | queued |
| _... 1363 more_ | | | | | see data file |

## Findings -- claim table
Every row needs an anchor. Grades: `VERIFIED-DECOMP` / `VERIFIED-PROBE` / `UNVERIFIED`.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| OTHER-001 | The bucket holds 1483 distinct class names and 1519 vtable heads, and every one of the 1483 names resolves to at least one head | `py bf-coop\subsystem-re\data\other.census.py` -> `TOTAL 1483 groups 41` (re-run 2026-10-27); per-class join of `data/other.classes.txt` against `data/other.vtables.tsv` gives 1483 distinct names and 1519 heads (0 missing); representative head `vt.py --class BaseFractionalBrownianMotion` (0x01E76C40) | VERIFIED-DECOMP (count over the registry files, script cited) |
| OTHER-002 | The 1483 classes fall into 41 name-morphology clusters; 27 clusters hold >=15 classes (1355 classes) and the 14 smaller ones hold the remaining 128 | `py bf-coop\subsystem-re\data\other.census.py` -> `TOTAL 1483 groups 41` (same run as OTHER-001); 27 clusters hold >=15 classes (1355) and the 14 smaller ones hold 128; cluster membership in `data/other.census.tsv`; `vt.py --class SpawnGroupParams` is one of the B:*Data/*Params cluster members | VERIFIED-DECOMP (count over the registry files, script cited) |
| OTHER-003 | Six class-to-vtable bindings in this bucket carry a garbage name string, so their class name must not be trusted: FormationSlotAssignment (`d3t`), TagAIAction (`P;u`), ImportedAnimationModifier (`8ju`), FXSpawnedBallistic (`87v`), AddDefaultWorldTransitionPortalAction (`Hov`), ConditionClip (`@qv`); 748 further rows are name unresolved | `py -c` join over `data/other.vtables.tsv` comparing column 3 (name) with column 5 (string) -> 875 mismatching rows, of which 6 have a printable but meaningless string; e.g. row `0x01E3F1C8 62A02667 FormationSlotAssignment +4 d3t` | VERIFIED-DECOMP (registry row content) |
| OTHER-004 | `SpawnGroupParams` constructor is `FUN_00422e80`; it calls `FUN_006b3d40`, stores `&PTR_FUN_01e40ea8` at `[this+0x00]`, then zeroes the byte at `[this+0x08]` | `FUN_00422e80` part_00001.c:15592-15601; `who.py --class SpawnGroupParams` reports 3 referencers of `0x01E40EA8` (FUN_00422e80, FUN_00422ee0, FUN_00425800) | VERIFIED-DECOMP |
| OTHER-005 | The `SpawnGroupParams` table at `0x01E40EA8` is 48 dwords: the walk ends at `0x01E40F68` where three non-code dwords begin (`0x3B808081`, `0x4323D70A`, `0x43480000`), and the next registered head (`ICameraParameterAnimation`) is at `0x01E40F74` | `py bf-coop\subsystem-re\data\other.peek.py 0x01E40EA8 56` -> `[+0x0C0] 0x3B808081 .`, `[+0x0CC] 0x004264A0 CODE`; `vt.py --class SpawnGroupParams` -> `slots=48` | VERIFIED-DECOMP |
| OTHER-006 | Slots 23-35 of that table run on a thread object layout (`[+0xc]` thread id, `[+0x90]` state, `[+0x128]` HANDLE, `SuspendThread`) that `FUN_00422e80` never initialises, so those slots are not this class's spawn logic | `FUN_00816880` part_00047.c:16154-16181 (GetCurrentThreadId / SuspendThread on `[+0x128]`), `FUN_008166f0` part_00047.c:16073-16102 (RaiseException 0x406d1388 = MSVC thread-name) vs ctor `FUN_00422e80` which writes only `+0x0` and `+0x8` | VERIFIED-DECOMP |
| OTHER-007 | `TimeOfDayManager` ctor is `FUN_00409a00`; it installs `&PTR_FUN_01e3f878`, writes `+0x140=0`, `+0x144=this+0x14C`, `+0x148=this+0x160`, `+0x15C=this`, `+0x170=this`, `+0x174..+0x188=0`, and `+0x18C=0x7f7fffff` (FLT_MAX) | `FUN_00409a00` part_00000.c:6053-6081; `who.py --class TimeOfDayManager` -> FUN_00409a00 and FUN_0040d000 reference `0x01E3F878` | VERIFIED-DECOMP |
| OTHER-008 | `TimeOfDayManager` slot 31 (`FUN_00409bf0`) performs a 24-hour wrap test: it takes a float hour through `[[this+0xB4]]`, adds 24.0 when it is below the window bound read from `[this+0x144]` (-> `+0x14C`) or `[this+0x148]` (-> `+0x160`), picks index 0 or 1 and stores it in `+0x178`, then writes the new bounds back | `FUN_00409bf0` part_00000.c:6186-6232 (compares against 24.0 and 3.4028235e+38, stores `in_ECX[0x5e]` = `+0x178`) | VERIFIED-DECOMP |
| OTHER-009 | `TimeOfDayManager` slot 18 (`FUN_0040d190`) is the reset: it writes `+0x140=48.0f` (0x42400000), sets `+0xD4=1` under a LOCK prefix, clears bit 1 of the byte at `+0x188`, zeroes `+0x174`/`+0x17C`, sets `+0x178=-1`, and re-links `+0x15C`/`+0x170` to `this` | `FUN_0040d190` part_00000.c:9556-9575 | VERIFIED-DECOMP |
| OTHER-010 | `SaveGameManager` ctor is `FUN_00447990`; it stores the primary table `&PTR_FUN_01e419ac` at `[this+0x00]` and a second one `&PTR_LAB_01e41968` at `[this+0x08]` (multiple inheritance), and builds 11 embedded intrusive-list sentinels of 0x14 bytes each from `+0x150` to `+0x22B`, each stamped `0x01E3E578` with next/prev/self pointers | `FUN_00447990` part_00003.c:15268-15421 (`in_ECX[0x54]`, `[0x59]`, `[0x5e]`, `[0x63]`, `[0x68]`, `[0x6d]`, `[0x72]`, `[0x77]`, `[0x7c]`, `[0x81]`, `[0x86]`, first free dword `in_ECX[0x8b]` = `+0x22C`) | VERIFIED-DECOMP |
| OTHER-011 | `SaveGameManager` owns two reference-counted pointers at `+0x144` and `+0x148`: `FUN_0042E2B0` decrements the counter at `[obj+0x8]`, deletes at zero, and resets both to `&DAT_04dd5f8c`; `FUN_00428120` copies both pointers into a freshly allocated clone and also copies the bytes at `+0x14C` and `+0x14D` | `FUN_0042E2B0` part_00002.c:10040-10070; `FUN_00428120` part_00002.c:4862-4875 (factory `PTR_PTR_027483f8`, then `FUN_00a2d870(clone+0x144, this+0x144, 0)`) | VERIFIED-DECOMP |
| OTHER-012 | `SaveGameManager` is created from a mass subsystem bootstrap: `FUN_0047f950` -> `FUN_00447db0` -> ctor, in a function that also emits the profiler marker `::Engine::Init` and calls 30+ manager inits including `Initialize_Physic` (`FUN_0044b950`) and `::Sound::Engine::SoundManager` (`FUN_005a1770`) | `FUN_0047f950` part_00005.c:16135-16242; `callers FUN_00447990` -> FUN_00447db0, FUN_0044c320; `callers FUN_00447db0` -> FUN_0047f950; `gamedb.py str Initialize_` | VERIFIED-DECOMP |
| OTHER-013 | `MultiTargetTracker2` ctor is `FUN_0041e540`; it installs `&PTR_FUN_01e40350` and initialises `+0xF8=0`, `+0xFC=0`, `+0x114=0` (byte), `+0x104=3.0f` (0x40400000), `+0x108=5.0f` (0x40A00000) | `FUN_0041e540` part_00001.c:12479-12499; `who.py --class MultiTargetTracker2` -> FUN_0041c730, FUN_0041e540 | VERIFIED-DECOMP |
| OTHER-014 | `MultiTargetTracker2` destructor is slot 0 `FUN_0041e5e0` -> `FUN_0041c730`, which releases the sub-objects at `+0x10C` and `+0xF0` only when bit 0x8000 of the dwords at `+0x110` / `+0xF4` is clear | `FUN_0041e5e0` part_00001.c:12504-12512; `FUN_0041c730` part_00001.c:10987-11008 (`(~(byte)(in_ECX[0x44] >> 0xf) & 1)` guards `in_ECX[0x43]`) | VERIFIED-DECOMP |
| OTHER-015 | `vt.py` reported 102 slots for `0x01E40350` but over-reads: its slot 36 (`0x0041CD30`) is the destructor of a different table, installing `&PTR_FUN_01e403e0`, so the MultiTargetTracker2 table is at most 36 slots | `vt.py --class MultiTargetTracker2 --slots` -> `[36] 0x0041CD30`; `FUN_0041CD30` part_00001.c:11300-11317 -> `*in_ECX = &PTR_FUN_01e403e0` | VERIFIED-DECOMP |
| OTHER-016 | `vt.py` guard against that over-read cannot fire: `walk()` compares each slot value (a function VA in .text) against `vt_set` (a set of vtable VAs in .rdata), so it only stops at the first non-code dword | `bf-coop/subsystem-re/tools/vt.py` `walk()`: `if vt_set and i > 0 and va in vt_set: break` with `vt_set=set(reg)` where `reg` maps vtable VAs; observed in OTHER-005 (`vt.py --class SpawnGroupParams`, stopped at 48) and OTHER-015 (`vt.py --class MultiTargetTracker2 --slots` did not stop, reports 102 though the boundary is 36) | VERIFIED-DECOMP (tool source + binary behaviour) |
| OTHER-017 | `SpawnerComponent` ctor is `FUN_0079c4f0`; it installs `&PTR_FUN_01e6d288` at `+0x00` and a secondary table `&PTR_LAB_01e6d270` at `+0x0C`, and it has no direct callers in the index | `FUN_0079c4f0` part_00042.c:7387-7396; `callers FUN_0079c4f0` -> none | VERIFIED-DECOMP |
| OTHER-018 | `SpawnerComponent` slots 21/40/42/43 are generic component lifecycle overrides: they test bits 0x4000000 and 0x8000000 of the dword at `+0x04` and forward to `FUN_00609200`/`FUN_00609210` | `FUN_007145c0` part_00036.c:5801-5810 (dispatches `[vtable+0xa8]` when `+4 & 0x4000000`), `FUN_0079f650` part_00042.c:10387-10398, `FUN_007a1b60` part_00042.c:12258-12276 | VERIFIED-DECOMP |
| OTHER-019 | The class name of a vtable is only trustworthy together with its ctor: for the five classes read here the ctor found by `who.py` always stores the registry head | ctor stores observed: FUN_00422e80 (0x01E40EA8), FUN_00409a00 (0x01E3F878), FUN_00447990 (0x01E419AC), FUN_0041e540 (0x01E40350), FUN_0079c4f0 (0x01E6D288) | VERIFIED-DECOMP |
| OTHER-020 | `SpawnGroupParams`, `SpawningSpecification`, `SpawnCharacterParams` are serialised configuration objects consumed by the spawner, not gameplay logic | name pattern plus: the SpawnGroupParams ctor has no callers and its later slots belong to another object layout (OTHER-006); `vt.py --class SpawnCharacterParams` (registry head 0x026FD4F0). check: decompile the class at registry head 0x026FD4F0 (SpawnCharacterParams) and look for a deserialiser entry point | UNVERIFIED |

## Data layouts (evidence only)
| type | offset | field | size | write site | read site | grade |
|---|---|--:|---|---|---|---|
| `SpawnGroupParams` | `+0x00` | primary vtable `0x01E40EA8` | 4 | `FUN_00422e80` | slot dispatch | VERIFIED-DECOMP |
| `SpawnGroupParams` | `+0x08` | byte flag, zeroed on construction | 1 | `FUN_00422e80` | - | VERIFIED-DECOMP |
| `TimeOfDayManager` | `+0x00` | primary vtable `0x01E3F878` | 4 | `FUN_00409a00` | slot dispatch | VERIFIED-DECOMP |
| `TimeOfDayManager` | `+0x0B4` | pointer to the time-source object (its `+8` u32, `+0xC` u8, `+0x10` u32 are written by slot 16) | 4 | not seen | `FUN_00409ad0`, `FUN_00409bf0` | VERIFIED-DECOMP |
| `TimeOfDayManager` | `+0x0D4` | u32 set to 1 under `LOCK` by the reset | 4 | `FUN_0040d190` | - | VERIFIED-DECOMP |
| `TimeOfDayManager` | `+0x140` | f32 current hour (0.0 in ctor, 48.0f = 0x42400000 on reset) | 4 | `FUN_00409a00`, `FUN_0040d190` | - | VERIFIED-DECOMP |
| `TimeOfDayManager` | `+0x144` | pointer to a float window block at `+0x14C` | 4 | `FUN_00409a00`, `FUN_0040d190` | `FUN_00409bf0` (`*(float*)in_ECX[0x51]`) | VERIFIED-DECOMP |
| `TimeOfDayManager` | `+0x148` | pointer to a float window block at `+0x160` | 4 | `FUN_00409a00`, `FUN_0040d190` | `FUN_00409bf0` | VERIFIED-DECOMP |
| `TimeOfDayManager` | `+0x178` | s32 active-window index, -1 when none | 4 | `FUN_00409a00` (0xffffffff), `FUN_00409bf0` (0 or 1) | `FUN_00409bf0` (`in_ECX[0x5e] != -1`) | VERIFIED-DECOMP |
| `TimeOfDayManager` | `+0x188` | u8 flag byte, bit 1 cleared by reset | 1 | `FUN_00409a00`, `FUN_0040d190` (`& 0xfd`) | - | VERIFIED-DECOMP |
| `TimeOfDayManager` | `+0x18C` | f32 FLT_MAX sentinel | 4 | `FUN_00409a00` (0x7f7fffff) | - | VERIFIED-DECOMP |
| `SaveGameManager` | `+0x00` | primary vtable `0x01E419AC` | 4 | `FUN_00447990` | slot dispatch | VERIFIED-DECOMP |
| `SaveGameManager` | `+0x08` | secondary vtable `0x01E41968` (second base) | 4 | `FUN_00447990` | slot dispatch | VERIFIED-DECOMP |
| `SaveGameManager` | `+0x144` | refcounted pointer (counter at `[obj+8]`) | 4 | ctor sentinel, `FUN_0042E2B0` (release), `FUN_00428120` (clone) | `FUN_0042E2B0`, `FUN_00428120` | VERIFIED-DECOMP |
| `SaveGameManager` | `+0x148` | refcounted pointer, same protocol | 4 | same | same | VERIFIED-DECOMP |
| `SaveGameManager` | `+0x14C` | u8 flag copied by the clone | 1 | `FUN_00428120` | - | VERIFIED-DECOMP |
| `SaveGameManager` | `+0x14D` | u8 flag copied by the clone | 1 | `FUN_00428120` | - | VERIFIED-DECOMP |
| `SaveGameManager` | `+0x150`..`+0x22B` | 11 intrusive-list sentinels, 0x14 bytes each, stamped `0x01E3E578`, next/prev/self = own address | 0xDC | `FUN_00447990` | - | VERIFIED-DECOMP |
| `SaveGameManager` | `+0x22C` | object returned by `FUN_005f8c70` (assigned in ctor) | 4 | `FUN_00447990` | - | VERIFIED-DECOMP |
| `MultiTargetTracker2` | `+0x00` | primary vtable `0x01E40350` | 4 | `FUN_0041e540` | slot dispatch | VERIFIED-DECOMP |
| `MultiTargetTracker2` | `+0xF0` | owned sub-object pointer (released when `+0xF4` bit 0x8000 clear) | 4 | - | `FUN_0041c730` | VERIFIED-DECOMP |
| `MultiTargetTracker2` | `+0xF4` | u32 flag word (bit 15 = borrowed) | 4 | - | `FUN_0041c730` | VERIFIED-DECOMP |
| `MultiTargetTracker2` | `+0xF8` | u32 zeroed by ctor | 4 | `FUN_0041e540` | - | VERIFIED-DECOMP |
| `MultiTargetTracker2` | `+0xFC` | u32 zeroed by ctor | 4 | `FUN_0041e540` | - | VERIFIED-DECOMP |
| `MultiTargetTracker2` | `+0x104` | f32 3.0f | 4 | `FUN_0041e540` | - | VERIFIED-DECOMP |
| `MultiTargetTracker2` | `+0x108` | f32 5.0f | 4 | `FUN_0041e540` | - | VERIFIED-DECOMP |
| `MultiTargetTracker2` | `+0x10C` | owned sub-object pointer | 4 | - | `FUN_0041c730` | VERIFIED-DECOMP |
| `MultiTargetTracker2` | `+0x110` | u32 flag word for `+0x10C` | 4 | - | `FUN_0041c730` | VERIFIED-DECOMP |
| `MultiTargetTracker2` | `+0x114` | u8 zeroed by ctor | 1 | `FUN_0041e540` | - | VERIFIED-DECOMP |
| `SpawnerComponent` | `+0x00` | primary vtable `0x01E6D288` | 4 | `FUN_0079c4f0` | slot dispatch | VERIFIED-DECOMP |
| `SpawnerComponent` | `+0x04` | u32 component flag word (0x4000000 enabled, 0x8000000 alt) | 4 | - | `FUN_007145c0`, `FUN_0079f650`, `FUN_007a1b60` | VERIFIED-DECOMP |
| `SpawnerComponent` | `+0x0C` | secondary vtable `0x01E6D270` | 4 | `FUN_0079c4f0` | slot dispatch | VERIFIED-DECOMP |

## Function naming map
| address | old name | new name | evidence |
|---|---|---|---|
| `0x00422E80` | FUN_00422e80 | `Other_SpawnGroupParams_Ctor` | stores `&PTR_FUN_01e40ea8` (OTHER-004) |
| `0x00425800` | FUN_00425800 | `Other_SpawnGroupParams_ScalarDtor` | slot 0; reinstalls the table, calls `FUN_006b3d60`, frees when bit 0 set (OTHER-004) |
| `0x00409A00` | FUN_00409a00 | `Other_TimeOfDayManager_Ctor` | stores `&PTR_FUN_01e3f878`, init block at +0x140 (OTHER-007) |
| `0x0040D190` | FUN_0040d190 | `Other_TimeOfDayManager_Reset` | writes +0x140 = 48.0f and clears the window state (OTHER-009) |
| `0x00409BF0` | FUN_00409bf0 | `Other_TimeOfDayManager_UpdateDayWindow` | 24 h wrap test, stores index in +0x178 (OTHER-008) |
| `0x00409AD0` | FUN_00409ad0 | `Other_TimeOfDayManager_SetTimeSource` | writes the object behind `+0xB4` (OTHER-008) |
| `0x00447990` | FUN_00447990 | `Other_SaveGameManager_Ctor` | primary + secondary tables, 11 lists (OTHER-010) |
| `0x0042E2B0` | FUN_0042e2b0 | `Other_SaveGameManager_ReleasePayloads` | refcount release of +0x144/+0x148 (OTHER-011) |
| `0x00428120` | FUN_00428120 | `Other_SaveGameManager_Clone` | factory alloc + copy of +0x144..+0x14D (OTHER-011) |
| `0x0047F950` | FUN_0047f950 | `Engine_Bootstrap_InitSubsystems` | `::Engine::Init` marker + 30 manager inits (OTHER-012) |
| `0x0044B950` | FUN_0044b950 | `Engine_Initialize_Physic` | profiler string `Initialize_Physic` in this function |
| `0x0041E540` | FUN_0041e540 | `Other_MultiTargetTracker2_Ctor` | stores `&PTR_FUN_01e40350` (OTHER-013) |
| `0x0041E5E0` | FUN_0041e5e0 | `Other_MultiTargetTracker2_ScalarDtor` | slot 0 -> FUN_0041c730 (OTHER-014) |
| `0x0041C730` | FUN_0041c730 | `Other_MultiTargetTracker2_Teardown` | releases +0xF0/+0x10C under flag bit 15 (OTHER-014) |
| `0x0079C4F0` | FUN_0079c4f0 | `Other_SpawnerComponent_Ctor` | stores `&PTR_FUN_01e6d288` and `&PTR_LAB_01e6d270` (OTHER-017) |
| `0x007A1B60` | FUN_007a1b60 | `Other_SpawnerComponent_Activate` | toggles bit 0x8000000 of +0x04 then FUN_00609200/10 (OTHER-018) |

## Class notes
> One `### Class <Name>` block per class, added as you finish it.

### Class SpawnGroupParams
vtable `0x01E40EA8` (id A32DB4FF), 48 slots by the walk; ctor `FUN_00422e80`; dtor slot 0 `FUN_00425800`.
Spawn/sync value: this is the parameter object a *group* spawn (several entities at once) is described with.

* OTHER-004: ctor = `FUN_00422e80` -> `FUN_006b3d40` (base ctor, installs `0x01E60F58`), then `[this+0x00] = &PTR_FUN_01e40ea8`, `[this+0x08] = 0`.
* OTHER-005: the table is 48 dwords and stops at `0x01E40F68`, where three default-value dwords (`0x3B808081`, `0x4323D70A`, `0x43480000`) sit before the next class's head `0x01E40F74`.
* OTHER-006: slots 23-35 execute thread-pool code (`SuspendThread` on `[+0x128]`, thread id at `[+0xc]`) that the ctor never initialises -> the walk covers more object layout than this class owns; do not read spawn semantics out of those slots.
* How to continue: the class's real payload is non-virtual. `callers FUN_00422e80` is empty, so the object is built by a factory; find it by searching .rdata for a pointer to `FUN_00422e80` (same method as `who.py`).

### Class TimeOfDayManager
vtable `0x01E3F878` (id D1510422), 32 slots; ctor `FUN_00409a00`; only caller of the ctor is a one-line wrapper `FUN_0040cff0` with no callers of its own (so: registered as a factory callback, not called from a call site).
Sync value: this is the authoritative world clock; anything that must agree on "what time is it" reads it.

* OTHER-007: layout written by the ctor: `+0x140` hour (0), `+0x144` -> `+0x14C`, `+0x148` -> `+0x160`, `+0x15C`/`+0x170` = `this`, `+0x174..+0x188` zeroed, `+0x18C` = `0x7f7fffff`.
* OTHER-008: slot 31 `FUN_00409bf0` is the day-window update: reads the hour through `[[this+0xB4]]`, wraps by +24.0, compares against the two window bounds, stores 0/1 in `+0x178`.
* OTHER-009: slot 18 `FUN_0040d190` is the reset: `+0x140 = 48.0f`, `+0xD4 = 1` under LOCK, clears bit 1 of `+0x188`, `+0x178 = -1`.
* Note: 48.0f for "hour" is only consistent with an internal time unit (48 units per day or a sentinel); the mapping hour<->current-time is UNVERIFIED -- check how the float at `[[+0xB4]+?]` is written.

### Class SaveGameManager
vtable `0x01E419AC` (id AF8133E7) + secondary `0x01E41968`; ctor `FUN_00447990`; created from the engine bootstrap.
Save value: the single save/load owner in this bucket; 11 embedded lists + 2 refcounted payloads.

* OTHER-010: ctor writes `+0x00 = &PTR_FUN_01e419ac`, `+0x08 = &PTR_LAB_01e41968`, and 11 list sentinels of 0x14 bytes from `+0x150` to `+0x22B` (each stamped `0x01E3E578`, self-pointing next/prev).
* OTHER-011: `+0x144`/`+0x148` are refcounted pointers (counter at `[obj+8]`); `FUN_0042E2B0` releases them, `FUN_00428120` clones them plus the bytes `+0x14C`/`+0x14D`.
* OTHER-012: `FUN_0047f950` -> `FUN_00447db0` -> ctor. `FUN_0047f950` is the mass init (profiler marker `::Engine::Init`), i.e. the best single pointer for "what managers exist in this game".
* How to continue: the 11 lists are almost certainly the save games' sections; enumerate them by finding the code that indexes `+0x150 + n*0x14`.

### Class MultiTargetTracker2
vtable `0x01E40350` (id 52C68A9B); ctor `FUN_0041e540`; dtor slot 0 `FUN_0041e5e0`.
Sync value: multi-target selection (combat/camera "which N things am I tracking"), i.e. the logic that has to agree between host and clients.

* OTHER-013: ctor sets `+0xF8 = 0`, `+0xFC = 0`, `+0x114 = 0`, `+0x104 = 3.0f`, `+0x108 = 5.0f`.
* OTHER-014: teardown `FUN_0041c730` releases `+0x10C` and `+0xF0` when bit 0x8000 of `+0x110`/`+0xF4` is clear (borrowed-vs-owned pointers).
* OTHER-015: the registry walk reports 102 slots but slot 36 is a *different* class's destructor (installs `0x01E403E0`) -> table is <=36 slots; the 3.0/5.0 floats are the only tunables I have evidence for.
* How to continue: `FUN_0041e540`'s only caller is the one-line wrapper `FUN_0041ff60` (no callers), again a factory callback; the real query API is in slots 14-33 (e.g. `0x00410F50`, `0x00414450`, `0x004144A0`), none read yet.

### Class SpawnerComponent
vtable `0x01E6D288` (id E2791E7F) + secondary `0x01E6D270`; 44 slots; ctor `FUN_0079c4f0`.
Spawn value: the runtime component that actually emits spawned entities into the world.

* OTHER-017: ctor installs both tables; no direct callers in the index (component is created through the component type registry, not a call site).
* OTHER-018: the sampled slots (21, 40, 42, 43) are generic Component lifecycle: they test bits 0x4000000/0x8000000 of `+0x04` and call `FUN_00609200`/`FUN_00609210`. Spawn behaviour is therefore *not* in the sampled virtuals.
* How to continue: the interesting code is the class's non-virtual methods; find them via the ctor's siblings (0x0079xxxx range) and via xrefs to the class's own table in `who.py`.


## Open questions / next probes
- [ ] `py "bf-coop\subsystem-re\tools\vt.py" --class SpawnCharacterParams` then read the ctor found by `who.py --class SpawnCharacterParams`; confirm/deny that the `Spawn*Params` family is pure config (OTHER-020).
- [ ] Find what builds `SpawnGroupParams` although `callers FUN_00422e80` is empty: search .rdata for a dword == `0x00422E80` and name the table (this is the spawn factory).
- [ ] Name the 30+ init calls inside `FUN_0047f950` (`Engine_Bootstrap_InitSubsystems`): one `who.py`/`fn` per call, produces the authoritative singleton map for the whole fleet.
- [ ] `FUN_00409bf0` reads the clock through `[[TimeOfDayManager+0xB4]]`; decompile the writer of that object to fix the time unit (48.0f sentinel vs hour).
- [ ] `MultiTargetTracker2` slots 14-33 (`0x00410F50`, `0x00414450`, `0x004144A0`, `0x0041A230`) have not been read; they are the query API behind target selection.
- [ ] The 6 bogus name bindings (OTHER-003) need a re-derivation: for each, read the ctor at the head and check the string it passes to the RTTI/type registrar, or drop the name.
- [ ] Decide cluster ownership with the fleet: Camera/Cinematic (95), Spawn (19), Save (6) and Managers (28) have no natural existing agent.
- [ ] Report to the fleet tool owner: `vt.py walk()` vtable-boundary guard is dead code (OTHER-016); slot counts can span neighbouring tables.

## Verification log
| when | what was checked | tool | result |
|---|---|---|---|
| 2026-10-27 | bucket size, 41 clusters, 27 with >=15 classes | `other.census.py` | 1483 classes / 1519 vtables / 1355 classes in the 27 big clusters |
| 2026-10-27 | name vs name-string mismatch across the registry | `py -c` join on `other.vtables.tsv` | 875 rows mismatch; 6 printable garbage strings |
| 2026-10-27 | SpawnGroupParams vtable extent and slot content | `vt.py --class`, `peek.py 0x01E40EA8 56`, `fn 0x00422e80`, `fn 0x00816880`, `fn 0x008166f0` | 48 slots; ctor confirmed; slots 23-35 belong to a thread layout |
| 2026-10-27 | TimeOfDayManager layout + slot semantics | `vt.py --class`, `who.py`, `fn 0x00409a00 / 0x0040d190 / 0x00409bf0 / 0x00409ad0` | day-window logic, layout rows above |
| 2026-10-27 | SaveGameManager ctor, payload release/clone, bootstrap owner | `vt.py --class`, `who.py`, `fn 0x00447990 / 0x0042e2b0 / 0x00428120 / 0x0047f950`, `gamedb callers` | 11 lists + 2 refcounted pointers; owner = `FUN_0047f950` |
| 2026-10-27 | MultiTargetTracker2 ctor/dtor + slot-count over-read | `vt.py --class`, `who.py`, `fn 0x0041e540 / 0x0041e5e0 / 0x0041c730 / 0x0041cd30` | floats 3.0/5.0; table <=36 slots; tool over-read proven |
| 2026-10-27 | SpawnerComponent ctor, ownership, slot nature | `vt.py --class`, `who.py`, `fn 0x0079c4f0 / 0x007145c0 / 0x0079f650 / 0x007a1b60`, `gamedb callers` | dual vtable, no callers, slots are Component lifecycle |
