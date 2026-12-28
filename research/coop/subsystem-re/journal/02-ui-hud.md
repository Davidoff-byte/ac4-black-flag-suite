# 02 -- UI/HUD

> Owner agent: `.opencode/agents/ac4bf-ui-hud.md`
> Registry: `bf-coop/logs/ai/vt_class_map.txt` -- 138 distinct class names, 138 resolved vtables, 0 unresolved (`name=?`)
> **STATUS: in progress 2026-10-27** (update this line: `in progress <date>` / `done <date>`)


## What this subsystem actually does
> Filled from the claims below (wave 6); every sentence carries claim ids.

1. The UI layer is message-driven, not polled: the engine multicasts typed event objects to registered
   `{interface vtable, self, callback}` records (`FUN_00796370` registers, `FUN_00796470` walks the event's type
   descriptor chain and calls interface slot 1, which is the shared forwarder `FUN_017dbec0`) -- UI_HUD-044/045.
2. Every HUD widget is a `HUDModuleComponent` (`0x026CF9C8`) subclass whose real table is exactly **50 slots**
   (UI_HUD-064/083); a widget adds only a data tail from +0x58 and overrides 7-14 of those slots (UI_HUD-067).
3. Each widget reserves a **HUD slot index** in u32 `+0x34`, 1..0x3F (`0x40` = unassigned): 0x1E, 0x27, 0x2F,
   0x30, 0x31, 0x33, 0x37, 0x3A, 0x3B, 0x3C are now mapped to classes (UI_HUD-047/082).
4. Widget initialisation is virtual slot 30: call the base `FUN_014f16d0` (register into the 64-entry registry,
   install the base record at +0x44/+0x48/+0x4C with callback `FUN_014e6750`, set byte +0x54 from a feature
   bitmask), then own slot 25, then push named Flash variables through own slot 19 (UI_HUD-062/080).
5. Widget message records live at the stride-0xC offsets +0x58, +0x64, +0x70, +0x7C, +0x88, +0x94: the
   surveillance-camera widget installs six, the minigame sphere three, the reticule and stop-fight widgets two,
   present-feedback one, the communicator transition none (UI_HUD-081).
6. Slot 18 is the per-frame / per-message tick and is where gameplay state is read: the camera widget pushes
   `setCurrentCamera` / `setIsLoading` / `setIsEavesdropping` only when a staged field differs from its shadow,
   the reticule positions a Flash movie at (x*1280, y*720) and feeds it a clamped 0..1 gauge, present-feedback
   runs a 64-bit deadline (UI_HUD-078/076/073).
7. Slot 48 is a visibility gate over the local player: it needs the player object, a live player sub-object
   (+0x930 or +0x8F8) and the base predicate (UI_HUD-079).
8. Menus are separate: `*MenuOperator` classes hold priority-selected candidate lists (+0xB8 / +0x148 selector),
   and `*MenuFireComponent` / `InventoryMenuFireComponent` are menu *pages* named by a refcounted string at +0x48
   ("INVENTORY", "CRAFTING", "PRESENT_DAY_MESSAGES") -- UI_HUD-012/017/085.
9. Menu events are 10-slot objects over an unnamed base (ctor `FUN_005f0190`, table `0x01E56EFC`) carrying 0-8
   scalar/handle fields; 13-slot `*EventSeed` objects (`FUN_00735500`) carry the same plus a refcounted object at
   +0xC; both are created by reflection (their ctors have 0 static callers) (UI_HUD-026/027/084-088).
10. Methodological result used throughout: a vtable length must be proven by the *next* table's install site or by
    grepping the consecutive `PTR_FUN_/PTR_LAB_` heads in .rdata; the linear walk over-reports every widget here
    (UI_HUD-064).
11. Wave 7 added the two **menu-page** hierarchies, which are not HUD widgets: `MenuPageManagerComponent`
    (0x026DB570, 50 slots, record at +0x34) -> unnamed online base (0x026A6040, 56 slots, records at +0x50/+0x5C/+0x68)
    -> the store and leaderboard pages, 56 slots each; and `FUN_0112f2b0` -> `MenuBaseFireComponent` (0x026B2C60,
    51 slots) which is the base of 13 menu pages (UI_HUD-089/090/091/093/097/098). Their slot 30 is the same
    "init then register with FUN_00796370" step as the HUD widgets, and Marketplace shows the full
    ctor-installs-interface then slot-30-fills-self-and-callback-then-registers sequence (UI_HUD-092/094).
    None of them uses +0x34 as a HUD slot index (UI_HUD-106).
12. Wave 8 closed the **page-request** model: a 0x1C-byte object built by `FUN_00ff7100` carries the **host menu
    class id at +8** (default `MenuBaseFireComponent` 0xdec0ec29) and the **page class id at +0x10**, plus an
    argument vector at +0x14; 22 script-facing emitters allocate it with `FUN_00fa2180` and append it to the global
    vector `DAT_02ac1fbc` (count in the high 16 bits of `DAT_02ac1fc0`), which the frame pump clears (UI_HUD-109/110).
13. `MenuBaseFireComponent` has exactly **13 direct subclasses** (the 13 callers of `FUN_01345320`); 7 are registered
    class records with sizes 0x70/0x7C/0x98 and 6 have neither a registry entry nor a class record, so nothing can
    instantiate those 6 (UI_HUD-107/108).
14. The old Menu3DFXData "8 vs 21 slots" contradiction is **resolved**: one object, two vfptrs -- its own 8-slot table
    at +0 and an embedded sub-object at +4 with the 21-slot table `0x01E6D958` (disassembly + record size 0x28)
    (UI_HUD-111).
15. `MenuManager` is the system owner (24 slots, 0xC50 bytes, UniverseComponent): slot 14 publishes the singleton
    and registers five delegate records, slot 23 is the menu frame tick, and slot 2 shows it holding a Menu3DManager
    reference at +0x40C (UI_HUD-112).
16. Wave 9 closed the **dispatch** half of the request model: the deferred-deletion vector `DAT_02ac1fbc` is *not*
    the delivery path (UI_HUD-042 stands). After filling +8/+0x10 every emitter calls `FUN_00649fe0(request,
    sender-token)`, a 5-instruction thunk that loads the global dispatcher `DAT_02ABEAC4` into ECX and enters
    `FUN_004545a0`; that function allocates a 0xC-byte record from the pool `DAT_02ABEAC0` (record = {&0x01e418d4
    vtable, +4 sender token, +8 refcounted request}) and appends it to the dispatcher's vector at +0 under the
    critical section at +8 (UI_HUD-118/119). The dispatcher object itself is 0x48 bytes: vector A +0/CS +8,
    CS2 +0x24, inline 0x30-byte queue B at +0x40 (UI_HUD-119); queue B is drained by the pump FUN_00455AC0, which
    multicasts each element through `FUN_00796470` -- the same multicast path as UI_HUD-044/045 -- and queue A's
    records are never read back by address in this image (UI_HUD-120).

## Scope
Role per `bf-coop/CODE-MAP.md`: menus, HUD widgets, minigame UI

### Seed questions
1. What is the menu stack / event-driven UI model (MenuOperator, *MenuEventSeed)?
2. How do HUD widgets bind to gameplay state (Hud*FireComponent, *EventSeed)?
3. Which UI entry points are reachable from gameplay and how is the front-end booted?

## Class inventory (138 classes)
Full list: `../data/ui-hud.classes.txt` | Vtables: `../data/ui-hud.vtables.tsv`

| class | vtable | class id | slots dumped | slots read | status |
|---|---|---|--:|--:|---|
| `AFSLinkActionCheatsMenu` | `0x0269EA58` | FFEF737E | 18 | 13 | done |
| `ActivityPresentDayMenu` | `0x026BC1A0` | 2D1C00A4 |  |  | queued |
| `AssassinContractMenuOperator` | `0x026D98C8` | B2443FA3 |  |  | queued |
| `AvelineTitleMenuSavegame` | `0x0269B220` | FFA74A59 |  |  | queued |
| `BoardingDecisionMenuOperator` | `0x02721B90` | 4D4901F1 | 5 | 5 | done |
| `ComputerMenuFireComponent` | `0x026BFDC0` | 4F807219 | 5 | 5 | done |
| `CraftingMenuFireComponent` | `0x026CF3B8` | 78C5B053 | 7 | 7 | done |
| `CreditsMenuAICondition` | `0x01E57EC0` | 3596F1DD | 26 | 5 | done |
| `CreditsMenuFireComponent` | `0x026E0A78` | F2C4168B | 39 | 5 | done |
| `DebugMenuClip` | `0x02725E58` | A6E7FA41 | 5 | 5 | done |
| `DebugMenuDLCAddon` | `0x026FD228` | D8CECAC8 | 5 | 5 | done |
| `DecisionMenuOperator` | `0x02689600` | 63C19D70 | 19 | 19 | done |
| `E3MenuFireComponent` | `0x026F74B0` | E99D8CCD | 5 | 5 | done |
| `EnterShopMenuEvent` | `0x0268A3AC` | DEC49798 | 10 | 9 | done |
| `ExitMinigameMenuEvent` | `0x02688AE8` | 5CD075AB | 10 | 9 | done |
| `FleetRefreshMissionMenuEvent` | `0x02689410` | EBD12CA3 | 10 | 9 | done |
| `FleetRouteDifficultyChangeMenuEvent` | `0x026893B4` | 085DD675 | 10 | 9 | done |
| `GameConventionBootMenuComponent` | `0x027162B0` | E1EE7B06 | 14 | 10 | done |
| `GenericPopupMenu` | `0x0268A550` | 0A9810B5 | 14 | 11 | done |
| `HudBowlsEndGameEvent` | `0x02688D1C` | 55826CC8 | 10 | 9 | done |
| `HudBowlsSetRoundEventSeed` | `0x02688CE8` | F82AA02E | 13 | 10 | done |
| `HudBowlsUpdatePlayerEvent` | `0x02688C30` | E16FDA93 | 10 | 9 | done |
| `HudBowlsUpdatePlayerEventSeed` | `0x02688CB4` | FE361712 | 13 | 10 | done |
| `HudControlsLegend` | `0x026E61B0` | DFA1A5DF | 50 | 19 | done |
| `HudControlsLegendEventSeed` | `0x02688DAC` | 11470392 | 13 | 12 | done |
| `HudEquipmentCyclerFireComponent` | `0x0269C058` | 4432E1B8 | 50 | 10 | done |
| `HudItemDescriptionItemEventSeed` | `0x02688E98` | 1BECC7FD | 13 | 12 | done |
| `HudItemDescriptionMenuEvent` | `0x02688ECC` | 744A7623 | 10 | 10 | done |
| `HudItemDescriptionMessageEvent` | `0x02688F28` | C9EBF37C | 10 | 10 | done |
| `HudItemDescriptionMessagePromptEvent` | `0x02688F84` | C8ECD196 | 10 | 9 | done |
| `HudMessageEventSeed` | `0x02688D78` | 555C1E47 | 13 | 12 | done |
| `HudMessagesWidgetFireComponent` | `0x0270ABA0` | 730B6223 | 50 | 10 | done |
| `HudPresentBackgroundFireComponent` | `0x0272BA58` | 6E986C53 | 50 | 10 | done |
| `HudPresentCommunicatorTransitionFireComponent` | `0x027040D8` | D52FAAE6 | 50 | 9 | done |
| `HudPresentFeedback` | `0x02683AC0` | 7FA23E4A | 50 | 10 | done |
| `HudPresentMinigameSphere` | `0x026CB2E0` | 96507B8B | 50 | 9 | done |
| `HudReticuleFireComponent` | `0x026F73C0` | 9BD390F2 | 50 | 10 | done |
| `HudStopFightActionEvent` | `0x0268903C` | D722DD6D | 10 | 10 | done |
| `HudStopFightComponent` | `0x026F9D98` | 7A3C39F1 | 50 | 12 | done |
| `HudStopFightUpdateEvent` | `0x02689098` | 75AF31FC | 10 | 10 | done |
| `HudSurveillanceCameraFireComponent` | `0x026DE548` | B9B76099 | 50 | 12 | done |
| `HudTitleActionEvent` | `0x02688FE0` | 7031FFAD | 10 | 10 | done |
| `InventoryMenuFireComponent` | `0x02716BB0` | 1A240A9D | 71 | 6 | done |
| `LeaderboardMenuFireComponent` | `0x02704518` | 400D01DC | 56 | 24 | done |
| `MarketplaceMenuComponent` | `0x026B6498` | D8E1022A | 56 | 26 | done |
| `MatrixFroggerMenuFireComponent` | `0x02692058` | 146DD260 | 50 | 22 | done |
| `Menu3DCameraData` | `0x026CB49C` | 3D451123 | 8 | 8 | done |
| `Menu3DFXData` | `0x0270842C` | C761139C | 8 | 8 | done |
| `Menu3DManager` | `0x0269200C` | 4578ACF6 | 14 | 12 | done |
| `Menu3DManagerDLCAddon` | `0x02684638` | DA99C195 | 18 | 12 | done |
| `MenuBaseFireComponent` | `0x026B2C60` | DEC0EC29 | 51 | 20 | done |
| `MenuCameraComponent` | `0x026DD810` | B2F3B01D | 44 | 18 | done |
| `MenuCommandCameraMove` | `0x026C7638` | 25B75008 | 12 | 12 | done |
| `MenuManager` | `0x0268D2E8` | 99712CA9 | 26 | 10 | done |
| `MenuPageComponent` | `0x026D68C0` | DDD48BB7 | 57 | 12 | done |
| `MenuPageManagerComponent` | `0x026DB570` | 0D61DFE1 | 50 | - | done |
| `MenuPageManagerComponentExtraData` | `0x026D9714` | B88CF81A | 22 | 6 | done |
| `MinigameMenuSetBettingInfoEventSeed` | `0x02688AB4` | 126C94BD | 200 | 7 | done |
| `NewsMenuComponent` | `0x026DE7D0` | E8525113 | 56 | 12 | done |
| `OptionsMenuFireComponent` | `0x026F06D0` | 58237AFA | 56 | 12 | done |
| `PauseRootMenuFireComponent` | `0x02684078` | 62B3274F | 56 | 12 | done |
| `PersonalStatsMenuFireComponent` | `0x0268C630` | D9366D1A | 82 | 6 | done |
| `PresentDayElevatorMenuEvent` | `0x026D1624` | FB6C11BB | 10 | 8 | done |
| `PresentDayMenuBaseEvent` | `0x026CEAC4` | C9A328F9 | 200 | 8 | done |
| `PresentDayMenuBaseEventSeed` | `0x026CEA90` | 4E179773 | 13 | 6 | done |
| `PresentDayMenuDataCustom` | `0x026C47D8` | 8A313A07 | 8 | 5 | done |
| `PresentDayMenuDataWithScript` | `0x026C47B8` | A2BAA8E7 | 8 | 5 | done |
| `PresentDayMenuResponseEvent` | `0x026CF5BC` | 1B373C7B | 10 | 4 | done |
| `PresentDayMenuSystemEvent` | `0x026CEC90` | 1930630B | 10 | 3 | done |
| `PresentDaySecretFilesMenuEvent` | `0x026CEC34` | 96264542 | 10 | 4 | done |
| `QuestionnaireMenuComponent` | `0x026FCFA0` | 9489BEFD | 87 | 6 | done |
| `ReturnToMissionEndMenuEvent` | `0x026A8908` | 01FF86A7 | 10 | 2 | done |
| `SetupVRMissionResultMenuEvent` | `0x026885C0` | 8EA1B655 | 10 | 3 | done |
| `ShowBackMenuPageEventSeed` | `0x02688DE0` | A79B5C2F | 13 | 3 | done |
| `ShowDecisionMenuEvent` | `0x026F9960` | 9E31C248 |  |  | queued |
| `ShowFightClubResultMenuEvent` | `0x026884EC` | 99AF192A |  |  | queued |
| `ShowHideoutMenuEvent` | `0x02688490` | 8C9DCD5A |  |  | queued |
| `ShowPigeonCoopMenuEvent` | `0x02688434` | 9ED1F5B0 |  |  | queued |
| `ShowWeaponSelectorMenuEvent` | `0x026882E8` | 519BA677 |  |  | queued |
| `TitleMenu` | `0x026A8E48` | CCA336D1 |  |  | queued |
| `TitleMenuPressStartComponent` | `0x026F4148` | B4347154 |  |  | queued |
| `TitleMenuRoot` | `0x02711070` | 1F30700A |  |  | queued |
| `TitleMenuSavegame` | `0x027004C8` | AFE5141C |  |  | queued |
| `UIAvailableAICondition` | `0x01E5A678` | E17D73DE |  |  | queued |
| `UICargoInfo` | `0x026B2258` | C4042C0E |  |  | queued |
| `UICraftingRecipe` | `0x0270DF70` | E6209291 |  |  | queued |
| `UIDateTimeLocationInfo` | `0x02719AD0` | 68191099 |  |  | queued |
| `UIEntityInfoData` | `0x0269120C` | 785B5EF9 |  |  | queued |
| `UIFactionContext` | `0x027046F8` | 42DEA2FA |  |  | queued |
| `UIFactionInfo` | `0x02716A38` | 7046ED88 |  |  | queued |
| `UIFx` | `0x027164E4` | 5A21874E |  |  | queued |
| `UIHideoutContext` | `0x026DE670` | 112D43D8 |  |  | queued |
| `UIHideoutInfo` | `0x026A8F60` | 0E5A41E2 |  |  | queued |
| `UIHideoutPage` | `0x02725B70` | D1D9C695 |  |  | queued |
| `UIInventoryContext` | `0x0271CF60` | 04B49419 |  |  | queued |
| `UIInventoryInfo` | `0x026C7730` | 6692B46F |  |  | queued |
| `UIInventoryItem` | `0x026B22A0` | B200A026 |  |  | queued |
| `UIInventoryItemCategoryIconRepository` | `0x0271CDB4` | 9842A1EB |  |  | queued |
| `UIInventoryItemCategorySubCategoryIcon` | `0x0271CDD4` | CA6B6209 |  |  | queued |
| `UIInventoryItemCategorySubCategoryTexture` | `0x0271CD74` | 32E495C0 |  |  | queued |
| `UIInventoryItemCategorySubCategoryUIString` | `0x0271CD34` | 5D0E3633 |  |  | queued |
| `UIInventoryUpgradeStack` | `0x0271CA04` | C41A4789 |  |  | queued |
| `UIMapLimitsEventSeed` | `0x0268946C` | DEE4F634 |  |  | queued |
| `UIMapTileRegion` | `0x0268CD2C` | 95AF4036 |  |  | queued |
| `UIMapTileTable` | `0x02710E34` | 842B79C7 |  |  | queued |
| `UIMemoryContext` | `0x026B6350` | A9183D94 |  |  | queued |
| `UIMemorySubjectNameDLCMaskPair` | `0x026BF6F8` | 2B97D2EC |  |  | queued |
| `UIMinigamesContext` | `0x026927A8` | 9B49FD70 |  |  | queued |
| `UIMissionConstraintInfo` | `0x026F08A8` | 156A1D29 |  |  | queued |
| `UIPOIContext` | `0x026F4EA0` | 4C693CDD |  |  | queued |
| `UIPOIEventInfo` | `0x026949C0` | 00880876 |  |  | queued |
| `UIPOIHarpooningInfo` | `0x0270B198` | 12F07390 |  |  | queued |
| `UIPOIInfo` | `0x02719A88` | 2AD9E312 |  |  | queued |
| `UIPOILocationInfo` | `0x02710F70` | 0319347B |  |  | queued |
| `UIPresentDayMinigameBase` | `0x0271325C` | 434E77BB |  |  | queued |
| `UIPresentDayVoiceoverSelector` | `0x02713148` | F7449523 |  |  | queued |
| `UIProgressTrackerCategory` | `0x026EE910` | 4C7591E2 |  |  | queued |
| `UIProgressTrackerItem` | `0x026A5A88` | 4C51097F |  |  | queued |
| `UIProgressTrackerItemCollectibles` | `0x026EB690` | EACB7A5E |  |  | queued |
| `UIProgressTrackerSubCategory` | `0x0268CF08` | 62FEA4A6 |  |  | queued |
| _... 18 more_ | | | | | see data file |

## Findings -- claim table
Every row needs an anchor. Grades: `VERIFIED-DECOMP` / `VERIFIED-PROBE` / `UNVERIFIED`.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| UI_HUD-111 | The Menu3DFXData 8-vs-21 contradiction is RESOLVED: both lengths are real and address different vfptrs of one object. The ctor is exactly `mov eax,[ebp+8]; mov [eax],0x270842c; lea ecx,[eax+4]; jmp 0x7a0620` and the dtor `lea ecx,[esi+4]; call 0x79df70`, so the object has its own 8-slot table 0x0270842C at +0 and an embedded sub-object at +4 built/ destroyed with the 21-slot table 0x01E6D958; the class record size 0x28 = 4 + 0x24 matches the sub-object extent (FUN_0079df70 touches member dwords in_ECX[1],[2],[6],[7],[8]). It is therefore not a base class (record parent = 2 = none). | capstone disasm of 0x0194C280 (bytes 8b4508 c7002c847002 8d4804 ... e98b43e5fe) and 0x0194C2A0 (8d4e04 c7062c847002 e8bc1ce5fe) via tools/_dis_range.py at 0x0194c280 / 0x0194c2a0; FUN_0079df70 (part_00042.c:8900-8957) installs 0x01e6d958 then 0x01e5cfa8; FUN_007a0620 (part_00042.c:11032-11047) installs 0x01e6d958 and zeros +4..+0x20; record 0x02A417D8 Menu3DFXData C761139C parent 00000002 size 0x28 factory 0x0194C280; vt.py 0x01E6D958 = 21 slots | VERIFIED-DECOMP |
| UI_HUD-112 | MenuManager (0x0268D2E8) is **24 slots** (slots 24/25 of the walk are the UTF-16 word "Ab" at 0x0268D348) and a 0xC50-byte UniverseComponent (record parent EED18A51, factory 0x01040A30 which is not in the corpus): slot 14 FUN_01034ac0 publishes the singleton DAT_04de4d34 and registers five delegate records at +0xB7C/+0xB88/+0xBD4/+0xBE0/+0xBEC through FUN_007963d0 with callbacks FUN_01019070 / LAB_00fff690 / FUN_01028260 / FUN_01028170 / FUN_01031320, slot 20 FUN_00fff5c0 unregisters three of them and clears DAT_04de4d34, slot 23 FUN_01030e70 is the menu frame tick, and slot 2 writes 20+ streamed containers including a **Menu3DManager reference at +0x40C tagged with class id 0x4578acf6**. | vt.py --class MenuManager (raw dwords at 0x0268D348 = 0x00620041 0x0072006F); FUN_01034ac0 (part_00118.c:18242-18303); FUN_00fff5c0 (part_00115.c:19978-19998); FUN_01030e70 (part_00118.c:15262-15415); FUN_01037810 (part_00118.c:20566-20727) writes +0xC/+0x14/+0x1C/+0x20/+0x24/+0x28(count+0x2E)/+0x30(+0x36)/+0x38(+0x3E)/+0x410(+0x416)/+0x418(+0x41E)/+0x420(+0x426)/+0x5C(+0x6A)/+0x70..+0x7C/+0x80/+0x84/+0x408/+0x40C(FUN_009fc0b0 tag 0x4578acf6)/+0xB28(+0xB2E)/+0xB33; record 0x028A8048 | VERIFIED-DECOMP |
| UI_HUD-113 | MenuPageComponent (0x026D68C0) is **44 slots**, not 57: the boundary +0xB0 lands on table 0x026D6970 (whose slot 0 FUN_01599700 installs it), so slots 44..56 in the vt.py dump belong to that neighbour -- the shared 0x01E66E98 base table, because slots 2/15/17/21/23/35 are byte-identical to MenuCameraComponent's. Its payload is +0xC refcounted handle, bytes +0x10/+0x11 (both copied by clone FUN_015937b0), an interface at +0x14 whose virtual +0x1C slot 7 invokes, and a container at +0x18; slot 14 FUN_0159f4b0 appends the literal u32 0x27 to the caller's vector and slot 37 FUN_015b2b80 resets +0xC to the empty sentinel &DAT_04dd5f8c. | vt.py --class MenuPageComponent boundary candidates; raw dwords 0x026D68C0+0xB0 = 0x01599700 (same value as walk slot 44); FUN_015994b0 (part_00179.c:5222-5246) dtor calls FUN_0044b170 and FUN_0070e5b0; FUN_015937b0 (part_00178.c:12175-12186); FUN_01599510 (part_00179.c:5251-5273); FUN_0159f4b0 (part_00179.c:10533-10556); FUN_015b2b80 (part_00180.c:5201-5221); record 0x029AA380 size 0x34 factory 0x0159F520 (not in corpus) | VERIFIED-DECOMP |
| UI_HUD-114 | MenuPageManagerComponentExtraData (0x026D9714) is **14 slots** (slots 14..21 of the walk are the UTF-16 string "id","ps","la","Py",...) with a one-byte payload at +8 and total size 0xC: dtor FUN_015d6ed0 = own table + FUN_007efb30; slot 2 FUN_015d6e70 = base read FUN_01426140 then exactly one byte into +8; slot 3 clone FUN_015d6f00 = FUN_00a38120(PTR_PTR_029b1024) + FUN_014e6c60 + copy byte +8; slot 5 FUN_015ca7b0 returns the same descriptor. | vt.py --class MenuPageManagerComponentExtraData; FUN_015d6ed0 (part_00182.c:1675-1686); FUN_015d6e70 (1646-1658); FUN_015d6f00 (1691-1701); FUN_015ca7b0 (part_00181.c:3047-3051); record 0x029B5558 size 0xC factory 0x015D6EB0 | VERIFIED-DECOMP |
| UI_HUD-115 | MinigameMenuSetBettingInfoEventSeed (0x02688AB4) is **13 slots** -- vt.py's 200 is fifteen back-to-back 0x34-byte seed tables -- and adds no field to the seed base (record size 0x14 = the base request/seed extent): the ctor is just the base ctor FUN_0073e520 plus the table store, slot 2 FUN_00752930 = base read FUN_00738600, slot 3 clone FUN_00fd4760 = FUN_00a38120(PTR_DAT_02897c5c) + FUN_00743070, slot 5 is the descriptor getter for the same PTR_DAT_02897c5c and slot 18 FUN_00fc8b30 returns PTR_PTR_02897ccc. | vt.py --class MinigameMenuSetBettingInfoEventSeed (boundary +0x34 -> 0x02688AE8); FUN_00fd4730 (part_00113.c:9291-9302); FUN_00752930 (part_00039.c:6091-6096); FUN_00fd4760 (part_00113.c:9307-9315); FUN_00fc8b30 (part_00112.c:23274-23278); record 0x0289D708 size 0x14 factory 0x00FD4710 (not in corpus) | VERIFIED-DECOMP |
| UI_HUD-116 | The present-day event pair: PresentDayMenuBaseEvent (0x026CEAC4) is **10 slots** (raw dwords: ten code pointers, then the next table head at +0x28) and is the generic request object with one extra store, +8 = 0xddf53df3 (ctor FUN_014f1cd0 = FUN_00ff7100 + table + that store); PresentDayElevatorMenuEvent (0x026D1624) is 10 slots and 0x2C bytes, and its ctor FUN_01514e40 sets +8 = 0x4cd93638 (NoPauseCommunicatorFireComponent) and +0x10 = 0xa0506414 (ElevatorFireComponent), i.e. it is the "open the elevator page inside a no-pause communicator" request, carrying an extra vector of 0x10-byte elements at +0x24 with u16 count +0x2A plus dwords +0x1C/+0x20. | raw dwords at 0x026CEAC4 (+0x28 = 0x014F8CF0 starts the next table, 0x026CEAEC); FUN_014f1cd0 (part_00172.c:5906-5913); FUN_014f8c70 (12989-13000) dtor = FUN_00ff4ce0 base; FUN_014f1cf0 (5918-5926) clone = FUN_00a38120(PTR_DAT_0298d01c); FUN_014e6910 (part_00171.c:13699-13703) getter; FUN_01514e40 (part_00173.c:21211-21225); FUN_01514e80 (21230-21251) clone copies the +0x24 vector with elem size 0x10; FUN_014ffb60 (5373-5406) stream read; FUN_014f1eb0 (part_00172.c:6035-6049) destroys 0x10-byte elements; records 0x02991DB8 size 0x1C factory 0x014F1CD0 and 0x02991F98 size 0x2C factory 0x0151BF30 | VERIFIED-DECOMP |
| UI_HUD-117 | The four large menu pages are the 56-slot panel family and push Flash variables through virtual slot 19 (vtable+0x4C): NewsMenuComponent (0x1C0, parent FA1947F1) slot 30 FUN_01655e90 pushes "NewsConnectOnline" and "ShowInStore" and slot 18 FUN_0165d0c0 runs an online-state machine on +0xA0 (2->3->4) gated by +8 in {2,3} and +0x28; PauseRootMenuFireComponent (0x88) slot 29 FUN_00fc09e0 builds the pause root by pushing "setMenu"."menuRoot" then "addCommand"/"RESUME" (localised id 0x6b75d) and setting +0x60 = 0x18; OptionsMenuFireComponent (0x160) slot 29 FUN_0177d650 pushes "setMenu"/"menuRoot", slot 30 FUN_0177f760 pushes "restoreDefaultOption", slot 24 FUN_01771180 sets +0x130 = 1 and raises the named event "MENU_OPTIONS_EXIT" through FUN_012decd0; PersonalStatsMenuFireComponent (0xE4) uses the same base clone FUN_01247550 and its slot 7 resets +0xC4's virtual +0x1C. | FUN_01655e90 (part_00186.c:24389-24414); FUN_0165d0c0 (part_00187.c:5371-5399); FUN_00fc09e0 (part_00112.c:18084-18383); FUN_0177d650 (part_00198.c:17170-17193); FUN_0177f760 (18549-18574); FUN_01771180 (8079-8096); FUN_01027aa0 (part_00118.c:7102-7112); records 0x029BDB30 0x02891658 0x029EACE8 0x028A7588 | VERIFIED-DECOMP |
| UI_HUD-107 | MenuBaseFireComponent (DEC0EC29) has exactly **13 direct subclasses** -- the 13 functions that call its ctor FUN_01345320 and then overwrite slot 0 -- of which 7 are registered class records: FleetMetagameFireComponent (table 0x02687F90, ctor FUN_00fd1490, size 0x70), PauseComponent (0x026948A8, FUN_010b8320, 0x70), PausePresentComponent (0x02697818, FUN_0112f3d0, 0x7C), MissionEndMenuFireComponent (0x026A8D68, FUN_01299130, 0x98, record factory is the forwarding ctor FUN_0129d3a0), PauseHackingFireComponent (0x026CACC0, FUN_014b5ce0, 0x70), NoPauseCommunicatorFireComponent (0x02708450, FUN_0194c330, 0x70) and MaroonFireComponent (0x0270AAD0, FUN_01985210, 0x70); the other six install tables 0x026A2528, 0x026BA790, 0x026E4AC0, 0x026FA068, 0x02721A88, 0x027285E8 which have no vt_class_map entry and no class record. | gamedb.py callers FUN_01345320 returns exactly those 13 ctors; who.py for each installed table returns only the ctor and the dtor (no .data reference); data-params.records.tsv rows with parent DEC0EC29 (7 rows) plus factory lookups; vt.py on the six tables reports class=? classid=? | VERIFIED-DECOMP |
| UI_HUD-108 | Gameplay reachability inside that 13 splits cleanly: the 7 registered pages are the host-menu id written at event+8 by the 22 script-facing emitters (PauseComponent 14 sites, PausePresent 2, Maroon 3, FleetMetagame 1, MissionEnd 1; PauseHacking and NoPauseCommunicator only by the ctors of their own present-day event classes), while the 6 unregistered tables have no class id, no record, no emitter and no static reference anywhere except their own ctor+dtor, so nothing in this build instantiates them. | bf-coop/subsystem-re/data/ui-hud.scan_menu_req.py (enumerates every FUN_00fa2180 emitter and its +8/+0x10 stores) run 2026-10-27; ui-hud.scan_id.py over the corpus for the seven class ids; who.py on 0x026A2528 / 0x026BA790 / 0x026E4AC0 / 0x026FA068 / 0x02721A88 / 0x027285E8 (2 references each: own ctor and own dtor) | VERIFIED-DECOMP |
| UI_HUD-109 | The menu page request object is FUN_00ff7100: 0x1C bytes, base ctor FUN_005f0190 (table 0x01E56EFC), own table 0x0268A294, **+8 = host menu class id** (default 0xdec0ec29 = MenuBaseFireComponent), +0xC = 0xffffffff, **+0x10 = page class id**, +0x14/+0x18 = argument-vector header zeroed by FUN_00a062a0; the emitter helper FUN_00fa2180 allocates it with FUN_00418a80(0x1c,4) and appends the pointer to the global vector DAT_02ac1fbc (count in the high 16 bits of DAT_02ac1fc0, capacity in the low 14 bits), the same vector FUN_0043a360 clears each frame. | FUN_00ff7100 (part_00115.c:12515-12527); FUN_005f0190 (part_00022.c:7809-7817); FUN_00a062a0 (part_00065.c:16576-16584) zeroes 2 dwords at ECX; FUN_00fa2180 (part_00111.c:11359-11389); FUN_00ff7140 (part_00115.c:12532-12540) dtor; FUN_0043a360 (part_00003.c:6547-6578) | VERIFIED-DECOMP |
| UI_HUD-110 | 22 functions emit that request and they write exactly **7 host ids at +8** (0x34771a5a FleetMetagame, 0x5fb76920 PausePresent, 0x73f71a5b MissionEnd, 0xddf53df3, 0xe08da1f3, 0xe4348bf9 Pause, 0xea7428a4 Maroon) and **13 page ids at +0x10** (0x1a240a9d Inventory, 0x1cefa12b AvelineProgressTracker, 0x2a35fb8a MaroonProgression, 0x32f85371 AbstergoChallenges, 0x400d01dc Leaderboard, 0x4f807219 ComputerMenu, 0x62b3274f PauseRootMenu, 0x78c5b053 Crafting, 0xb96f7a3a, 0xc243d0e0 TreasureMap, 0xd6d88fc2 AnimusDatabase, plus 0x35484f9e and 0x6b54cdb6 which have no record); one emitter is gameplay-reachable by name, FUN_012b2210 issues "FLEET_START" then FUN_00fa5b40 which posts the FleetMetagame host id. | ui-hud.scan_menu_req.py output 2026-10-27 (id histogram over all FUN_00fa2180 call sites); names from data-params.records.tsv; FUN_012b2210 (part_00145.c:1187-1210) calls FUN_009ce4d0("FLEET_START") then FUN_00fa5b40; FUN_017f4d40 (part_00204.c:13301-13367) shows the same two fields plus the 64-bit arg formatted by FUN_00a2a930(L"0x%08llx") | VERIFIED-DECOMP |
| UI_HUD-088 | HudStopFightUpdateEvent (0x02689098, 10 slots) carries the richest StopFight payload: byte +0x20, u32 +8, u32 +0xC, u32 +0x10, byte +0x21, u32 +0x14, u32 +0x18, u32 +0x1C in that stream order; the reader FUN_00fd5c20 requires 0x1A bytes, the ctor FUN_00fd5cb0 zeroes exactly those eight fields and the clone FUN_00fd5d20 copies them all. | FUN_00fd5c20 (part_00114.c:680-706); FUN_00fd5cb0 (711-724); FUN_00fd5d20 (745-762); 0x02689098 is the table at +0x5C of the 0x0268903C walk, next head 0x026890C0 | VERIFIED-DECOMP |
| UI_HUD-087 | HudStopFightActionEvent (0x0268903C, 10 slots, boundary +0x28 to 0x02689064) has a single u32 payload at +8: ctor FUN_00fd5b10 writes only +8 = 0, slot 2 is the shared FUN_014f1ab0 that reads exactly 4 bytes into +8, clone FUN_00fd5b60 copies +8 and copy-new FUN_00feb280 allocates 0xC bytes. | FUN_00fd5b10 (part_00114.c:597-604); FUN_014f1ab0 (part_00172.c:5750-5762); FUN_00fd5b60 (625-635); FUN_00feb280 (part_00115.c:1910-1949) FUN_00a085b0(0xc,4) | VERIFIED-DECOMP |
| UI_HUD-086 | HudTitleActionEvent (0x02688FE0, 10 slots, boundary +0x28 to 0x02689008) carries two u32s at +8 and +0xC: ctor FUN_00fd5a00 zeroes both, slot 2 FUN_005f2af0 requires 8 bytes and reads +8 then +0xC, clone FUN_00fd5a50 copies both (descriptor PTR_PTR_028983f0) and copy-new FUN_00feb150 allocates 0x10 bytes and copies both fields. | FUN_00fd5a00 (part_00114.c:512-520); FUN_005f2af0 (part_00022.c:10318-10332); FUN_00fd5a50 (541-552); FUN_00feb150 (part_00115.c:1817-1858) | VERIFIED-DECOMP |
| UI_HUD-085 | InventoryMenuFireComponent is the inventory menu page, not a HUD widget: ctor FUN_01a41290 calls the menu-page base FUN_0127b740, installs 0x02716BB0, sets +0xE8 = &DAT_04dd5f8c, zeroes +0xDC/+0xE0 and byte +0xE4, and replaces the page-name object at +0x48 with the refcounted literal "INVENTORY" through FUN_00407a00 with default &DAT_01e3e570. | FUN_01a41290 (part_00231.c:5300-5330); FUN_0127b740 is the same base ctor CraftingMenuFireComponent uses (UI_HUD-017); who.py 0x02716BB0 returns only FUN_01a2f1b0 and FUN_01a41290 | VERIFIED-DECOMP |
| UI_HUD-084 | InventoryMenuFireComponent's own vtable is 71 slots followed by ten 3-dword delegate-interface tables at 0x02716CCC, 0x02716CD8, 0x02716CE4, 0x02716CF0, 0x02716CFC, 0x02716D08, 0x02716D14, 0x02716D20, 0x02716D2C, 0x02716D38 (stride 0xC); 0x02716CCC = 0x02716BB0 + 71*4 and 71 + 10*3 = 101 dwords, exactly where the vt.py walk stops. Each trio is {class-id getter, FUN_017dbec0 forwarder, deleting dtor}; the first dtor FUN_0194f330 installs PTR_LAB_026834a0. | vt.py --class InventoryMenuFireComponent (101 code dwords, no boundary candidate); grep of PTR_LAB_02716ccc/cd8/ce4/cf0/cfc/d08/d14/d20/d2c/d38 in the corpus (part_00230.c:10619 stores &PTR_LAB_02716cd8 at an object's +0x128); FUN_0194f330 (part_00219.c:8880-8890); FUN_017dbec0 (part_00203.c:8222-8231) | VERIFIED-DECOMP |
| UI_HUD-083 | Six HUDModuleComponent widgets have exactly 50 slots and the vt.py linear walk overruns into the static vtables that follow them in .rdata: HudPresentFeedback 50 (then seven 4-slot tables 0x02683B88..0x02683BE8 at stride 0x10 and three 3-dword delegate tables from 0x02683BF8, next real table 0x02683C1C), HudPresentMinigameSphere 50 (then five 4-slot tables 0x026CB3A8..0x026CB3E8, next 0x026CB3F8), HudReticuleFireComponent 50 (then delegate tables 0x026F7488/0x026F7494/0x026F74A0, next 0x026F74B0), and HudStopFightComponent, HudSurveillanceCameraFireComponent and HudPresentCommunicatorTransitionFireComponent 50 each (boundary +0xC8 confirmed by the next head's slot-0 dtor). | grep PTR_FUN_ in the corpus returns 02683b88/98/a8/b8/c8/d8/e8 and 026cb3a8/b8/c8/d8/e8, each installed as a vtable by a ctor; grep PTR_LAB_026f7494 shows six unrelated ctors storing it as a delegate interface; vt.py dumps of all seven tables, e.g. `vt.py 0x02683B88`, `vt.py 0x026CB3A8`, `vt.py 0x026F7494` | VERIFIED-DECOMP |
| UI_HUD-082 | The HUD slot-index field +0x34 now covers 0x27, 0x30, 0x31, 0x33, 0x3B and 0x3C: HudStopFightComponent 0x27, HudReticuleFireComponent 0x30, HudSurveillanceCameraFireComponent 0x31, HudPresentCommunicatorTransitionFireComponent 0x33, HudPresentMinigameSphere 0x3B, HudPresentFeedback 0x3C (plus the wave-5 0x1E/0x2F/0x37/0x3A), all below the 0x40 bound FUN_013433c0 enforces. | FUN_01827810 in_ECX[0xd] (part_00207.c:10738-10761); FUN_017fa060 (part_00204.c:17400-17430); FUN_0165d160 (part_00187.c:5404-5456); FUN_0190c8e0 (part_00216.c:11113-11132); FUN_014dc1a0 (part_00171.c:6515-6542); FUN_00fc1300 (part_00112.c:18453-18471); bound from UI_HUD-047 | VERIFIED-DECOMP |
| UI_HUD-081 | Widget delegate records occupy the fixed stride-0xC sequence +0x58, +0x64, +0x70, +0x7C, +0x88, +0x94 and the callbacks are installed in two steps: HudSurveillanceCameraFireComponent installs six (PTR_LAB_026DE0E4/F0/FC/108/114/120 with FUN_01659050, FUN_0165a550, FUN_0162bbf0, FUN_0162bc30, FUN_0162bc10, FUN_01648f50), HudPresentMinigameSphere three (PTR_LAB_026CB610/61C/628 with FUN_014d8440, FUN_014ad1b0, LAB_014ad1e0), HudReticuleFireComponent two (PTR_LAB_026F75BC/F5C8 with FUN_017f80e0, LAB_017ecdd0), HudStopFightComponent two (PTR_LAB_026FA1B0/1BC, self and callback left 0 in the ctor and filled by slot 30), HudPresentFeedback one (PTR_LAB_02683E7C with FUN_00fbc480), HudPresentCommunicatorTransitionFireComponent none. | FUN_0165d160 (part_00187.c:5404-5456); FUN_014dc1a0 (part_00171.c:6515-6542); FUN_017fa060 (part_00204.c:17400-17430); FUN_01827810 (part_00207.c:10738-10761); FUN_00fc1300 (part_00112.c:18453-18471); FUN_0190c8e0 (part_00216.c:11113-11132); FUN_01847400 fills the HudStopFight pair | VERIFIED-DECOMP |
| UI_HUD-080 | HUDModuleComponent slot 30 overrides follow one recipe: call the base FUN_014f16d0, call own vtable slot 25 (vtable+0x64), then push one named Flash variable through own vtable slot 19 (vtable+0x4C). HudStopFightComponent FUN_01847400 pushes "totalGaugeWidth" (value from FUN_01a0d820) and then installs FUN_01810220/FUN_01810230 at +0x5C/+0x60 and +0x68/+0x6C; HudPresentMinigameSphere FUN_014cc700 pushes "onSuccessAnimationOver" (value from FUN_0144c490); HudSurveillanceCameraFireComponent FUN_0162bb10 pushes nothing and caches the player object instead. | FUN_014f16d0 (part_00172.c:5477-5500); FUN_01847400 (part_00208.c:6995-7018); FUN_014cc700 (part_00170.c:15389-15408); FUN_0162bb10 (part_00185.c:331-356) | VERIFIED-DECOMP |
| UI_HUD-079 | HUDModuleComponent slots 46 and 48 are visibility gates over the local player: base slot 48 FUN_01527340 is wrapped by FUN_018ea400, which returns 1 only when this+0x28 is non-null, FUN_007efa90() (the local player/world accessor) is non-null, *(player+0x930) is non-null and FUN_01527340() returns non-zero; FUN_014ad140 is the same predicate against *(player+0x8F8). HudPresentCommunicatorTransitionFireComponent, HudSurveillanceCameraFireComponent and HudPresentMinigameSphere use them at slot 48. | FUN_018ea400 (part_00214.c:16557-16574); FUN_014ad140 (part_00169.c:1465-1482); vt.py slot 48 of 0x027040D8, 0x026DE548, 0x026CB2E0, 0x02683AC0 | VERIFIED-DECOMP |
| UI_HUD-078 | HudSurveillanceCameraFireComponent's per-frame slot 18 (FUN_0165a430) is a dirty-flag to Flash push: after the base tick FUN_014e6740 it acts only in state 2 or 3, and for each staged field compares against a shadow copy, issues a Flash call and copies the staged value over - +0xA8 vs +0xAC gives FUN_00fb2530(L"setCurrentCamera", value), +0xA1 vs +0xA2 gives FUN_005ab7e0(L"setIsLoading", byte), +0xA3 vs +0xA4 gives FUN_011846c0(L"setIsEavesdropping", byte, byte at +0xA5). | FUN_0165a430 (part_00187.c:3351-3372); base FUN_014e6740 (part_00171.c:13571-13576) is FUN_015d1af0 | VERIFIED-DECOMP |
| UI_HUD-077 | HudSurveillanceCameraFireComponent's slot 30 (FUN_0162bb10) initialises through FUN_014f16d0, calls own slot 25, and caches camera state: when this+0x28 is non-null it takes FUN_007efa90(), stores player+0x888 at +0xCC and the pair *(player+0x888)/*(player+0x88C) twice at +0xB0/+0xB4 and +0xB8/+0xBC. Its slot 24 FUN_0162bb60 and slot 29 FUN_0165d290 bracket the camera with FUN_01acb5f0(1) and FUN_01acb5f0(0) when the player's +0x8F8 sub-object is live. | FUN_0162bb10 (part_00185.c:331-356); FUN_0162bb60 (361-375); FUN_0165d290 (part_00187.c:5461-5478) | VERIFIED-DECOMP |
| UI_HUD-076 | HudReticuleFireComponent's slot 18 (FUN_017f7f00) is the crosshair update: it clamps the two floats +0x74 and +0x78 to [0.1, 0.9], calls the base tick FUN_014e6740, and only in state 2/3 resolves the Flash handle at +0x88 (FUN_007fc6e0), positions it with FUN_007f2710/FUN_007f22c0 from (x*1280.0, y*720.0), lazily loads the movie L"FloatingIconGaugeReticule" into +0x8C when +0x80 == 4, and passes FUN_01390960() clamped to [0,1] into FUN_007eff50. | FUN_017f7f00 (part_00204.c:15933-16008); FUN_017fa060 zeroes +0x88/+0x8C (17400-17430) | VERIFIED-DECOMP |
| UI_HUD-075 | HudReticuleFireComponent's ctor FUN_017fa060 installs two delegate records (+0x58 = &PTR_LAB_026F75BC, self, FUN_017f80e0 and +0x64 = &PTR_LAB_026F75C8, self, &LAB_017ecdd0), zeroes byte +0x70 and the pair +0x88/+0x8C, sets +0x34 = 0x30, and seeds +0x74/+0x78 from a lazily initialised global pair (guard DAT_02abeb9c bit 0, values DAT_02abeb94 and DAT_02abeb98). | FUN_017fa060 (part_00204.c:17400-17430) | VERIFIED-DECOMP |
| UI_HUD-074 | HudPresentCommunicatorTransitionFireComponent's ctor installs no message record at all; instead it appends two 8-byte (wstring, integer) entries through FUN_018892d0 (a vector whose u16 count lives at vector+6, growth FUN_00622e40/FUN_00a09ab0): L"startOpenAnimation" with 1 and L"startCloseAnimation" with 0, then key: +0x60 = 0. | FUN_0190c8e0 (part_00216.c:11113-11132); FUN_018892d0 (part_00210.c:9582-9611); FUN_0190c960 (11137-11154) releases the refcounted +0x58 | VERIFIED-DECOMP |
| UI_HUD-073 | HudPresentFeedback's ctor FUN_00fc1300 sets +0x34 = 0x3C, one record at +0x58 = &PTR_LAB_02683E7C with self at +0x5C and callback FUN_00fbc480 at +0x60, zeroes +0x68..+0x7C and byte +0x80, and clears +0x84; its slot 18 FUN_00faa350 is a deadline tick that compares the 64-bit pair +0x70/+0x74 with +0x78/+0x7C (or the pair at +0x84 when both are zero) and, when byte +0x80 is set and the deadline has passed, calls FUN_00fa3770, writes byte +0x10 = 0 and dword +8 = 2, then FUN_006e5470/FUN_00649fe0. | FUN_00fc1300 (part_00112.c:18453-18471); FUN_00faa350 (477-515) | VERIFIED-DECOMP |
| UI_HUD-072 | HudPresentMinigameSphere's slot 18 FUN_014d43a0 is a one-shot completion latch: after FUN_017e3020 it acts only when byte +0xB8 is set, FUN_017cdb40() returns 0 and byte +0xB9 is still 0, and then calls FUN_014ccfe0, FUN_006e5470/FUN_00649fe0, clears the global byte DAT_04deeddc+0x3B2 and sets +0xB9 = 1. | FUN_014d43a0 (part_00171.c:3-22) | VERIFIED-DECOMP |
| UI_HUD-071 | HudPresentMinigameSphere's slot 15 FUN_017ac320 is the container registration: it calls the base FUN_01505e30 and then appends this+0x58, this+0x64 and this+0x70 (its three delegate records) to the caller's 4-byte-element vector with FUN_00a09ab0 growth, matching the three-record layout its ctor builds. | FUN_017ac320 (part_00201.c:5428-5483); FUN_014dc1a0 (part_00171.c:6515-6542) | VERIFIED-DECOMP |
| UI_HUD-070 | HudStopFightComponent's slots 7/21/22 are Flash-field reset helpers and slots 23/24 only wrap the base: FUN_01810170 is thunk_FUN_007f37b0 then clearing the four handles +0x80/+0x84/+0x88/+0x8C; FUN_018101d0 sets +0x70 = 1, clears the same four, then FUN_007f77b0; FUN_0134d480 wraps FUN_007efad0 and FUN_01802260 wraps FUN_007efae0; slot 46 is the constant stub 0x01802250. | FUN_01810170 (part_00206.c:3609-3620); FUN_018101d0 (3636-3648); FUN_0134d480 (part_00152.c:2828-2833); FUN_01802260 (part_00205.c:4439-4444) | VERIFIED-DECOMP |
| UI_HUD-069 | HudStopFightComponent's ctor FUN_01827810 sets the HUD slot index +0x34 = 0x27, two record interfaces at +0x58 = &PTR_LAB_026FA1B0 and +0x64 = &PTR_LAB_026FA1BC whose self/callback dwords are left 0 at ctor time (slot 30 later writes FUN_01810220/FUN_01810230), sets dword +0x70 = 1 and zeroes +0x74..+0x8C. | FUN_01827810 (part_00207.c:10738-10761); FUN_01847400 (part_00208.c:6995-7018); slot 0 dtor FUN_0181a1b0 installs 0x026F9E60 at +0xC8 | VERIFIED-DECOMP |
| UI_HUD-068 | HudPresentFeedback's own table is 50 slots: 0x02683B88 (slot 50) and the six following 0x10-stride addresses are separate class vtables whose slot 0 is the same folded deleting destructor FUN_00f814c0 (it installs base PTR_FUN_01e52cd4), and 0x02683BF8 begins 36 bytes of three 3-dword delegate tables, so the vt.py "87 slots" reading merges 37 dwords of neighbouring static vtables. | FUN_00f814c0 (part_00109.c:10297-10307); FUN_007f3580 (part_00046.c:3035-3042) forwards to its own slot 3; grep PTR_FUN_02683b88/98/a8/b8/c8/d8/e8 and PTR_LAB_02683bf8 in the corpus | VERIFIED-DECOMP |
| UI_HUD-067 | The override set of the 50-slot widget family is small and clustered: every widget overrides [0] dtor, [2], [3] (descriptor trio), [5] descriptor getter, [7] and [15]; per-widget work sits in [17], [18] (tick), [21]-[24], [29], [30] (init) and [46]/[48]. HudPresentCommunicatorTransitionFireComponent overrides only 7 slots (0,2,3,5,7,30,48), HudPresentFeedback 8, HudReticuleFireComponent 12, HudSurveillanceCameraFireComponent 12, HudStopFightComponent 13, HudPresentMinigameSphere 14. | slot-by-slot comparison of 0x027040D8, 0x02683AC0, 0x026CB2E0, 0x026F73C0, 0x026F9D98, 0x026DE548 against base 0x026CF9C8 | VERIFIED-DECOMP |
| UI_HUD-066 | HudPresentCommunicatorTransitionFireComponent's dtor FUN_0190c960 releases the refcounted pair at +0x58/+0x5C when bit 15 of the flags dword is clear and then calls FUN_01505de0, so +0x58 is a (pointer, flags) pair initialised by the ctor's FUN_00a062a0(0) call, not a message record. | FUN_0190c960 (part_00216.c:11137-11154); FUN_0190c8e0 (11113-11132) | VERIFIED-DECOMP |
| UI_HUD-065 | All six widget ctors begin with FUN_01505d90 (the HUDModuleComponent ctor) and then write their own vtable, so their layout is the base layout plus a widget tail starting at +0x58; none of them calls FUN_00796370, so the record triples they build are registered elsewhere, which is the same open question as for the FireComponent family. | first statement of FUN_0190c8e0, FUN_00fc1300, FUN_014dc1a0, FUN_017fa060, FUN_01827810, FUN_0165d160; FUN_01505d90 (part_00173.c:10910-10926) | VERIFIED-DECOMP |
| UI_HUD-064 | The vt.py linear walk is not a length measurement for these classes: when the next .rdata object is another vtable (or a 3-dword delegate-interface table) the walk continues into it, and the reliable test is whether the dword at the candidate index is a table head that some ctor stores. Proven on six HUDModuleComponent widgets whose real length is 50 while the walk reported 59, 70, 73, 110, 139 and 200. | vt.py dumps of 0x026F73C0 (59), 0x026CB2E0 (110), 0x026DE548 (73), 0x02683AC0 (139), 0x027040D8 (200), 0x026F9D98 (200); heads confirmed by grep of PTR_FUN_/PTR_LAB_ at +0xC8 and beyond | VERIFIED-DECOMP |
| UI_HUD-063 | The clone slots of the HUDModuleComponent / menu-event / event-seed families all follow the E5 descriptor trio: FUN_00a38120(descriptor) then the family base clone (FUN_014f1690 for the 50-slot widgets, FUN_007cc4e0 for the 10-slot menu events, FUN_00743070 for the 13-slot seeds) then a field copy. | FUN_019852f0 (part_00221.c:7325-7333) PTR_DAT_02a483f4 + FUN_014f1690; FUN_00fd5660 (part_00114.c:271-283) PTR_PTR_028982a0 + FUN_007cc4e0 + copies +8/+0xC/+0xD; FUN_00fd51b0 (part_00113.c:10069-10077) PTR_DAT_02898050 + FUN_00743070; FUN_014f1690 (part_00172.c:5462-5472); FUN_00743070 (part_00038.c:10660-10672) | VERIFIED-DECOMP |
| UI_HUD-062 | The base module initialiser (HUDModuleComponent slot 30, FUN_014f16d0) runs FUN_007f7760, calls FUN_01343390 or FUN_0133fc60 with the +0x34 HUD slot index depending on byte +0x38, then installs a second record (+0x48 = this, +0x4C = FUN_014e6750) and sets byte +0x54 from a global feature bitmask; FUN_014e6750 compares message+8 with *(this+0x50) and calls own vtable slot 47 only when it changed. | FUN_014f16d0 (part_00172.c:5477-5500); FUN_014e6750 (part_00171.c:13581-13591); FUN_01505d90 (part_00173.c:10910-10926) sets +0x50 = 2 and the +0x54 u16 | VERIFIED-DECOMP |
| UI_HUD-061 | FUN_006c7ee0 is the in-place initialiser of the 8-byte handle used by the item-description events: it writes u32 0xFFFFFFFF at +0 and byte 0 at +4, matching the pairs copied at +8/+0xC and +0x10/+0x14. | FUN_006c7ee0 (part_00032.c:7253-7261); FUN_00feb030 (part_00115.c:1769-1812) copies +8/+0xC/+0x10/+0x14 | VERIFIED-DECOMP |
| UI_HUD-060 | HudPresentBackgroundFireComponent (0x0272BA58, 50 slots, boundary +0xC8 to 0x0272BB20 whose dtor FUN_01c5d320 stores that table) is ctor FUN_01c5d270 = FUN_01505d90 plus own table plus +0x34 = 0x3A and nothing else, dtor FUN_01c5d290 = own table plus FUN_01505de0, clone FUN_01c5d2c0 with PTR_DAT_02ab6aec, slot 30 FUN_01afb940 and slot 48 FUN_018ea400 replacing the base FUN_01527340. | FUN_01c5d270 (part_00252.c:4666-4673); FUN_01c5d290 (4678-4689); FUN_01c5d2c0 (4694-4702); FUN_01c5d320 (4721-4732); FUN_01afb940 (part_00236.c:14282-14292); vt.py dump of 0x0272BA58 | VERIFIED-DECOMP |
| UI_HUD-059 | HudMessagesWidgetFireComponent (0x0270ABA0, 50 slots, slot 50 = neighbour dtor FUN_019854b0 which stores 0x0270AC68) is a bare HUDModuleComponent: ctor FUN_01985290 = FUN_01505d90 plus table plus +0x58 = 0 plus +0x34 = 0x37, dtor FUN_019852c0 is only the table plus FUN_01505de0, clone FUN_019852f0 is FUN_00a38120(PTR_DAT_02a483f4) plus FUN_014f1690, and slot 30 FUN_01afb940 is FUN_014f16d0 followed by own vtable slot 25. | FUN_01985290 (part_00221.c:7296-7304); FUN_019852c0 (7309-7320); FUN_019852f0 (7325-7333); FUN_019854b0 (7423-7435) | VERIFIED-DECOMP |
| UI_HUD-058 | HudItemDescriptionMessagePromptEvent (0x02688F84, 10 slots, boundary +0x28 to 0x02688FAC) is the three-handle variant of the message event: ctor FUN_00fd5880 emits three inline FUN_006c7ee0 initialisers, FUN_00fc8e50 rebuilds typed containers at +8/+0x10/+0x18 (descriptors PTR_PTR_02898358/35c/360) and clone FUN_00fd5900 copies all three with FUN_00a275a0; its copy-new slot 0x00FEB0E0 is not in the corpus so the allocation size is NOT verified. | FUN_00fd5880 (part_00114.c:418-427); FUN_00fc8e50 (part_00112.c:23407-23429); FUN_00fd5900 (part_00114.c:451-467); vt.py dump of 0x02688F84 slot 8 = 0x00FEB0E0 | VERIFIED-DECOMP |
| UI_HUD-057 | HudItemDescriptionMessageEvent (0x02688F28, 10 slots, boundary +0x28 to 0x02688F50) carries two 8-byte object handles at +8 and +0x10: the ctor FUN_00fd5730 emits two inline FUN_006c7ee0 initialisers, stream slot FUN_00fc8de0 rebuilds the two typed containers with descriptors PTR_PTR_028982e8 and PTR_PTR_028982ec, clone FUN_00fd57a0 copies them with FUN_00a275a0, and copy-new FUN_00feb030 allocates 0x18 bytes copying +8/+0xC/+0x10/+0x14. | FUN_00fd5730 (part_00114.c:328-336); FUN_00fc8de0 (part_00112.c:23384-23402); FUN_00fd57a0 (part_00114.c:359-373); FUN_00feb030 (part_00115.c:1769-1812) FUN_00a085b0(0x18,4,...) | VERIFIED-DECOMP |
| UI_HUD-056 | HudItemDescriptionItemEventSeed (0x02688E98, 13 slots, boundary +0x34 to 0x02688ECC) is fieldless (ctor FUN_00fd5540, dtor FUN_00fd5560, clone FUN_00fd5590); its neighbour HudItemDescriptionMenuEvent (0x02688ECC, 10 slots) carries u32 +8 and bytes +0xC/+0xD read in the order +0xC, +0xD, +8 by FUN_00fd55c0 with a 6-byte minimum, copied by clone FUN_00fd5660, and its copy-new FUN_00feb1e0 allocates 0x10 bytes. | FUN_00fd5540 (part_00114.c:181-187); FUN_00fd5590 (208-216); FUN_00fd5610 (242-250); FUN_00fd55c0 (221-237); FUN_00fd5660 (271-283); FUN_00feb1e0 (part_00115.c:1863-1905) | VERIFIED-DECOMP |
| UI_HUD-055 | HudMessageEventSeed (0x02688D78, 13 slots, boundary +0x34 to 0x02688DAC) and HudControlsLegendEventSeed (0x02688DAC, 13 slots, boundary +0x34 to 0x02688DE0) are fieldless EventSeed derivations: ctors FUN_00fd5060 and FUN_00fd5160 are FUN_00735500 plus a table store, dtors FUN_00fd5080 and FUN_00fd5180 are FUN_0073e520 plus optional free, clones FUN_00fd50b0 / FUN_00fd51b0 only call FUN_00743070, so the whole payload is the EventSeed base (+8 u32, +0xC object, +0x10 byte). | FUN_00fd5060 (part_00113.c:9975-9981); FUN_00fd5080 (9986-9997); FUN_00fd5160 (10042-10048); FUN_00fd5180 (10053-10064); FUN_00fd50b0 (10002-10010); FUN_00fd51b0 (10069-10077) | VERIFIED-DECOMP |
| UI_HUD-054 | HudEquipmentCyclerFireComponent slots 23/24 (FUN_01177930, FUN_01177960) are the two cycle directions - they wrap FUN_007efad0/FUN_007efae0 with FUN_0116e950(arg,0,-1) where arg is 2 and 3; slot 29 FUN_0118b700 re-reads the player and mirrors +8/+0xC/+0x10/+0xA5 into +0xB8/+0xB0/+0xB4/+0xBD, sets byte +0xBE = 1 (the no-player path writes +0xB8 = 1.0f), and slot 46 FUN_0114c410 returns byte +0xBE unless FUN_01390b10() is set. | FUN_01177930 (part_00133.c:6189-6196); FUN_01177960 (6201-6210); FUN_0118b700 (part_00133.c:22000-22023); FUN_0114c410 (part_00131.c:1362-1373) | VERIFIED-DECOMP |
| UI_HUD-053 | HudEquipmentCyclerFireComponent's per-frame work is slot 18 FUN_0118f570: it reads the local player through FUN_01bb2490 (byte +0xA4 enabled, bytes +0xA5/+0xA6), re-initialises when FUN_01bbc610() differs from *(this+0x7C), branches on *(this+8) == 2 or 3 into FUN_01188db0 or FUN_01188b00 plus FUN_01158350, and when byte +0xE0 is set compares the u32 pair +0xD0/+0xD4 with the cached +0xD8/+0xDC (or the pair at *(this+0xE4)) before firing FUN_01135b40(0x333,0) and FUN_00408d70. | FUN_0118f570 (part_00133.c:24619-24674); ctor FUN_011777e0 (part_00133.c:6120-6171) zeroes +0xD0..+0xDC and sets byte +0xE0 | VERIFIED-DECOMP |
| UI_HUD-052 | HudEquipmentCyclerFireComponent (0x0269C058, 50 slots - slot 50 is the neighbour dtor FUN_01177a40 whose body FUN_0116ef60 stores 0x0269C120) is the weapon/equipment cycler: ctor FUN_011777e0 writes +0x34 = 0x2F, +0x78 = -1, +0xB8 = 1.0f, +0xC0 = +0xC4 = -1, byte +0xE0 = 0, byte +0x100 = 0 and zeroes the rest of the +0x58..+0x10C block, and dtor FUN_0116e8e0 releases four (pointer, flags) pairs at +0x90/+0x94, +0x98/+0x9C, +0xA0/+0xA4, +0xA8/+0xAC when bit 15 of the flags dword is clear. | FUN_011777e0 (part_00133.c:6120-6171); FUN_0116e8e0 (part_00132.c:19266-19290); FUN_01177a40 (part_00133.c:6267-6275); FUN_0116ef60 (part_00132.c:19519-19548) | VERIFIED-DECOMP |
| UI_HUD-051 | HudControlsLegend slot 18 FUN_016ab8e0 only calls own vtable slot 32 (offset 0x80) when FUN_00a0d2b0() differs from *(this+0x170) and then caches it; slot 30 FUN_0169e680 runs the base FUN_014f16d0, caches FUN_00a0d2b0() in the same +0x170 field, memsets 0x35 bytes at +0x138, then calls own vtable slot 25. | FUN_016ab8e0 (part_00191.c:1094-1107); FUN_0169e680 (part_00190.c:2080-2094) | VERIFIED-DECOMP |
| UI_HUD-050 | The FireComponent message layout is anchored by four independent callbacks: event id at message+8, first argument at +0xC, second argument at +0x10, an inline payload at +0x14 and a byte at +0x18. | FUN_017047f0 (part_00193.c:20871-20900) uses +8/+0xC/+0x10/+0x14/+0x18; FUN_014e67d0 (part_00171.c:13638-13649) reads the id at +8; FUN_01695ac0 (part_00189.c:16027-16103) reads id at +8 and float at +0xC; FUN_013ddc20 (part_00160.c:101-110) tests the class tag at +0x10 | VERIFIED-DECOMP |
| UI_HUD-049 | HudControlsLegend's callback FUN_017047f0 is a 7-case switch on message+8: 0 and 1 toggle byte +0x16D, 2 calls FUN_01701a60(*(msg+0xC), msg+0x14, byte msg+0x18), 3 calls FUN_016f9c10(*(msg+0xC)), 4 calls FUN_016ab920() which clears all 0x35 entries and issues the Flash call FUN_00801690(L clear), 5 calls FUN_01701ad0(*(msg+0x10), msg+0x14, byte msg+0x18) and 6 calls FUN_016f9c60(*(msg+0x10)); slot 46 FUN_0169e6e0 returns the +0x16D byte. | FUN_017047f0 (part_00193.c:20871-20900); FUN_016ab920 (part_00191.c:1112-1136); FUN_0169e6e0 (part_00190.c:2112-2118) | VERIFIED-DECOMP |
| UI_HUD-048 | HudControlsLegend (0x026E61B0, 50 slots - slot 50 is the neighbouring class whose dtor FUN_016ca7e0 stores PTR_FUN_026e6278) is a 53-entry controls legend: ctor FUN_017061d0 zeroes 53 dwords at +0x64..+0x134, writes byte +0x16D = 0, +0x58 = PTR_LAB_026E6308, +0x5C = this, +0x60 = FUN_017047f0 and +0x34 = 0x1E, and the dtor body FUN_016b60d0 releases the same 53 pointers at +0x64..+0x134 and swaps +0x58 to PTR_LAB_026E4C54. | FUN_017061d0 (part_00193.c:21742-21762); FUN_01706780 (21982-22001) identical copy; FUN_016b60d0 (part_00191.c:10891-10916) 0x34-seeded loop = 53 iterations; FUN_016ca5a0 (part_00192.c:4433-4441) | VERIFIED-DECOMP |
| UI_HUD-047 | +0x34 is an index into a 64-entry HUD slot table, not an arbitrary enum: FUN_013433c0 acts only when the index is below 0x40 and then indexes *(this + index*4) plus a parallel 8-byte-entry table at +0x100; so the HUDModuleComponent default 0x40 means unassigned and the four widgets of this wave override it with 0x1E (HudControlsLegend), 0x2F (HudEquipmentCyclerFireComponent), 0x37 (HudMessagesWidgetFireComponent) and 0x3A (HudPresentBackgroundFireComponent). | FUN_014f1740 (part_00172.c:5505-5517) passes *(this+0x34) to FUN_013433c0 or FUN_0133b000 on byte +0x38; FUN_013433c0 (part_00151.c:18978-19029) guard if param_2 < 0x40 and indexes (in_ECX + param_2*4) and (in_ECX + 0x100 + param_2*8); the four ctors cited in UI_HUD-048/052/059/060 | VERIFIED-DECOMP |
| UI_HUD-046 | HUDModuleComponent (vtable 0x026CF9C8, 50 slots) is the base of all four widgets in this wave: its ctor FUN_01505d90 installs FUN_007fc660, the table, u32 +0x34 = 0x40, byte +0x38 = 0, a refcounted reset at +0x3C, +0x44 = PTR_LAB_026cf8c0, +0x48 = +0x4C = 0, +0x50 = 2 and u16 +0x54 = 0x100; its dtor FUN_01505de0 swaps +0x44 to PTR_LAB_026cada4 and releases +0x3C when bit 15 of the +0x40 flags dword is clear. | FUN_01505d90 (part_00173.c:10910-10926); FUN_01505de0 (10931-10946); registry name HUDModuleComponent from vt_class_map.txt via vt.py 0x026CF9C8 | VERIFIED-DECOMP |
| UI_HUD-045 | The FireComponent delegate record is three dwords (interface vtable, self, callback) and slot 1 of that interface is the shared forwarder FUN_017dbec0, whose body is a single indirect jump through [ecx+8] - the callback dword of the record; e.g. ComputerMenuFireComponent's interface 0x026C0048 is exactly {0x013DDE90 getter, FUN_017dbec0, FUN_013de110 dtor} and HudControlsLegend's 0x026E6308 has the same triple shape. The exact register adjustment into the callback is not recoverable from the decompile (Ghidra reports an unrecovered jumptable), but every callback read this wave addresses component fields, i.e. it receives the component as this. | FUN_017dbec0 (part_00203.c:8222-8231); vt.py 0x026C0048 and 0x026E6308; FUN_01407cc0 stores +0x50/+0x54/+0x58; FUN_017061d0 stores +0x58/+0x5C/+0x60; FUN_013ddc20 writes +0x5C of the component | VERIFIED-DECOMP |
| UI_HUD-044 | UI event multicast is FUN_00796470: it takes the event's own vtable slot 5 as a type descriptor, walks the descriptor chain (id at descriptor+0x14, parent at +0x24), binary-searches a sorted id-to-list map and calls interface slot 1 on every registered delegate with the event as the argument; registration is FUN_00796370(record), which keys the record by the value returned by the record's interface slot 0 and links it into that map. | FUN_00796470 (part_00042.c:1888-1999); FUN_00796370 (part_00042.c:1831-1846); FUN_007963d0 (1851-1883) appends to the same per-id list | VERIFIED-DECOMP |
| UI_HUD-043 | FUN_0043a360 has exactly one caller, FUN_0043bbe0, which first iterates a second container (calling vtable slot 2 on each element and zeroing its u16 count at +6) and then drains DAT_02ac1fbc; FUN_0043bbe0 itself has zero static callers, so the pump is reached through an address-taken pointer (whether it runs once per frame is NOT established). | FUN_0043bbe0 (part_00003.c:7700-7723); gamedb.py callers FUN_0043a360 returns only FUN_0043bbe0; gamedb.py callers FUN_0043bbe0 returns none | VERIFIED-DECOMP |
| UI_HUD-042 | CORRECTION to ENGINE-FACTS E10: the only code that reads the global event vector DAT_02ac1fbc does not dispatch the entries - FUN_0043a360 computes end = DAT_02ac1fbc + count*4 (count = high u16 of DAT_02ac1fc0), calls FUN_014e52f0 once per element and then zeroes the count, and FUN_014e52f0 calls vtable slot 0 of the element with argument 0 (the non-freeing destructor form, given that slot 0 is the deleting destructor in every UI/HUD table read so far); so the vector behaves as a per-frame destruction list, not as a message queue. | FUN_0043a360 (part_00003.c:6547-6578); FUN_014e52f0 (part_00171.c:12455-12462); spawner side FUN_00fa2cc0 (part_00111.c:11989-12019) does nothing but allocate, construct and push | VERIFIED-DECOMP |
| UI_HUD-041 | The seven tables in the HudBowls block are contiguous and their lengths are fixed by the ctor/dtor pairs that store each head: 0x02688C30 = 10, 0x02688C58 = 10, 0x02688C80 = 13, 0x02688CB4 = 13, 0x02688CE8 = 13, 0x02688D1C = 10, 0x02688D44 = 13. | stores read in part_00113.c: 0x02688c30 (FUN_00fd4c30 9656-9666), 0x02688c58 (FUN_00fd4d00 9717-9728), 0x02688c80 (FUN_00fd4d70 9748-9754), 0x02688cb4 (FUN_00fd4df0 9788-9794), 0x02688ce8 (FUN_00fd4e70 9828-9834), 0x02688d1c (FUN_00fd4ef0 9868-9874), 0x02688d44 (FUN_00fd4f70 9908-9914); every +0x28/+0x34 step matches the next head exactly | VERIFIED-DECOMP |
| UI_HUD-040 | GenericPopupMenu's registered callback FUN_00ffbde0 applies the refcounted object at message+8: it bumps that object's refcount, releases the DAT_04dd5f8c sentinel, then calls FUN_00ffb890, which walks the object's element vector - u16 count at object+0x12, elements from FUN_00ff2c70(obj+0x14, obj+0x1C, 0) - and calls FUN_00fd99c0 on each. | FUN_00ffbde0 (part_00115.c:16446-16481); FUN_00ffb890 (part_00115.c:16164-16187); FUN_00ff6e40 (part_00115.c:12345-...) iterates count at param+0x12 and calls FUN_00fd99c0 | VERIFIED-DECOMP |
| UI_HUD-039 | GenericPopupMenu (table 0x0268A550, 14 code dwords then a zero dword, no boundary candidate) owns a menu-page record at +0x4C/+0x50/+0x54 (sub-interface vtable &PTR_LAB_02689EDC, self, callback FUN_00ffbde0) over a base ctor FUN_0112f2b0 that installs table 0x02697C78 and puts a refcounted page name at +0x44 defaulting to the literal UNKNOWN_MENU. | FUN_00ffbea0 (part_00115.c:16499-16512); FUN_0112f2b0 (part_00130.c:1066-1098); FUN_00ffbb50 (part_00115.c:16318-16341) swaps +0x4C back to &PTR_LAB_02689514 | VERIFIED-DECOMP |
| UI_HUD-038 | GameConventionBootMenuComponent obeys the E5 descriptor trio: slot 3 FUN_01a28310 allocates through FUN_00a38120(0x02A6F60C) then base-clones with FUN_007f7710 (copies the container at +0x24), slot 2 FUN_01a1d660 routes to FUN_007f1b60 which reads named block 0x8e8c833f into +0x24, and slot 5 is the 6-byte stub at 0x01A1D670 that returns that same descriptor. | FUN_01a28310 (part_00229.c:11616-11624); FUN_007f7710 (part_00046.c:7014-7024); FUN_007f1b60 (part_00046.c:1486-1497); data/vt_gap_functions.tsv first bytes of 0x01A1D670 = a1 0c f6 a6 02 c3 (mov eax,[0x02A6F60C]; ret) | VERIFIED-DECOMP |
| UI_HUD-037 | The UI "component" family here is FireItemComponent, not the FireComponent family: GameConventionBootMenuComponent's ctor FUN_01a282c0 is only FUN_007fc660 plus its own vtable store, and FUN_007fc660 installs FireItemBase (0x01E73160) then FireItemComponent (0x01E731E8), zeroing +4, +8, +0x14, +0x18, +0x1C, u16 +0x20, +0x24 and +0x28; the class adds no field of its own and its table has 14 slots. | FUN_01a282c0 (part_00229.c:11589-11595); FUN_007fc660 (part_00046.c:11538-11556); vt_class_map.txt lines 901-902 name 0x01E73160 FireItemBase and 0x01E731E8 FireItemComponent | VERIFIED-DECOMP |
| UI_HUD-036 | HudBowlsUpdatePlayerEventSeed and HudBowlsSetRoundEventSeed are fieldless derivations of the EventSeed base: ctor FUN_00735500 installs vtable 0x01E6872C with +4 and +0xC refcounted pointers (freed by dtor FUN_0073e520), u32 +8 and byte +0x10 = 1, and each derived ctor FUN_00fd4df0 / FUN_00fd4e70 adds only its vtable; both tables are 13 slots. | FUN_00735500 (part_00037.c:15469-15480); FUN_0073e520 (part_00038.c:6872-6896); FUN_00fd4df0 (part_00113.c:9788-9794) and FUN_00fd4e70 (9828-9834); next heads 0x02688CE8 and 0x02688D1C stored by FUN_00fd4e90 / FUN_00fd4f10 | VERIFIED-DECOMP |
| UI_HUD-035 | HudBowlsEndGameEvent carries no payload at all: ctor FUN_00fd4ef0 only writes the vtable after FUN_005f0190, its stream slot FUN_009ab370 just calls the base FUN_01bffd00, and its clone FUN_00fd4f40 copies nothing; the table is 10 slots. | FUN_00fd4ef0 (part_00113.c:9868-9874); FUN_009ab370 (part_00061.c:10902-10907); FUN_00fd4f40 (part_00113.c:9895-9903); next head 0x02688D44 stored by FUN_00fd4f90 (9919-9930) | VERIFIED-DECOMP |
| UI_HUD-034 | HudBowlsUpdatePlayerEvent is four consecutive u32s at +8, +0xC, +0x10, +0x14: the ctor zeroes exactly those four, the stream slot FUN_019a9680 requires 0x10 bytes and fills them in order, and the copy-new slot FUN_00feac40 allocates 0x18 bytes and copies them back; the table is 10 slots. | FUN_00fd4c30 (part_00113.c:9656-9666); FUN_019a9680 (part_00223.c:3967-3985); FUN_00fd4c90 (part_00113.c:9687-9700); FUN_00feac40 (part_00115.c:1587-1632); next head 0x02688C58 stored by FUN_00fd4d00 (9717-9728) | VERIFIED-DECOMP |
| UI_HUD-033 | In both fleet events slot 8 is the shared FUN_0043a2e0, which allocates 8 bytes, runs only the grandbase ctor FUN_00650df0 and moves the refcounted +4 pointer - so it returns a base-class copy rather than a copy of the derived event. | FUN_0043a2e0 (part_00003.c:6506-6542); FUN_00650df0 (part_00027.c:5740-5748) installs PTR_FUN_01e52fc8 and +4 = &DAT_04dd5f8c | VERIFIED-DECOMP |
| UI_HUD-032 | FleetRefreshMissionMenuEvent and FleetRouteDifficultyChangeMenuEvent are the same one-field class: the ctor writes the vtable and +8 = 0 only, the shared stream slot FUN_014f1ab0 reads exactly 4 bytes into +8, and the clone copies +8; each table is 10 slots. | FUN_00fd6ba0 (part_00114.c:1815-1822) and FUN_00fd69f0 (1698-1705); FUN_014f1ab0 (part_00172.c:5750-5762); FUN_00fd6bf0 (1843-1853) and FUN_00fd6a40 (1726-1736); next heads 0x02689438 and 0x026893DC stored by FUN_00fd6c50 (1867-...) and FUN_00fd6b40 | VERIFIED-DECOMP |
| UI_HUD-031 | ExitMinigameMenuEvent's only payload is u32 +8 plus two bytes +0xC and +0xD, and the stream order is byte +0xC, byte +0xD, then dword +8. | ctor FUN_00fd4790 (part_00113.c:9320-9328) sets +8 = 0 and the u16 at +0xC = 0; FUN_00fd55c0 (part_00114.c:221-237) reads 6 bytes in that order; clone FUN_00fd47e0 (part_00113.c:9349-9361) copies the same three | VERIFIED-DECOMP |
| UI_HUD-030 | EnterShopMenuEvent's table is 10 slots: the 11th dword at 0x0268A3D4 is 0x006F0050, the first two UTF-16LE characters P,o of a string that continues through 0x0268A3E8, not a code pointer. | vt.py --class EnterShopMenuEvent 2026-10-27 slot dump (slots 10-16 = 0x006F0050 0x00690073 0x00690074 0x006E006F 0x0063003A 0x006E0065 0x00650074 = "Position:cente") | VERIFIED-DECOMP |
| UI_HUD-029 | EnterShopMenuEvent serialization is split base/derived: the base stream slot FUN_00fe48b0 reads three dwords into +8, +0xC, +0x10 and rebuilds the 4-byte-element vector at +0x14 (u16 count at +0x1A), the derived FUN_00fe87f0 adds FUN_009fdb00 into +0x1C, and the clone FUN_00ff70b0 mirrors it with FUN_00ff4c70 plus FUN_00a2b6c0 on +0x1C. | FUN_00fe48b0 (part_00114.c:11752-11777); FUN_00fe87f0 (part_00114.c:15880-15888); FUN_00ff4c70 (part_00115.c:10971-10986); FUN_00ff70b0 (part_00115.c:12500-12510) | VERIFIED-DECOMP |
| UI_HUD-028 | EnterShopMenuEvent is created by a process-wide event spawner, not by gameplay code: its ctor FUN_00ff8c60 first installs an unregistered intermediate table 0x0268A294 and stamps +8 = 0xDEC0EC29, +0xC = 0xFFFFFFFF, +0x10 = 0, then installs 0x0268A3AC and re-stamps +8 = 0xE4348BF9, +0x10 = 0xF0FAFD4C, and its single caller FUN_00fa2cc0 allocates 0x20 bytes, constructs it and pushes the pointer into the global vector at DAT_02ac1fbc (u16 count low half, capacity high half of DAT_02ac1fc0). | FUN_00ff8c60 (part_00115.c:13962-13978); FUN_00fa2cc0 (part_00111.c:11989-12019): FUN_00418a80(0x20,4), FUN_00ff8c60, FUN_00a09ab0 grow, DAT_02ac1fc0 +1, store at DAT_02ac1fbc + (n-1)*4, FUN_00ac6580 | VERIFIED-DECOMP |
| UI_HUD-027 | The 13-slot EventSeed tables repeat one signature: [0] deleting dtor, [1] empty FUN_01243a70, [2] shared stream read FUN_00752930 to FUN_00738600, [3] clone FUN_00743070, [4] empty, [5] descriptor getter, [6] FUN_006c7780 returns 0, [7] shared 8-byte e9 jump thunk 0x01423420, [8] FUN_00fc8d30 (FUN_006e5470 plus FUN_007431e0), [9] copy-new, [10] empty, [11] and [12] the two stubs 0x00409D20 and 0x00409D30 that return 0x01E3F924 and 0x01E3F92C. | vt.py dumps of 0x02688CB4 and 0x02688CE8; FUN_00738600 (part_00038.c:1357-1372); FUN_00743070 (part_00038.c:10660-10672); data/vt_gap_functions.tsv first bytes 0x00409D20 b8 24 f9 e3 01 c3 and 0x00409D30 b8 2c f9 e3 01 c3; 0x01423420 e9 fb 20 31 ff | VERIFIED-DECOMP |
| UI_HUD-026 | The 10-slot menu-event tables all share one slot signature: [0] deleting dtor, [1] empty FUN_01243a70, [2] read-from-stream, [3] clone into a descriptor instance (FUN_00a38120 on the descriptor returned by slot 5, then base clone FUN_007cc4e0), [4] empty, [5] 6-byte type-descriptor getter mov eax,[imm32]; ret, [6] FUN_006c7780 returns 0, [7] shared e9 jump thunk 0x01876710, [8] copy-new built from FUN_00a085b0(size,4,DAT_04dd5ee0) and FUN_004061f0, [9] FUN_0064a080 which returns FUN_005220e0() for a non-zero argument and 0 otherwise. | vt.py dumps of 0x02688AE8, 0x0268A3AC, 0x02689410, 0x026893B4, 0x02688C30, 0x02688D1C show the identical 10-entry signature; FUN_00fc8b30 returns PTR_PTR_02897ccc and slot 3 FUN_00fd47e0 passes PTR_PTR_02897ccc to FUN_00a38120; gap first bytes of the descriptor stubs are a1 imm32 c3; 0x01876710 e9 4b 73 e6 fe; ENGINE-FACTS E5 | VERIFIED-DECOMP |
| UI_HUD-025 | CraftingMenuFireComponent's callback FUN_014e67d0 handles only event ids 0 and 1 from message+8 and writes the boolean u8 +0xE8 = (id == 1), ignoring every other id. | FUN_014e67d0 (part_00171.c:13638-13649); ctor FUN_015061c0 (part_00173.c:11156-11191) stores it at +0xE4 | VERIFIED-DECOMP |
| UI_HUD-024 | CreditsMenuAICondition is a single-byte AI condition: ctor FUN_00609ea0 sets u8 +0x2C = 1 after the base AICondition ctor FUN_005d09e0, slot 2 deserializes one byte from the stream cursor into +0x2C and slot 3 clones it; the table is exactly 5 slots (dtor, set-owner, deserialize, clone, empty). | FUN_00609ea0 (part_00023.c:11574-11581); FUN_0146b520 (part_00166.c:3542-3554); FUN_00609ef0 (part_00023.c:11602-11612); FUN_00609ec0 (part_00023.c:11586-11597) | VERIFIED-DECOMP |
| UI_HUD-023 | DebugMenuDLCAddon is a three-pointer payload: ctor sets only +0xC +0x10 +0x14 to 0, slot 2 loads them with FUN_009f88a0 typed PTR_PTR_02a16760/64/68 and slot 3 copies them as refcounted objects via FUN_00407a00. | FUN_0188f640 (part_00211.c:915-924); FUN_01877b30 (part_00209.c:16682-16692); FUN_018990f0 (part_00211.c:9057-9088) | VERIFIED-DECOMP |
| UI_HUD-022 | DebugMenuClip carries clip data, not UI: float pair +0x70/+0x74 defaulting to 50.0 (0x42480000), u32 +0x78, +0x7C, count +0x80, a keyframe vector at +0x84 with u16 count at +0x8A and 8-byte elements, and two auxiliary containers at +0x8C/+0x90; slot 2 reads exactly 0x14 bytes into +0x70..+0x80 and slot 3 deep-copies the vector and both containers. | FUN_01beefb0 (part_00247.c:2934-2957); FUN_01bd3550 (part_00246.c:5587-5626); FUN_01bef050 (part_00247.c:2975-3018) | VERIFIED-DECOMP |
| UI_HUD-021 | E3MenuFireComponent is a process-wide singleton whose ctor publishes itself into the global DAT_04e1b940 (and its record is registered with FUN_00796370 at +0x44); its callback FUN_017e3280 revalidates +0x50 against DAT_02ac07d8 and dispatches vtable+8 on the object held at +0x50. | FUN_017ecdf0 (part_00204.c:6294-6308); FUN_017e3280 (part_00203.c:14706-14721) | VERIFIED-DECOMP |
| UI_HUD-020 | BoardingDecisionMenuOperator's callback FUN_01b89900 is a selection sink that keeps the current decision target as a refcounted pointer at +0xE0: it takes FUN_012b3390() when *(short*)(param+0x12) == 0, otherwise the object at *(int*)(*(int*)(param+0xC)+0xC), returns early if that already equals in_ECX+0xE0 and substitutes the default &DAT_01e3e570 when null before assigning through FUN_00407a00; the dtor releases +0xE0 with FUN_0080ac30 plus its vtable slot 5 (offset 0x14). | FUN_01b89900 (part_00242.c:9461-9484); FUN_01b7cbf0 (part_00241.c:9764-9797) releases in_ECX[0x38] | VERIFIED-DECOMP |
| UI_HUD-019 | ComputerMenuFireComponent's callback FUN_013ddc20 dispatches on the 32-bit class id at message+0x10: only when *(int*)(param+0x10) == 0x4f807219 (its own registry class id) does it set u8 +0x5C = 1. | FUN_013ddc20 (part_00160.c:101-110); class id from bf-coop/logs/ai/vt_class_map.txt line 026BFDC0 id=4F807219 | VERIFIED-DECOMP |
| UI_HUD-018 | FireComponent event callbacks are keyed by an integer event id at message+8 and drive Flash: CreditsMenuFireComponent callback FUN_01695ac0 switches on *(param+8) for ids 0..3 and issues FUN_015669e0(L fadeCredits, *(float*)(param+0xC)) and FUN_005ab7e0(L setVisibility, 0/1), calling own vtable slot 25 for id 0 and slot 28 for id 3. | FUN_01695ac0 (part_00189.c:16027-16103) | VERIFIED-DECOMP |
| UI_HUD-017 | The FireComponent family base is MenuPageManagerComponent: its ctor FUN_01617410 installs vtable PTR_FUN_026db570, a sub-interface at +0x34 (PTR_LAB_026da7d4) with self at +0x38 and callback FUN_015ca780 at +0x3C, a u32 at +0x4C, and a refcounted page-name object at +0x48 defaulting to the literal UNKNOWN_MENU_PAGE; derived ctors override +0x48 with their own name (PRESENT_DAY_MESSAGES for ComputerMenuFireComponent, CRAFTING for CraftingMenuFireComponent, which is built on FUN_0127b740 instead of FUN_01617410). | FUN_01617410 (part_00184.c:14077-14111); FUN_01407cc0 (part_00162.c:4685-4715); FUN_015061c0 (part_00173.c:11156-11191) | VERIFIED-DECOMP |
| UI_HUD-016 | The MenuOperator registration record is a 3-dword sub-object (interface vtable, self pointer, callback) passed to FUN_00796370: seen at +0xC4 in BoardingDecisionMenuOperator (&PTR_LAB_02721d74, this, FUN_01b89900) and at +0x12C in DecisionMenuOperator (&PTR_LAB_02721d74, this, FUN_00fc6920); both destructors swap that first dword to &PTR_LAB_027217b4. | FUN_01b8e950 (part_00242.c:14090-14114) and FUN_01b7cbf0 (part_00241.c:9764-9797); FUN_00fe0b00 (part_00114.c:8835-8858) and FUN_00fcb640 (part_00113.c:1209-1226) | VERIFIED-DECOMP |
| UI_HUD-015 | The on-disk exe only carries vtable contents up to VA 0x026BDA00: the .data raw image ends there (.data VA 0x2343000 raw 0x2341600 rawsize 0x37AA00 vs vsize 0x26FEFE0), so tables registered above it read as zeros and vt.py reports slots=0; for those classes analysis/vtables_sp.txt supplies the first 5 slots from the IDB and the remainder is deferred to a live read. | vt.py load_pe section table; raw dword read at 0x02721B90 (non-pointer garbage) and 0x026BFDC0 (zeros) | VERIFIED-DECOMP |
| UI_HUD-014 | DecisionMenuOperator serialization is symmetric: slot 2 (FUN_00fc67c0) constructs the 7 containers with FUN_009fbad0 at +0x30/+0x54/+0x78/+0x9C/+0xC0/+0xE4/+0x108 typed PTR_PTR_02892328/2c/30/34/38/3c/40 and slot 3 (FUN_00fcb580) clones exactly those 7 with FUN_00a27530; slot 7 (FUN_00fc6870) calls vfunc+0x1c on +0x30,+0x54,+0x78,+0x9C,+0xC0,+0xE4,+0x108, then FUN_005955d0, then vfunc+0x1c on +0x138. | FUN_00fc67c0 (part_00112.c:21309-21323); FUN_00fcb580 (part_00113.c:1188-1204); FUN_00fc6870 (part_00112.c:21328-21345) | VERIFIED-DECOMP |
| UI_HUD-013 | DecisionMenuOperator holds the MenuOperator registration record at +0x12C (+0x12C = PTR_LAB_02721d74, +0x130 = self, +0x134 = callback FUN_00fc6920), registered through FUN_00796370; the destructor swaps +0x12C to PTR_LAB_027217b4 and the callback body is exactly *(this+0x148) = *(param+8). | FUN_00fe0b00 (part_00114.c:8835-8858); FUN_00fcb640 (part_00113.c:1209-1226); FUN_00fc6920 (part_00112.c:21363-21370) | VERIFIED-DECOMP |
| UI_HUD-012 | DecisionMenuOperator uses the same priority-selected operator model: 7 sub-collections at +0x30 +0x54 +0x78 +0x9C +0xC0 +0xE4 +0x108 (stride 0x24) and a selector at +0x148 defaulting to 0x7fffffff; slot 15 resets +0x148 to INT_MAX and returns the 4-dword result 1,0,0,0, slot 16 maps 0..4 to +0x54..+0xE4, any other value to +0x108, and INT_MAX to 1,0,0,0. | FUN_00fe0b00 (part_00114.c:8835-8858) writes in_ECX[0x52] (+0x148) = 0x7fffffff; FUN_00fe5d60 (part_00114.c:13165-13180); FUN_00fe5db0 (part_00114.c:13185-13235) switch on *(this+0x148) | VERIFIED-DECOMP |
| UI_HUD-011 | AFSLinkActionCheatsMenu ctor FUN_011ad700 is base ctor FUN_019e2550 plus a vtable store; the base installed there (vtable 0x02710918) has layout +0x4 refcounted container, +0xC u32 id written by FUN_019c5ef0, +0x10 refcounted sub-object assigned via FUN_00407a00 with default and DAT_01e3e570; the derived class adds no fields. | FUN_011ad700 (part_00134.c:10570-10576); FUN_019e2550 (part_00226.c:10485-10513) writes in_ECX[3] i.e. +0xC = 0 and in_ECX[4] i.e. +0x10 = 0 then assigns +0x10; FUN_019c5ef0 (part_00224.c:15651-15659) | VERIFIED-DECOMP |
| UI_HUD-010 | AFSLinkActionCheatsMenu real vtable length is 13 slots: slots 13..17 are not code but the words 0x0065006D 0x0075006E 0x00680043 0x00610065 0x00730074, which read as UTF-16LE menuCheats (a menu name that follows the table). | vt.py --class AFSLinkActionCheatsMenu 2026-10-27 slot dump; same words at the tail of the analysis/vtables_sp.txt block | VERIFIED-DECOMP |
| UI_HUD-009 | The save-slot model walked by this menu is a global vector at DAT_04e38128+0x1184 with a u16 count at DAT_04e38128+0x118a; per element, +0x10 is the slot id, +0x28 the slot name string and +0x40/+0x41/+0x42 three mutually exclusive slot-kind flags, with +0x34 an ordering/rank value. | FUN_018e2080 (part_00214.c:10195-10347): reads *(u16*)(DAT_04e38128+0x118a) as element count; uVar5+0x41/+0x42/+0x40 branch; *(uVar5+0x10) passed as slot id; *(uVar5+0x28) char* name; *(uVar5+0x34) compared into local_1c/local_28 | VERIFIED-DECOMP |
| UI_HUD-008 | Contract parameters are streamed as five u32/object fields +0x50..+0x60 plus two named blocks keyed 0x5fdacba0 and 0xe9bc901c. | FUN_015cb870 (part_00181.c:4189-4200) FUN_009f55c0(0x5fdacba0, this+0x50, ...); FUN_015cba30 (part_00181.c:4293-4319) reads +0x50/0x54/0x58/0x60 and FUN_009f55c0(0xe9bc901c, this+0x5c, ...) | VERIFIED-DECOMP |
| UI_HUD-007 | The operator holds four independently serialized sub-collections at +0x30, +0x40, +0x64 and +0x88, and slot 16 picks which one is active purely from the +0xB8 priority (INT_MAX = none, 0 = the +0x64 one, anything else = the +0x88 one). | FUN_015c47e0 (part_00180.c:20107-20118); FUN_015cb7f0 (part_00181.c:4171-4184); FUN_015eeec0 (part_00183.c:4122-4155) | VERIFIED-DECOMP |
| UI_HUD-006 | AssassinContractMenuOperator is an ordered 'menu operator': it exposes a priority at +0xB8 defaulting to INT_MAX, installs a registration record at +0xAC (self at +0xB0, callback FUN_019437d0 at +0xB4) and lets the engine lower/raise that priority by writing *(this+0xb8)=*(param+8). | FUN_015e1b70 (part_00182.c:12338-12355), FUN_019437d0 (part_00218.c:19230-19237), FUN_00796370 call at part_00182.c:12352 | VERIFIED-DECOMP |
| UI_HUD-005 | The activity id at +0x20 is also validated against gameplay state reached through *(*(*(this+0xc))+0x930), comparing the +0xd4 field to 2 or 4. | FUN_013abab0 (part_00157.c:12168-12285): iVar4 = *(int*)(**(int**)(in_ECX+0xc) + 0x930); bVar5 = *(int*)(iVar4+0xd4)==2 / ==4 | VERIFIED-DECOMP |
| UI_HUD-004 | The class is a present-day activity step driver, not a rendered menu: +0x8 is a 3-state field (0 idle, 1 running, 2 done) and slot 15 dispatches on +0x20 to minigame-specific calls (FUN_01425750/FUN_01425790/FUN_014257b0, FUN_014544a0, FUN_014624e0, piVar vfunc+0x78 with 0..3). | FUN_013c8a50 (part_00159.c:2448-2495) writes *(this+8)=1/2; FUN_013abab0 (part_00157.c:12168-12285) case 1..8 on *(this+0x20), writes *(this+8)=2 | VERIFIED-DECOMP |
| UI_HUD-003 | ActivityPresentDayMenu persists exactly four members to a stream: u32 +0x20 (activity id, switched on 1/2/3/8), u32 +0x24 (sub-id passed to FUN_01460960/FUN_01462310), an 8-byte value at +0x28 and a named block 0x463b1c26 stored at +0x30, plus u8 +0x34; clone (slot 3) copies exactly the same set. | FUN_01399d20 (part_00156.c:6209-6230) and FUN_01399db0 (part_00156.c:6235-6249) | VERIFIED-DECOMP |
| UI_HUD-002 | The class's base subobject (vtable 0x02710918, 91 slots) stores a container at +0x4, a u32 at +0xC and a sub-object at +0x10; the derived class adds no fields of its own. | FUN_019c5ea0 (part_00224.c:15612-15625) reads in_ECX+4; FUN_019c5ef0 (part_00224.c:15651-15659) writes *(this+0xc)=param and calls FUN_015f7520(this+0x10); FUN_019d5460 (part_00225.c:10955-10972) frees in_ECX[4] | VERIFIED-DECOMP |
| UI_HUD-001 | AFSLinkActionCheatsMenu has a 13-slot vtable at 0x0269EA58; its only non-trivial overrides are clone ([3]), container-rebuild ([2]), set-id ([8]), string-copy ([12]) and a cheat-toggle style branch in [9]. | FUN_011ad700 (part_00134.c:10570-10576), FUN_011a2f80 (part_00134.c:2400-2405), FUN_011ad750 (part_00134.c:10597-10605), FUN_011b4380 (part_00135.c:6393-6410), FUN_011a2fa0 (part_00134.c:2410-2427), FUN_019f5950 (part_00227.c:5798-5820) | VERIFIED-DECOMP |
| UI_HUD-106 | Outside the HUDModuleComponent family the offset +0x34 is NOT a HUD slot index: in MenuPageManagerComponent it holds a delegate-interface pointer (self +0x38, callback +0x3C) and in the FUN_0112f2b0 family it is a zero byte. None of the ten wave-7 classes writes a 1..0x3F value at +0x34, so the +0x34 HUD map of UI_HUD-047/082 does not extend to the menu families. | FUN_01617410 (part_00184.c:14077-14111) in_ECX[0xd] = &PTR_LAB_026da7d4 then [0xe] = this and [0xf] = FUN_015ca780; FUN_0112f2b0 (part_00130.c:1066-1098) writes a single byte at in_ECX+0xd; all ten ctors of wave 7 read in the class blocks below | VERIFIED-DECOMP |
| UI_HUD-105 | Menu3DManagerDLCAddon (0x02684638) is 18 slots (UTF-16 "OnAcceptLegalOptIn" at 0x02684680), ctor FUN_00fb3090 is only FUN_004f4370 + table + one FUN_00a062a0(0), and its payload is a single container at +0xC (pointer +0xC, flags dword +0x10, u16 count +0x12) of refcounted objects; slot 15 FUN_00fa9de0 copies every element into another manager's container and bumps each element refcount at element+8. | FUN_00fb3090 (part_00112.c:7127-7134); FUN_00f8f5d0 (part_00110.c:12038-12054) stream read; FUN_00fa9d10 (part_00112.c:173-185) clone; FUN_016d7860 (part_00192.c:15415-15427) clear; FUN_00fa9de0 (part_00112.c:212-256); dtor FUN_00fa9d70 (190-207) frees the array; raw dwords read from the exe at 0x02684638 show 18 code pointers then 0x006E004F | VERIFIED-DECOMP |
| UI_HUD-104 | Menu3DManager (0x0269200C) is 14 slots (UTF-16 "Default..." at 0x02692044) with no base ctor; layout is +8 refcounted object (initialised to the empty sentinel &DAT_04dd5f8c), container A at +0xC (count +0x12, flags +0x10), container B at +0x14 (count +0x1A), byte +0x1C flag, +0x30 zero; slot 2 FUN_01069740 is the stream read of both containers plus byte +0x1C and slot 7 FUN_01092250 resets the object (releases +8, frees A, zeroes both counts, calls virtual +0x1C on every element of B). | FUN_0108ca90 (part_00123.c:1794-1811); FUN_01069740 (part_00121.c:16447-16482); FUN_0108cb20 (part_00123.c:1829-1847) clone; FUN_01092250 (part_00123.c:6489-6524); raw dwords at 0x02692038 = 0x01243A70 0x006C7780 0x017591A0 0x00650044 | VERIFIED-DECOMP |
| UI_HUD-103 | Menu3DFXData (0x0270842C) is 8 slots terminated by a literal null dword at +0x20 (slot 8), after which two delegate trios follow; ctor FUN_0194c280 stores the table into its explicit parameter and then calls FUN_007a0620, which installs the 21-slot table 0x01E6D958 -- the two tables cannot be in one inheritance chain, so which object the callee ECX points at is unresolved in this row -- **superseded by UI_HUD-111, which proves the callee ECX is the sub-object at +4**. Slot 7 FUN_01800fc0 forwards to virtual slot 0x1C of the object at +4, and clone FUN_0194c2e0 copies that +4 container. | FUN_0194c280 (part_00219.c:5663-5669); FUN_0194c2a0 (5674-5686) dtor; FUN_01945330 (part_00219.c:65-72); FUN_0194c2e0 (5691-5702); FUN_007a0620 (part_00042.c:11032-11047); raw dwords at 0x0270842C = 8 code pointers then 0x00000000 0x0194C360 0x009F0AB0 0x0194C360-family trio; vt.py 0x01E6D958 = 21 slots | VERIFIED-DECOMP |
| UI_HUD-102 | Menu3DCameraData (0x026CB49C) is 8 slots terminated by the float constant 0x3F7FBE77 at +0x20 followed by the two 3-dword delegate trios 0x026CB4BC and 0x026CB4C8 (first trio = 0x014AD320 id getter, 0x017DBEC0 forwarder, 0x014BB1C0 dtor); the object is a 4x4 float matrix at +0x10 (identity by default, built once into globals DAT_02abe5a0..DAT_02abe5dc), a typed object at +0x50 and a byte at +0x54. | FUN_014baab0 (part_00170.c:292-351) ctor; FUN_014c2410 (6965-6984) dtor releases +0x50; FUN_014b5750 (part_00169.c:7971-7984) reads 0x40 bytes into +0x10 then one byte into +0x54; FUN_014cc220 (part_00170.c:15114-15164) clone; FUN_014acb30 (part_00169.c:950-954) returns the clone descriptor; raw dwords at 0x026CB4B4 = 0x006C7780 0x01426100 0x3F7FBE77 0x014AD320 | VERIFIED-DECOMP |
| UI_HUD-101 | MenuCommandCameraMove (0x026C7638) is 12 slots (boundary +0x30 to 0x026C7668, whose slot-0 dtor FUN_014780d0 installs 0x026C7668; the descriptor-getter boundary also reports 12); ctor FUN_01477f00 = FUN_016b62c0 (base table 0x026E6278) + table + +0x10 = &DAT_04dd5f8c + byte +0x14 = 1; dtor FUN_01477f20 releases the +0x10 refcounted object and clone FUN_01477f70 copies the 8 bytes at +0x10 plus byte +0x14. | FUN_01477f00 (part_00167.c:221-231); FUN_01477f20 (236-259); FUN_01477f70 (264-275); FUN_016b62c0 (part_00191.c:11007-11017); FUN_014780d0 (part_00167.c:361-372); raw dwords at 0x026C7638 = 12 code pointers | VERIFIED-DECOMP |
| UI_HUD-100 | MenuCameraComponent (0x026DD810) is 44 slots (base 0x01E66E98 is also 44 slots; the table is followed by UTF-16 "closeMenu" at 0x026DD8C0); ctor FUN_016349a0 is FUN_00717cd0 + table + +0xC = 0, slot 15 FUN_004092c0 forwards to own slot 14 (vtable+0x38), slots 21/23 FUN_007145c0 and FUN_00714050 call the base virtual at vtable+0xA8 with the flag (this[1] and 0x04000000) != 0, slot 17 returns -1 and slot 35 returns 0. | FUN_016349a0 (part_00185.c:7595-7602); FUN_016349c0 (7607-7618) dtor; FUN_01046370 (part_00119.c:8353-8358); FUN_004092c0 (part_00000.c:5508-5517); FUN_007145c0 (part_00036.c:5801-5810); FUN_00714050 (part_00036.c:5482-5489); FUN_00aec440 (part_00073.c:10525-10529); vt.py 0x01E66E98 = 44 slots; raw dwords at 0x026DD8A8 end with 0x006C0063 0x0073006F | VERIFIED-DECOMP |
| UI_HUD-099 | MenuBaseFireComponent's per-frame slots are slot 30 FUN_0133B340 (base tick FUN_007f7760, then walk container +0xC count +0x12 and store the first element whose vtable+0x14 object wins a u16 ordering test into +0x68) and slot 29 FUN_0133FE20 (unload: byte +0x4C = 0, release +0x50, dispatch the Flash call "menuMaster"."load" through FUN_007fe9a0(L"Call",3,...) while base state +0x38 is not 3 or 4, then empty container +0x54 count +0x5A and clear +0x6C). | FUN_0133B340 (part_00151.c:12315-12358); FUN_0133FE20 (part_00151.c:16187-16271); FUN_0133FFC0 (16276-16282) = FUN_01115fd0 + FUN_0133b460 | VERIFIED-DECOMP |
| UI_HUD-098 | MenuBaseFireComponent (0x026B2C60) is 51 slots and is itself a base class: 13 functions call its ctor FUN_01345320, and the ctor adds one delegate record {&PTR_LAB_026B2374 at +0x5C, self at +0x60, FUN_0131d020 at +0x64} to the FUN_0112f2b0 family layout, zeroes byte +0x4C, +0x50, +0x68 and +0x6C, and slot 15 FUN_01330E60 appends this+0x5C to the caller's record vector. | FUN_01345320 (part_00151.c:20719-20735); gamedb callers FUN_01345320 = 13 (FUN_00fd1490, FUN_010b8320, FUN_0112f3d0, FUN_011f9d70, FUN_01299130, FUN_013ca5a0, FUN_014b5ce0, FUN_016abc40, FUN_018761c0, FUN_0194c330, FUN_01985210, FUN_01b96680, FUN_01c20070); FUN_01330E60 (part_00151.c:3333-3358); base 0x02697C78 = 50 slots by descriptor boundary and by the slot-50 dtor 0x0112ACE0; raw dwords at 0x026B2CF0 end at 0x026B2D2C with 0x00650025 | VERIFIED-DECOMP |
| UI_HUD-097 | MenuBaseFireComponent's table 0x026B2C60 is exactly one slot longer than its base 0x02697C78 (50 slots): slots 46..49 are identical to the base and only slot 50 differs, holding FUN_0169eb60 (ret 1), after which UTF-16 text begins at 0x026B2D2C. | vt.py --class MenuBaseFireComponent (52 upper bound, slots 50 and 51 both 0x0169EB60); vt.py 0x02697C78 (descriptor boundary 50, slot 50 = dtor 0x0112ACE0); raw dword read at 0x026B2D2C = 0x00650025 | VERIFIED-DECOMP |
| UI_HUD-096 | MatrixFroggerMenuFireComponent (0x02692058) is a 50-slot menu page deriving straight from MenuPageManagerComponent: ctor FUN_0108d2d0 calls FUN_01617410, installs one record {&PTR_LAB_026916D0 at +0x54, self at +0x58, FUN_0105d2e0 at +0x5C}, sets +0x68 = &DAT_04dd5f8c and replaces the page name with "PRESENT_DAY_MATRIXFROGGER_MINIGAME"; the stream payload is a single byte at +0x50 and slot 30 FUN_010A0FB0 pushes only the Flash variables "GetConfiguration" and "SetSuccess". | FUN_0108d2d0 (part_00123.c:2276-2311); FUN_019A9FE0 (part_00223.c:4560-4572) reads 1 byte into +0x50; FUN_01053be0 (part_00120.c:6697-6707) clone copies byte +0x50; FUN_010A0FB0 (part_00123.c:18289-18314); dtor FUN_01081040 (part_00122.c:17537-17564); boundary 0x02692120 installed by FUN_0108d410 | VERIFIED-DECOMP |
| UI_HUD-095 | MarketplaceMenuComponent's page state is u32 +0xA0 (0..4) plus the refcounted product object +0xA4: slot 50 FUN_01385e10 tears the product down (state 1 calls FUN_0097a1c0(1,1) and FUN_01385d10, state 3 calls FUN_009bd1d0, then releases +0xA4 and writes +0xA0 = 4), and slot 18 FUN_0138bea0 drives +0xA8 (0..4) and +0xA0 against the base state dword +8 (values 2 and 3 mean active). | FUN_01385e10 (part_00155.c:4385-4413); FUN_0138BEA0 (part_00155.c:8841-8895); ctor FUN_01385980 zeroes +0xA0 and +0xA8 and sets +0xAC and +0xB0 to -1 (part_00155.c:4182-4265) | VERIFIED-DECOMP |
| UI_HUD-094 | MarketplaceMenuComponent slot 30 FUN_0138c170 is the init that completes and registers the four ctor-installed records: it writes self and callback into +0x1C8/+0x1CC (FUN_0138bc20), +0x1EC/+0x1F0 (&LAB_0135a4b0), +0x1D4/+0x1D8 (FUN_0138bff0) and +0x1E0/+0x1E4 (FUN_01385dc0), calls FUN_00796370 on each record, and pushes seven Flash variables through own vtable slot 19 (vtable+0x4C): ConnectOnline, ShowStoreCatalog, ShowProduct, ProductSelected, watchTrailer, cancelTrailer, ConnectForCommercePC. This generalises the HUDModuleComponent slot-30 recipe of UI_HUD-080 to the menu-page family. | FUN_0138C170 (part_00155.c:8970-9046); FUN_01385980 installs the interfaces &PTR_LAB_026B5B78/84/90/9C at +0x1C4/+0x1D0/+0x1DC/+0x1E8 with self and callback left 0 (part_00155.c:4182-4265); FUN_00796370 signature from UI_HUD-044 | VERIFIED-DECOMP |
| UI_HUD-093 | MarketplaceMenuComponent (0x026B6498) is 56 slots (UTF-16 "setItemImage" begins at 0x026B6578); ctor FUN_01385980 calls the 56-slot online-menu base FUN_0125eb00, installs the table, sets +0x1B0 = &DAT_04dd5f8c, allocates two intrusive list sentinels of 0x20 bytes at +0x1F8 and +0x208, replaces the page-name object with the refcounted literal "DLC_STORE", and zeroes +0xA0, +0xA8, byte +0x1AC, u16 +0xB4, u16 +0x218 while setting +0xAC and +0xB0 to 0xFFFFFFFF. | FUN_01385980 (part_00155.c:4182-4265); raw dwords read from the exe at 0x026B6498 show 56 code pointers then 0x00650073 0x00490074 (setItemImage); FUN_0125eb00 (part_00141.c:17547-17597) | VERIFIED-DECOMP |
| UI_HUD-092 | The cycle for a menu-page delegate record is exposed directly in LeaderboardMenuFireComponent: the ctor installs only the interface, slot 30 FUN_018ea270 runs the base tick FUN_007f7760 and then FUN_00796370(this+0x12C), and slot 17 FUN_018ea2a0 runs the base FUN_007ffa60 and then FUN_0078c570(this+0x12C) to withdraw it. | FUN_018ea270 (part_00214.c:16493-16504); FUN_018ea2a0 (part_00214.c:16509-16521); ctor FUN_019110d0 writes +0x12C/+0x130/+0x134 (part_00216.c:14890-14948); FUN_00796370 from UI_HUD-044 | VERIFIED-DECOMP |
| UI_HUD-091 | LeaderboardMenuFireComponent (0x02704518) is 56 slots (UTF-16 "txtResetIn..." begins at 0x027045F8) and overrides 17 of the 56 slots of the online-menu base 0x026A6040 ([0] [2] [3] [5] [7] [17] [18] [21] [24] [29] [30] [38] [50] [51] [52] [53] [54]); its ctor FUN_019110d0 calls FUN_0125eb00, installs the table, adds a fourth record {&PTR_LAB_02703930 at +0x12C, self at +0x130, &LAB_018EA3C0 at +0x134}, sets +0x180 = &PTR_FUN_02703244 and zeroes +0xA0, +0xA4, +0xA8, +0xAC and byte +0xB0, which is exactly the field set the clone FUN_018f44b0 copies. | FUN_019110d0 (part_00216.c:14890-14948); FUN_018f44b0 (part_00215.c:3812-3826); raw dwords at 0x02704518 = 56 code pointers then 0x00780074 0x00520074 (txtResetIn); vt.py 0x026A6040 | VERIFIED-DECOMP |
| UI_HUD-090 | The intermediate online-menu base 0x026A6040 (unnamed in the registry, ctor FUN_0125eb00) is 56 slots -- the descriptor-getter boundary says 56 and the boundary candidate +0xE0 points at 0x026A6120 whose slot-0 dtor FUN_0124e5e0 installs it. It derives from MenuPageManagerComponent, sets +0x48 to the refcounted literal "UNKNOWN_ONLINE_MENU", adds three records at +0x50, +0x5C and +0x68, and overrides slot 15 with FUN_0125ebf0, which appends this+0x50, this+0x5C and this+0x68 to the caller's vector. | FUN_0125eb00 (part_00141.c:17547-17597); FUN_0125ebf0 (part_00141.c:17602-17657); vt.py 0x026A6040 (56 slots, both signals); vt.py 0x026A6120 head FUN_0124e5e0 (part_00141.c:4720-4733) | VERIFIED-DECOMP |
| UI_HUD-089 | MenuPageManagerComponent (0x026DB570, classid 0D61DFE1) is the 50-slot menu-page base: its ctor FUN_01617410 calls FUN_007fc660, installs the table, zeroes +0x4C, sets the record {&PTR_LAB_026DA7D4 at +0x34, self at +0x38, FUN_015ca780 at +0x3C}, sets +0x48 to the refcounted literal "UNKNOWN_MENU_PAGE" and calls FUN_00a062a0(0). Its walk stops at a zero dword after 50 slots. | FUN_01617410 (part_00184.c:14077-14111); vt.py 0x026DB570 (class=MenuPageManagerComponent, classid=0D61DFE1, 50 slots, ends at a zero dword) | VERIFIED-DECOMP |
| UI_HUD-118 | The menu request is **dispatched, not left in DAT_02ac1fbc**: the emitter calls FUN_00fa2180, writes +8/+0x10, then calls FUN_00649fe0(request in ECX, token in arg1); the 12-byte thunk is `mov eax,[ebp+8]; push eax; push ecx; mov ecx,[0x2abeac4]; call 0x4545a0; ret 4`, so every request is handed to the global dispatcher `DAT_02ABEAC4`. | capstone disasm of 0x00FA5B40 (call 0xfa2180; mov [esi+8],0x34771a5a; call 0x6e5470; push eax; mov ecx,esi; call 0x649fe0) and of 0x00649FE0 via data/ui-hud.dis.py 2026-10-27; FUN_00649fe0 (part_00026.c:14644-14651) | VERIFIED-DECOMP |
| UI_HUD-119 | The dispatcher singleton is a 0x48-byte object built by FUN_00450ea0 = {vector A at +0 (data/flags/u16 count at +6) + CRITICAL_SECTION at +8; CRITICAL_SECTION at +0x24; vector B at +0x40}. Enqueue FUN_004545a0/FUN_00454460 append a 0xC-byte record from the pool at DAT_02ABEAC0 to vector A under CS+8; the record is {+0 = &0x01E418D4 (3 slots: dtor FUN_0042ee30 releases +8, run FUN_00455f30 = call FUN_00454710(rec+4, rec+8 masked), pool-return FUN_00444430 -> FUN_00443e960 on [0x2abeac0]), +4 = sender token, +8 = refcounted request}. FUN_00649fe0 has 799 callers, so this is the engine-wide typed-event post, not a menu-only path. | disasm of 0x00450EA0 (alloc 0x48; FUN_00a062a0 at +0; FUN_00ac70e0 at +8 and +0x24; FUN_00a062a0 at +0x40; store DAT_02abeac4) and of 0x004545A0 (lea ebx,[esi+8]; call 0xd587f0; call 0x4526a0; call 0x434df0; append [esi+6]+1); FUN_004526a0 (part_00003.c:23845-23937); FUN_00434df0 (1681-1717); FUN_00455f30 / FUN_0042ee30 / FUN_00444430 disasm; gamedb callers FUN_00649fe0 = 799 | VERIFIED-DECOMP |
| UI_HUD-120 | Static negative, whole image: the dword 0x02ABEAC4 occurs in .text at exactly 19 sites, and no site iterates vector A (+0, count u16 +6) -- they are the initialiser (0x00450EE8/0x00450EFE), one naked thunk 0x0045C130 -> FUN_00455ac0, seven post thunks 0x00649F80..0x0064A06D, three synchronous-dispatch helpers 0x0064D860/0x0064D890/0x0064D8C0 (0x0064D860 and 0x0064D8C0 enter FUN_00423c10 -> FUN_00796470(event,1) under the critical section at 0x02AC1FA0, 0x0064D890 enters FUN_00454640, the same multicast loop as FUN_00796470 over a subscriber container), and six re-enqueues in the 0x00664xxx/0x0066B3FB module. The one loop that does walk the object is the pump FUN_00455AC0, and it walks the *other* queue: it locks [obj+8], iterates [obj+0x40] with u16 count [obj+0x46] at 0x30-byte stride, then dispatches each copied element with FUN_00796470(obj,0,param) when byte [elem+0x28]==0 else FUN_00454710(obj,param). | data/ui-hud.refs.py 0x02abeac4 0x02abeac0 (2026-10-27) enumerating every 4-byte occurrence per PE section; disasm 0x0045C130 (mov ecx,[0x2abeac4]; jmp 0x455ac0), 0x00455AC0-0x00455D78 (lock [edi+8]; movzx [edi+0x46]; add esi,[edi+0x40]; call 0x796470), 0x00649F80-0x00649FE0, 0x0064D860-0x0064D8F1 | VERIFIED-DECOMP |
| UI_HUD-121 | PresentDaySecretFilesMenuEvent (0x026CEC34, 10 slots, record 0x02992298 parent PresentDayMenuBaseEvent, size 0x1C) **is** an open-a-menu request: ctor FUN_014f2170 = FUN_00ff7100 + table + host id **+8 = 0xddf53df3** + page id **+0x10 = 0xd7837479**, adding no field (size = the request's 0x1C). This assigns the previously unnamed host id 0xddf53df3 of UI_HUD-110 to the present-day menu host; 0xd7837479 is a page id with no class record. | FUN_014f2170 (part_00172.c:6259-6267); record 0x02992298 in data-params.records.tsv; raw dwords at 0x026CEC34 = ten code pointers then a new group at +0x28 | VERIFIED-DECOMP |
| UI_HUD-122 | QuestionnaireMenuComponent (0x026FCFA0) is **87 slots** -- raw code pointers +0x00..+0x158 then a literal 0x00000000 at +0x15C and a new table at 0x026FD100 (slot 0 = 0x01889280); record 0x02A19CA0 parent MenuPageManagerComponent (0D61DFE1), size 0x70, factory 0x018959A0. Ctor FUN_018959a0 = FUN_01617410 + own table + **+0x50 = &PTR_LAB_026FD294** and zeroes +0x54/+0x58/+0x5C/+0x60/+0x68/+0x6C; slot 29 FUN_01877eb0 writes +0x5C = 99 and +0x60 = 99 and pushes two Flash selectors through FUN_00801560(L"Call",0xc,...): "addSelecter"/RATE_DIFFICULTY/"Difficulty" (No Answer, Too Easy, Easy, Just Right, Hard, Too Hard) and "addSelecter"/RATE_FUN/"Appreciation" (No Answer, Very Boring, Boring, ..., Very Fun), then FUN_0160dd50. | raw dword dump 0x026FCFA0 x100 via data/ui-hud.dis.py dw; FUN_018959a0 (part_00211.c:6425-6438); FUN_01877eb0 (part_00209.c:16998-17063); FUN_01889070 (part_00210.c:9393-9405); FUN_018830b0 (part_00210.c:3329-3337); record 0x02A19CA0 | VERIFIED-DECOMP |
| UI_HUD-123 | The present-day data pair and the six event/seed lengths of wave 9: PresentDayMenuDataCustom 0x026C47D8 = 8 slots (then float 0xBF07AE14), size 0x14, ctor FUN_01461040 (base table 0x026C4778, +4 = 0, vector header at +8, byte +0x10 = 1); PresentDayMenuDataWithScript 0x026C47B8 = 8 slots (then Custom's dtor at +0x20), size 0x2C, ctor FUN_01460fd0 sets **+0x14 and +0x18 to the empty refcounted sentinel** and slot 2 FUN_014420b0 reads three typed fields (+0x14 id 0xfbb63e47, +0x18 id 0x41813744, +0x1C PTR_PTR_0296b66c) while dtor FUN_0145ddd0 releases only +0x18 and +0x14. Events: ResponseEvent 0x026CF5BC 10 slots size 0x14 (+8 = 0, +0xC = &DAT_04dd5f8c, +0x10 = 0x7fffffff), SystemEvent 0x026CEC90 10 slots size 0xC (+8 = 0), ReturnToMissionEndMenuEvent 0x026A8908 10 slots size 0x8 (no field), SetupVRMissionResultMenuEvent 0x026885C0 10 slots size 0x20 (+8..+0x18 = 0, byte +0x1C = 0), ShowBackMenuPageEventSeed 0x02688DE0 13 slots size 0x14 and PresentDayMenuBaseEventSeed 0x026CEA90 13 slots size 0x14 (both = FUN_00735500 + own table only). | ctors FUN_014ffaf0 (part_00173.c:5342-5351), FUN_014f2220 (part_00172.c:6309-6316), FUN_01288a10 (part_00143.c:6735-6741), FUN_00fd3180 (part_00113.c:7739-7751), FUN_00fd5260 (part_00113.c:10106-10112), FUN_014f1c80 (part_00172.c:5882-5888), FUN_01461040 (part_00165.c:23940-23949), FUN_01460fd0 (23910-23922), FUN_014420b0 (part_00164.c:15649-15668), FUN_0145ddd0 (part_00165.c:20878-20908); raw dwords at 0x026C47B8/0x026C47D8; records 0x0296E408 0x0296E3A8 0x02991E18 0x02992358 0x02909FF0 0x0289C988 0x0289DF48 0x02991D58 | VERIFIED-DECOMP |
| | | | |

## Data layouts (evidence only)
| type | offset | field | size | write site | read site | grade |
|---|---|--:|---|---|---|---|
| EnterShopMenuEvent | +8, +0xC, +0x10 | three u32 stamped twice by the ctor (0xDEC0EC29 / 0xFFFFFFFF / 0, then 0xE4348BF9 / unchanged / 0xF0FAFD4C) | 4 each | FUN_00ff8c60 (part_00115.c:13962-13978) | FUN_00fe48b0 (part_00114.c:11752-11777) | VERIFIED-DECOMP |
| EnterShopMenuEvent | +0x14 | vector of 4-byte elements, u16 count at +0x1A, ownership flags in the dword at +0x18 | ptr 4 | FUN_00ff4c70 (part_00115.c:10971-10986) clones it; FUN_00ff4ce0 (10991-11008) frees it | FUN_00fe48b0 rebuilds it | VERIFIED-DECOMP |
| EnterShopMenuEvent | +0x1C | second container read by FUN_009fdb00(ptr, PTR_PTR_02896f88) | 4 | FUN_00fe87f0 (part_00114.c:15880-15888) | FUN_00ff70b0 copies it with FUN_00a2b6c0 | VERIFIED-DECOMP |
| ExitMinigameMenuEvent | +8, +0xC, +0xD | u32 and two u8 | 4+1+1 | FUN_00fd4790 (part_00113.c:9320-9328) | FUN_00fd55c0 (part_00114.c:221-237); FUN_00fd47e0 (part_00113.c:9349-9361) | VERIFIED-DECOMP |
| FleetRefresh/FleetRoute*MenuEvent | +8 | single u32 | 4 | FUN_00fd6ba0 (1815-1822), FUN_00fd69f0 (1698-1705) set 0 | FUN_014f1ab0 (part_00172.c:5750-5762) | VERIFIED-DECOMP |
| HudBowlsUpdatePlayerEvent | +8, +0xC, +0x10, +0x14 | four opaque u32 (payload of the bowls update) | 4 each | FUN_00fd4c30 (part_00113.c:9656-9666) | FUN_019a9680 (part_00223.c:3967-3985) | VERIFIED-DECOMP |
| EventSeed (base 0x01E6872C) | +4, +0xC | refcounted pointers released by FUN_0073e520 | 4 each | FUN_00735500 (part_00037.c:15469-15480) sets 0 | FUN_00743070 (part_00038.c:10660-10672) copies them | VERIFIED-DECOMP |
| EventSeed (base 0x01E6872C) | +8, +0x10 | u32 + u8 (default 1) | 4+1 | FUN_00735500 | FUN_00738600 (part_00038.c:1357-1372) | VERIFIED-DECOMP |
| GameConventionBootMenuComponent (FireItemComponent base) | +0x24 | container read from named block 0x8e8c833f | 4 | FUN_007fc660 (part_00046.c:11538-11556) inits to DAT_04dd5f8c | FUN_007f1b60 (part_00046.c:1486-1497) | VERIFIED-DECOMP |
| GenericPopupMenu | +0x44 | refcounted page-name string, default literal UNKNOWN_MENU | 4 | FUN_0112f2b0 (part_00130.c:1066-1098) | same function reads it back | VERIFIED-DECOMP |
| GenericPopupMenu | +0x4C, +0x50, +0x54 | interface vtable / self / callback record | 4 each | FUN_00ffbea0 (part_00115.c:16499-16512) | FUN_00ffbb50 (16318-16341) resets +0x4C | VERIFIED-DECOMP |
| HUDModuleComponent (base 0x026CF9C8) | +0x34 | HUD slot index, index range checked as below 0x40, default 0x40 = unassigned | 4 | FUN_01505d90 (part_00173.c:10910-10926); overridden by FUN_017061d0 (0x1E), FUN_011777e0 (0x2F), FUN_01985290 (0x37), FUN_01c5d270 (0x3A) | FUN_014f1740 (part_00172.c:5505-5517) passes it to FUN_013433c0 (part_00151.c:18978-19029) | VERIFIED-DECOMP |
| HUDModuleComponent | +0x38 | u8 branch flag selecting the slot-release path | 1 | FUN_01505d90 | FUN_014f1740 and FUN_014f16d0 (part_00172.c:5477-5500) | VERIFIED-DECOMP |
| HUDModuleComponent | +0x3C, +0x40 | refcounted pointer + ownership flags (bit 15 = not owned) | 4 each | FUN_00a062a0(0) inside FUN_01505d90 (target offset hidden by the decompiler) | FUN_01505de0 (part_00173.c:10931-10946) releases it | VERIFIED-DECOMP |
| HUDModuleComponent | +0x44, +0x48, +0x4C | base interface table / self / callback (callback FUN_014e6750) | 4 each | FUN_01505d90 sets +0x44 to PTR_LAB_026cf8c0; FUN_014f16d0 writes +0x48 and +0x4C | FUN_01505de0 swaps +0x44 to PTR_LAB_026cada4; FUN_01505e30 appends +0x44 to a caller container | VERIFIED-DECOMP |
| HUDModuleComponent | +0x50, +0x54 | u32 state id (init 2) + u8 flag set from a global feature bitmask | 4+1 | FUN_01505d90; FUN_014f16d0 | FUN_014e6750 (part_00171.c:13581-13591) compares message+8 with +0x50 and calls vtable slot 47 on change | VERIFIED-DECOMP |
| HUDModuleComponent | +0xC, +0x10, +0x12 | child widget vector: data ptr, flags/capacity, u16 count | 4/4/2 | FUN_014043f0 (part_00162.c:1938-1964) appends | FUN_008016c0 (part_00046.c:15679-15699) iterates and calls vtable+0x80 on each child | VERIFIED-DECOMP |
| HudControlsLegend | +0x58, +0x5C, +0x60 | per-class delegate record (interface PTR_LAB_026E6308 / this / callback FUN_017047f0) | 4 each | FUN_017061d0 (part_00193.c:21742-21762) | FUN_016b60d0 (part_00191.c:10891-10916) resets +0x58 | VERIFIED-DECOMP |
| HudControlsLegend | +0x64..+0x134 | 53 refcounted entry pointers | 53 x 4 | FUN_017061d0 zeroes them | FUN_016b60d0 releases them; FUN_016ab920 (part_00191.c:1112-1136) clears them and issues Flash clear | VERIFIED-DECOMP |
| HudControlsLegend | +0x138..+0x16C, +0x16D, +0x170 | 53 per-entry flag bytes, master flag byte, cached id | 53/1/4 | FUN_0169e680 (part_00190.c:2080-2094) memsets +0x138 and caches +0x170; callback sets +0x16D | FUN_0169e6e0 (part_00190.c:2112-2118) returns +0x16D; FUN_016ab8e0 (part_00191.c:1094-1107) compares +0x170 | VERIFIED-DECOMP |
| HudEquipmentCyclerFireComponent | +0x90..+0xAC | four refcounted (pointer, flags) pairs | 4 x 8 | four FUN_00a062a0(0) in FUN_011777e0 (part_00133.c:6120-6171), targets hidden in the decompile | FUN_0116e8e0 (part_00132.c:19266-19290) releases them | VERIFIED-DECOMP |
| HudEquipmentCyclerFireComponent | +0xB0..+0xC4, +0xD0..+0xF4, +0x100..+0x104 | player snapshot (two floats/u32 + 1.0f default), cached coordinate pairs, flag byte +0x100 | mixed | FUN_011777e0; FUN_0118b700 (part_00133.c:22000-22023) writes +0xB0..+0xB8 and +0xBD; FUN_01158280 (part_00131.c:10443-10494) writes the coordinate pairs | FUN_0118f570 (part_00133.c:24619-24674) compares +0xD0/+0xD4 with +0xD8/+0xDC | VERIFIED-DECOMP |
| HudItemDescriptionMenuEvent | +8, +0xC, +0xD | u32 + two u8, stream order +0xC, +0xD, +8 | 4+1+1 | FUN_00fd5610 (part_00114.c:242-250) | FUN_00fd55c0 (part_00114.c:221-237); copy-new FUN_00feb1e0 allocates 0x10 | VERIFIED-DECOMP |
| HudItemDescriptionMessageEvent | +8, +0x10 | two 8-byte object handles (u32 id 0xFFFFFFFF = null, u8 flag) | 8 each | FUN_00fd5730 (part_00114.c:328-336) via two FUN_006c7ee0 | FUN_00fc8de0 (part_00112.c:23384-23402); copy-new FUN_00feb030 allocates 0x18 | VERIFIED-DECOMP |
| HudItemDescriptionMessagePromptEvent | +8, +0x10, +0x18 | three 8-byte object handles | 8 each | FUN_00fd5880 (part_00114.c:418-427) via three FUN_006c7ee0 | FUN_00fc8e50 (part_00112.c:23407-23429); clone FUN_00fd5900 copies all three | VERIFIED-DECOMP |

## Function naming map
| address | old name | new name | evidence |
|---|---|---|---|
| FUN_00fe5d60 | FUN_00fe5d60 | MenuOperator_ResetSelection | UI_HUD-012 |
| FUN_00fe5db0 | FUN_00fe5db0 | MenuOperator_SelectCandidate | UI_HUD-012 |
| FUN_00fc6920 | FUN_00fc6920 | MenuOperator_OnSetSelectionIndex | UI_HUD-013 |
| FUN_01b89900 | FUN_01b89900 | BoardingDecisionMenuOperator_OnSetTarget | UI_HUD-020 |
| FUN_01695ac0 | FUN_01695ac0 | CreditsMenuFireComponent_OnCreditsEvent | UI_HUD-018 |
| FUN_013ddc20 | FUN_013ddc20 | ComputerMenuFireComponent_OnClassIdMessage | UI_HUD-019 |
| FUN_014e67d0 | FUN_014e67d0 | CraftingMenuFireComponent_OnVisibilityEvent | UI_HUD-025 |
| FUN_00fa2cc0 | FUN_00fa2cc0 | UIEventQueue_SpawnEnterShopMenuEvent | UI_HUD-028 |
| FUN_00ff8c60 | FUN_00ff8c60 | EnterShopMenuEvent_Ctor | UI_HUD-028 |
| FUN_00fe48b0 | FUN_00fe48b0 | EnterShopMenuEventBase_ReadStream | UI_HUD-029 |
| FUN_00ff4c70 | FUN_00ff4c70 | EnterShopMenuEventBase_Clone | UI_HUD-029 |
| FUN_00fd55c0 | FUN_00fd55c0 | ExitMinigameMenuEvent_ReadStream | UI_HUD-031 |
| FUN_014f1ab0 | FUN_014f1ab0 | FleetMenuEvent_ReadU32 | UI_HUD-032 |
| FUN_0043a2e0 | FUN_0043a2e0 | UIEvent_CopyBaseOnly | UI_HUD-033 |
| FUN_019a9680 | FUN_019a9680 | HudBowlsUpdatePlayerEvent_ReadStream | UI_HUD-034 |
| FUN_00feac40 | FUN_00feac40 | HudBowlsUpdatePlayerEvent_CopyNew | UI_HUD-034 |
| FUN_00735500 | FUN_00735500 | EventSeed_Ctor | UI_HUD-036 |
| FUN_0073e520 | FUN_0073e520 | EventSeed_Dtor | UI_HUD-036 |
| FUN_00738600 | FUN_00738600 | EventSeed_ReadStream | UI_HUD-027 |
| FUN_00743070 | FUN_00743070 | EventSeed_Clone | UI_HUD-027 |
| FUN_01a282c0 | FUN_01a282c0 | GameConventionBootMenuComponent_Ctor | UI_HUD-037 |
| FUN_00ffbea0 | FUN_00ffbea0 | GenericPopupMenu_Ctor | UI_HUD-039 |
| FUN_00ffbb50 | FUN_00ffbb50 | GenericPopupMenu_DtorBody | UI_HUD-039 |
| FUN_0112f2b0 | FUN_0112f2b0 | NamedMenuPageBase_Ctor | UI_HUD-039 |
| FUN_00ffbde0 | FUN_00ffbde0 | GenericPopupMenu_OnEntryMessage | UI_HUD-040 |
| FUN_00ffb890 | FUN_00ffb890 | PopupEntry_Apply | UI_HUD-040 |
| FUN_0043a360 | FUN_0043a360 | UIEventQueue_DestroyPending | UI_HUD-042 |
| FUN_014e52f0 | FUN_014e52f0 | UIEventQueue_DestroyEntry | UI_HUD-042 |
| FUN_0043bbe0 | FUN_0043bbe0 | UIFramePump_DispatchAndDestroy | UI_HUD-043 |
| FUN_00796470 | FUN_00796470 | UIEventMulticast_FireByTypeChain | UI_HUD-044 |
| FUN_00796370 | FUN_00796370 | UIEventListener_Register | UI_HUD-044 |
| FUN_007963d0 | FUN_007963d0 | UIEventListener_RegisterUnkeyed | UI_HUD-044 |
| FUN_017dbec0 | FUN_017dbec0 | UIDelegate_ForwardToCallback | UI_HUD-045 |
| FUN_01505d90 | FUN_01505d90 | HUDModuleComponent_Ctor | UI_HUD-046 |
| FUN_01505de0 | FUN_01505de0 | HUDModuleComponent_DtorBody | UI_HUD-046 |
| FUN_014f1650 | FUN_014f1650 | HUDModuleComponent_ReadSlotIndex | UI_HUD-046 |
| FUN_014f1690 | FUN_014f1690 | HUDModuleComponent_Clone | UI_HUD-046 |
| FUN_014f16d0 | FUN_014f16d0 | HUDModuleComponent_Init | UI_HUD-062 |
| FUN_014e6750 | FUN_014e6750 | HUDModuleComponent_OnStateIdChanged | UI_HUD-062 |
| FUN_013433c0 | FUN_013433c0 | HUDRegistry_ReleaseSlot | UI_HUD-047 |
| FUN_014043f0 | FUN_014043f0 | HUDModuleComponent_AddChild | UI_HUD-046 |
| FUN_008016c0 | FUN_008016c0 | HUDModuleComponent_RefreshButtonsFlash | UI_HUD-046 |
| FUN_017061d0 | FUN_017061d0 | HudControlsLegend_Ctor | UI_HUD-048 |
| FUN_016b60d0 | FUN_016b60d0 | HudControlsLegend_DtorBody | UI_HUD-048 |
| FUN_017047f0 | FUN_017047f0 | HudControlsLegend_OnLegendEvent | UI_HUD-049 |
| FUN_016ab920 | FUN_016ab920 | HudControlsLegend_ClearEntriesFlash | UI_HUD-049 |
| FUN_016ab8e0 | FUN_016ab8e0 | HudControlsLegend_OnTickCacheGuard | UI_HUD-051 |
| FUN_0169e680 | FUN_0169e680 | HudControlsLegend_Init | UI_HUD-051 |
| FUN_011777e0 | FUN_011777e0 | HudEquipmentCycler_Ctor | UI_HUD-052 |
| FUN_0116e8e0 | FUN_0116e8e0 | HudEquipmentCycler_DtorBody | UI_HUD-052 |
| FUN_0118f570 | FUN_0118f570 | HudEquipmentCycler_Update | UI_HUD-053 |
| FUN_0118b700 | FUN_0118b700 | HudEquipmentCycler_CapturePlayerState | UI_HUD-054 |
| FUN_01177930 | FUN_01177930 | HudEquipmentCycler_CycleNext | UI_HUD-054 |
| FUN_01177960 | FUN_01177960 | HudEquipmentCycler_CyclePrev | UI_HUD-054 |
| FUN_006c7ee0 | FUN_006c7ee0 | UIObjectHandle_InitNull | UI_HUD-061 |
| FUN_00fc8de0 | FUN_00fc8de0 | HudItemDescriptionMessageEvent_ReadHandles | UI_HUD-057 |
| FUN_00fd5900 | FUN_00fd5900 | HudItemDescriptionMessagePromptEvent_Clone | UI_HUD-058 |
| FUN_01c5d270 | FUN_01c5d270 | HudPresentBackgroundFireComponent_Ctor | UI_HUD-060 |
| FUN_01985290 | FUN_01985290 | HudMessagesWidgetFireComponent_Ctor | UI_HUD-059 |
| FUN_0190c8e0 | FUN_0190c8e0 | HudPresentCommunicatorTransition_Ctor | UI_HUD-074 |
| FUN_0190c960 | FUN_0190c960 | HudPresentCommunicatorTransition_DtorBody | UI_HUD-066 |
| FUN_018892d0 | FUN_018892d0 | UINameValueVector_Append | UI_HUD-074 |
| FUN_00fc1300 | FUN_00fc1300 | HudPresentFeedback_Ctor | UI_HUD-073 |
| FUN_00faa350 | FUN_00faa350 | HudPresentFeedback_TickDeadline | UI_HUD-073 |
| FUN_014dc1a0 | FUN_014dc1a0 | HudPresentMinigameSphere_Ctor | UI_HUD-071 |
| FUN_017ac320 | FUN_017ac320 | HudPresentMinigameSphere_RegisterRecords | UI_HUD-071 |
| FUN_014cc700 | FUN_014cc700 | HudPresentMinigameSphere_InitFlashVar | UI_HUD-080 |
| FUN_014d43a0 | FUN_014d43a0 | HudPresentMinigameSphere_TickCompletionLatch | UI_HUD-072 |
| FUN_017fa060 | FUN_017fa060 | HudReticule_Ctor | UI_HUD-075 |
| FUN_017f7f00 | FUN_017f7f00 | HudReticule_Update | UI_HUD-076 |
| FUN_017cdb80 | FUN_017cdb80 | HudReticule_ResetFlashHandles | Class note |
| FUN_01827810 | FUN_01827810 | HudStopFightComponent_Ctor | UI_HUD-069 |
| FUN_01847400 | FUN_01847400 | HudStopFightComponent_InitTotalGauge | UI_HUD-080 |
| FUN_01810170 | FUN_01810170 | HudStopFightComponent_ResetFlashFields | UI_HUD-070 |
| FUN_018101d0 | FUN_018101d0 | HudStopFightComponent_ResetAndFlag | UI_HUD-070 |
| FUN_0165d160 | FUN_0165d160 | HudSurveillanceCameraFireComponent_Ctor | UI_HUD-081 |
| FUN_0165a430 | FUN_0165a430 | HudSurveillanceCamera_UpdatePushStates | UI_HUD-078 |
| FUN_0162bb10 | FUN_0162bb10 | HudSurveillanceCamera_InitCacheCamera | UI_HUD-077 |
| FUN_0162bb60 | FUN_0162bb60 | HudSurveillanceCamera_ActivateCameraUI | UI_HUD-077 |
| FUN_0165d290 | FUN_0165d290 | HudSurveillanceCamera_DeactivateCameraUI | UI_HUD-077 |
| FUN_018ea400 | FUN_018ea400 | HUDWidget_CanShow_Player930 | UI_HUD-079 |
| FUN_014ad140 | FUN_014ad140 | HUDWidget_CanShow_Player8F8 | UI_HUD-079 |
| FUN_01afb940 | FUN_01afb940 | HUDWidget_Slot30_BaseInitPlusOwn25 | UI_HUD-080 |
| FUN_01a41290 | FUN_01a41290 | InventoryMenuFireComponent_Ctor | UI_HUD-085 |
| FUN_00fd5a00 | FUN_00fd5a00 | HudTitleActionEvent_Ctor | UI_HUD-086 |
| FUN_005f2af0 | FUN_005f2af0 | HudTitleActionEvent_ReadStream | UI_HUD-086 |
| FUN_00feb150 | FUN_00feb150 | HudTitleActionEvent_CopyNew | UI_HUD-086 |
| FUN_00fd5b10 | FUN_00fd5b10 | HudStopFightActionEvent_Ctor | UI_HUD-087 |
| FUN_00feb280 | FUN_00feb280 | HudStopFightActionEvent_CopyNew | UI_HUD-087 |
| FUN_00fd5cb0 | FUN_00fd5cb0 | HudStopFightUpdateEvent_Ctor | UI_HUD-088 |
| FUN_00fd5c20 | FUN_00fd5c20 | HudStopFightUpdateEvent_ReadStream | UI_HUD-088 |
| FUN_00fd5d20 | FUN_00fd5d20 | HudStopFightUpdateEvent_Clone | UI_HUD-088 |

## Class notes
> One `### Class <Name>` block per class, added as you finish it.

### Class ActivityPresentDayMenu
vtable 0x026BC1A0, 26 slots dumped; slots 24 and 25 (0x006C0025, 0x0058006C) are not code -> real vtable is 24 slots. Ctor FUN_013cdba0 (part_00159.c:6254-6267): FUN_007ce5f0 (base ctor, vtable 0x01e70528, sets this+0x4/0x8/0x10/0x14/0x18/0x1c incl. two string literals 'Target Entity' and 'Entity2'), writes &PTR_FUN_026bc1a0, +0x20=0, +0x24=0, +0x30=&DAT_04dd5f8c, u16 at +0x34 = 1 (+0x34=1,+0x35=0), +0x10=0. Real destructor body FUN_013c89b0 (part_00159.c:2414ff) also writes &PTR_FUN_026bc1a0 and frees the small-vector at +0x38 (in_ECX[0xe]) with ownership bits 0xe/0xf of +0x3c and u16 count at +0x3e, then releases the refcounted object at +0x30 (in_ECX[0xc]). Slot map: [0]=FUN_013cbd50 deleting-dtor -> FUN_013c89b0; [2]=FUN_01399d20 DESERIALIZE from a stream (reader: +0x14 cursor, +0x18 end; bounds-check FUN_009f0990) reads +0x20 u32, +0x24 u32, constructs +0x28 with PTR_PTR_02943708, reads named block 0x463b1c26 into +0x30, then u8 into +0x34; [3]=FUN_01399db0 CLONE via FUN_00a38120(PTR_PTR_02943714,param_1) then copies +0x20,+0x24, +0x28 (FUN_00a27530), +0x30 (FUN_00a2b760), u8 +0x34; [7]=FUN_0138ed20 calls vfunc+0x1c of *(this+0x28) then thunk_FUN_009f2eb0; [14]=FUN_013c8a50 tick/step; [15]=FUN_013abab0 state-machine step; [10]=FUN_0169eb60 ret 0 and [13]/[19]=FUN_017591a0 ret 1 are constant returns; [21]/[22]=FUN_00430140/FUN_00430180 read a small-vector element (PTR_DAT_027f3f90 default) from in_ECX[3]+10 / +0x12; [1]=FUN_009f0ab0 shared 'set owner' helper (writes param+0x30=this, registers 'ManagedObject' id 0xbb96607d, clears bit 0x8 of param+0x65). State field: +0x8 (ctor/base sets 0; FUN_013c8a50 sets 1 or 2; FUN_013abab0 sets 2).

### Class AssassinContractMenuOperator
vtable 0x026D98C8, 57 slots. Ctor FUN_015e1b70 (part_00182.c:12338-12355): FUN_005a4610 (base ctor), writes &PTR_FUN_026d98c8, FUN_0078c550 + FUN_00707480 x3 (member ctors), +0xAC (in_ECX[0x2b]) = &PTR_LAB_02721d74, +0xB0 = this (self back-pointer), +0xB4 = FUN_019437d0 (callback that writes *(this+0xb8) = *(param+8)), FUN_00796370(this+0xac) registers that callback struct, +0xB8 = 0x7fffffff (INT_MAX priority). Deleting dtor FUN_015d82e0 (part_00182.c:2872-2888) writes the same vtable, runs four member dtors (FUN_00704bd0 x3, FUN_00799530) then FUN_0059fd90 and frees. A SIBLING class shares the family: FUN_015d8340 (part_00182.c:2893-2916) releases in_ECX[0x14] and installs vtable 0x026D9914; ctor FUN_015e1bd0 installs 0x026D9914. Serialization: slot 2 FUN_015c47e0 (part_00180.c:20107-20118) constructs four containers at +0x30, +0x40, +0x64 and +0x88 (FUN_009fbad0 with PTR_PTR_029aa940/944/948/94c); slot 3 FUN_015cb7f0 (part_00181.c:4171-4184) clones those same four with FUN_00a27530. Slot 21 FUN_015cb870 reads named block 0x5fdacba0 into +0x50; slot 31 FUN_015cba30 reads +0x50, +0x54, +0x58 as u32, named block 0xe9bc901c into +0x5c and +0x60 as u32. Slot 16 FUN_015eeec0 SELECTS a candidate container from the priority at +0xB8: INT_MAX -> {1,0,0,0}; -1 or any other non-zero -> none + container +0x88; 0 -> none + container +0x64. Slot 15 FUN_015eee40 resets +0xB8 to INT_MAX and fills a 4-dword result. Slot 7 FUN_01943790 calls vfunc+0x1c on each of +0x30,+0x40,+0x64,+0x88 then FUN_005955d0. Trivial slots: [1]=FUN_009f0ab0 shared set-owner helper, [4],[8],[9],[11],[20],[23],[30],[33],[41],[44],[50],[51]=FUN_01243a70 empty, [6],[12],[14],[25],[35],[46],[52]=FUN_006c7780 return 0, [10]=FUN_0169eb60 ret 0, [13]=FUN_017591a0 ret 1, [28],[38]=FUN_01426100 empty. [5],[24],[26],[27],[34],[36],[37],[45],[47],[53],[54] are not function starts in the corpus.

### Class AvelineTitleMenuSavegame
vtable 0x0269B220, 64 slots dumped of which 56 (0..55) are code; 56..63 are the tail of a UTF-16 literal ('dl','cS','av','eG','am','eA','cc','ep' -> slots 51's string table), so the real vtable is 56 slots. Ctor FUN_011587a0 (part_00131.c:10726-10732) = FUN_018da8f0 (base ctor) + write &PTR_FUN_0269b220; deleting dtor FUN_011587c0 (part_00131.c:10737-10748) writes the vtable and calls FUN_018b5f70. Slot map (non-trivial): [29]=FUN_018e2080 populates the save-slot list for the Flash menu - iterates a global vector at DAT_04e38128+0x1184 (count u16 at +0x118a), and for each slot object reads +0x10 (slot id), +0x28 (char* slot name) and flags +0x40/+0x41/+0x42, then pushes L" setSaveGameSlot\ via FUN_0072d710(method, slotId, arg); finishes with FUN_00fb2530(L\setStartIndex\, bestRankFrom+0x34) and FUN_0160dd50(); it also calls FUN_0059e9c0(L\activateSaveMode\,...) and vfunc+0xc8/+0xd4 on itself. [30]=FUN_018e4010 (related list builder). [51]=FUN_0114c7d0 fills a 6-entry table of ActionScript event names: L\dlcSlotActivated\, L\dlcSlotSelected\, L\dlcSaveGameDeleted\, L\dlcEmptySlotSelected\, L\dlcSaveGameCancel\, L\dlcSaveGameAccept\. [52]=FUN_018001e0 (4-line getter), [53]=FUN_0117ccb0 (136-line handler), [17]=FUN_018a66d0, [18]=FUN_018daab0, [24]=FUN_018a6720. Constant stubs: [10]/[48]=FUN_0169eb60 ret 0, [13]/[40]/[42]/[46]/[49]=FUN_017591a0 ret 1, [16]/[36]/[37]/[41]/[43]=FUN_01426100 empty, [6]/[12]=FUN_006c7780 ret 0, [1]=FUN_009f0ab0 shared set-owner. [5],[7],[39],[47],[50],[54],[55] are not function starts in the corpus. Feature anchor: the literal L\menuDlcAvelineTitleSavegame\ is used by FUN_01188820 (the menu-open path for this screen), not by any slot of this vtable.

### Class AFSLinkActionCheatsMenu
vtable 0x0269EA58, 18 dwords walked, real length 13 (slots 13..17 are the UTF-16LE bytes of menuCheats). Ctor FUN_011ad700 (part_00134.c:10570-10576) = FUN_019e2550 (base ctor of vtable 0x02710918) + vtable store; the class adds no fields. Deleting dtor FUN_011ad720 (part_00134.c:10581-10592) stores the vtable, calls FUN_019d5460 and frees when bit 0 is set. Slot map: [0]=dtor FUN_011ad720; [1]/[4]/[10]/[11]=FUN_01243a70 empty; [2]=FUN_011a2f80 -> FUN_019c5ea0 rebuilds the +0x4 container with FUN_006c7ed0/FUN_009fbbe0 and PTR_PTR_02a5b778; [3]=FUN_011ad750 clone -> FUN_00a38120(PTR_DAT_028e0094, ctx) then FUN_019cfc10(new, src); [5]=0x011a2f90 not a function start; [6]=FUN_006c7780 ret 0; [7]=0x006dda60 not in corpus; [8]=FUN_011b4380 -> FUN_019c5ef0(param) writes +0xC and calls FUN_015f7520(+0x10), then resolves a singleton through FUN_00fc81c0 (returns PTR_DAT_028968e0) and FUN_019e6ec0, and if it resolves calls FUN_0166eeb0+FUN_007f7920(obj,1); [9]=FUN_011a2fa0 -> FUN_019c5ed0 then FUN_0169df60 gate, FUN_016aa4d0(1) decides between FUN_00fa5de0 and FUN_00faceb0; [12]=FUN_019f5950 shared helper that picks src+0x40 or src+0x54 via FUN_019def60/FUN_0132abb0 and copies with FUN_00605c70.

### Class DecisionMenuOperator
vtable 0x02689600, 19 slots (vt.py full walk; the table is file-backed). Ctor FUN_00fe0b00 (part_00114.c:8835-8858): FUN_005a4610 base ctor, vtable store, seven FUN_00707480 container ctors (the +0x30 step-0x24 family), then the operator record: +0x12C = PTR_LAB_02721d74, +0x130 = this, +0x134 = FUN_00fc6920, FUN_0078c550, FUN_00796370(this+0x12C) registers, +0x148 = 0x7fffffff. Dtor FUN_00fcb640 (part_00113.c:1209-1226): vtable store, FUN_00799530, +0x12C = PTR_LAB_027217b4, seven FUN_00704bd0 member dtors, FUN_0059fd90. Slot map: [0]=FUN_00fd7830 deleting dtor; [1]=FUN_009f0ab0 shared set-owner; [2]=FUN_00fc67c0 DESERIALIZE (calls FUN_00598c10 then builds the 7 containers at +0x30 +0x54 +0x78 +0x9C +0xC0 +0xE4 +0x108 with FUN_009fbad0 and PTR_PTR_02892328..340); [3]=FUN_00fcb580 CLONE (FUN_00a38120(PTR_PTR_02892344,ctx), FUN_005a4690, then 7x FUN_00a27530); [5]=0x00fc6860 not a function start; [6]/[12]/[14]=FUN_006c7780 ret 0; [7]=FUN_00fc6870 reset: vfunc+0x1c on each of the 7 containers, FUN_005955d0, then vfunc+0x1c on +0x138; [10]/[15]-second-is-distinct: [10]=FUN_0169eb60 ret 0; [13]=FUN_017591a0 ret 1; [15]=FUN_00fe5d60 RESET-SELECTION (FUN_00fc4500(param3+0x50,0), FUN_006e5470/FUN_00777350, +0x148 = INT_MAX, out = 1,0,0,0); [16]=FUN_00fe5db0 SELECT (switch on +0x148: 0->+0x54, 1->+0x78, 2->+0x9C, 3->+0xC0, 4->+0xE4, else->+0x108, INT_MAX->none; out = 0,candidate,0,0); [17]=FUN_00fc6900 FUN_006e5470/FUN_00777360; [18]=FUN_00a02b10 ret 1; [22..25]=FUN_00411ba0/FUN_004168d0/FUN_00411c00/FUN_00416910 small-vector accessors. Fields: +0x30..+0x11F container block, +0x12C registration record, +0x138 extra container touched by slot 7, +0x148 selector (u32, INT_MAX = no candidate).

### Class BoardingDecisionMenuOperator
vtable 0x02721B90 (registry address is in the zero-filled .data tail; vt.py slots=0, so slots 0..4 come from the IDB export analysis/vtables_sp.txt and each was decompiled). Ctor FUN_01b8e950 (part_00242.c:14090-14114): FUN_005a4610 base ctor, vtable store, four FUN_00707480 container ctors (+0x30 +0x54 +0x78 +0x9C), +0xC0 = &DAT_04dd5f8c (default empty container), +0xC4 = &PTR_LAB_02721d74, +0xC8 = this, +0xCC = FUN_01b89900, FUN_0078c550, FUN_00796370(this+0xC4) registers the operator record, +0xE0 = 0. Dtor FUN_01b7cbf0 (part_00241.c:9764-9797): vtable store, releases the refcounted +0xE0 through FUN_0080ac30 and its vtable+0x14, FUN_00799530, +0xC4 = &PTR_LAB_027217b4, four FUN_00704bd0 member dtors, FUN_0059fd90. Slot map: [0]=FUN_01b828a0 deleting dtor; [1]=FUN_009f0ab0 shared set-owner; [2]=FUN_01b71d30 DESERIALIZE (FUN_00598c10, four containers via FUN_009fbad0 with PTR_PTR_02a8916c/70/74/78, then a bounds-checked named block 0x0984415e of 9 bytes into +0xC0 via FUN_009f55c0 with PTR_PTR_02a8917c); [3]=FUN_01b71dc0 CLONE (FUN_00a38120(PTR_PTR_02a89220), FUN_005a4690, four FUN_00a27530 + FUN_00a2b760 for +0xC0); [4]=FUN_01243a70 empty. Callback FUN_01b89900 (part_00242.c:9461-9484) is the selection sink: when *(short*)(param+0x12) == 0 it takes FUN_012b3390(), otherwise it reads the candidate object at *(int*)(*(int*)(param+0xC)+0xC), returns early if that equals in_ECX+0xE0 and substitutes the default &DAT_01e3e570 when it is null, then assigns it with FUN_00407a00 - so +0xE0 holds the currently selected decision target as a refcounted pointer. Length evidence: the IDB export lists exactly 5 code slots and the next table starts at +0x18.

### Class ComputerMenuFireComponent
vtable 0x026BFDC0 (zero-filled .data tail; slots 0..4 from the IDB export, all decompiled). Ctor FUN_01407cc0 (part_00162.c:4685-4715): base ctor FUN_01617410 = MenuPageManagerComponent (it installs PTR_FUN_026db570 and creates +0x34 sub-interface PTR_LAB_026da7d4, +0x38 self, +0x3C FUN_015ca780, +0x48 refcounted page-name object defaulting to the literal UNKNOWN_MENU_PAGE via FUN_00407a00, +0x4C 0). The derived ctor then stores vtable 0x026BFDC0, +0x50 = &PTR_LAB_026c0048, u8 +0x5C = 0, +0x54 = this, +0x58 = FUN_013ddc20, and REPLACES the page name at +0x48 with the refcounted literal PRESENT_DAY_MESSAGES. Deleting dtor FUN_013f7b90 (part_00161.c:7976-7988) stores the vtable, +0x50 = &PTR_LAB_026bf804 and calls FUN_01613860. Slot map: [0]=FUN_013f7b90; [1]=FUN_009f0ab0 set-owner; [2]=FUN_013ddc00 -> FUN_01a1d660 -> FUN_007f1b60 (shared clone thunk); [3]=FUN_013eda80 clone thunk (FUN_00a38120(PTR_DAT_0295d878) + FUN_015d6e40); [4]=FUN_01243a70 empty. The registered callback FUN_013ddc20 (part_00160.c:101-110) is the type-tag test: if *(int*)(param+0x10) == 0x4f807219 (this class own registry id) it sets u8 +0x5C = 1, otherwise it ignores the message.

### Class CraftingMenuFireComponent
vtable 0x026CF3B8 (zero-filled .data tail; slots 0..6 from the IDB export analysis/vtables_sp.txt, all decompiled). Ctor FUN_015061c0 (part_00173.c:11156-11191): FUN_0127b740 base ctor (NOT MenuPageManagerComponent), vtable store, +0xD8 = &PTR_LAB_026cf8cc, +0xDC = 0, +0xE0 = 0, +0xF0 = &DAT_04dd5f8c, page-name object at +0x48 replaced with the refcounted literal CRAFTING, then +0x38 slot record: +0xE0 = this, +0xE4 = FUN_014e67d0, u8 +0xE8 = 0, +0xEC = 0, u8 +0xF4 = 0. Slot map: [0]=FUN_014f8a30 deleting dtor; [1]=FUN_009f0ab0 set-owner; [2]=FUN_01a1d860 clone thunk; [3]=FUN_014f1990; [4]=FUN_01243a70 empty; [5]=FUN_014e67a0; [6]=FUN_006c7780 ret 0. Callback FUN_014e67d0 (part_00171.c:13638-13649): reads the event id at param+8 and only for id 0 or 1 writes u8 +0xE8 = (id == 1) - a single boolean crafting-menu flag driven by an event id.

### Class CreditsMenuAICondition
vtable 0x01E57EC0 (file-backed .rdata; vt.py walks 26 dwords but slot 5 = 0x00608D20 is not a function start and the IDB export reports the next table at +0x14, so the real length is 5). Ctor FUN_00609ea0 (part_00023.c:11574-11581): FUN_005d09e0 base AICondition ctor, vtable store, u8 +0x2C = 1. Slot map: [0]=FUN_00609ec0 deleting dtor (vtable store, FUN_005d0a40, optional free); [1]=FUN_009f0ab0 set-owner; [2]=FUN_0146b520 DESERIALIZE (FUN_01a75160(param) then a bounds check against the stream cursor +0x14 and end +0x18 and one byte from the stream copied into +0x2C); [3]=FUN_00609ef0 CLONE (FUN_00a38120(PTR_PTR_0277b970), FUN_005d0a20, copies u8 +0x2C); [4]=FUN_01243a70 empty. So the whole class is a single boolean/byte AI condition at +0x2C, default 1.

### Class CreditsMenuFireComponent
vtable 0x026E0A78 (zero-filled .data tail; 39 slots in the IDB export, first 5 decompiled). Ctor FUN_01696680 (part_00189.c:16514-16536): base FUN_01617410 (MenuPageManagerComponent, PTR_FUN_026db570), vtable store, +0x50 = &PTR_LAB_026e0ec0 (+0x14), +0x60 = &DAT_04dd5f8c (+0x18, empty container), u8 +0x64 = 0 (+0x19), +0x68 +0x6C +0x70 +0x74 +0x78 = 0 (+0x1a..0x1e), u8 +0x80 = 0, +0x84 = 0, u16 +0x88 = 0, then +0x54 = this, +0x58 = FUN_01695ac0 (registered event callback). Slot map: [0]=FUN_01672ec0 deleting dtor; [1]=FUN_009f0ab0 set-owner; [2]=FUN_013ddc00 -> FUN_01a1d660 shared clone thunk; [3]=FUN_0166e860 clone thunk (FUN_00a38120(PTR_DAT_029c48c4)+FUN_015d6e40); [4]=FUN_01243a70 empty; [6]=FUN_006c7780 ret 0; [10]=FUN_0169eb60 ret 0; [13]=FUN_017591a0 ret 1; [16]/[36]/[37]=FUN_01426100 empty. Callback FUN_01695ac0 (part_00189.c:16027-16103) is the credits state machine: gated on u8 +0x64, switch on *(param+8): id 0 -> if *(this+0x8) == 8 call vtable slot 25; id 1 -> FLASH CALL FUN_015669e0(L fadeCredits, *(float*)(param+0xC)) after caching the +0x84/+0x88 range into +0x68..+0x7C, sets u8 +0x89, and for t <= 0 also FUN_005ab7e0(L setVisibility, 0); id 2 -> clears +0x89 and calls FUN_005ab7e0(L setVisibility, 1); id 3 -> call vtable slot 28.

### Class DebugMenuClip
vtable 0x02725E58 (zero-filled .data tail; slots 0..4 from the IDB export, all decompiled). Ctor FUN_01beefb0 (part_00247.c:2934-2957): FUN_007497d0 base ctor, vtable store, +0x70..+0x80 zeroed, FUN_00a062a0(0), then byte at +0x18 = 0x80 and dword +0x18 |= 0x100, floats 0x42480000 (=50.0) at +0x70 and +0x74, +0x78 = 0, +0x7C = 0, +0x8C and +0x90 = DAT_02743058 / DAT_0274305c, +0x80 = 1. Slot map: [0]=FUN_01bef020 deleting dtor -> FUN_01beb840; [1]=FUN_009f0ab0 set-owner; [2]=FUN_01bd3550 DESERIALIZE (rebuilds a vector at +0x84 with u16 count at +0x8A elements of 8 bytes typed PTR_PTR_02a9daf8, then two containers at +0x8C/+0x90, then reads 0x14 bytes: four dwords into +0x70 +0x74 +0x78 +0x7C and one into +0x80); [3]=FUN_01bef050 CLONE (FUN_00a38120(PTR_PTR_02a9db10)+FUN_00736d90, resizes and copies the +0x84 vector with FUN_01be5aa0/FUN_01069ff0/FUN_01bd3c40 and FUN_00a275c0, clones +0x8C/+0x90 with FUN_00a275a0, then copies +0x70..+0x80); [4]=FUN_01243a70 empty. Field summary: time-like float pair +0x70/+0x74 default 50.0, +0x78, +0x7C, count +0x80, keyframe vector +0x84 (count u16 +0x8A, stride 8), two auxiliary containers +0x8C/+0x90.

### Class DebugMenuDLCAddon
vtable 0x026FD228 (zero-filled .data tail; slots 0..4 from the IDB export, all decompiled). Ctor FUN_0188f640 (part_00211.c:915-924): FUN_004f4370 base ctor, vtable store, +0xC = 0, +0x10 = 0, +0x14 = 0 - nothing else, so the class is exactly three refcounted pointers. Slot map: [0]=FUN_0188f670 deleting dtor; [1]=FUN_009f0ab0 set-owner; [2]=FUN_01877b30 DESERIALIZE (FUN_004f0760(param) then three FUN_009f88a0 loads at +0xC/+0x10/+0x14 typed PTR_PTR_02a16760/64/68); [3]=FUN_018990f0 CLONE (FUN_00a38120(PTR_PTR_02a1676c)+FUN_004ee2d0 then three refcounted copies via FUN_00407a00 with default and DAT_01e3e570); [4]=FUN_01243a70 empty.

### Class E3MenuFireComponent
vtable 0x026F74B0 (zero-filled .data tail; slots 0..4 from the IDB export, all decompiled). Ctor FUN_017ecdf0 (part_00204.c:6294-6308): FUN_007fc660 base ctor, vtable store, FUN_0078c550, +0x44 = &PTR_LAB_026f75d4, +0x50 = 0, +0x54 = 0, GLOBAL DAT_04e1b940 = this (the class is a process-wide singleton, the ctor overwrites the previous pointer), +0x48 = this, +0x4C = FUN_017e3280, FUN_00796370(this+0x44) registers the record. Slot map: [0]=FUN_017e30e0 deleting dtor; [1]=FUN_009f0ab0 set-owner; [2]=FUN_01a1d660 shared clone thunk -> FUN_007f1b60; [3]=FUN_017d75c0 clone thunk (FUN_00a38120(PTR_DAT_02a014dc)+FUN_007f7710); [4]=FUN_01243a70 empty. Registered callback FUN_017e3280 (part_00203.c:14706-14721): if (+0x50 == 0 || +0x54 != DAT_02ac07d8) it calls FUN_017dbbb0() and then, when +0x50 is non-null, dispatches vfunc+8 on the object stored at +0x50 - so +0x50 is a refcounted target whose vtable the E3 menu drives.

### Class CreditsMenuFireComponent
CORRECTION to the sentence above: the ctor FUN_01696680 does NOT call FUN_00796370; it only stores self at +0x54 and FUN_01695ac0 at +0x58, and the base ctor FUN_01617410 likewise only stores +0x38 self / +0x3C FUN_015ca780. Where that record is registered is still an open question.

### Class ComputerMenuFireComponent
CORRECTION to the sentence above: FUN_01407cc0 does NOT call FUN_00796370 - it only stores +0x54 = self and +0x58 = FUN_013ddc20 next to the +0x50 interface vtable PTR_LAB_026c0048. Registration of that record is an open question.

### Class ComputerMenuFireComponent
OWNER: the ctor FUN_01407cc0 has exactly one caller, the 5-line factory wrapper FUN_0140e5c0 (part_00162.c:9772-9777), which itself has 0 callers, so it is address-taken and invoked through a table rather than called. The generic register helper FUN_00796370 is called from 292 functions, which identifies it as the framework-wide subscribe call; neither FUN_01407cc0 nor the base FUN_01617410 calls it, so who registers the +0x50/+0x54/+0x58 record remains open.

### Class EnterShopMenuEvent
vtable 0x0268A3AC (DEC49798), **10 slots**: the walk stops at slot 10 = 0x006F0050 because that dword is the first two UTF-16LE chars ('P','o') of a string that runs on through 0x0268A3E8, so the 11th..17th dwords are text, not code. Ctor FUN_00ff8c60 (part_00115.c:13962-13978): FUN_005f0190 base (which installs unregistered table 0x01E56EFC), intermediate table 0x0268A294, +8 = 0xDEC0EC29, +0xC = 0xFFFFFFFF, +0x10 = 0, FUN_00a062a0(0), then own vtable, +0x1C = 0, +8 = 0xE4348BF9, +0x10 = 0xF0FAFD4C. Deleting dtor FUN_00ff8cb0 (13983-13994): vtable, FUN_00ff4ce0 (base dtor: frees the +0x14 vector, then FUN_005f01b0), free on bit 0. Slot map: [0]=FUN_00ff8cb0; [1]=FUN_01243a70 empty; [2]=FUN_00fe87f0 stream read (FUN_00fe48b0 + FUN_009fdb00 into +0x1C); [3]=FUN_00ff70b0 clone (FUN_00a38120(PTR_PTR_02896f8c), FUN_00ff4c70, FUN_00a2b6c0 on +0x1C); [4]=FUN_01243a70 empty; [5]=0x00FC8530 = mov eax,[0x02896F8C]; ret (same descriptor slot 3 allocates from); [6]=FUN_006c7780 ret 0; [7]=0x01876710 e9 jump thunk; [8]=0x00FF9AA0 copy-new (gap file first bytes a1 e0 5e dd 04 56 57 50 = the FUN_00a085b0(size,4,DAT_04dd5ee0) prologue; body not in corpus, alloc size not readable from the first bytes); [9]=FUN_0064a080. Layout: +4 refcounted (base), +8/+0xC/+0x10 u32, +0x14 vector of 4-byte elements with u16 count at +0x1A and ownership flags in the dword at +0x18, +0x1C a second container read by FUN_009fdb00. Instance size is **0x20**: the only caller FUN_00fa2cc0 (part_00111.c:11989-12019) does FUN_00418a80(0x20,4). Owner: FUN_00fa2cc0 is one of a run of identical spawners (FUN_00fa2cc0, FUN_00fa2d60, FUN_00fa2e00, FUN_00fa2ea0, FUN_00fa2f40 ...) that each allocate, ctor, and push into the global event vector DAT_02ac1fbc (count low u16 / capacity high u16 of DAT_02ac1fc0). The dtor body does not free +0x1C.

### Class ExitMinigameMenuEvent
vtable 0x02688AE8 (5CD075AB), **10 slots** -- boundary +0x28 -> 0x02688B10, whose slot-0 dtor FUN_00fd4890 (part_00113.c:9390-9401) stores 0x02688B10. Ctor FUN_00fd4790 (9320-9328): FUN_005f0190, vtable, +8 = 0, u16 at +0xC = 0. Dtor FUN_00fd47b0 (9333-9344): vtable, FUN_005f01b0, free on bit 0. Slot map: [1]/[4]=FUN_01243a70 empty; [2]=FUN_00fd55c0 (part_00114.c:221-237) reads byte -> +0xC, byte -> +0xD, dword -> +8 (bounds check requires 6 bytes); [3]=FUN_00fd47e0 (9349-9361) clone via FUN_00a38120(PTR_PTR_02897ccc) + FUN_007cc4e0, copies +0xC, +0xD, +8; [5]=FUN_00fc8b30 returns PTR_PTR_02897CCC -- the same descriptor slot 3 uses, so [5] is the type-descriptor getter (E5); [6]=FUN_006c7780 ret 0; [7]=0x01876710 e9 jump thunk; [8]=FUN_00fea970 (part_00115.c:1443-1485) copy-new: FUN_00a085b0(0x10,4,DAT_04dd5ee0)+FUN_004061f0, ctor, atomic swap of the +4 refcounted pointer, copies +8, +0xC, +0xD -> instance size **0x10**; [9]=FUN_0064a080. No own fields beyond +8/+0xC/+0xD. Owner: ctor has 0 static callers (E1 reflection creation); who.py shows only ctor, dtor, slot 8 and FUN_00fc8b40 referencing the table.

### Class FleetRefreshMissionMenuEvent
vtable 0x02689410 (EBD12CA3), **10 slots** -- boundary +0x28 -> 0x02689438, slot-0 dtor FUN_00fd6c50 (part_00114.c:1867-...) stores 0x02689438. Ctor FUN_00fd6ba0 (1815-1822): FUN_005f0190, vtable, +8 = 0 (nothing else). Dtor FUN_00fd6bc0 (1827-1838): vtable, FUN_005f01b0, optional free. Slot map: [1]/[4]=FUN_01243a70; [2]=FUN_014f1ab0 (part_00172.c:5750-5762) reads exactly 4 bytes into +8 (bounds check +4); [3]=FUN_00fd6bf0 (1843-1853) FUN_00a38120(PTR_PTR_02898948)+FUN_007cc4e0, copies +8; [5]=0x00FC9250 = mov eax,[0x02898948]; ret; [6]=ret 0; [7]=0x01876710 thunk; [8]=FUN_0043a2e0 (part_00003.c:6506-6542) shared base-class copy-new: allocs 8 bytes, runs only FUN_00650df0, moves the refcounted +4; [9]=FUN_0064a080. So the whole event is one u32 at +8. Owner: 0 static callers of the ctor.

### Class FleetRouteDifficultyChangeMenuEvent
vtable 0x026893B4 (085DD675), **10 slots** -- boundary +0x28 -> 0x026893DC, slot-0 dtor FUN_00fd6b40 (part_00114.c:1786-1797) stores 0x026893DC. Identical shape to FleetRefreshMissionMenuEvent: ctor FUN_00fd69f0 (1698-1705) = FUN_005f0190 + vtable + +8 = 0; dtor FUN_00fd6a10 (1710-1721); [2]=FUN_014f1ab0 (shared with FleetRefresh) reads 4 bytes into +8; [3]=FUN_00fd6a40 (1726-1736) FUN_00a38120(PTR_PTR_028988d0)+FUN_007cc4e0 copying +8; [5]=0x00FC9200 = mov eax,[0x028988D0]; ret; [8]=FUN_0043a2e0 (shared base-class copy-new); [9]=FUN_0064a080; [1]/[4]=FUN_01243a70; [6]=ret 0; [7]=0x01876710 thunk. Neighbouring table 0x026893DC belongs to an unnamed EventSeed-derived class (ctor FUN_00fd6b10, dtor FUN_00fd6b40). Owner: 0 static callers of the ctor.

### Class GameConventionBootMenuComponent
vtable 0x027162B0 (E1EE7B06), **14 slots** -- the walk stops at a zero dword at 0x027162E8 and there is no boundary candidate; slots 8, 9 and 11 are FUN_01243a70, 10 is FUN_0169eb60 (ret 1), 12 is FUN_006c7780 (ret 0), 13 is FUN_017591a0 (ret 1). Ctor FUN_01a282c0 (part_00229.c:11589-11595): FUN_007fc660 + vtable store, **no own fields**. Dtor FUN_01a282e0 (11600-11611): vtable, FUN_007fa430, optional free. Base FUN_007fc660 (part_00046.c:11538-11556) installs FireItemBase (0x01E73160, registry `FireItemBase`) then FireItemComponent (0x01E731E8, registry `FireItemComponent`) and sets +4 = 0, +8 = 0, +0x14 = &DAT_04dd5f8c, +0x18 = 0, +0x1C = 0, u16 +0x20 = 0, +0x24 = &DAT_04dd5f8c, +0x28 = 0. Slot map: [1]=FUN_009f0ab0 shared set-owner; [2]=FUN_01a1d660 -> FUN_007f1b60 (part_00046.c:1486-1497) base stream read, named block 0x8e8c833f into +0x24; [3]=FUN_01a28310 (11616-11624) FUN_00a38120(PTR_DAT_02a6f60c) + FUN_007f7710 (part_00046.c:7014-7024) which copies +0x24 with FUN_00a2b760; [4]=FUN_01243a70; [5]=0x01A1D670 = mov eax,[0x02A6F60C]; ret -- the same descriptor slot 3 allocates from (E5 trio confirmed); [7]=0x014E6790 = 8-byte e9 jump thunk (bytes e9 7b d0 30 ff), target not an indexed function. Owner: 0 static callers (E1).

### Class GenericPopupMenu
vtable 0x0268A550 (0A9810B5), **14 slots** -- 14 code dwords then a zero dword at 0x0268A588, no boundary candidate; [8]/[9]=FUN_01243a70, [10]=FUN_0169eb60 ret 1, [11]=FUN_01243a70, [12]=FUN_006c7780 ret 0, [13]=FUN_017591a0 ret 1. Ctor FUN_00ffbea0 (part_00115.c:16499-16512): FUN_0112f2b0 base, vtable, +0x50 = 0, +0x4C = &PTR_LAB_02689EDC, +0x54 = 0, +0x58 = 0, FUN_00a062a0(0), then +0x50 = this and +0x54 = FUN_00ffbde0 -- i.e. the same 3-dword registration record shape as the FireComponent family (UI_HUD-016), here at +0x4C. Base FUN_0112f2b0 (part_00130.c:1066-1098): FUN_007fc660, table 0x02697C78, byte +0x34 = 0, +0x38 = 0, +0x3C = 0xFFFFFFFF, byte +0x40 = 0, +0x44 = refcounted literal "UNKNOWN_MENU" (via FUN_00407a00, default &DAT_01e3e570), +0x48 = 0. Dtor body FUN_00ffbb50 (16318-16341): releases +0x58, FUN_00ffb660(1), releases +0x5C when flag bit 15 of the dword at +0x60 is clear, resets +0x4C to the base interface &PTR_LAB_02689514, FUN_011230e0; note it also reads a u16 vector count at +0x06-shaped offsets in FUN_00ffb660. Slot map: [0]=FUN_00ffbe70 deleting dtor -> FUN_00ffbb50; [1]=FUN_009f0ab0 set-owner; [2]=FUN_015ca7c0 -> FUN_0111de20 base stream read; [3]=FUN_00fd1240 FUN_00a38120(PTR_DAT_028968d4)+FUN_0111de60; [5]=0x00FC80A0 = mov eax,[0x028968D4]; ret; [6]=ret 0; [7]=FUN_00ffbbe0 (16346-16363) thunk_FUN_007f37b0, releases +0x58, FUN_00ffb660(1). Registered callback FUN_00ffbde0 (16446-16481) = the apply path described in UI_HUD-040. Fields: +0x34..+0x48 base (page name +0x44), +0x4C interface vtable, +0x50 self, +0x54 callback, +0x58/+0x5C pointers owned by the dtor. Owner: 0 static callers (E1).

### Class HudBowlsUpdatePlayerEvent
vtable 0x02688C30 (E16FDA93), **10 slots** -- vt.py offered three candidates (+0x28, +0x50, +0x84); the correct one is +0x28 because 0x02688C58 is a *different* class whose slot-0 dtor FUN_00fd4d00 (part_00113.c:9717-9728) stores 0x02688C58 and whose own ctor is FUN_00fd4d10. The whole block is a contiguous chain (UI_HUD-041). Ctor FUN_00fd4c30 (9656-9666): FUN_005f0190, vtable, +8/+0xC/+0x10/+0x14 = 0. Dtor FUN_00fd4c60 (9671-9682): vtable, FUN_005f01b0, optional free. Slot map: [1]/[4]=FUN_01243a70; [2]=FUN_019a9680 (part_00223.c:3967-3985) requires 0x10 bytes, fills +8, +0xC, +0x10, +0x14 in order; [3]=FUN_00fd4c90 (9687-9700) FUN_00a38120(PTR_PTR_02897dec)+FUN_007cc4e0 copying all four; [5]=0x00FC8C00 = mov eax,[0x02897DEC]; ret; [6]=ret 0; [7]=0x01876710 thunk; [8]=FUN_00feac40 (part_00115.c:1587-1632) copy-new, FUN_00a085b0(0x18,4,...) -> instance size **0x18**, copies the four dwords and swaps the +4 refcount; [9]=FUN_0064a080. Layout: +8 u32, +0xC u32, +0x10 u32, +0x14 u32 (semantics not established -- four opaque dwords). Owner: 0 static callers (E1).

### Class HudBowlsEndGameEvent
vtable 0x02688D1C (55826CC8), **10 slots** -- boundary +0x28 -> 0x02688D44, whose slot-0 dtor FUN_00fd4f90 (part_00113.c:9919-9930) stores 0x02688D44. Ctor FUN_00fd4ef0 (9868-9874): FUN_005f0190 + vtable only. Dtor FUN_00fd4f10 (9879-9890): vtable, FUN_005f01b0, optional free. Slot map: [1]/[4]=FUN_01243a70; [2]=FUN_009ab370 (part_00061.c:10902-10907) = FUN_01bffd00 and nothing else -- the event has **no stream payload**; [3]=FUN_00fd4f40 (9895-9903) FUN_00a38120(PTR_DAT_02897eb4)+FUN_007cc4e0, copies nothing; [5]=0x00FC8C90 = mov eax,[0x02897EB4]; ret; [6]=ret 0; [7]=0x01876710 thunk; [8]=FUN_00fead70 (part_00115.c:1681-1718) copy-new, FUN_00a085b0(8,4,...) -> instance size **8**, swaps the +4 refcount, copies no field; [9]=FUN_0064a080. Owner: 0 static callers (E1); who.py additionally shows FUN_00fc8ca0 referencing the table.

### Class HudBowlsUpdatePlayerEventSeed
vtable 0x02688CB4 (FE361712), **13 slots** -- boundary +0x34 -> 0x02688CE8, whose dtor FUN_00fd4e90 stores it. Ctor FUN_00fd4df0 (part_00113.c:9788-9794): FUN_00735500 (EventSeed base: vtable 0x01E6872C, +4 = 0, +0xC = 0, +8 = 0, byte +0x10 = 1) + own vtable, **no own field**. Dtor FUN_00fd4e10 (9799-9810): vtable, FUN_0073e520 (releases the refcounted +4 and +0xC), optional free. Slot map (inherited, per UI_HUD-027): [1]/[4]/[10]=FUN_01243a70; [2]=FUN_00752930 -> FUN_00738600 (part_00038.c:1357-1372) reads u32 +8, byte +0x10, and the object at +0xC via FUN_009fbf20; [3]=FUN_00fd4e40 (9815-9823) FUN_00a38120(PTR_DAT_02897eac)+FUN_00743070, which copies +4, +8, +0xC, +0x10; [5]=0x00FC8C70 = mov eax,[0x02897EAC]; ret; [6]=ret 0; [7]=0x01423420 e9 thunk; [8]=FUN_00fc8d30 (part_00112.c:23355-23365) FUN_006e5470(0) + FUN_007431e0; [9]=0x00FDAC30 copy-new (gap first bytes a1 e0 5e dd 04 53 56 57, body not in corpus); [11]=0x00409D20 returns 0x01E3F924; [12]=0x00409D30 returns 0x01E3F92C. Owner: 0 static callers; only ctor and dtor reference the table (who.py).

### Class HudBowlsSetRoundEventSeed
vtable 0x02688CE8 (F82AA02E), **13 slots** -- boundary +0x34 -> 0x02688D1C (HudBowlsEndGameEvent), stored by its dtor FUN_00fd4f10. Ctor FUN_00fd4e70 (part_00113.c:9828-9834): FUN_00735500 + own vtable, no own field. Dtor FUN_00fd4e90 (9839-9850): vtable, FUN_0073e520, optional free. Slot map: identical to HudBowlsUpdatePlayerEventSeed except [3] clone is FUN_00fd4ec0 (9855-9863, descriptor PTR_DAT_02897eb0) and [5] is 0x00FC8C80 = mov eax,[0x02897EB0]; ret, [9] is 0x00FDAC90 copy-new. Same inherited [2] FUN_00752930 -> FUN_00738600. Owner: 0 static callers; who.py shows only ctor and dtor.

## Entity: the UI event pump (answers the wave-4 open question)

`DAT_02ac1fbc` / `DAT_02ac1fc0` are a **destruction list**, not a dispatch queue (UI_HUD-042). The chain:

1. a spawner (`FUN_00fa2cc0` and its ~40 siblings) allocates, constructs and pushes; the object is *not*
   delivered anywhere in that call;
2. `FUN_0043bbe0` (UI_HUD-043) iterates a second container (vtable slot 2 on each element) and zeroes that
   container's u16 count at +6, then calls `FUN_0043a360`;
3. `FUN_0043a360` walks `DAT_02ac1fbc` up to the snapshot count, calls `FUN_014e52f0` per element, and
   clears the count. `FUN_014e52f0` calls **vtable slot 0 with argument 0** - the non-freeing destructor.

So an event object is destroyed by the next drain of that vector, and no delivery happens inside the drain.
That the drain is once per frame is an **UNVERIFIED** assumption (based only on FUN_0043bbe0 being the sole
caller of FUN_0043a360); delivery, if any, happens either in the spawner's caller or through the multicast
path in UI_HUD-044. **E10 needs the "pending events" wording corrected**; the reusable pattern is
"post-and-destroy-later", not "post-to-a-consumer".

The actual message delivery path found this wave (UI_HUD-044/045):

* `FUN_00796370(record)` registers a 3-dword record {interface vtable, self, callback}: it calls the
  interface's slot 0 to get a class id and links the record into a per-id list;
* `FUN_00796470(event, lock)` takes the event's own slot 5 as a type descriptor, walks the descriptor chain
  (id at +0x14, parent at +0x24) and calls interface **slot 1** on every record registered for any id in
  that chain;
* slot 1 is the shared forwarder `FUN_017dbec0`, a single indirect jump through `[ecx+8]` = the record's
  callback dword.

That is the concrete answer to seed question 2: a `Hud*FireComponent` binds to gameplay state by owning a
{interface, self, callback} record and handling ids from `message+8`; there is no polling loop per widget.

**Wave-9 addendum (UI_HUD-118/119/120):** the *menu* side posts through a second, engine-wide object. Every
`FUN_00fa2180` emitter ends with `FUN_00649fe0(request, token)`, which loads `ECX = DAT_02ABEAC4` (a 0x48-byte
singleton initialised by `FUN_00450ea0`) and calls `FUN_004545a0`; that appends a 0xC-byte record
{`&0x01E418D4`, +4 token, +8 refcounted request} from the pool `DAT_02ABEAC0` to the vector at +0 under the
critical section at +8. A whole-image scan finds 19 references to that global and **none iterates the vector**,
so the records are never read back by address; the only loop over the object is the pump `FUN_00455AC0`
(reached by the naked thunk `0x0045C130`), which drains the *other* lane -- the inline 0x30-byte queue at +0x40
(count u16 +0x46) -- and hands each element to `FUN_00796470`, the multicast above. Producer of that lane:
`FUN_0044afb0`. So "open a menu" = build request (host id +8, page id +0x10) -> post (FUN_00649fe0) -> whoever
pumps the dispatcher multicasts the type; the request's own vector is only a lifetime list.

## Class notes (wave 5, continued)
> Blocks below are wave 5; the wave 1-4 blocks are above the Entity section.

### Class HudControlsLegend
vtable 0x026E61B0 (DFA1A5DF), **50 slots**. vt.py walks 155 dwords; slot 50 (0x026E6278) is a *neighbouring class*, not a continuation - its dtor FUN_016ca7e0 (part_00192.c:4549-4568) stores &PTR_FUN_026e6278 and frees its +4 member, i.e. +0xC8 is exactly the 50-slot boundary the other HUDModuleComponent widgets show. Ctor FUN_017061d0 (part_00193.c:21742-21762) = FUN_01505d90 (base, see UI_HUD-046) + vtable store, +0x58 = &PTR_LAB_026E6308 (3-slot delegate table: slot 0 = 0x0169EAE0 unindexed class-id getter, slot 1 = FUN_017dbec0, slot 2 = FUN_016b64c0 dtor), 53 dwords zeroed at +0x64..+0x134, byte +0x16D = 0, +0x5C = this, +0x60 = FUN_017047f0, then +0x34 = 0x1E (HUD slot 30, overriding the base 0x40). FUN_01706780 (21982-22001) is a byte-identical second copy of the ctor (address-taken factory). Dtor body FUN_016b60d0 (part_00191.c:10891-10916): vtable, 53 iterations releasing the refcounted pointers at +0x134 down to +0x64 (each through FUN_0080ac30 and the allocator's vtable +0x14), +0x58 = &PTR_LAB_026E4C54, then FUN_01505de0. Slot map (non-trivial only): [0]=FUN_016ca5a0 (deleting dtor -> body above); [2]=FUN_00f73820 forwards to the base read FUN_014f1650 (u32 -> +0x34); [3]=FUN_016ab8b0 = FUN_00a38120(PTR_DAT_029d2a6c) + FUN_014f1690 (clone); [15]=FUN_01834920 = FUN_01505e30 plus append this+0x58; [17]=FUN_016ab980 = FUN_016ab920 + FUN_014f1740; [18]=FUN_016ab8e0 (see UI_HUD-051); [29]=FUN_0169e6c0 = own vtable+0x80 then FUN_007fa4a0; [30]=FUN_0169e680 (see UI_HUD-051); [32]=FUN_016f9cb0 (part_00193.c:12924-12973, 50 lines, not analysed); [46]=FUN_0169e6e0 returns byte +0x16D. Trivial/shared: [1]/[4]/[8]/[9]/[11]=FUN_01243a70 empty, [6]/[12]=FUN_006c7780 ret 0, [10]=FUN_0169eb60 ret 0, [13]/[40]/[42]/[49]=FUN_017591a0 ret 1, [16]/[36]/[37]/[41]/[43]/[47]=FUN_01426100 empty, [19]-[28]/[31]/[33]-[35]/[38]/[44]/[45]/[48] identical to HUDModuleComponent 0x026cf9c8. Not function starts in the index: [5]=0x0169E670, [7]=0x019A2000, [39]=0x007EFAB0. Layout: +0x58/+0x5C/+0x60 delegate record, +0x64..+0x134 53 entry pointers, +0x138..+0x16C 53 flag bytes, byte +0x16D master flag, +0x170 cached tick/id, +0x34 HUD slot 30. Owner: 0 static callers of either ctor (E1), and no FUN_00796370 call exists in part_00193.c for +0x16, so where the +0x58 record is registered is still open - the sibling class FUN_016ab9f0 (part_00191.c:1180-1210) shows the exact pattern (writes {this, callback} triples at +0x5C/+0x60, +0x68/+0x6C, +0x74/+0x78 and registers +0x58, +0x64, +0x70), which is the model to look for.

### Class HudControlsLegendEventSeed
vtable 0x02688DAC (11470392), **13 slots** - boundary +0x34 -> 0x02688DE0 whose slot-0 dtor FUN_00fd5280 stores it (and is the 14th dword of this walk). Ctor FUN_00fd5160 (part_00113.c:10042-10048) = FUN_00735500 (EventSeed base) + vtable store, **no own field**; dtor FUN_00fd5180 (10053-10064) = vtable + FUN_0073e520 + optional free. Slots: [1]/[4]/[10]=FUN_01243a70 empty; [2]=FUN_00752930 -> FUN_00738600 (shared EventSeed stream read); [3]=FUN_00fd51b0 (10069-10077) = FUN_00a38120(PTR_DAT_02898050) + FUN_00743070 (EventSeed clone); [5]=0x00FC8D00 descriptor getter (not in corpus); [6]=FUN_006c7780 ret 0; [7]=0x01423420 e9 thunk; [8]=FUN_00fc8d30 (part_00112.c:23355-23365) = FUN_006e5470 + FUN_007431e0; [9]=0x00FDADF0 copy-new (not in corpus); [11]=0x00409D20 and [12]=0x00409D30 return 0x01E3F924 / 0x01E3F92C (same pair as UI_HUD-027). Whole payload is the EventSeed base: u32 +8, refcounted object +0xC, byte +0x10 = 1 by default.

### Class HudEquipmentCyclerFireComponent
vtable 0x0269C058 (4432E1B8), **50 slots**. vt.py gives no boundary candidate because slot 50 (FUN_01177a40) is a deleting dtor that *delegates*: FUN_01177a40 (part_00133.c:6267-6275) calls FUN_0116ef60 and then optionally frees, and FUN_0116ef60 (part_00132.c:19519-19548) is a different class's dtor body that stores 0x0269C120 and frees a vector at +0x14 (count u16 at +0x1A). 0x0269C120 = 0x0269C058 + 0xC8, the same boundary as the other HUDModuleComponent widgets, so the class is 50 slots. Ctor FUN_011777e0 (part_00133.c:6120-6171): FUN_01505d90 + vtable, +0x58/+0x5C/+0x60/+0x64/+0x68/+0x6C = 0, byte +0x70 = 0, +0x74 = 0, +0x78 = 0xFFFFFFFF, +0x7C = 0, four FUN_00a062a0(0) resets, +0x80..+0x8C = 0, +0xB0 = +0xB4 = 0, +0xB8 = 1.0f, +0xBC = 0, +0xC0 = +0xC4 = 0xFFFFFFFF, +0xC8..+0xDC = 0, byte +0xE0 = 0, +0xE4..+0xFC = 0, byte +0x100 = 0, +0x104 = 0, then +0x34 = 0x2F (HUD slot 47). Dtor body FUN_0116e8e0 (part_00132.c:19266-19290): vtable, four (pointer, flags) pairs at +0xA8/+0xAC, +0xA0/+0xA4, +0x98/+0x9C, +0x90/+0x94 released when bit 15 of the flags dword is clear, then FUN_01505de0. No delegate record is written in the ctor (all three dwords 0), so this widget is polled, not messaged. Non-trivial slots: [0]=FUN_01177900 (deleting dtor); [2]=FUN_00f73820 (base read); [3]=FUN_01158250 = FUN_00a38120(PTR_DAT_028d50c8) + FUN_014f1690; [18]=FUN_0118f570 (per-frame, UI_HUD-053); [23]/[24]=FUN_01177930/FUN_01177960 (cycle next/prev, UI_HUD-054); [29]=FUN_0118b700 (capture player state); [30]=FUN_01158280 (part_00131.c:10443-10494: FUN_014f16d0, then DAT_04dd5f70 2D cursor into +0x58/+0x5C/+0x60/+0x64 and +0x74, world+0x888 coordinates into +0xC8..+0xD4, +0xE4 and +0xE8..+0xF4, +0x104, then own vtable slot 25); [32]=0x01188A10 (not in corpus); [46]=FUN_0114c410 (returns byte +0xBE unless FUN_01390b10() is set); [5]=0x0114C400, [55]=0x0114C9A0, [58]=0x01177A70, [68]=0x0114CBB0, [74]/[75]=0x0116EF40/0x0116EF50 are not function starts in the corpus. OPEN: the four FUN_00a062a0(0) targets are hidden by the decompiler; the dtor's four pairs at +0x90..+0xAC are the candidates but the pairing is not proven.

### Class HudItemDescriptionItemEventSeed
vtable 0x02688E98 (1BECC7FD), **13 slots** - boundary +0x34 -> 0x02688ECC (slot-0 dtor FUN_00fd5630). Ctor FUN_00fd5540 (part_00114.c:181-187) = FUN_00735500 + vtable, **no own field**; dtor FUN_00fd5560 (192-203) = vtable + FUN_0073e520 + optional free. Slots: [1]/[4]/[10]=FUN_01243a70; [2]=FUN_00752930 (EventSeed read); [3]=FUN_00fd5590 (208-216) = FUN_00a38120(PTR_DAT_02898214) + FUN_00743070; [5]=0x00FC8DB0 getter (not in corpus); [6]=ret 0; [7]=0x01423420 thunk; [8]=0x00FDB060 copy-new (not in corpus, size unverified); [11]/[12]=0x00409D20/0x00409D30.

### Class HudItemDescriptionMenuEvent
vtable 0x02688ECC (744A7623), **10 slots** - boundary +0x28 -> 0x02688EF4 (slot-0 dtor FUN_00fd56d0). Ctor FUN_00fd5610 (part_00114.c:242-250): FUN_005f0190 + vtable, +8 = 0, u16 at +0xC = 0; dtor FUN_00fd5630 (255-266). Payload: u32 +8, byte +0xC, byte +0xD, stream order +0xC, +0xD, +8 with a 6-byte minimum (FUN_00fd55c0, the same reader as ExitMinigameMenuEvent), clone FUN_00fd5660 (PTR_PTR_028982a0 + FUN_007cc4e0), copy-new FUN_00feb1e0 (part_00115.c:1863-1905) allocates **0x10** bytes. [5]=0x00FC8DC0 getter; [6]=ret 0; [7]=0x01876710 thunk; [9]=FUN_0064a080.

### Class HudItemDescriptionMessageEvent
vtable 0x02688F28 (C9EBF37C), **10 slots** - boundary +0x28 -> 0x02688F50 (slot-0 dtor FUN_00fd5820). Ctor FUN_00fd5730 (part_00114.c:328-336): FUN_005f0190 + vtable + two inline FUN_006c7ee0 calls (each writes u32 0xFFFFFFFF and byte 0 = an 8-byte null object handle); dtor FUN_00fd5760 (341-354). Payload = two handles at +8 and +0x10: the stream slot FUN_00fc8de0 (part_00112.c:23384-23402) rebuilds two typed containers in place (descriptors PTR_PTR_028982e8 at +8 and PTR_PTR_028982ec at +0x10) via FUN_006c7ed0 + FUN_009fbbe0, clone FUN_00fd57a0 (part_00114.c:359-373) copies them with FUN_00a275a0, copy-new FUN_00feb030 (part_00115.c:1769-1812) allocates **0x18** bytes and copies +8, +0xC, +0x10, +0x14. [5]=0x00FC8E30 getter; [6]=ret 0; [7]=0x01876710 thunk; [9]=FUN_0064a080.

### Class HudItemDescriptionMessagePromptEvent
vtable 0x02688F84 (C8ECD196), **10 slots** - boundary +0x28 -> 0x02688FAC (slot-0 dtor FUN_00fd59a0). Ctor FUN_00fd5880 (part_00114.c:418-427): FUN_005f0190 + vtable + three inline FUN_006c7ee0 calls; dtor FUN_00fd58b0 (432-446). Payload = three handles at +8, +0x10, +0x18: FUN_00fc8e50 (part_00112.c:23407-23429) rebuilds three typed containers (descriptors PTR_PTR_02898358/35c/360), clone FUN_00fd5900 (part_00114.c:451-467) copies all three with FUN_00a275a0. [8] copy-new is 0x00FEB0E0 and is **not in the corpus**, so the instance size is not verified (three 8-byte handles put the minimum at 0x20). [5]=0x00FC8EB0 getter; [6]=ret 0; [7]=0x01876710 thunk; [9]=FUN_0064a080.

### Class HudMessageEventSeed
vtable 0x02688D78 (555C1E47), **13 slots** - boundary +0x34 -> 0x02688DAC (slot-0 dtor FUN_00fd5180). Ctor FUN_00fd5060 (part_00113.c:9975-9981) = FUN_00735500 + vtable, **no own field**; dtor FUN_00fd5080 (9986-9997). Slots: [1]/[4]/[10]=FUN_01243a70; [2]=FUN_00752930 (EventSeed read: u32 +8, object +0xC, byte +0x10); [3]=FUN_00fd50b0 (10002-10010) = FUN_00a38120(PTR_DAT_02897f50) + FUN_00743070; [5]=0x00FC8CE0 getter (not in corpus); [6]=ret 0; [7]=0x01423420 thunk; [8]=0x00FDAD60 copy-new (not in corpus); [11]/[12]=0x00409D20/0x00409D30. So the HUD message is carried by the EventSeed base's +0xC object reference; this class adds nothing.

### Class HudMessagesWidgetFireComponent
vtable 0x0270ABA0 (730B6223), **50 slots** - boundary +0xC8 -> 0x0270AC68 whose slot-0 dtor FUN_019854b0 (part_00221.c:7423-7435) stores it (and calls FUN_01426100 + FUN_0162bf10), so it is a separate neighbour class. Ctor FUN_01985290 (7296-7304): FUN_01505d90 + vtable, +0x58 = 0, +0x34 = 0x37 (HUD slot 55) - no own members. Dtor FUN_019852c0 (7309-7320) is only the vtable store + FUN_01505de0 + optional free. Overrides vs HUDModuleComponent: [2]=FUN_00f73820, [3]=FUN_019852f0 = FUN_00a38120(PTR_DAT_02a483f4) + FUN_014f1690, [5]=0x0197C750, [7]=0x019A2000 (both not in corpus), [30]=FUN_01afb940 (part_00236.c:14282-14292) = FUN_014f16d0 then own vtable slot 25; [46]=FUN_017591a0 ret 1, [48]=FUN_01527340 (base). Everything else is the base table verbatim. Because the ctor leaves +0x58 = 0 there is no per-class delegate table; message handling can only go through the base record +0x44/+0x48/+0x4C that slot 30 installs.

### Class HudPresentBackgroundFireComponent
vtable 0x0272BA58 (6E986C53), **50 slots** - boundary +0xC8 -> 0x0272BB20 whose slot-0 dtor FUN_01c5d320 (part_00252.c:4721-4732) stores it and calls FUN_005f01b0. Ctor FUN_01c5d270 (4666-4673): FUN_01505d90 + vtable + +0x34 = 0x3A (HUD slot 58) only. Dtor FUN_01c5d290 (4678-4689): vtable + FUN_01505de0 + optional free. Overrides: [2]=FUN_00f73820, [3]=FUN_01c5d2c0 (4694-4702) = FUN_00a38120(PTR_DAT_02ab6aec) + FUN_014f1690, [5]=0x01C52720 (not in corpus), [30]=FUN_01afb940 (same as the messages widget), [48]=FUN_018ea400 (part_00214.c:16557-16574) instead of the base FUN_01527340; the rest is the base table. Class id 6E986C53 and HUD slot 0x3A are the only class-specific data written by the ctor.

## Class notes (wave 6)
> Wave 6 answered the widget half: every Hud*FireComponent widget is a 50-slot HUDModuleComponent subclass and the
> table lengths were established by grepping the PTR_FUN_/PTR_LAB_ heads that follow each table, not by the vt.py walk
> (UI_HUD-064/083). Evidence for the base table comparison is `vt.py 0x026CF9C8`.

### Class HudPresentFeedback
vtable 0x02683AC0 (7FA23E4A), **50 slots**. vt.py walks 139 dwords and reports a boundary at 87, but 0x02683B88 (= slot 50) is itself a vtable head (`PTR_FUN_02683b88`, installed by ctors in part_00165.c:6951 and part_00170.c:12562) and the seven 0x10-stride heads 0x02683B88/98/A8/B8/C8/D8/E8 are seven 4-slot classes whose slot 0 is the same folded deleting dtor FUN_00f814c0 (it installs base PTR_FUN_01e52cd4); from 0x02683BF8 (PTR_LAB) come 36 bytes = the three 3-dword delegate tables seen at walk slots 78..86, and the next real widget table is 0x02683C1C. So the class's own table is 50 slots (UI_HUD-068/083).
Ctor FUN_00fc1300 (part_00112.c:18453-18471): FUN_01505d90 + own vtable; +0x58 = &PTR_LAB_02683E7C, +0x68..+0x7C = 0, byte +0x80 = 0, +0x84 = 0, +0x34 = 0x3C (HUD slot 60), +0x5C = this, +0x60 = FUN_00fbc480. Overrides vs base: [0]=FUN_00F878A0, [2]=FUN_00F73820, [3]=FUN_00F810F0, [5]=FUN_00F73830, [7]=0x019A2000, [15]=FUN_01834920, [18]=FUN_00FAA350, [30]=FUN_00F73840; the other 42 slots are the base pointers verbatim. Slot 18 FUN_00faa350 (477-515) is a deadline tick: base tick FUN_014e6740, then in state 2/3 it compares the 64-bit pair +0x74 (high) / +0x70 (low) with +0x7C/+0x78 - or with the pair at +0x84 when both are zero - and when byte +0x80 is set and the deadline has passed it calls FUN_00fa3770, writes byte +0x10 = 0 and dword +8 = 2, then FUN_006e5470/FUN_00649fe0; outside state 2/3 it copies the +0x84 pair into +0x78/+0x7C. The 28 dwords at walk slots 50..77 are the seven 4-slot helper tables, not class methods.

### Class HudPresentMinigameSphere
vtable 0x026CB2E0 (96507B8B), **50 slots**. vt.py reports 70 via the +0x118 candidate, but 0x026CB3A8 (= slot 50) is a vtable head (`PTR_FUN_026cb3a8` stored by its own ctor at part_00170.c:12451) and 0x026CB3A8..0x026CB3E8 are five 4-slot class tables at stride 0x10; the next real table is 0x026CB3F8 (UI_HUD-083).
Ctor FUN_014dc1a0 (part_00171.c:6515-6542): FUN_01505d90 + own vtable; three delegate records: +0x58 = &PTR_LAB_026CB610 with +0x5C = this and +0x60 = FUN_014d8440; +0x64 = &PTR_LAB_026CB61C with +0x68 = this, +0x6C = FUN_014ad1b0; +0x70 = &PTR_LAB_026CB628 with +0x74 = this, +0x78 = &LAB_014ad1e0; FUN_017f2c20; then u16 +0xB8 = 0, +0x34 = 0x3B (HUD slot 59), u16 +0x7C = 0x100. Overrides (14): [0]=FUN_014BB170, [2]=FUN_00F73820, [3]=FUN_014B5AF0, [5]=0x014AD130, [7]=0x019A2000, [15]=FUN_017AC320, [18]=FUN_014D43A0, [23]=FUN_014B5B90, [24]=FUN_014AD180, [27]=FUN_014AD1A0, [28]=FUN_014B5BF0, [29]=FUN_014B5B20, [30]=FUN_014CC700, [48]=FUN_014AD140. [15] FUN_017ac320 = FUN_01505e30 plus appending this+0x58, this+0x64, this+0x70 to the caller's vector (FUN_00a09ab0 growth); [18] FUN_014d43a0 = FUN_017e3020 then a one-shot latch (+0xB8 set, FUN_017cdb40()==0, +0xB9==0 -> FUN_014ccfe0, FUN_006e5470/FUN_00649fe0, global DAT_04deeddc+0x3B2 = 0, +0xB9 = 1); [30] FUN_014cc700 = FUN_014f16d0 + own slot 25 + own slot 19 L"onSuccessAnimationOver" (value from FUN_0144c490); [48] FUN_014ad140 = the visibility gate against *(player+0x8F8) (UI_HUD-079).

### Class HudReticuleFireComponent
vtable 0x026F73C0 (9BD390F2), **50 slots**. vt.py walks 59 and finds no boundary; slots 50..58 are the three 3-dword delegate tables 0x026F7488 / 0x026F7494 / 0x026F74A0 (0x026F7494 alone is stored as a delegate interface by six unrelated ctors: part_00138.c:15286, part_00176.c:21708, part_00186.c:8381, part_00192.c:4457, part_00204.c:18714, part_00224.c:10767), and E3MenuFireComponent's table starts at 0x026F74B0 = +0xF0 (UI_HUD-083).
Ctor FUN_017fa060 (part_00204.c:17400-17430): FUN_01505d90 + own vtable; two records +0x58 (&PTR_LAB_026F75BC, self, FUN_017f80e0) and +0x64 (&PTR_LAB_026F75C8, self, &LAB_017ecdd0); byte +0x70 = 0; +0x34 = 0x30 (HUD slot 48); +0x88/+0x8C = 0; a lazy once-init guarded by DAT_02abeb9c bit 0 seeds the global pair DAT_02abeb94/98 into +0x74/+0x78; +0x7C/+0x80/+0x84 = 0. Overrides (12): [0]=FUN_017DBB20, [2]=FUN_00F73820, [3]=FUN_017D74B0, [5]=0x017CDB60, [7]=0x019A2000, [15]=FUN_017E7A60, [17]=FUN_017CDB80, [18]=FUN_017F7F00, [24]=FUN_017CDBB0, [29]=0x017E3080, [30]=FUN_01AFB940, [46]=0x017CDB70. [17] FUN_017cdb80 releases the two Flash handles +0x88/+0x8C through FUN_007fa170 before the base FUN_014f1740. [18] FUN_017f7f00 is the crosshair update: clamp +0x74/+0x78 to [0.1,0.9], base tick, then in state 2/3 load/position the Flash movie (x*1280.0, y*720.0), lazy-load L"FloatingIconGaugeReticule" into +0x8C when +0x80 == 4 and push FUN_01390960() clamped to [0,1] (UI_HUD-076).

### Class HudStopFightComponent
vtable 0x026F9D98 (7A3C39F1), **50 slots** - boundary +0xC8 -> 0x026F9E60 whose slot-0 dtor FUN_0181a1b0 installs it; the later candidates (+0x190, +0x208, +0x2D0) are further widget tables, not continuations.
Ctor FUN_01827810 (part_00207.c:10738-10761): FUN_01505d90 + own vtable; +0x58 = &PTR_LAB_026FA1B0 with +0x5C/+0x60 left 0, +0x64 = &PTR_LAB_026FA1BC with +0x68/+0x6C left 0; +0x70 = 1; +0x74..+0x8C = 0; +0x34 = 0x27 (HUD slot 39). Overrides (13): [0]=FUN_0181A170, [2]=FUN_00F73820, [3]=FUN_01810140 (FUN_00a38120(PTR_DAT_02a0a840) + FUN_014f1690), [5]=0x01802240, [7]=FUN_01810170, [15]=FUN_017E7A60, [21]=FUN_018101B0, [22]=FUN_018101D0, [23]=FUN_0134D480, [24]=FUN_01802260, [29]=0x0152ADC0, [30]=FUN_01847400, [46]=0x01802250. Slot 30 FUN_01847400 = base init + own slot 25 + own slot 19 L"totalGaugeWidth" (value from FUN_01a0d820) and then installs the two record callbacks FUN_01810220/FUN_01810230 at +0x5C/+0x60 and +0x68/+0x6C (UI_HUD-080); slots 7/21/22 are the Flash-field reset trio over +0x80..+0x8C (UI_HUD-070).

### Class HudSurveillanceCameraFireComponent
vtable 0x026DE548 (B9B76099), **50 slots** - boundary +0xC8 -> 0x026DE610 whose slot-0 dtor FUN_01655f90 installs it.
Ctor FUN_0165d160 (part_00187.c:5404-5456): FUN_01505d90 + own vtable; **six** delegate records at +0x58/+0x64/+0x70/+0x7C/+0x88/+0x94 with interfaces PTR_LAB_026DE0E4 / F0 / FC / 108 / 114 / 120 and callbacks FUN_01659050, FUN_0165a550, FUN_0162bbf0, FUN_0162bc30, FUN_0162bc10, FUN_01648f50 (all with self = this); u16 +0xA4 = 0, byte +0xC8 = 0, +0xCC = 0, FUN_00a062a0(0); +0x34 = 0x31 (HUD slot 49). Overrides (12): [0]=FUN_01655F20, [2]=FUN_00F73820, [3]=FUN_01634A80, [5]=0x0162BB00, [7]=0x019A2000, [15]=FUN_01648D40, [18]=FUN_0165A430, [24]=FUN_0162BB60, [29]=FUN_0165D290, [30]=FUN_0162BB10, [46]=0x0162BBA0, [48]=FUN_018EA400. [18] FUN_0165a430 is the dirty-flag push for L"setCurrentCamera" / L"setIsLoading" / L"setIsEavesdropping" (UI_HUD-078); [30] FUN_0162bb10 caches player+0x888 and the pair at +0x888/+0x88C into +0xCC and +0xB0/+0xB4/+0xB8/+0xBC; [24]/[29] bracket the camera UI with FUN_01acb5f0(1) / FUN_01acb5f0(0) (UI_HUD-077).

### Class HudPresentCommunicatorTransitionFireComponent
vtable 0x027040D8 (D52FAAE6), **50 slots** - boundary +0xC8 -> 0x027041A0 whose slot-0 dtor FUN_0190d3d0 installs it, and the descriptor-getter boundary agrees at 50.
Ctor FUN_0190c8e0 (part_00216.c:11113-11132): FUN_01505d90 + own vtable; FUN_00a062a0(0); +0x34 = 0x33 (HUD slot 51); then two 8-byte (wstring, integer) entries appended through FUN_018892d0 - L"startOpenAnimation" with 1 and L"startCloseAnimation" with 0; +0x60 = 0. No delegate record is built here, which makes this widget the odd one out of the six (UI_HUD-074/081). Dtor FUN_0190c960 (11137-11154): own vtable, release +0x58 when bit 15 of the +0x5C flags dword is clear, FUN_01505de0, optional free. Overrides (7 only): [0]=FUN_0190C960, [2]=FUN_00F73820, [3]=FUN_018F4700 (FUN_00a38120(PTR_DAT_02a2d07c) + FUN_014f1690), [5]=0x018EA3F0, [7]=0x019A2000, [30]=FUN_01AFB940, [48]=FUN_018EA400 - slots 5 and 48 are shared verbatim with HudSurveillanceCameraFireComponent and HudPresentBackgroundFireComponent, and the remaining 43 slots are the base pointers.

### Class HudTitleActionEvent
vtable 0x02688FE0 (7031FFAD), **10 slots** - boundary +0x28 -> 0x02689008 whose slot-0 dtor FUN_00fd5ab0 installs it. vt.py's 200-dword walk then runs through 19 more event tables in the same contiguous .rdata block (0x0268903C HudStopFightActionEvent, 0x02689064, 0x02689098 HudStopFightUpdateEvent, 0x026890C0 ... 0x02689358), so a single class's table here is only the first 10 dwords.
Ctor FUN_00fd5a00 (part_00114.c:512-520): FUN_005f0190 + own vtable + +8 = 0 + +0xC = 0. Dtor FUN_00fd5a20 (525-536): own vtable, FUN_005f01b0, optional free. Slots: [0]=dtor, [1]/[4]=FUN_01243a70, [2]=FUN_005f2af0 (part_00022.c:10318-10332) reads 8 bytes - u32 into +8 then u32 into +0xC, [3]=FUN_00fd5a50 clone (descriptor PTR_PTR_028983f0, copies +8/+0xC), [5]=0x00FC8ED0 type-descriptor getter, [6]=FUN_006c7780 ret 0, [7]=0x01876710 e9 thunk, [8]=FUN_00feb150 copy-new which allocates 0x10 and copies +8/+0xC (instance size 0x10), [9]=FUN_0064a080 (UI_HUD-086).

### Class HudStopFightActionEvent
vtable 0x0268903C (D722DD6D), **10 slots** - boundary +0x28 -> 0x02689064 (the vt.py list offers 19 candidates because the whole event block continues end to end; only +0x28 is this class's boundary).
Ctor FUN_00fd5b10 (part_00114.c:597-604): FUN_005f0190 + own vtable + +8 = 0, nothing else. Dtor FUN_00fd5b30 (609-620): own vtable, FUN_005f01b0, optional free. Slots: [0]=dtor, [1]/[4]=FUN_01243a70, [2]=FUN_014f1ab0 (part_00172.c:5750-5762) reads exactly 4 bytes into +8 - the same reader FleetRefreshMissionMenuEvent uses, [3]=FUN_00fd5b60 clone (descriptor PTR_PTR_02898438, copies +8), [5]=0x00FC8EF0 getter, [6]=ret 0, [7]=0x01876710 thunk, [8]=FUN_00feb280 copy-new, FUN_00a085b0(0xc,4) -> instance size 0xC, copies +8, [9]=FUN_0064a080. Owner: 0 static callers of the ctor (E1 reflection creation) (UI_HUD-087).

### Class HudStopFightUpdateEvent
vtable 0x02689098 (75AF31FC), **10 slots** - boundary +0x28 -> 0x026890C0.
Ctor FUN_00fd5cb0 (part_00114.c:711-724): FUN_005f0190 + own vtable + +8..+0x1C = 0 + u16 at +0x20 = 0. Dtor FUN_00fd5cf0 (729-740). Slots: [0]=dtor, [1]/[4]=FUN_01243a70, [2]=FUN_00fd5c20 (680-706) the stream reader - requires 0x1A bytes and fills in this order: byte +0x20, u32 +8, u32 +0xC, u32 +0x10, byte +0x21, u32 +0x14, u32 +0x18, u32 +0x1C; [3]=FUN_00fd5d20 clone (descriptor PTR_PTR_02898560, copies all eight fields in a different order but the same set), [5]=0x00FC8F30 getter, [6]=ret 0, [7]=0x01876710 thunk, [8]=0x00FEB310 copy-new (not in the corpus, so the instance size is not verified; eight fields put the minimum at 0x22), [9]=FUN_0064a080. This is the only StopFight event with more than one field (UI_HUD-088).

### Class InventoryMenuFireComponent
vtable 0x02716BB0 (1A240A9D), **71 slots** followed by ten 3-dword delegate-interface tables at 0x02716CCC, 0x02716CD8, 0x02716CE4, 0x02716CF0, 0x02716CFC, 0x02716D08, 0x02716D14, 0x02716D20, 0x02716D2C, 0x02716D38 (stride 0xC, all referenced as PTR_LAB; 0x02716CCC = 0x02716BB0 + 71*4 and 71 + 30 = 101, exactly where the walk stops). Each trio is {class-id getter, FUN_017dbec0 forwarder, deleting dtor}; the first dtor FUN_0194f330 (part_00219.c:8880-8890) installs PTR_LAB_026834a0. There is no boundary candidate because the next registry vtable is 0x02717758 (UIVideoContext), 0xBA8 bytes away (UI_HUD-084).
Ctor FUN_01a41290 (part_00231.c:5300-5330): base FUN_0127b740 (the same menu-page base as CraftingMenuFireComponent, UI_HUD-017), own vtable, +0xE8 = &DAT_04dd5f8c, +0xDC = +0xE0 = 0, byte +0xE4 = 0, then the page-name object at +0x48 is replaced by the refcounted literal "INVENTORY" (FUN_00407a00 with default &DAT_01e3e570). So this class is a menu page, not a HUD widget, and it has no +0x34 HUD slot index. Slot shape: [0]=FUN_01A3A550 dtor, [1]=FUN_009f0ab0, [2]=FUN_01a1d860 (the shared clone thunk CraftingMenuFireComponent also uses), [3]=FUN_01a28460 = FUN_00a38120(PTR_DAT_02a6f668) + FUN_0123a4f0, [5]=FUN_01a1d850 which returns PTR_DAT_02a6f668 (the same descriptor [3] allocates from), [7]=0x014E67B0, [21]=FUN_01a41320, [29]=FUN_01a526a0, [53]=FUN_01a414a0, [54]=FUN_01a1d8f0, [55]=FUN_01a614a0, [62]=FUN_01a1d870 (returns param != 0), [65]=FUN_01a5cf10, [66]=FUN_01a591d0, [69]=FUN_01a4b420; the ten record triples at 71+ are installed outside the ctor, which is the same open registration question as for the FireComponent family (UI_HUD-085).

## Class notes (wave 7)
> Wave 7 covered the menu families rather than the HUD widgets. Two structural results: the menu-page
> hierarchy is MenuPageManagerComponent (0x026DB570, 50 slots) -> unnamed online base (0x026A6040, 56 slots)
> -> the store/leaderboard pages (56 slots), while a second family FUN_0112f2b0 -> MenuBaseFireComponent
> (0x026B2C60, 51 slots) is the base of 13 menu pages. Table lengths here come from a raw dword read of the
> exe at each table (dump script in the verification log) plus the next head, not from the vt.py walk.

### Class MenuPageManagerComponent (base, re-read for the family)
vtable 0x026DB570 (registry: `MenuPageManagerComponent`, classid 0D61DFE1), **50 slots** -- the walk ends at a
zero dword immediately after slot 49, so no boundary search is needed. Ctor FUN_01617410 (part_00184.c:14077-14111):
FUN_007fc660, own vtable, +0x34 = &PTR_LAB_026DA7D4, +0x38 = 0, +0x3C = 0, FUN_00a062a0(0), +0x48 = 0 then
replaced by the refcounted literal "UNKNOWN_MENU_PAGE" (FUN_00407a00 with default &DAT_01e3e570), +0x4C = 0, and
finally +0x38 = this / +0x3C = FUN_015ca780, i.e. the record at +0x34 is {interface, self, callback}. Note that
**+0x34 here is an interface pointer, not a HUD slot index** (UI_HUD-106). Dtor FUN_016174b0 (14116-14124).
Overrides vs 0x026DB570 in the derived pages: [2] read, [3] clone, [5] descriptor getter, [15] record append,
[18] tick, [29]/[30] init/unload, [46]/[48] predicates.

### Class LeaderboardMenuFireComponent
vtable 0x02704518 (400D01DC), **56 slots**. vt.py walks 61 because the table is followed by a UTF-16 string; the
raw dwords at 0x02704518 are 56 code pointers and the next dword at 0x027045F8 is 0x00780074 = 't','x' of
"txtResetIn..." (UI_HUD-091). Base = the 56-slot online menu 0x026A6040 via FUN_0125eb00, so 56 is also the
minimum possible length. Ctor FUN_019110d0 (part_00216.c:14890-14948): FUN_0125eb00, own vtable, +0xA0..+0xAC = 0,
byte +0xB0 = 0, FUN_009b4810, +0x108..+0x11C = 0, byte +0x120 = 0, +0x124 = 0, +0x12C = &PTR_LAB_02703930,
+0x134 = 0, FUN_00a35080, FUN_0078c550, +0x154 = 0, +0x158/+0x15C/+0x160 = 0, two FUN_00a062a0(0), FUN_01b06350,
+0x180 = &PTR_FUN_02703244, +0x1B4/+0x1B8 = 0, byte +0x128 = 0, u16 +0xF8 = 0, byte +0x100 = 0, +0xFC = 0,
byte +0x138 = 0, +0x164 = 0, +0x178..+0x17C = 0, +0x1BC = 0xFFFFFFFF, byte +0x1C0 = 0, then the record
+0x130 = this and +0x134 = &LAB_018EA3C0, +0x154 = 0x018F4610, +0x15C/+0x160 = index / FUN_0162c0d0,
+0xAC = 1, +0xA8 = (byte +0x128 != 0).
Dtor body FUN_0190c4e0 (10893-10917): own vtable, +0x180 = &PTR_FUN_02703244, FUN_01b06380, release the two
(pair +0x170 flags +0x174) and (+0x168 flags +0x16C) refcounted pointers when bit 15 of the flags dword is clear,
FUN_00799530, FUN_00a351b0, +0x12C = &PTR_LAB_0268BEAC, FUN_009b37f0, FUN_01247580.
Slot map (non-trivial only): [0]=FUN_019112A0 deleting dtor -> FUN_0190c4e0; [2]=FUN_019FC230 empty (the class
disables the base stream read); [3]=FUN_018f44b0 clone, FUN_00a38120(PTR_PTR_02a2d074) + FUN_01247550 base clone,
copies +0xA0, +0xA4, +0xA8, byte +0xB0, +0xAC; [5]=FUN_018ea260 returns PTR_PTR_02a2d074 (same descriptor as [3],
E5 trio); [7]=FUN_018f4520 = thunk_FUN_007f37b0, release Flash handle +0xFC through FUN_007fa170, FUN_00a30240,
indirect jump through (*[+0x144])+0x1C; [17]=FUN_018ea2a0 = FUN_007ffa60, (*[*[+0x180]+0x20])(1), FUN_00977ec0,
FUN_00777360, FUN_0078c570(this+0x12C) = **withdraw the +0x12C record**; [18]=FUN_019185e0 (121 lines, not
analysed); [21]=FUN_0134d460; [24]=FUN_019071a0; [29]=FUN_01918240 (121 lines, not analysed);
[30]=FUN_018ea270 = FUN_007f7760, **FUN_00796370(this+0x12C)**, FUN_00977ec0, FUN_00777350; [38]=FUN_019038e0;
[50]=FUN_019169e0 = the "connect" routine: byte +0xF8 = 0, Flash event L"onConnectionSuccess" through
FUN_00801690, +0xAC = 1, byte +0xB0 = 0, +0xA8 = (byte +0x128 != 0), FUN_01903860, byte +0x138 = 1, release
+0xFC, then if +0x1BC != -1 call FUN_0117fe20(L"directLinkFromAFS", +0x1BC) and return, else FUN_014e5470 and a
FUN_00a09b60 append to a 4-byte vector at that object's +0x8C; [51]=FUN_018ea2e0, [52]=FUN_018ea310,
[53]=0x00FFF450, [54]=FUN_018ea300 (none in the corpus). Trivial/shared: [1]=FUN_009f0ab0, [4]/[8]/[9]/[11]
=FUN_01243a70, [6]/[12]=FUN_006c7780, [10]/[46]/[48]=FUN_0169eb60, [13]/[40]/[42]/[49]=FUN_017591a0,
[16]/[36]/[37]/[41]/[43]/[55]=FUN_01426100, [19]/[33]-[35] shared base Flash helpers.
Layout: base 0x026A6040 fields up to +0x7C, then +0xA0 u32, +0xA4 u32, +0xA8 u32, +0xAC u32, byte +0xB0,
+0xF8 byte, +0xFC Flash handle, +0x128 byte, +0x12C/+0x130/+0x134 record, +0x138 byte, +0x144 object ptr,
+0x154/+0x158, +0x15C index, +0x160 callback, +0x164, +0x168/+0x16C and +0x170/+0x174 (pointer, flags) pairs,
+0x178..+0x17C, +0x180 static table ptr, +0x1B4/+0x1B8, +0x1BC u32 (index, -1 = none), byte +0x1C0.
Owner: one static caller of the ctor, FUN_01912920 (a factory wrapper); no owner chain beyond that.

### Class MarketplaceMenuComponent
vtable 0x026B6498 (D8E1022A), **56 slots** -- 56 code pointers then 0x00650073 = 's','e' of the UTF-16
"setItemImage" at 0x026B6578 (UI_HUD-093). Ctor FUN_01385980 (part_00155.c:4182-4265): FUN_0125eb00, own vtable,
+0xA4 = 0, FUN_013015d0, FUN_0126bb30, FUN_00a35080, +0x1B0 = &DAT_04dd5f8c, FUN_0078c550, then the four records
+0x1C4 = &PTR_LAB_026B5B78, +0x1D0 = &PTR_LAB_026B5B84, +0x1DC = &PTR_LAB_026B5B90, +0x1E8 = &PTR_LAB_026B5B9C
with self and callback all left 0; two 0x20-byte intrusive sentinels from FUN_00f1903a at +0x1F8 and +0x208
(each {next, prev, ?, ..., +0x1C = 1, +0x1D = 1}), +0x20C = 0, +0x214 = 0; page name replaced by the
refcounted literal "DLC_STORE"; +0xAC = +0xB0 = 0xFFFFFFFF, +0xA0 = +0xA8 = 0, byte +0x1AC = 0, u16 +0xB4 = 0,
u16 +0x218 = 0.
Slot 30 FUN_0138c170 (8970-9046) is the init (UI_HUD-094): pushes seven Flash variables through own slot 19
(vtable+0x4C), then fills and registers the four records (+0x1C8/FUN_0138bc20, +0x1EC/&LAB_0135a4b0,
+0x1D4/FUN_0138bff0, +0x1E0/FUN_01385dc0, registration order +0x1C4, +0x1E8, +0x1D0, +0x1DC), then two
FUN_01b99a70(this+0x2E, this, FUN_0138bc90, 0) and (this+0x33, this, FUN_0138bd20, 0) subscriptions.
Slot 18 FUN_0138bea0 (8841-8895) is the frame tick over base state +8 (2/3) with sub-states +0xA8 (0..4) and
+0xA0 (0..4); slot 50 FUN_01385e10 (4385-4413) is the product/trailer teardown (UI_HUD-095).
Other overrides: [0]=FUN_01387CF0, [2]=FUN_019FC230 empty, [3]=FUN_0135a3e0 (FUN_00a38120(PTR_DAT_02933854) +
FUN_01247550, copies nothing), [5]=FUN_0134D420 returns PTR_DAT_02933854, [7]=FUN_0134D430 = thunk_FUN_007f37b0 +
FUN_00a30240 + indirect jump through (*[+0x1B4])+0x1C, [17]=FUN_0138BE00, [21]=FUN_0134d460, [23]=FUN_0134d480,
[24]=FUN_0136ae60, [29]=FUN_01382ba0, [48]=FUN_017591a0 (base has FUN_0169eb60), [51]=FUN_0135a550,
[52]=FUN_0135a450, [53]=0x0135A410, [54]=FUN_0134d490 (last two not in the corpus).
Owner: one static caller FUN_01387ce0.

### Class MatrixFroggerMenuFireComponent
vtable 0x02692058 (146DD260), **50 slots** -- boundary +0xC8 -> 0x02692120 whose slot-0 dtor FUN_0108d410
(part_00123.c:2364-2382) installs 0x02692120, and the descriptor-getter boundary also says 50 (UI_HUD-096).
It derives **directly from MenuPageManagerComponent** (ctor FUN_01617410), not from the 56-slot online base, so
50 is exactly the base length with no added virtuals. Ctor FUN_0108d2d0 (part_00123.c:2276-2311): FUN_01617410,
own vtable, byte +0x50 = 0, +0x54 = &PTR_LAB_026916D0, +0x58 = self, +0x5C = FUN_0105d2e0, +0x68 = &DAT_04dd5f8c,
FUN_017f2c20, then the page-name object at +0x48 replaced by the refcounted literal
"PRESENT_DAY_MATRIXFROGGER_MINIGAME". Dtor chain FUN_0108d370 (2316-2324) -> FUN_01081040 (part_00122.c:17537-17564):
own vtable, FUN_017ecd80, release the +0x68 refcounted object, free +0x60 when bit 15 of the flags dword +0x64 is
clear, +0x54 = &PTR_LAB_026907FC (parent interface of the +0x54 record), FUN_01613860.
Overrides (10): [0]=FUN_0108D370, [2]=FUN_019A9FE0 (FUN_01a1d660 base read then exactly **1 byte into +0x50**),
[3]=FUN_01053be0 (FUN_00a38120(PTR_PTR_028b2fd0) + FUN_015d6e40, copies byte +0x50), [5]=0x01046CD0 not in corpus,
[7]=0x019A2000 not in corpus, [15]=FUN_01072260, [18]=0x01046CE0 not in corpus, [24]=FUN_010924f0,
[29]=FUN_0109f890, [30]=FUN_010A0FB0 (pushes "GetConfiguration" and "SetSuccess" through slot 19, then
FUN_007f7760; note it does **not** call FUN_00796370). All other 40 slots are the MenuPageManagerComponent
pointers verbatim.
Layout: whole own payload is byte +0x50; the record sits at +0x54/+0x58/+0x5C; +0x60/+0x64 (pointer, flags) pair;
+0x68 refcounted object. Owner: one static caller FUN_010924b0.

### Class MenuBaseFireComponent
vtable 0x026B2C60 (DEC0EC29), **51 slots** -- slots 0..49 are the 50-slot table 0x02697C78 of its base
(FUN_0112f2b0, same base as GenericPopupMenu), the class adds exactly one slot [50] = FUN_0169eb60 (ret 1), and
UTF-16 text starts at 0x026B2D2C (UI_HUD-097). Ctor FUN_01345320 (part_00151.c:20719-20735): FUN_0112f2b0, own
vtable, byte +0x4C = 0, +0x50 = 0, FUN_00a062a0(0), +0x5C = &PTR_LAB_026B2374, +0x68 = 0, +0x6C = 0, +0x60 = self,
+0x64 = FUN_0131d020. Dtor FUN_01345360 (20740-20748) -> FUN_013438b0. Clone FUN_0131cff0 (part_00150.c:768-776) =
FUN_00a38120(PTR_DAT_02923c88) + FUN_0111de60 base clone. **This is a base class: 13 functions call FUN_01345320**
(UI_HUD-098). Slot map: [15]=FUN_01330E60 = FUN_007f7680 + append this+0x5C to the caller's vector;
[18]=FUN_0133FFC0 = FUN_01115fd0 + FUN_0133b460; [20]=FUN_01134be0; [22]=FUN_01139db0; [29]=FUN_0133FE20 (unload,
UI_HUD-099); [30]=FUN_0133B340 (tick, selects into +0x68, UI_HUD-099); [46]=0x01134C50 not in the corpus; [48]=FUN_006c7780.
Layout: +0x24 refcounted object, +0x38 u32 base state (3/4 = inactive branch), byte +0x4C, +0x50 pointer,
+0x54 container (flags +0x58, u16 count +0x5A), +0x5C/+0x60/+0x64 record, +0x68 and +0x6C pointers.
**The 13 direct subclasses (wave 8, UI_HUD-107/108)** -- each is `FUN_01345320(); *this = own table`:

| ctor | own table | class | size | record |
|---|---|---|---|---|
| FUN_00fd1490 | 0x02687F90 | FleetMetagameFireComponent | 0x70 | 0x0289B7C8 |
| FUN_010b8320 | 0x026948A8 | PauseComponent | 0x70 | 0x028C2FF8 |
| FUN_0112f3d0 | 0x02697818 | PausePresentComponent | 0x7C | 0x028CB788 |
| FUN_011f9d70 | 0x026A2528 | (unnamed, no record) | - | - |
| FUN_01299130 | 0x026A8D68 | MissionEndMenuFireComponent | 0x98 | 0x02909F90 (factory = forwarding ctor FUN_0129d3a0) |
| FUN_013ca5a0 | 0x026BA790 | (unnamed, no record) | - | - |
| FUN_014b5ce0 | 0x026CACC0 | PauseHackingFireComponent | 0x70 | 0x02987500 |
| FUN_016abc40 | 0x026E4AC0 | (unnamed, no record) | - | - |
| FUN_018761c0 | 0x026FA068 | (unnamed, no record) | - | - |
| FUN_0194c330 | 0x02708450 | NoPauseCommunicatorFireComponent | 0x70 | 0x02A41838 |
| FUN_01985210 | 0x0270AAD0 | MaroonFireComponent | 0x70 | 0x02A4B028 |
| FUN_01b96680 | 0x02721A88 | (unnamed, no record) | - | - |
| FUN_01c20070 | 0x027285E8 | (unnamed, no record) | - | - |

### Class MenuCameraComponent
vtable 0x026DD810 (B2F3B01D), **44 slots** -- base 0x01E66E98 is also 44 slots (walk stops at a zero dword) and
UTF-16 "closeMenu" starts at 0x026DD8C0, so the derived table cannot be longer (UI_HUD-100). Ctor FUN_016349a0
(part_00185.c:7595-7602): FUN_00717cd0 (base ctor, installs 0x01E66E98 and sets the flag dword +4), own vtable,
+0xC = 0. Dtor FUN_016349c0 (7607-7618): own vtable, FUN_0070e5b0, optional free. Clone FUN_016349f0 (7623-7631) =
FUN_00a38120(PTR_PTR_029bb284) + FUN_00717d40 base clone. Slot map: [2]=FUN_01046370 -> FUN_00717c70 base read;
[7]=0x00408BA0 not in corpus; [14]=FUN_01243a70 empty; [15]=FUN_004092c0 forwards to own vtable+0x38 (= slot 14);
[17]=FUN_00aec440 returns 0xFFFFFFFF; [21]=FUN_007145c0 (param 0 or 2 -> base virtual +0xA8 with the
(this[1] and 0x04000000) != 0 flag); [23]=FUN_00714050 (same call, unconditional); [35]=FUN_009ed490 returns 0;
[36]/[37] not in corpus. Layout: base 0x01E66E98 (refcount + flag dword +4, virtual at +0xA8 = slot 42) plus a
single u32 +0xC. Owner: 0 static callers (E1 reflection creation).

### Class MenuCommandCameraMove
vtable 0x026C7638 (25B75008), **12 slots** -- boundary +0x30 -> 0x026C7668 whose slot-0 dtor FUN_014780d0
(part_00167.c:361-372) installs 0x026C7668, and the descriptor-getter boundary agrees at 12 (UI_HUD-101). The
following dwords belong to a run of five small command tables: 0x026C7668/0x026C7688/0x026C76A8/0x026C76C8 are
8-slot tables (each {dtor FUN_014780d0, empty, empty, a distinct clone 0x01477FC0/0x01478030/0x01478080/0x01478100,
empty, a distinct descriptor getter 0x0146A9D0/0x0146AA50/0x0146AA80/0x0146AAB0, ret 0, empty}) and 0x026C76E8 is a
10-slot event-style table whose dtor is FUN_014783b0. Ctor FUN_01477f00 (221-231): FUN_016b62c0 (base table
0x026E6278), own vtable, +0x10 = &DAT_04dd5f8c, byte +0x14 = 1. Dtor FUN_01477f20 (236-259): own vtable, release
the +0x10 refcounted object, FUN_016b62e0 base dtor. Clone FUN_01477f70 (264-275): FUN_00a38120(PTR_PTR_0297a250)
+ FUN_016e6260 + FUN_00a2b760(dst+0x10, this+0x10, 0) + byte +0x14. Slot map: [2]=FUN_01a75130,
[3]=FUN_01477f70, [5]=0x0146A9C0 (not in corpus, descriptor getter), [7]=0x006DDA60, [8]=0x0149CF30,
[9]=0x01A75150, [10]=FUN_0149d150, [11]=FUN_01426100 (0x006DDA60/0x0149CF30/0x01A75150 not in the corpus).
Layout: base 0x026E6278 fields, +0x10 refcounted 8-byte object, byte +0x14 = 1. Owner: 0 static callers.

### Class Menu3DCameraData
vtable 0x026CB49C (3D451123), **8 slots** -- the raw dwords show 8 code pointers, then the float 0x3F7FBE77 at
+0x20, then two 3-dword delegate trios 0x026CB4BC {0x014AD320 id getter, 0x017DBEC0 forwarder, 0x014BB1C0 dtor}
and 0x026CB4C8, so 8 is proven by content, not by a zero dword alone (UI_HUD-102). Ctor FUN_014baab0
(part_00170.c:292-351): no base ctor, own vtable, lazily builds a 16-float identity matrix in globals
DAT_02abe5a0..DAT_02abe5dc and copies it into +0x10..+0x4C, then +0x50 = 0, byte +0x54 = 0. Dtor FUN_014c2410
(6965-6984): own vtable, release +0x50, FUN_00a1c980. Slot map: [0]=FUN_014C2410, [2]=FUN_014b5750 (stream read:
FUN_009f8900(this+0x50, PTR_PTR_02984834), then 0x41 bytes minimum, FUN_004090d0(this+0x10) for the 4x4 matrix, then
one byte into +0x54), [3]=FUN_014cc220 clone (FUN_00a38120(PTR_PTR_029848a0) + FUN_00a2b630 + FUN_01426100, copies
the +0x50 object with FUN_00406a40, the 16 floats and byte +0x54), [5]=FUN_014acb30 returns PTR_PTR_029848a0
(same descriptor as [3]), [6]=ret 0, [1]/[4]/[7]=empty. Owner: one static caller FUN_014c2400.

### Class Menu3DFXData
vtable 0x0270842C (C761139C), **8 slots** -- the raw dwords are 8 code pointers then a literal 0x00000000 at +0x20,
then a delegate trio {0x0194C360, 0x009F0AB0, 0x0194C360-family} (UI_HUD-103). Ctor FUN_0194c280
(part_00219.c:5663-5669) stores the table into its explicit parameter and calls FUN_007a0620, which installs a
**21-slot** base table 0x01E6D958 -- the two lengths are incompatible with a single inheritance chain, so either the
callee ECX is a different (embedded) object or this 8-dword run is not the live table; recorded as an open
question rather than resolved. Dtor FUN_0194c2a0 (5674-5686): own vtable, FUN_0079df70, FUN_00a1c980. Slot map:
[2]=FUN_01945330 (FUN_009fba00(this+4, PTR_PTR_02a3fd50) = stream read into the +4 container), [3]=FUN_0194c2e0
clone (FUN_00a38120(PTR_PTR_02a3fd54) + FUN_00a2b630 + FUN_01426100 + FUN_00a27530(dst+4, src+4, param)),
[5]=0x01945350 (not in corpus, expected descriptor getter), [6]=ret 0, [7]=FUN_01800fc0 = indirect call through
(*[+4])+0x1C, i.e. this class forwards slot 7 to a virtual on its +4 object. Owner: 0 static callers.
**RESOLVED 2026-10-27 (UI_HUD-111):** the ctor disassembles to `mov eax,[ebp+8]; mov [eax],0x270842c;
lea ecx,[eax+4]; jmp 0x7a0620` -- the 21-slot table 0x01E6D958 is installed on the **embedded sub-object at +4**,
not on this object, and the dtor mirrors it with `lea ecx,[esi+4]; call 0x79df70`. Record size 0x28 =
4 (own vfptr) + 0x24 (sub-object). So 8 and 21 are both correct lengths of different vfptrs.

### Class Menu3DManager
vtable 0x0269200C (4578ACF6), **14 slots** -- UTF-16 "Default..." starts at 0x02692044 (slot 14 = 0x00650044
= 'D','e') (UI_HUD-104). Ctor FUN_0108ca90 (part_00123.c:1794-1811): no base ctor, +4 = 0, own vtable,
+8 = &DAT_04dd5f8c, four FUN_00a062a0(0), byte +0x1C = 0 then = 1, +0x30 = 0. Dtor FUN_0108caf0 (1816-1824) ->
FUN_010807e0 (part_00122.c:17065). Slot map: [2]=FUN_01069740 (stream read: FUN_009fc0b0(tag 0x20bd7acc, +8,
PTR_PTR_028b2ee0), FUN_00623190(+0xC, PTR_PTR_028b2ee8) plus per-element FUN_009fc0b0(tag 0xe2b70e50), resize
FUN_0040e330 of the 4-byte vector at +0x14 with count u16 +0x1A and per-element FUN_009fdb00, then one byte into
+0x1C); [3]=FUN_0108cb20 clone (FUN_00a38120(PTR_PTR_028b2e5c) + FUN_009f0b10, copies +8, +0xC count +0x12, +0x14
count +0x1A, byte +0x1C); [5]=0x01046C10 not in corpus; [7]=FUN_01092250 reset (release +8 and restore the
&DAT_04dd5f8c sentinel, free the +0xC array when bit 14 of the flags dword +0x10 is clear, u16 +0x12 = 0, call
virtual +0x1C on every element of the +0x14 vector, then FUN_009f2eb0, FUN_0108cbd0, FUN_0108d4f0(1)).
Layout: +4 u32, +8 refcounted object, +0xC container A (count +0x12, flags +0x10), +0x14 container B (count +0x1A,
flags +0x18), byte +0x1C flag = 1, +0x30 u32. Owner: one static caller FUN_01092240.

### Class Menu3DManagerDLCAddon
vtable 0x02684638 (DA99C195), **18 slots** -- UTF-16 "OnAcceptLegalOptIn" starts at 0x02684680 (slot 18 =
0x006E004F = 'O','n') (UI_HUD-105). Ctor FUN_00fb3090 (part_00112.c:7127-7134): FUN_004f4370, own vtable,
one FUN_00a062a0(0) -- no other own write. Dtor FUN_00fa9d70 (190-207): own vtable, free the +0xC array
(FUN_0042eab0 over data..data+count*4) when bit 14 of the flags dword +0x10 is clear, release the pointer when
bit 15 is clear, FUN_004f07a0 base dtor. Slot map: [2]=FUN_00f8f5d0 (FUN_004f0760 base read, FUN_00623190(+0xC,
PTR_PTR_0288d5ac) plus per-element FUN_009fc0b0(tag 0xe2b70e50)); [3]=FUN_00fa9d10 clone (FUN_00a38120(
PTR_PTR_0288d5d0) + FUN_004ee2d0, copies the +0xC array); [5]=0x00F72C20 (not in corpus, descriptor getter);
[7]=FUN_016d7860 clear (free the array, u16 +0x12 = 0, thunk_FUN_009f2eb0); [15]=FUN_00fa9de0 append-all (copies
every element of this +0xC array into another manager's container and increments the refcount at element+8);
[16]=0x00FA9E90 not in corpus. Layout: one container at +0xC (pointer +0xC, flags +0x10, u16 count +0x12) of
refcounted objects. Owner: 0 static callers.

### Class MenuManager
vtable 0x0268D2E8 (99712CA9), **24 slots** -- vt.py walks 26 and slots 24/25 read 0x00620041 / 0x0072006F, the
UTF-16 start of a name at 0x0268D348, so 24 is proven by content (UI_HUD-112). Record 0x028A8048: parent
EED18A51 (UniverseComponent), size 0xC50, factory 0x01040A30 (not in the corpus and not in
vt_gap_functions.tsv). Slot map: [0]=FUN_01040300 dtor -> FUN_0103ef60, [2]=FUN_01037810 the stream read,
[3]=FUN_01040a40 the clone, [7]=FUN_0100ecc0 reset (calls virtual +0x1C on +0xBC4 and the handles at
+8/+0xC/+0x10/+0x14/+0x18, then releases +0x80/+0x84/+0x408/+0x40C), [14]=FUN_01034ac0 the initialiser,
[15]=FUN_01426100 empty, [16]=FUN_01037e10 (FUN_01344fb0 + FUN_01028020 + FUN_01037d20, byte +0xB33 = 1, byte
+0xC44 = 0), [20]=FUN_00fff5c0 unregister, [22]=FUN_01030ca0 handle test, [23]=FUN_01030e70 frame tick,
[5]=0x00FFF5B0 not in corpus.
**Slot 14 FUN_01034ac0** is the system hook-up: DAT_04de4d34 = this; a (function,object) pair at +0xBA8 via
FUN_0065c570; then five delegate records, each `{at +0xB7C: iface, +0xB80: this, +0xB84: callback}` registered
by FUN_007963d0 -- FUN_01019070, &LAB_00fff690, FUN_01028260, FUN_01028170, FUN_01031320; then FUN_0082b470(+0x420).
**Slot 23 FUN_01030e70** is the menu frame tick: early-out on FUN_0060f440 + handle +0xBF8 == empty + byte
+0xB78; a cursor/"translate menu" request block +0xC18/+0xC1C (target) against +0xC10/+0x14 and +0x140-style
shadow at +0xC20/+0xC24 with byte +0xC28; menu-open state +0xC34 (0/1) cross-checked against the player object
from FUN_0054d4d0/FUN_0070e810 with a 0.0005 float dead-zone at +0xE0; then virtual +0x48 on the local player
handle +0xBF8 and on +8/+0x10/+0xB98/+0x18; sets the global DAT_04dd9910 = (handle +0xBB8 != empty).
**Slot 2 field map** (from the stream read): containers at +0xC, +0x14, +0x1C, +0x20, +0x24, +0x28 (u16 count
+0x2E), +0x30 (count +0x36), +0x38 (count +0x3E), +0x410 (count +0x416), +0x418 (count +0x41E), +0x420
(count +0x426), +0x5C (count +0x6A), +0xB28 (count +0xB2E); named blocks (tag, offset) 0xe9bc901c/+0x5C,
0x989dc6b2/+0x70, 0x7c00f6af/+0x74, 0x1756b2ba/+0x78, 0xfbb63e47/+0x7C; handles +0x80, +0x84 (tag
0x824a23ba), +0x408 (tag 0xea58e7b5) and **+0x40C (tag 0x4578acf6 = Menu3DManager's class id)**; byte +0xB33.
Owner: it is a UniverseComponent, created by the universe component factory (0 static callers, E1).

### Class MenuPageComponent
vtable 0x026D68C0 (DDD48BB7), **44 slots** -- the boundary candidate +0xB0 lands on table 0x026D6970 whose slot 0
FUN_01599700 installs it, and the descriptor-getter boundary also says 44; slots 44..56 in the raw walk are that
neighbour's slots (UI_HUD-113). Record 0x029AA380: parent CB0F23F4 (unnamed), size 0x34, factory 0x0159F520
(absent from the corpus and from vt_gap_functions.tsv). Dtor FUN_015994b0 (part_00179.c:5222-5246) = own table,
FUN_0044b170 (installs 0x01E41F90), release +0xC, FUN_0070e5b0 (installs 0x01E66E98), optional free -- two base
dtors, so the object has two base chains. Clone FUN_015937b0 (part_00178.c:12175-12186) =
FUN_00a38120(PTR_PTR_029a55bc) + **FUN_00717d40**, the clone of the 0x01E66E98 base that MenuCameraComponent also
uses, then copies bytes +0x10/+0x11; slot 5 FUN_015887f0 returns the same descriptor.
Overrides: [2]=FUN_01046370 (FUN_00717c70 base read), [7]=FUN_01599510 (FUN_005ea110(this+0x14,5,0), clears
DAT_02abe588+0x1EC when byte +0x10, calls virtual +0x1C of +0x14), [14]=FUN_0159f4b0 (appends the constant
**0x27** to the caller's vector), [37]=FUN_015b2b80 (FUN_015abcf0(0) then release +0xC to &DAT_04dd5f8c),
[41]=FUN_01599570 (the +0x14/+0x10 half of slot 7 without the virtual call). Everything else is the 0x01E66E98
base (empty FUN_01243A70, FUN_01426100, FUN_006C7780, FUN_0169EB60, FUN_017591A0, FUN_009ed490, FUN_00aec440).
Layout: base 0x01E66E98 fields, +0xC refcounted handle, bytes +0x10/+0x11, +0x14 interface, +0x18 container.
Owner: 0 static callers (reflection, E1).

### Class MenuPageManagerComponentExtraData
vtable 0x026D9714 (B88CF81A), **14 slots** -- slots 14..21 read as UTF-16 "id","ps","la","Py","re","ss","St","ar",
i.e. the string 0x026D9738 starts at slot 14 (UI_HUD-114). Record 0x029B5558: parent 8E8C833F (unnamed), size
0xC, factory 0x015D6EB0 (absent from the corpus and from vt_gap_functions.tsv). Dtor FUN_015d6ed0
(part_00182.c:1675-1686) = own table + FUN_007efb30 + optional free. Slot map: [2]=FUN_015d6e70 stream read
(FUN_01426140 base read, then exactly one byte into +8), [3]=FUN_015d6f00 clone (FUN_00a38120(PTR_PTR_029b1024)
+ FUN_014e6c60 + copy byte +8), [5]=FUN_015ca7b0 descriptor getter returning PTR_PTR_029b1024, [7]=0x00408BA0 not
in the corpus. Everything is inherited/defaulted: the whole own payload is **one byte at +8**.
Owner: 0 static callers. It is the extra "is the manager ...?" flag attached to a MenuPageManagerComponent.

### Class MinigameMenuSetBettingInfoEventSeed
vtable 0x02688AB4 (126C94BD), **13 slots** -- vt.py walks 200 because 0x02688AB4 heads a run of fifteen
contiguous 0x34-byte event-seed tables (0x02688AE8, 0x02688B10, ... each starting with its own dtor), so the
first boundary (+0x34) and the descriptor-getter boundary (+0x34) agree on 13 (UI_HUD-115). Record
0x0289D708: parent 3AE012B2 (no name), size 0x14, factory 0x00FD4710 (absent from the corpus). Ctor = base ctor
FUN_0073e520 + own table only, i.e. **no field beyond the seed base**. Slot map: [0]=FUN_00fd4730 dtor ->
FUN_0073e520, [2]=FUN_00752930 (base read FUN_00738600), [3]=FUN_00fd4760 clone
(FUN_00a38120(PTR_DAT_02897c5c) + FUN_00743070), [5]=0x00FC8B20 descriptor getter, [8]=FUN_00fc8d30 (pushes the
value into the script context via FUN_007431e0), [18]=FUN_00fc8b30 returns PTR_PTR_02897ccc.
Owner: 0 static callers (reflection, E1). Named for the minigame betting info (dice/bowls family).

### Class NewsMenuComponent
vtable 0x026DE7D0 (E8525113), **56 slots** -- same shape as LeaderboardMenuFireComponent, i.e. the unnamed
FA1947F1 panel base; record 0x029BDB30 size 0x1C0, factory 0x0165D0B0 = FUN_0165a100. Dtor FUN_0165a190
(part_00187.c:3201-3213) = own table + FUN_01658f50 + FUN_01247580 + optional free. Slot map (own overrides):
[5]=FUN_0162ba20 descriptor getter (PTR_DAT_029bb288), [14]=FUN_014043f0, [15]=FUN_0125ebf0 (the panel container
append shared with Leaderboard/PersonalStats), [17]/[20]/[22]=the shared Flash setters FUN_007ffa60 /
FUN_007ffa90 / FUN_007f77b0, [18]=FUN_0165d0c0 tick, [21]=FUN_0162ba30, [24]=FUN_019c5dd0, [25]/[26]=FUN_00804c40
/ FUN_00804cc0, [27]/[28]=FUN_007fa4f0 / FUN_007fa550, [29]=FUN_01634a50, [30]=FUN_01655e90, [31]=FUN_005ab080,
[32]=FUN_008016c0, [33..35]=FUN_007f7830/7880/78d0 (4-arg Flash calls).
**Slot 18 FUN_0165d0c0** = online-mode state machine: only when +0x28 != 0 and +8 is 2 or 3; +0xA0 == 2 -> when
DAT_04dd3024 virtual +0x30 returns true set +0xA0 = 3; +0xA0 == 3 -> on the same test call FUN_0165a1d0, push
L"startOnlineMode" (FUN_00801690), set +0xA0 = 4. **Slot 30 FUN_01655e90** pushes L"NewsConnectOnline" and
L"ShowInStore" through vtable+0x4C (slot 19). Owner: 0 static callers (reflection, E1).

### Class OptionsMenuFireComponent
vtable 0x026F06D0 (58237AFA), **56 slots**, record 0x029EACE8 parent 0D61DFE1 (MenuPageManagerComponent), size
0x160, factory 0x01771170 = FUN_0176da00. Dtor FUN_01763050 (part_00197.c:7078-7091) = own table + FUN_01264bf0
+ FUN_014f7b90 + FUN_01613860 + optional free (three base dtors). Own overrides: [5]=0x01759DD0 (not in corpus,
descriptor getter), [7]=0x019A2000 (not in corpus), [15]=FUN_01935850, [18]=FUN_0177e550 tick, [21]=FUN_015ca720,
[23]=FUN_01759de0, [24]=FUN_01771180, [29]=FUN_0177d650, [30]=FUN_0177f760. The rest of the 56 slots are the
MenuPageManagerComponent/panel defaults (identical addresses: FUN_013ddc00 [2], FUN_014043f0 [14], FUN_007ffa60
[17], FUN_007f3820 [19], FUN_00804c40/CC0 [25]/[26], FUN_007fa4f0/A550 [27]/[28], FUN_005ab080 [31], ...).
**Slot 24 FUN_01771180** enters the page: FUN_015f7950(param), byte +0x130 = 1, FUN_014e6300(+0x158) when
DAT_04deeddc != -0x20, FUN_0176a8e0(1), then raises the named event **L"MENU_OPTIONS_EXIT"** via
FUN_012decd0(name, FUN_01116460(), *(this+0x4C)). **Slot 29 FUN_0177d650** sets +100 (0x64) = 0, pushes
"setMenu"."menuRoot" when FUN_01601730, then runs 12 refreshers. **Slot 30 FUN_0177f760** pushes
L"restoreDefaultOption" through vtable+0x4C then 7 refreshers. **Slot 18 FUN_0177e550** is the cursor/focus tick
(block +0x138..+0x150, sound 0x461b3 via FUN_007fae70, then the +0x64 object).
Owner: 0 static callers (reflection, E1); host id 0x58237AFA is not among the 22 emitter page ids, so it is
reached from the pause/options menu tree rather than from a direct request.

### Class PauseRootMenuFireComponent
vtable 0x02684078 (62B3274F), **56 slots**, record 0x02891658 parent 0D61DFE1 (MenuPageManagerComponent), size
0x88, factory 0x00FAA290 = FUN_00f9f7a0. Dtor FUN_00f9f850 (part_00111.c:9034-9042) = FUN_00f96b60 + optional
free. Own overrides: [3]=FUN_00f810c0 clone (base clone FUN_01247550 family), [5]=FUN_00f73670 descriptor getter,
[7]=0x019A2000 (not in corpus), [14]=FUN_014043f0, [15]=FUN_01407d50, [18]=FUN_00fc1580 tick, [20]=FUN_00f96be0,
[21]=FUN_015ca720, [23]=FUN_007efad0, [24]=FUN_00fb10f0, [29]=FUN_00fc09e0, [30]=FUN_00fc3ad0.
**Slot 29 FUN_00fc09e0** builds the pause root: u32 +0x60 = 0x18, FUN_015ca750() gate, then pushes
"setMenu"."menuRoot" (FUN_0059e9c0) and L"addCommand" / L"RESUME" with localised string id 0x6b75d
(FUN_007f1ba0 then FUN_00fb25d0), continuing with the rest of the root entries (part_00112.c:18084-18383).
**Slot 18 FUN_00fc1580** is the tick: when +8 is 2 or 3 and +0x80 == 1 it increments +0x84 up to 0x1F and at
0x1E pushes L"tutorialSelectItem"; it also services the +0x70 object (an interface released through
FUN_00a0eb80(0) virtual +0x3C) and calls FUN_007f7920 on completion. **Slot 24 FUN_00fb10f0** fires the leave
path: when +0x80 != 0 it allocates a 0x18-byte event with FUN_00fa1500 and stores +8 = 1, +0x10 = 0x26, then a
second one with FUN_00fa15a0 (+8 = 0) and FUN_00a16a20 on the 8 bytes at +0xC, then FUN_00f907c0 + FUN_015f7950.
This class *is* the pause menu root page; PauseComponent (0x026948A8) is the host that contains it (UI_HUD-107).
Owner: 0 static callers (reflection, E1).

### Class PersonalStatsMenuFireComponent
vtable 0x0268C630 (D9366D1A), **56 slots** (descriptor-getter boundary; vt.py walks 82 because the next table
starts at +0xE0), record 0x028A7588 parent FA1947F1 (the same unnamed panel base as Leaderboard/News), size
0xE4, factory 0x01027A90 = FUN_0101fc10. Dtor FUN_0101fd40 (part_00117.c:15304-15312) = FUN_01018bc0 + optional
free. Slot map (own): [3]=FUN_010081b0 clone (FUN_00a38120(PTR_DAT_028a42e4) + FUN_01247550 -- the FA1947F1 base
clone), [5]=0x00FFF3E0 (not in corpus, descriptor getter), [7]=FUN_01027aa0 reset (FUN_007f37b0 + FUN_00a30240
+ virtual +0x1C on the object at **+0xC4** + FUN_0101ff20), [14]/[15] the shared panel slots, [18]/[29]/[30] the
page's own frame hooks (not read in detail).
Layout: the whole thing is the FA1947F1 panel base plus whatever the base puts there; the only own field proven
here is the interface pointer at +0xC4 used by slot 7. Owner: 0 static callers (reflection, E1).

### Class PresentDayElevatorMenuEvent
vtable 0x026D1624 (FB6C11BB), **10 slots** (walk stops at a zero/non-code dword, no boundary candidate), record
0x02991F98 parent C9A328F9 (PresentDayMenuBaseEvent), size 0x2C, factory 0x0151BF30 = FUN_01514e40.
**Ctor FUN_01514e40 (part_00173.c:21211-21225)**: FUN_00ff7100 (the generic 0x1C request), +8 = 0xddf53df3,
own table, +0x1C = -1, +0x20 = -1, FUN_00a062a0(0), then **+8 = 0x4cd93638 (NoPauseCommunicatorFireComponent)
and +0x10 = 0xa0506414 (ElevatorFireComponent)**, i.e. this event asks for the elevator page inside a
no-pause communicator (UI_HUD-116). Dtor FUN_0151bf70 (27333-27346). Slot map: [2]=FUN_014ffb60 stream read
(base read FUN_014e6920, FUN_014f95d0(+0x24, PTR_PTR_0298d0fc), then one FUN_009fbbe0 per element of the
0x10-byte-element vector whose u16 count is at +0x2A), [3]=FUN_01514e80 clone (FUN_00a38120(PTR_PTR_0298d168) +
FUN_014f1cf0, deep-copies the +0x24 vector with elem size 0x10 via FUN_00a275c0, copies +0x1C/+0x20),
[5]=0x014E6970 (not in corpus, descriptor getter), [7]=FUN_014f1eb0 (= destroy every 0x10-byte element incl.
the last, then FUN_01426100), [8]=0x01526310 (not in corpus), [9]=FUN_0064a080.
Layout: generic request 0x1C + 0x1C/0x20 dwords + vector at +0x24 (count u16 +0x2A). Owner: 0 static callers (E1).

### Class PresentDayMenuBaseEvent
vtable 0x026CEAC4 (C9A328F9), **10 slots** (raw dwords: ten code pointers then the next table head at +0x28;
vt.py's +0x5C candidate spans two tables) -- record 0x02991DB8: parent EE591554 (no name), size 0x1C, factory
0x014F1CD0 = FUN_014f1cd0. Ctor FUN_014f1cd0 (part_00172.c:5906-5913) = FUN_00ff7100 + own table + **+8 =
0xddf53df3**; so the base present-day event is the generic 0x1C request with one host id (UI_HUD-116). Dtor
FUN_014f8c70 (12989-13000) = own table + FUN_00ff4ce0 + optional free. Slot map: [2]=FUN_014e6920
(FUN_00fe48b0 base read), [3]=FUN_014f1cf0 clone (FUN_00a38120(PTR_DAT_0298d01c) + FUN_00ff4c70),
[5]=FUN_014e6910 descriptor getter returning PTR_DAT_0298d01c, [7]=**0x014F1FB0 = `jmp 0x01876710`**, and
0x01876710 = `jmp 0x006DDA60` = `jmp 0x01426100` (the empty function), so slot 7 of this family is a
no-op thunk chain (refines UI_HUD-026), [8]=0x00FF9AA0 (8 bytes `a1 e0 5e dd 04 56 57 50` = mov eax,[0x04dd5ee0];
push esi; push edi -- a real prologue the index does not contain), [9]=FUN_0064a080.
Owner: 0 static callers (E1); its three registered subclasses are PresentDayMinigameBaseEvent (0x026CF538),
PresentDayElevatorMenuEvent (0x026D1624) and PresentDaySecretFilesMenuEvent (record 0x02992298).

## Class notes (wave 9)
> Wave 9: the request *dispatch* path (UI_HUD-118..120) plus the present-day menu events/data and the questionnaire.

### Class PresentDayMenuBaseEventSeed
vtable 0x026CEA90 (4E179773), **13 slots** (raw dwords: thirteen code pointers, then at +0x34 the dtor 0x014F8C70
which installs 0x026CEAC4 = PresentDayMenuBaseEvent's table), record 0x02991D58 parent 3AE012B2 (the generic seed
base), size 0x14, factory 0x014F1C80. **Ctor FUN_014f1c80 (part_00172.c:5882-5888) = FUN_00735500 (the 13-slot
seed base ctor) + own table only** -- it adds no field, which the record size 0x14 confirms (UI_HUD-115 template).
Slot map: [0]=FUN_014f8cf0 dtor (own table + FUN_0073e520 + optional free), [1] empty FUN_01243a70, [2]=FUN_00752930
(base read), [3]=FUN_014f1ca0 clone, [4] empty, [5]=0x014E6900 descriptor getter (not in corpus), [6]=FUN_006c7780
(ret 0), [7]=0x01423420 / [11]=0x00409D20 / [12]=0x00409D30, [8]=FUN_00fc8d30 copy-new, [9]=0x014F8DA0,
[10] empty. Two registry subclasses name it as parent: PresentDayMinigameLinesEventSeed (5C551BC1) and
PresentDayMinigamePrimesEventSeed (FE568A7A). Owner: 0 static callers (reflection, E1).

### Class PresentDayMenuDataCustom
vtable 0x026C47D8 (8A313A07), **8 slots** (raw dwords: eight code pointers, then 0xBF07AE14 at +0x20 is a float,
not code), record 0x0296E408 parent 817C71CD (unnamed), size 0x14, factory 0x01461040. **Ctor FUN_01461040
(part_00165.c:23940-23949)** takes the object as an explicit argument (reflection factory form): installs the base
table 0x026C4778, +4 = 0, FUN_00a062a0(0) (zeroes the vector header at +8), byte **+0x10 = 1**, then own table.
Dtor FUN_01461070 (23954-23965) = own table + FUN_0145dca0 + optional free. Slot map: [2]=FUN_01442120 stream read
(= base FUN_01442000 only, no own payload), [3]=FUN_0145de40 clone (FUN_00a38120(PTR_DAT_0296b6d4) + FUN_0145dc30),
[5]=0x014E6930 getter, [7]=0x01876710 (the no-op thunk chain of UI_HUD-026/116). So Custom is the field-less
"present-day menu data" leaf. Owner: 0 static callers (E1).

### Class PresentDayMenuDataWithScript
vtable 0x026C47B8 (A2BAA8E7), **8 slots** (raw dwords: eight code pointers, then 0x01461070 at +0x20 = Custom's
dtor, i.e. the next table), record 0x0296E3A8 parent 817C71CD (same unnamed base as Custom), size **0x2C**,
factory 0x01460FD0. **Ctor FUN_01460fd0 (part_00165.c:23910-23922)** = base table 0x026C4778, +4 = 0, vector header
zeroed at +8, byte +0x10 = 1, own table, **+0x14 = &DAT_04dd5f8c, +0x18 = &DAT_04dd5f8c** (two empty refcounted
handles), then FUN_0067b620. **Slot 2 FUN_014420b0 (part_00164.c:15649-15668)** is the stream read: base
FUN_01442000, then two typed reads FUN_009f55c0(0xfbb63e47 -> +0x14, PTR_PTR_0296b664) and FUN_009f55c0(0x41813744
-> +0x18, PTR_PTR_0296b668), then a third typed read into **+0x1C** (FUN_00678470(PTR_PTR_0296b66c) +
FUN_009fbbe0). Slot 3 FUN_0145dd60 (20859-20873) is the clone and copies exactly +0x14/+0x18 (FUN_00a2b760, refcount
assign) and +0x1C (FUN_00a275a0). Dtor FUN_0145ddd0 (20878-20908) installs 0x026C47B8 and releases +0x18 then
+0x14 (in_ECX[6], in_ECX[5]) before FUN_0145dca0 -- it does **not** release +0x1C, so +0x1C is a by-value member.
Owner: 0 static callers (E1).

### Class PresentDayMenuResponseEvent
vtable 0x026CF5BC (1B373C7B), **10 slots** (raw/walk: ten code pointers then 0x026CF5E4 at +0x28, whose slot 0
FUN_014f9280 installs it), record 0x02991E18 parent F89B9074 (unnamed), size 0x14, factory 0x014FFAF0.
**Ctor FUN_014ffaf0 (part_00173.c:5342-5351)** = FUN_005f0190 (the plain 8-byte event base, table 0x01E56EFC) +
own table + **+8 = 0, +0xC = &DAT_04dd5f8c (empty refcounted), +0x10 = 0x7fffffff**. Dtor FUN_014f8e20. Slot map:
[2]=FUN_014f1d20 stream read, [3]=FUN_014f1d80 clone, [5]=FUN_014e6930 descriptor getter, [8]=FUN_0043a2e0
copy-new, [9]=FUN_0064a080. So the *response* event is a plain multicast event (no host/page ids) carrying
{+8 code, +0xC object, +0x10 int default INT_MAX}; it is not a FUN_00ff7100 request -- the present-day menu
*responds* through it. Owner: 0 static callers (E1).

### Class PresentDayMenuSystemEvent
vtable 0x026CEC90 (1930630B), **10 slots** (raw dwords: ten code pointers then 0x026CECB8 at +0x28, slot 0
FUN_014f2320 installs it), record 0x02992358 parent F89B9074, size **0xC**, factory 0x014F2220.
**Ctor FUN_014f2220 (part_00172.c:6309-6316)** = FUN_005f0190 + own table + **+8 = 0** only. Dtor FUN_014f2240
(6321-6332) = own table + FUN_005f01b0 + optional free. Slot map: [2]=FUN_014f1ab0 (base read), [3]=FUN_014f2270
clone, [5]=FUN_014e6a30 getter, [17]=0x01423420, [18]=FUN_00fc8d30, [25]=FUN_009ab370. A one-dword system
notification, not a request. Owner: 0 static callers (E1).

### Class PresentDaySecretFilesMenuEvent
vtable 0x026CEC34 (96264542), **10 slots** (raw dwords: 0x014F8C70 0x01243A70 0x014F1C70 0x014F21A0 0x01243A70
0x014E6A10 0x006C7780 0x014F1FB0 0x015263A0 0x0064A080, then a new group at +0x28), record **0x02992298 parent
C9A328F9 (PresentDayMenuBaseEvent), size 0x1C**, factory 0x014F2170. **Ctor FUN_014f2170 (part_00172.c:6259-6267)
= FUN_00ff7100 (the generic 0x1C request of UI_HUD-109) + own table + +8 = 0xddf53df3 + +0x10 = 0xd7837479**,
i.e. this event *is* an open-a-menu request: host 0xddf53df3, page 0xd7837479, and it adds no field beyond the
request's 0x1C bytes. Dtor FUN_014f8c70 (12989-13000) = own table + FUN_00ff4ce0 + optional free. Slot map:
[2]=FUN_014f1c70 stream read, [3]=FUN_014f21a0 clone, [5]=FUN_014e6a10 descriptor getter, [8]=0x015263A0
copy-new, [9]=FUN_0064a080. Owner: 0 static callers (E1) -- the emitter that posts it is not in the 22 of
UI_HUD-110; the id pair comes from the ctor, not from an emitter.
**Disagreement (recorded, not papered over):** the 13 dwords that follow at 0x026CEC5C are a *second, unnamed*
13-slot seed table -- ctor FUN_014f21d0 (part_00172.c:6285-6291) does FUN_00735500 + `*param_1 = 0x026cec5c`,
so it is a standalone class (no class record, no registry entry) -- yet its slot 0 is FUN_014f8cf0, whose body
installs 0x026CEA90 (PresentDayMenuBaseEventSeed). One of the two readings must be wrong: either this family's
dtor convention is "install the base table" (contradicting FUN_014f2240/FUN_014f8c70/FUN_01461070, which install
their own), or 0x026CEC5C is not a table head. Not resolved this wave; see open questions.

### Class QuestionnaireMenuComponent
vtable 0x026FCFA0 (9489BEFD), **87 slots** (raw dword read: continuous code pointers from +0x00 to +0x158, then a
literal **0x00000000 at +0x15C**, then a new table at 0x026FD100 whose slot 0 is 0x01889280; vt.py's "30 slots" is
a walk artifact), record 0x02A19CA0 parent **0D61DFE1 (MenuPageManagerComponent)**, size **0x70**, factory 0x018959A0.
**Ctor FUN_018959a0 (part_00211.c:6425-6438)** = FUN_01617410 (the MenuPageManagerComponent ctor that installs the
+0x34 record, UI_HUD-106) + own table + **+0x50 = &PTR_LAB_026FD294** (a delegate interface) and zeroes +0x54,
+0x58, +0x5C, +0x60, +0x68, +0x6C. Dtor FUN_01889070 (part_00210.c:9393-9405) reinstalls own table, +0x50 =
0x026B55D8, then FUN_01613860. Slot map: [2]=FUN_013ddc00 (forwards to FUN_01a1d660, the base read), [3]=FUN_018830b0
clone (FUN_00a38120(PTR_DAT_02a169fc) + FUN_015d6e40 base clone), [5]=0x01877EA0 descriptor getter for the same
descriptor, [14]=FUN_014043f0, [15]=FUN_01407d50, [17]=FUN_01877fb0, [24]=FUN_01877fd0, [29]=FUN_01877eb0.
**Slot 29 FUN_01877eb0 (part_00209.c:16998-17063) is the questionnaire builder** (the exit survey): it writes
u32 **+0x5C = 99** and **+0x60 = 99** (the "No Answer" preselection) and pushes two Flash selectors through
FUN_00801560(L"Call", 0xc, &args) -- "addSelecter"/**RATE_DIFFICULTY**/"Difficulty" with the six localised options
No Answer, Too Easy, Easy, Just Right, Hard, Too Hard, then "addSelecter"/**RATE_FUN**/"Appreciation" with
No Answer, Very Boring, Boring, <0x026fcb54>, <0x026fcb4c>, Very Fun -- and finally FUN_0160dd50. Owner:
0 static callers (reflection, E1); parent record is the menu-page base, so this is a *page*, not a HUD widget.

### Class ReturnToMissionEndMenuEvent
vtable 0x026A8908 (01FF86A7), **10 slots** (walk: ten code pointers then 0x026A8930 at +0x28, whose slot 0
FUN_01288af0 installs it), record 0x02909FF0 parent F89B9074 (unnamed plain-event base), size **0x8**, factory
0x01288A10. **Ctor FUN_01288a10 (part_00143.c:6735-6741)** = FUN_005f0190 + own table, nothing else -- the object
is exactly {vptr, refcount} and carries no payload, i.e. a pure signal "return to the mission-end screen". Dtor
FUN_01288a30 (6746-6757). Slot map: [2]=FUN_009ab370 stream read, [3]=FUN_01288a60 clone, [5]=0x01280BB0 getter,
[12]=FUN_01288a90, [13]=FUN_01288b20, and [19]..[29] are the slot range the class *inherits* from the next table
(0x0116eff0 / 0x01158c20 / 0x0115cd80 ...), so the walk past +0x50 belongs to a neighbouring class, not to this
one. Owner: 0 static callers (reflection, E1).

### Class SetupVRMissionResultMenuEvent
vtable 0x026885C0 (8EA1B655), **10 slots** (ten code pointers then 0x026885E8 at +0x28, slot 0 FUN_00fd3260
installs it), record 0x0289C988 parent F89B9074, size **0x20**, factory 0x00FD3180. **Ctor FUN_00fd3180
(part_00113.c:7739-7751)** = FUN_005f0190 + own table + **+8, +0xC, +0x10, +0x14, +0x18 = 0** and **byte +0x1C = 0**,
which is exactly the 0x20-byte record size. Dtor FUN_00fd31b0. Slot map: [2]=FUN_00fd3110 stream read (7712-7734),
[3]=FUN_00fd31e0 clone, [5]=0x00FC8760 getter, [10]=FUN_00fd3260 dtor of the next table, [13]=FUN_00fd3290,
[20]=FUN_00fd3390. A plain multicast event (no host/page ids): the VR mission result is *announced*, not requested.
Owner: 0 static callers (E1).

### Class ShowBackMenuPageEventSeed
vtable 0x02688DE0 (A79B5C2F), **13 slots** (thirteen code pointers then 0x02688E14 at +0x34, slot 0 FUN_00fd5300
installs it), record 0x0289DF48 parent 3AE012B2 (generic seed base), size **0x14**, factory 0x00FD5260.
**Ctor FUN_00fd5260 (part_00113.c:10106-10112) = FUN_00735500 + own table only**, so like every seed it adds no
field. Dtor FUN_00fd5280 (10117-10128). Slot map: [2]=FUN_00752930 base read, [3]=FUN_00fd52b0 clone, [5]=0x00FC8D20
descriptor getter, [8]=FUN_00fc8d30 copy-new, [9]=0x00FDAF80, [15]=FUN_014f1ab0, [16]=FUN_00fd5330 clone variant,
[23]=FUN_00fd53a0 (dtor of the next table), [25]=FUN_005f2af0, [26]=FUN_00fd53d0. The 13-slot layout matches the
seed template of UI_HUD-115 exactly (dtor/empty/read/clone/empty/getter/ret0/thunk/copy-new/extra/empty/0x409D20/
0x409D30), with [11]=0x00409D20 and [12]=0x00409D30 in the same positions. Owner: 0 static callers (E1).


## Open questions / next probes
- [x] ~~**Who consumes the menu page requests?**~~ **ANSWERED (UI_HUD-118/119/120)**: not DAT_02ac1fbc -- that vector
  is only the deferred-deletion list (UI_HUD-042). Every emitter calls **FUN_00649fe0(request, sender-token)** right
  after filling +8/+0x10; that thunk loads ECX = the global dispatcher `DAT_02ABEAC4` and enters FUN_004545a0, which
  allocates a 0xC-byte record from the pool `DAT_02ABEAC0` (FUN_004526a0) and appends it to the dispatcher's vector
  at +0 under the critical section at +8. What remains open is the *drain* of that vector: see the next item.
- [ ] **The 0xC request records in the dispatcher vector at DAT_02ABEAC4+0 are never read back by address.** A static
  scan of the whole image for the dword 0x02ABEAC4 finds exactly 19 .text references (data/ui-hud.refs.py,
  2026-10-27): 2 in the initialiser FUN_00450ea0, 1 naked thunk at 0x0045C130 -> FUN_00455ac0, 7 enqueue thunks at
  0x00649F80..0x0064A06D, 3 synchronous-dispatch helpers at 0x0064D860/0x0064D890/0x0064D8C0, and 6 in the
  0x00664xxx/0x0066B3FB module which all re-enqueue. None of them iterates (+0, count u16 +6). Probe: dynamic --
  break on FUN_004526a0's record alloc, then watch the record's slot-1 entry point (FUN_00455F30) with a hardware
  execute breakpoint; alternatively check whether a companion binary consumes the queue (this exe is SP only).
- [ ] The 0x30-byte inline queue at DAT_02ABEAC4+0x40 (count u16 +0x46, CS at +0x24) *is* drained: FUN_00455ac0
  copies it under lock into a stack vector and then dispatches each element with **FUN_00796470(obj, 0, param)** when
  byte [elem+0x28] == 0, else FUN_00454710(obj, param) (disasm 0x00455D40-0x00455D78). Its producer FUN_0044afb0
  appends 0x30-byte elements {+0x20 object, +0x24 object, +0x28 flag}. Which gameplay code feeds the *menu* case is
  not established -- probe: who calls the thunks 0x00649FA0 (-> FUN_00454500) and 0x00649FC0 (-> FUN_0044afb0).
- [ ] **0x026CEC5C disagreement** (see the PresentDaySecretFilesMenuEvent block): a 13-slot seed table whose ctor
  FUN_014f21d0 installs it, but whose slot 0 FUN_014f8cf0 installs 0x026CEA90 (PresentDayMenuBaseEventSeed). Probe:
  run `gamedb.py callers FUN_014f21d0` and check whether the built object is stored into another object (sub-object)
  or used standalone.
- [ ] What is 0x00FF9AA0 (slot 8 of PresentDayMenuBaseEvent and of the other 10-slot present-day events)? It is a real
  prologue (`a1 e0 5e dd 04 56 57 50` = mov eax,[0x04dd5ee0]; push esi; push edi) but absent from the corpus and
  classified `unknown-bytes` by gaps.py. Probe: disassemble past the 8 known bytes and name it (it is the alloc+copy
  helper of this event family).
- [ ] Four class-record factories are absent from the corpus and from vt_gap_functions.tsv: 0x01040A30 (MenuManager),
  0x0159F520 (MenuPageComponent), 0x015D6EB0 (MenuPageManagerComponentExtraData), 0x00FD4710
  (MinigameMenuSetBettingInfoEventSeed). Only the *forwarding* ctors exist (e.g. FUN_01027a90 -> FUN_0101fc10). Probe:
  check IDA for those four addresses; the gap table's coverage may simply exclude them.
- [ ] The six unregistered MenuBaseFireComponent subclasses (tables 0x026A2528, 0x026BA790, 0x026E4AC0, 0x026FA068,
  0x02721A88, 0x027285E8): are they live in the *retail* build through a data-driven class list rather than a class
  record? Probe: search the .forge menu definitions for a class-id/hash list, or look for a static array of those six
  vtable pointers in .data (who.py already reports only ctor+dtor references, so this is expected to be negative).
- [ ] The two host ids 0xddf53df3 and 0xe08da1f3 that the emitters write at request+8 have no class record and no
  registry name. Probe: read their vtable entries from the .data pointer table that must exist for a menu host
  (grep the corpus for the ids, then vt.py the table they head).
- [x] ~~Meaning of the HUD slot indices~~ **PARTIALLY ANSWERED (UI_HUD-082)**: 0x1E HudControlsLegend, 0x27 HudStopFightComponent, 0x2F HudEquipmentCyclerFireComponent, 0x30 HudReticuleFireComponent, 0x31 HudSurveillanceCameraFireComponent, 0x33 HudPresentCommunicatorTransitionFireComponent, 0x37 HudMessagesWidgetFireComponent, 0x3A HudPresentBackgroundFireComponent, 0x3B HudPresentMinigameSphere, 0x3C HudPresentFeedback, 0x40 = unassigned. Still open: the 64-entry registry object's own ctor and initialiser data (index -> widget), and which indices 0..0x3F remain unused.
- [ ] Are the seven 4-slot vtables at 0x02683B88..0x02683BE8 (after HudPresentFeedback) and the five at 0x026CB3A8..0x026CB3E8 (after HudPresentMinigameSphere) real classes with names in another bucket? Their slot 0 is the folded deleting dtor FUN_00f814c0 (installs PTR_FUN_01e52cd4) and slot 1 forwards to their own slot 3. Probe: grep the registry (`vt_class_map.txt`) for those addresses; if absent, they are unnamed helper classes (a 4-method container/iterator interface) built per widget.
- [ ] Who installs the ten delegate records that follow InventoryMenuFireComponent (0x02716CCC..0x02716D38) and the six/eight of the other widgets? No ctor calls FUN_00796370 for them (UI_HUD-065). Probe: who.py on each interface address, and search for FUN_00796370 call sites in the same part files.
- [ ] Disassembly needed for two decompile-hidden addresses: (a) which sub-object the vector in FUN_018892d0 is (the ctor FUN_0190c8e0 passes no visible ECX, so the offset of the (name,value) vector inside HudPresentCommunicatorTransitionFireComponent is unverified); (b) the four FUN_00a062a0(0) targets in FUN_011777e0 (carried over from wave 5).
- [ ] 0x00FEB310 (HudStopFightUpdateEvent copy-new) is not in the corpus, so its instance size is unverified; same for the getters 0x00FC8ED0 / 0x00FC8EF0 / 0x00FC8F30. Probe: vt_gap_functions.tsv first bytes, then IDA for the alloc size only.
- [ ] The semantics of the StopFight event fields (+8..+0x1C, bytes +0x20/+0x21) and of HudTitleActionEvent's +8/+0xC are not established - only the layout is. Probe: find the code that fills them (they are pushed by reflection, so search for the spawner that allocates 0x22/0x10 bytes and then look at the gameplay FSM that writes them).
- [ ] HudPresentFeedback state dword +8 takes the values 2 and 3 in its tick and byte +0x10 is cleared on completion; who sets state 0/1 and byte +0x10 is unknown. Probe: read the record callback FUN_00fbc480 (the +0x58 record) and the Flash-side names it pushes.
- [ ] ~~WITHDRAWN (UI_HUD-015)~~ "Vtables registered above VA 0x026BDA00 live in the zero-filled tail of .data and read as zeros on disk" -- see CORRECTIONS.md C-001 and the correction note below this section: every one of those tables is raw-backed .rdata and is statically readable, so the "zero-filled tail" wording in the wave-3 class blocks is wrong; the wave-3 lengths derived from it (dtor + IDB export) are still valid on their own evidence.
- [x] ~~Who drains the global UI-event vector DAT_02ac1fbc~~ **ANSWERED (UI_HUD-042/043)**: FUN_0043a360 is the only reader; it destroys each entry (vtable slot 0 with flag 0) and clears the count, and it is called from FUN_0043bbe0, the frame pump. The vector is a deferred-destruction list, not a dispatch queue -- ENGINE-FACTS E10 needs that wording corrected.
- [ ] Who calls FUN_0043bbe0 (0 static callers)? Probe: locate the .data dword 0x0043bbe0 and run who.py on the enclosing table; also check whether frame ticks reach it through a vtable slot.
- [ ] Where is the {interface, self, callback} record registered for HudControlsLegend (+0x58), HudMessagesWidgetFireComponent and the other HUDModuleComponent widgets? No FUN_00796370 call with in_ECX+0x16 exists in part_00193.c. Probe: the sibling class FUN_016ab9f0 (part_00191.c:1180-1210) registers three such triples, so find the function that does the same for 0x0270ABA0 / 0x0272BA58 (grep FUN_00796370 near their part files) -- or accept that only the base +0x44 record (installed by slot 30) is registered.
- [ ] 0x00FEB0E0 (HudItemDescriptionMessagePromptEvent copy-new) and 0x00FC8CE0 / 0x00FC8D00 / 0x00FC8DB0 / 0x00FC8DC0 / 0x00FC8E30 / 0x00FC8EB0 (the descriptor getters of the item-description events) are absent from the corpus: the getters are 6-byte mov eax,imm32;ret tables so check vt_gap_functions.tsv first bytes, and only then IDA for the copy-new alloc size.
- [ ] Which offsets do the four FUN_00a062a0(0) calls in FUN_011777e0 target? The decompiler hides the address; the dtor's four (pointer, flags) pairs at +0x90..+0xAC are the candidates. Probe: disassemble 0x011777e0 and read the lea ecx before each call.
- [x] ~~Menu3DFXData (0x0270842C) is 8 slots terminated by a null dword, yet its ctor FUN_0194c280 calls
  FUN_007a0620 which installs the 21-slot table 0x01E6D958.~~ **ANSWERED (UI_HUD-111)**: the ctor is
  `mov eax,[ebp+8]; mov [eax],0x270842c; lea ecx,[eax+4]; jmp 0x7a0620`, so the 21-slot table belongs to an
  embedded sub-object at **+4** and the 8-slot table to the object itself; the record size 0x28 = 4 + 0x24
  closes it. Nothing left to probe here.
- [ ] Base 0x026E6278 (MenuCommandCameraMove's base) has the same dword 0x00F17A13 in walk slots 8..11 and a
  dtor at slot 14. Probe: disassemble around 0x00F17A13 to see whether it is a shared thunk or data, and count
  the base's slots (12 is the minimum implied by the 12-slot derived table).
- [ ] Menu3DManager +4 is written 0 by the ctor and never read in the three slots analysed. Probe: read
  FUN_010807e0 (the dtor body) and FUN_0108cbd0 / FUN_0108d4f0 (slot 7 tail) for +4 accesses.
- [ ] LeaderboardMenuFireComponent slots 18 (FUN_019185e0) and 29 (FUN_01918240) are 121-line bodies that were
  not analysed; Marketplace slot 18/29 are the frame ticks. Probe: read them for the Flash variable names and
  the state fields they drive.
- [ ] The five single-caller factories FUN_01912920 (Leaderboard), FUN_01387ce0 (Marketplace), FUN_010924b0
  (MatrixFrogger), FUN_01092240 (Menu3DManager) and FUN_014c2400 (Menu3DCameraData) have no callers in the
  corpus themselves. Probe: who.py on each to find the address-taking table.
- [ ] 0x00FFF450 (Leaderboard [53]), 0x0135A410 (Marketplace [53]), 0x0134D490 (Marketplace [54]),
  0x01046CD0 / 0x019A2000 / 0x01046CE0 (MatrixFrogger [5]/[7]/[18]), 0x01046C10 (Menu3DManager [5]),
  0x00F72C20 (Menu3DManagerDLCAddon [5]), 0x01945350 (Menu3DFXData [5]), 0x01134C50 (MenuBaseFireComponent
  [46]) and 0x00408BA0 (MenuCameraComponent [7]) are not in the corpus. Probe: vt_gap_functions.tsv first
  bytes first, then IDA for the bodies only.
- [ ] Meaning of the HUD slot indices: 0x1E (HudControlsLegend), 0x2F (HudEquipmentCyclerFireComponent), 0x37 (HudMessagesWidgetFireComponent), 0x3A (HudPresentBackgroundFireComponent), 0x40 = unassigned, all indexing the 64-entry table used by FUN_013433c0. Probe: find the ctor of that registry object (the one holding the 64 pointers and the +0x100 8-byte entries) and its initialiser data to map index -> widget name.
- [ ] What was 0x00FC8530 doing before it became `mov eax,[0x02896F8C]; ret`? The gap dump only shows the first 6 bytes, so slots 5/8 of EnterShopMenuEvent (0x00FF9AA0) and the copy-new slots 0x00FDAC30 / 0x00FDAC90 / 0x00FDABD0 / 0x00FDAD60 / 0x00FDADF0 have no corpus body -- recover with capstone or IDA before claiming their alloc sizes or copy sets.
- [ ] Semantic meaning of the four opaque dwords of HudBowlsUpdatePlayerEvent (+8, +0xC, +0x10, +0x14) and of the two stubs 0x00409D20 / 0x00409D30 that return 0x01E3F924 and 0x01E3F92C. Probe: read those two globals (they look like static default objects) and find the gameplay code that writes the event fields before it is pushed.
- [ ] Is the 10-slot EventSeed-less family (base ctor FUN_005f0190, table 0x01E56EFC) the same as the "menu event" family used by the *MenuEventSeed classes? Both families are unnamed in the registry (0x01E56EFC and 0x01E6872C are absent from vt_class_map.txt), so their C++ names are still unknown.
- [ ] Original probe text kept for the audit trail (superseded): "read 128 dwords at each of 0x02721B90 0x026BFDC0 0x026CF3B8 0x026E0A78 0x02725E58 0x026FD228 0x026F74B0 with the live vt_dump.py and compare slots 0..4 against analysis/vtables_sp.txt". Not needed any more: vt.py reads these tables from disk today (C-001).
- [ ] Who registers the FireComponent record at +0x50/+0x54/+0x58 (ComputerMenuFireComponent) and +0x54/+0x58 (CreditsMenuFireComponent). Probe: callers of FUN_0140e5c0 is 0, so locate the .data dword 0x0140e5c0 (address-taken factory) and run who.py on it. Now known: registration is FUN_00796370(record) and delivery is FUN_00796470 (UI_HUD-044), so the missing piece is only the call site.
- [x] ~~Confirm the message layout used by FireComponent callbacks~~ **ANSWERED (UI_HUD-050)**: id at message+8, arguments at +0xC and +0x10, inline payload at +0x14, byte at +0x18.


> **CORRECTION 2026-10-27:** claim UI_HUD-015 (vtables above 0x026BDA00 unreadable) is withdrawn -- it mixed RVA and VA. Every listed address is raw-backed .rdata; see CORRECTIONS.md C-001 for the check and the corrected numbers.

## Verification log
| when | what was checked | tool | result |
|---|---|---|---|
| 2026-10-27 | UI/HUD wave 3 | re_subsystem.py, vt.py, who.py, gamedb.py, analysis/vtables_sp.txt | 10 classes journaled and marked done (AFSLinkActionCheatsMenu, BoardingDecisionMenuOperator, ComputerMenuFireComponent, CraftingMenuFireComponent, CreditsMenuAICondition, CreditsMenuFireComponent, DebugMenuClip, DebugMenuDLCAddon, DecisionMenuOperator, E3MenuFireComponent); claims UI_HUD-010..025; finding UI_HUD-015 = vtables above 0x026BDA00 are not in the on-disk image |
| 2026-10-27 | UI/HUD wave 4 | vt.py, who.py, gamedb.py callers, data/vt_gap_functions.tsv, ENGINE-FACTS E5, corpus part_00003/00027/00037/00038/00039/00046/00061/00111/00112/00113/00114/00115/00130/00172/00223/00229.c (read directly: py.exe stopped launching mid-wave) | 10 classes journaled and marked done (EnterShopMenuEvent, ExitMinigameMenuEvent, FleetRefreshMissionMenuEvent, FleetRouteDifficultyChangeMenuEvent, GameConventionBootMenuComponent, GenericPopupMenu, HudBowlsEndGameEvent, HudBowlsSetRoundEventSeed, HudBowlsUpdatePlayerEvent, HudBowlsUpdatePlayerEventSeed); claims UI_HUD-026..041; progress 23/138. UI_HUD-015 not repeated -- every length here comes from a next-head dtor/ctor store or a non-code dword |
| 2026-10-27 | UI/HUD wave 5 | vt.py (10 class dumps + 0x026CF9C8 base + 0x026C0048 + 0x026E6308), who.py (10 classes + 0x026CF9C8), re_subsystem.py fn (46 bodies), gamedb.py callers (FUN_0043a360, FUN_0043bbe0, FUN_014e52f0, FUN_00796470, FUN_00792bb0, FUN_00826410, FUN_017047f0, FUN_014e67d0, FUN_01695ac0), grep 02ac1fbc/02ac1fc0 over the whole corpus | 10 classes journaled (HudControlsLegend, HudControlsLegendEventSeed, HudEquipmentCyclerFireComponent, HudItemDescriptionItemEventSeed, HudItemDescriptionMenuEvent, HudItemDescriptionMessageEvent, HudItemDescriptionMessagePromptEvent, HudMessageEventSeed, HudMessagesWidgetFireComponent, HudPresentBackgroundFireComponent); claims UI_HUD-042..063; progress 33/138. Answered the wave-4 queue question (E10 correction: DAT_02ac1fbc is destroyed, not dispatched) and located the multicast path FUN_00796370 -> FUN_00796470 -> FUN_017dbec0 |
| 2026-10-27 | UI/HUD wave 6 | vt.py (7 table dumps incl. base 0x026CF9C8 at 50 slots), who.py (10 classes), re_subsystem.py fn (38 bodies), grep of PTR_FUN_/PTR_LAB_ over the whole corpus for 02683b**, 026cb3**, 026f74**, 02716c**, 02716d** | 10 classes journaled (HudPresentCommunicatorTransitionFireComponent, HudPresentFeedback, HudPresentMinigameSphere, HudReticuleFireComponent, HudStopFightActionEvent, HudStopFightComponent, HudStopFightUpdateEvent, HudSurveillanceCameraFireComponent, HudTitleActionEvent, InventoryMenuFireComponent); claims UI_HUD-064..088; progress 43/138. Proved every widget table is 50 slots (UI_HUD-083) - the vt.py walk had over-reported 59/70/73/110/139/200 - and wrote the subsystem summary from the claims |
| 2026-10-27 | UI/HUD wave 7 | vt.py (10 class dumps + bases 0x026DB570 0x026A6040 0x02697C78 0x026E6278 0x01E66E98 0x01E6D958), who.py (10 classes), gamedb.py func (36 bodies) and callers (10 ctors), plus a raw dword read of AC4BFSP.exe through its PE section table (%TEMP%\dmp.py and dmp2.py, read-only, 12 dwords at each table and 8 dwords at each tail) | 10 classes journaled (LeaderboardMenuFireComponent, MarketplaceMenuComponent, MatrixFroggerMenuFireComponent, Menu3DCameraData, Menu3DFXData, Menu3DManager, Menu3DManagerDLCAddon, MenuBaseFireComponent, MenuCameraComponent, MenuCommandCameraMove); claims UI_HUD-089..106; progress 53/138. Established the two menu-page hierarchies (50-slot MenuPageManagerComponent -> 56-slot unnamed online base -> 56-slot pages; FUN_0112f2b0 -> 51-slot MenuBaseFireComponent -> 13 pages) and that the +0x34 HUD slot rule does not apply to them |
| 2026-10-27 | UI/HUD wave 9 | re_subsystem.py info/queue/fn (24 bodies), vt.py (7 class dumps), who.py (9 classes + 3 unnamed tables), gamedb.py callers (FUN_00fa2180, FUN_004545a0, FUN_00450ea0, FUN_00649fe0), two new read-only helpers written this wave under data/ : `ui-hud.dis.py` (pefile+capstone: disassemble any VA range / dump raw dwords) and `ui-hud.refs.py` (count every 4-byte occurrence of a VA per PE section) | 10 classes journaled and marked done (PresentDayMenuBaseEventSeed, PresentDayMenuDataCustom, PresentDayMenuDataWithScript, PresentDayMenuResponseEvent, PresentDayMenuSystemEvent, PresentDaySecretFilesMenuEvent, QuestionnaireMenuComponent, ReturnToMissionEndMenuEvent, SetupVRMissionResultMenuEvent, ShowBackMenuPageEventSeed); claims UI_HUD-118..123; progress 74/138. Answered the standing "who consumes the request" question: the emitters post through FUN_00649fe0 into the global dispatcher DAT_02ABEAC4 (enqueue FUN_004545a0, pool DAT_02ABEAC0, 0xC record {vtable 0x01e418d4, +4 token, +8 refcounted request}), and a whole-image scan of 19 references shows the +0 vector is never iterated, while the +0x40 inline queue is pumped by FUN_00455AC0 into FUN_00796470 (the multicast of UI_HUD-044). Also found QuestionnaireMenuComponent = 87 slots (null at +0x15C) and its exit-survey builder slot 29 |
