# NATIVE-IDA-RECON — AC4BFSP.exe static IDA string/name recon (LEAD ONLY)

**STATUS:** DONE (string/name candidates only; no behavior verified)

**TASK:** NATIVE-IDA-RECON — AC4 Living Caribbean static IDA reconnaissance for four vanilla systems (bounty/notoriety/witness, naval nemesis, pigeon coop/assassin contracts, LB assassin group) + native HUD. Read-only; IDB not saved/modified; no game launch.

**METHOD / COVERED / NAMES**
- Session `6d0929da` on `D:\AC4-RE\ida\AC4BFSP.exe.i64` via `idb_open(mode=prefer_headless, run_auto_analysis=false, init_hexrays=false)`. Metadata: module `AC4BFSP.exe`, imagebase `0x400000`, strings cache size **110,332** (warmup health `strings_cache_ready=true`).
- Tool: `entity_query(kind="strings", regex=..., count=...)` (case-insensitive via `(?i)`; **hit counts below are totals reported by the tool**, samples truncated to the shown count), `lookup_funcs`, `get_string`.
- All string addresses are VAs as reported by IDA (imagebase 0x400000), all hits are in `.rdata`/`.data` except where noted. Hits look like RTTI/class/event/operator/menu names or dev-command/localization strings. **LEAD ONLY — static string evidence ≠ behavior; no xrefs_to / decompile / vtable / signature work was done.**
- Non-empty proof: same tool/call returned non-zero totals for many patterns (e.g. `notoriet` 23, `boarding` 68, `naval` 215, `assassin` 920, `HudMessage` 5); `bounty` returned 0 in the same call that returned `hunter` 3.
- Caveat: one early combined alternation `(?i)informer|bribe|(?i)\bwanted\b` returned 0 while `(?i)wanted` alone returned 16 — mid-pattern inline flags break alternation in this tool; all zeros below come from single-term patterns (or plain unflagged alternations).
- `MP binary D:\AC4-RE\ida\AC4BFMP.exe.i64`: **NOT COVERED** (not opened; time-box/cap).
- **Function-name queries (NAMES, negative):** `kind="functions"` with filters `*Naval*`, `*Assassin*`, `*Pigeon*`, `*Notoriet*`, `*Hunter*`, `*Boarding*` → **total 0 each**. IDB function names are not symbolic for these systems (mostly `sub_*`); do not read this as "no code exists".
- Undefined naval band `0x105xxxx–0x134xxxx`: **NOT PROBED** here (no `lookup_funcs` in that band); convention note carried from dispatch only.
- No `xrefs_to` / data-xref work: **NOT COVERED**. No `MenuManager` slot enumeration: **NOT COVERED**.

---

## 1. Bounty hunters / notoriety / witness

| Pattern | Hits | Notes |
|---|---|---|
| `(?i)bounty` | **0** | no literal "bounty" string in cache |
| `(?i)hunter` | 3 | all class/event names |
| `(?i)notoriet` | 23 | 15 shown |
| `(?i)witness` | 10 | 10 shown |
| `(?i)wanted` | 16 | 10 shown |
| `(?i)alert` | 31 | mostly OpenSSL `sslv3 alert ...` / `TLS alert` noise in `.data`; 3 relevant shown |
| `(?i)stealth\|silent.?kill` | 4 | all from "stealth" |
| `(?i)informer` | **0** | |
| `(?i)bribe` | 3 | Orator bribe events + bare "bribe" |
| `(?i)hunted` | **0** | |

**Candidate strings (LEAD ONLY):**
- `0x2698c50` `ModifyNotorietyWantedHunterSpawningRateAction`
- `0x26fad40` `NotorietyWantedHunterSpawnedEvent`
- `0x26c1644` `CraftedHunterOutfitDurangoEvent`
- `0x26a3f10` `NotorietyManager`; `0x26a3c38` `NotorietyComponent`; `0x26b70ac` `NotorietyLogic`
- `0x26a3e98` `NotorietyLogicWantedLevelEntry`; `0x26a3eb8` `NotorietyLevelInfo`; `0x26a3ecc` `NotorietyMeterDecrease`
- `0x26a3ee4` `WorldNotorietyValues`; `0x26a3efc` `WorldNotorietyValue`
- `0x268acf4` `PlayerNotorietyCondition`; `0x268d7d0` `MissionActionEnableNotorietySystem`; `0x2698b58` `ActionEnableNotorietySystem`; `0x26a7830` `ActionNotoriety`
- `0x26bcb6c` `Increase Notoriety`; `0x26bcb80` `Decrease Notoriety`; `0x26bcb3c` `Increase Wanted Level`; `0x26bcb54` `Decrease Wanted Level`
- `0x26a3bd0` `HideWantedLevelEventSeed`; `0x26a3bec` `HideWantedLevelEvent`; `0x26a3c04` `ShowWantedLevelEventSeed`; `0x26a3c20` `ShowWantedLevelEvent`; `0x2692404` `WANTED`
- `0x26afc60` `CSrvWitnessPropagation`; `0x26d1ca8` `ActionDisableWitnessPropagation`; `0x2704f6c` `MissionActionDisableWitnessPropagation`
- `0x26e1c24` `WitnessPlayerEventSeed`; `0x26e1c3c` `WitnessEventSeed`; `0x26e1c50` `WitnessEvent`
- `0x283bb4c`/`0x283bb64` `id-cmc-lraPOPWitness`; `0x283bc8c`/`0x283bca4` `id-cmc-popLinkWitness` (`.data`)
- `0x26929e8` `AlertedActionEvent`; `0x26bf434` `Alerted`; `0x2722da0` `ActionAlertedState`
- `0x26deeb4` `ActivityStealth`; `0x271fc48` `MissionPlayerStealthCondition`; `0x26c0318` `Swimming Stealth Wait`; `0x26c0330` `Swimming Stealth Slow`
- `0x2703948` `Orator_BribeSucceeded`; `0x2703960` `Orator_BribeFailed`; `0x2703c34` `bribe`
- Dev-command cluster: `0x2691944` `Board Reset Wanted Level` (also listed under naval cluster)

**Top leads:** `0x2698c50` ModifyNotorietyWantedHunterSpawningRateAction; `0x26fad40` NotorietyWantedHunterSpawnedEvent; `0x26a3f10` NotorietyManager; `0x26afc60` CSrvWitnessPropagation; `0x26a3c38` NotorietyComponent.

---

## 2. Naval Nemesis

| Pattern | Hits | Notes |
|---|---|---|
| `(?i)boarding` | 68 | 10 shown |
| `(?i)\bboard\b` | 4 | exact dev-command strings |
| `(?i)naval` | 215 | 10 shown |
| `(?i)\bnavy\b` | **0** | literal "navy" absent; `Board Add To Fleet` is nearest (LEAD ONLY) |
| `(?i)\bsink` | 4 | |
| `(?i)fleet` | 227 | dominated by `FleetProtocol::*` (`0x259bbcc` `FleetProtocol::StartSession_V1` … — Ubisoft online FleetProtocol; likely not the naval-fleet system, LEAD ONLY); 2 relevant shown earlier |
| `(?i)captain` | 2 | |
| `(?i)\bbrig` | 3 | all noise (`Bright Hall` `0x25e4e58`, `Bright Chamber` `0x25e4fa8`, `BRIGHT` `0x26da2c0`) — no ship-class "Brig" string |
| `(?i)man.?o.?war` / `(?i)manofwar` | **0** / **0** | |
| `(?i)\bcrew\b` | 4 | |
| `(?i)kenway` | 1 | localized fragment, see below |
| `(?i)upgrade` | 110 | mostly generic; relevant: `0x2717088`, `0x27170a8`, `0x25a20e4` `HERO_UPGRADES`, `0x2681348` `InventoryItemContainerUpgradeEvent` |
| ship-class pattern (`ShipTemplate\|ShipArchetype\|ShipClass\|ShipType\|Frigate\|Galleon\|Schooner\|ShipOfTheLine\|GcLNaval`) | 15 | 15 shown |
| boarding option/menu/event pattern | 13 | 13 shown |
| `(?i)GcLGroup\|GroupProcessBoard\|GroupManager` | 11 | 11 shown |

**Candidate strings (LEAD ONLY):**
- Dev-command cluster (contiguous, `.rdata` ~0x26918xx-0x26919xx): `0x2691890` `BOARDINGOBJDESTPOW`, `0x26918a4` `BOARDINGOBJDESTFLAG`, `0x26918b8` `BOARDINGOBJKILLSCT`, `0x26918cc` `BOARDINGOBJKILLOFF`, `0x2691914` `Board Other`, `0x2691920` `Board Repair`, `0x2691930` `Board Add To Fleet`, `0x2691944` `Board Reset Wanted Level`, `0x2691960` `Sink Fight`
- `0x2681210` `BoardingCinematicRetaggerAddon`; `0x2686538` `BoardingStatusUIEvent`; `0x268a960` `NavalBoardingGameplayPosition`; `0x268aa28` `NavalBoardingGameplayPositionData`; `0x268d350` `t Boarding` (fragment)
- `0x271ffa0` `BoardingDecisionMenuOperatorData`; `0x271ffc4` `BoardingDecisionMenuOperator` ← boarding decision menu
- `0x26d1a00` `ShipBoardingEvent`; `0x26ebe4c` `BoardingResolutionEvent`; `0x26ebe9c` `NPCDoneBoardingEvent`; `0x26ebf04` `BaseBoardingEvent`; `0x26c5644` `BoardingConditionEvent`; `0x26c1570` `CrewMembersLostBoardingDurangoEvent`
- `0x26ebf78` `NPCBoardingCustomActionData`; `0x26ec068` `NPCProcessBoardingCustomActionChangeStateData`; `0x26fe024` `GcLGroupProcessBoardingCustomAction`; `0x27050b4` `GcLNPCProcessBoardingCustomAction`
- `0x268d8a4` `GcLGroupProcessBoardingAbstract`; `0x270bc68` `GcLGroupProcessBoarding`; `0x27263f4` `GcLGroupProcessBoardingFight`; `0x271fd1c` `GcLGroupProcessBoardingFightStation`; `0x26b723c` `GcLGroupProcessBoardingTrapDoorStation`; `0x26b7264` `GcLGroupProcessBoardingTrapDoor`; also `0x268d88c` `GcLGroupProcessGrapple`, `0x2698a70` `GcLGroupProcessCoverAndShoot`, `0x26cd224` `GcLGroupProcessTraversal`, `0x2722c64` `GcLGroupManipulation`
- `0x1e673f4` `NavalManager`; `0x2681290` `NavalShip`; `0x268136c` `GcLNavalHealth`
- `0x2684e6c` `PAUSE_DEFAULT_NAVAL_CONTROLS`; `0x2684eb8` `menuNavalRemap`
- `0x26860a4` `NavalWeaponStateEvent`; `0x2686498` `UpdateNavalCrewFeedbackEvent`; `0x26865ac` `ShowNavalWheelEvent`; `0x2686ce0` `NavalNavigationEvent`; `0x268a888` `NavalCollectableEvent`
- `0x26bc7b8` `Naval Remove Crew :`; `0x26bc7cc` `Naval Add Crew :`; `0x26bc7e0` `Naval Crew Mode :`; `0x2713670` `u have no Crew members left`; `0x26bc884` `Naval Sink player ship`
- `0x26a75f4` `SinkingTemplate`; `0x26a82e4` `Sinking Ship`
- `0x2717088` `CAPTAIN CABIN - Ship Upgrade`; `0x27170a8` `CAPTAIN CABIN - Player Upgrade`
- Ship classes/archetypes: `0x268fd20` `Schooner`; `0x268fd50` `Frigate`; `0x269113c` `SHIPTYPE`; `0x26c1c2c` `ShipArchetypeConflictParams`; `0x26d4ba0` `ShipArchetypeSettingsBase`; `0x26ec404` `ShipArchetypeBase`; `0x26e26e8` `SlaveShipArchetype`
- Naval tower/scenario/crew: `0x26d4ac0` `GcLNavalTower`; `0x26f56dc` `GcLNavalTowerACGA`; `0x26a9ce4` `LastGcLNavalTowerACGADestroyedTracker`; `0x26faf68` `GcLNavalChase`; `0x26faf88` `GcLNavalFort`; `0x271464c` `GcLNavalCrew`; `0x26d1a58` `GclNavalWorldScenario`
- Escort/fleet: `0x2685cb0` `FleetEscortFinishedMenuEvent`; `0x2695540` `ESCORT`; `0x269fd44` `onEscortFriendBoat`; `0x26c1a14` `ReluctantEscortData`; `0x26c1a28` `GcLReluctantEscort`; `0x26d4a08` `ReluctantEscortCommenceEvent`; `0x26d4a28` `ReluctantEscortEscorterChangeStateEvent`; `0x26df09c` `GetNbSlaveShipEscortOperatorData`
- `0x1e60594` localized fragment `terkace s mapou Kenwayovy flotily` (Kenway's fleet; localization table)

**Top leads:** `0x271ffc4` BoardingDecisionMenuOperator (+Data `0x271ffa0`); `0x2691930` "Board Add To Fleet"; `0x270bc68` GcLGroupProcessBoarding; `0x1e673f4` NavalManager / `0x2681290` NavalShip; `0x2691960` "Sink Fight".

---

## 3. Pigeon coop / assassin contracts

| Pattern | Hits | Notes |
|---|---|---|
| `(?i)pigeon` | 2 | |
| `(?i)pidgeon` | **0** | |
| `(?i)coop` | 2 | only the two pigeon strings → no `coop_ui` collision: `(?i)coop_ui` = **0** hits |
| `(?i)contract` | 12 | 8 shown |
| `(?i)NavalContract\|Naval.*Menu\|Naval.*Offer\|Pigeon.*Menu` | 7 | 7 shown |
| `(?i)exposition` | 1 | graphics noise (`ShadeConstantWeatherExposition`) |
| `(?i)bureau` | **0** | |
| `(?i)homestead` | 4 | |
| `(?i)offer` | 3 | online-commerce noise |

**Candidate strings (LEAD ONLY):**
- `0x2686788` `ShowPigeonCoopMenuEventSeed`; `0x26867a4` `ShowPigeonCoopMenuEvent` (the only `coop`/`pigeon` hits)
- `0x26c0d84` `Assassin Contract`; `0x26f5110` `Assassination Contract`
- `0x26d7d2c` `AssassinContractMenuOperatorData`; `0x26d7d50` `AssassinContractMenuOperator`
- `0x26e21cc` `ActionAssassinContractFail`
- `0x2707394` `NavalContractMenuOperatorData`; `0x27073b4` `NavalContractMenuOperator`
- `0x26c16a8` `CompleteAllNavalContractsDurangoEvent`; `0x2717e80` `NavalContractManager`; `0x2717e98` `NavalContractData`
- Homestead: `0x26854f8` `TURN_TO_HOMESTEAD`; `0x26a6748` source path `...\homestead\minigame\weldingutility.cpp`; `0x26c0414` `HomesteadMiniGame`; `0x26c06a8` `Homestead`
- accept/reject/decline: **not queried** (too generic for a 1-term string scan under cap)

**Top leads:** `0x26867a4` ShowPigeonCoopMenuEvent (+Seed `0x2686788`); `0x26d7d50` AssassinContractMenuOperator (+Data `0x26d7d2c`); `0x26d7d2c`; `0x2717e80` NavalContractManager; `0x26c0d84` "Assassin Contract".

---

## 4. LB assassin group

| Pattern | Hits | Notes |
|---|---|---|
| `(?i)\bLB\b` | 1 | `0x1e60842` ` [LB] ` — UI glyph string |
| trigger button pattern `\[LB\]\|\[RB\]\|\[LT\]\|\[RT\]\|LeftTrigger\|RightTrigger` | 4 | `0x1e607f6` ` [LT] `, `0x1e6081c` ` [RT] `, `0x1e60842` ` [LB] `, `0x1e60868` ` [RB] ` (contiguous glyph strings) |
| `(?i)LeftBumper` | **0** | |
| `(?i)bumper` | **0** | |
| `(?i)brotherhood` | **0** | |
| `(?i)recruit` | **0** | |
| `(?i)dismiss` | **0** | |
| `(?i)call.?assassin` | **0** | |
| `(?i)\bgang` | 2 | localization noise (Norwegian/Danish fragments: `0x26adaa0`, `0x26adc10`) |
| `(?i)escort` | 15 | 8 shown (naval/fleet escort, listed in §2) |
| `(?i)assassin` | 920 | dominated by game title / source paths / `AssassinFilter` graphics strings; relevant subset below |
| `(?i)padbutton\|pad.button` | 3 | `0x1e5b4b4` `PadButtonReader`, `0x1e73550` `FirePadButtonReleased`, `0x1e7357c` `FirePadButtonPressed` |
| `(?i)inputbutton\|actionbutton` | **0** | |
| `(?i)Shoulder` | 13 | animation effectors, not bindings: `0x25de3e0` `RightShoulderEffector`, `0x25de3f8` `LeftShoulderEffector`, `0x25e1f10` `ShoulderCorrection`, `0x25e1f88`.. angle constants |

**Candidate strings (LEAD ONLY):**
- Controller glyphs: `0x1e60842` ` [LB] ` (plus `[LT]` `0x1e607f6`, `[RT]` `0x1e6081c`, `[RB]` `0x1e60868`); pad events `0x1e73550` `FirePadButtonReleased`, `0x1e7357c` `FirePadButtonPressed`, `0x1e5b4b4` `PadButtonReader`
- Assassin-related class/event names within the 920-hit "assassin" set: `0x2686ecc` `AssassinAbilitySet`; `0x1e54fb8` `AssassinationEvent`; `0x268ddec` `AssassinationCondition`; `0x2692964` `AC2AssassinationTypeCondition`; `0x2698a24` `AssassinationSituation`; `0x2698a3c` `CustomAssassinationData`; `0x2698664` `LockedByAssassinEvent`; `0x2692b48` `AssassinSoundSettingsDLCAddon`; `0x26c0d84` `Assassin Contract`; `0x26d7d2c`/`0x26d7d50` `AssassinContractMenuOperator(Data)`; `0x26e21cc` `ActionAssassinContractFail`; `0x26f5110` `Assassination Contract`
- Noise to ignore: `AssassinFilter*` (`0x259194c`, `0x1e7f77c`, `g_AssassinFilterEnabled` etc. — graphics post-filter), game-title/localization strings, `e:\work\assassin\...` source paths, p4 `F:/p4/assassin/...` paths.

**Top leads:** `0x1e60842` " [LB] "; `0x2686ecc` AssassinAbilitySet; `0x2698a3c` CustomAssassinationData; `0x2698a24` AssassinationSituation; `0x1e7357c` FirePadButtonPressed. (No "recruit/group/dismiss/call assassin/LeftBumper" literal strings exist in the string cache.)

---

## 5. Native HUD

| Pattern | Hits | Notes |
|---|---|---|
| `(?i)setText` | 4 | includes Flash metadata noise `0x25b45c6`; exact bare `0x268cb58` `setText`; `0x271fa44` `SetTextOperatorData`; `0x26fabd4` `setTexture` |
| `(?i)HudMessage` | 5 | |
| `(?i)HudNotification` | 1 | |
| `(?i)CriticalMessage` | 7 | |
| `(?i)MenuManager` | 2 | |
| `(?i)FireData` | 4 | |
| `(?i)localization\.lang` | 1 | |

**Candidate strings (LEAD ONLY):**
- `0x2686124` `HudMessageEventSeed`; `0x2686138` `HudMessageEvent`; `0x26a727c` `HudMessageComponent`; `0x2709198` `HudMessagesWidgetFireComponent`; `0x1e6c9cc` `HUDMESSAGE`
- `0x2686aa0` `HudNotificationBarFireComponent`
- `0x26c1398` `CriticalMessageClearMessageEventSeed`; `0x26c13c0` `CriticalMessageShowMessageEventSeed`; `0x26c13e4` `CriticalMessageClearMessageUIEvent`; `0x26c1408` `CriticalMessageShowMessageUIEvent`; `0x26c142c` `CriticalMessageBaseUIEvent`; `0x26fad04` `DrcCriticalMessage`; `0x270e274` `CriticalMessageComponent`
- `0x268cb58` `setText`; `0x271fa44` `SetTextOperatorData`
- `0x268a748` `MenuManager`; `0x2714488` `MenuManagerAddon`
- `0x1e728f0` `FireDataLoadOnDemand`; `0x1e72908` `FireDataBranch`; `0x1e72918` `FireDataPlatformSpecific`; `0x1e72934` `FireData`
- `0x1e4576c` `localization.lang`

**Known-address confirmation (P5c):** via `lookup_funcs` + `get_string` on each address (addresses responded; no "invalid address" errors):
- `0x026A95E8` — `lookup_funcs`: **"Not a function"**; `get_string`: `" "` (single space)
- `0x026A9108` — **"Not a function"**; `get_string`: "No string at address"
- `0x02909D50` — **"Not a function"**; `get_string`: "No string at address"
- `0x012AF6A0` — **"Not a function"**; `get_string`: `"SV"`
- `0x012AD960` — function `sub_12AD960`, size `0x147`; `get_string`: `"U"`
- `0x012AD750` — function `sub_12AD750`, size `0x11c`; `get_string`: `"U"`
(METHOD: `lookup_funcs` on the 6 addresses; 4 are not function entries per IDB — consistent with data/undefined-band or mid-function addresses; this is existence-in-IDB confirmation only, NOT a behavior or code-identity claim.)

**Top leads:** `0x2686138` HudMessageEvent (+Seed `0x2686124`, Component `0x26a727c`); `0x26c1408` CriticalMessageShowMessageUIEvent; `0x268cb58` `setText`; `0x268a748` MenuManager; `0x2709198` HudMessagesWidgetFireComponent.

---

## CHANGES
- Created `work\phase5\re\ida-recon.md` (this file). No other files written. IDB not saved; no analysis-state mutation tools (rename/patch/define etc.) were called. IDA session `6d0929da` left to idle-TTL (1200 s) exit.

## VERIFY
- All addresses above come verbatim from `entity_query` / `lookup_funcs` output in this session; re-check any address with `get_string(addr)` / `lookup_funcs(addr)` on the same IDB.
- Hit counts are tool-reported totals; samples were truncated in-conversation for the large sets (`notoriet` 23 showed 15; `wanted` 16 showed 10; `boarding` 68 showed 10+13; `naval` 215 showed 10; `assassin` 920 showed 45; `escort` 15 showed 8; `contract` 12 showed 8; `upgrade` 110 showed 9).

## OPEN
- MP binary absence checks (`AC4BFMP.exe.i64`) not done.
- No xrefs_to on any candidate string → no code VAs / functions tied to these leads yet; no `MenuManager` slot table inspection.
- No data-xref / vtable / RTTI structure confirmation; all items are LEAD ONLY.
- Negative (NAMES): literal strings absent from cache for `bounty`, `informer`, `hunted`, `navy`, `man-o-war`/`manofwar`, `brig` (ship), `pidgeon`, `coop_ui`, `bureau`, `recruit`, `dismiss`, `bumper`, `LeftBumper`, `brotherhood`, `call assassin`; function names matching `*Naval*`/`*Assassin*`/`*Pigeon*`/`*Notoriet*`/`*Hunter*`/`*Boarding*` = 0. Absence is string/name-level only, not proof the systems are absent (names may be built dynamically, hashed, in localization packs, or the IDB may lack symbols).
- Not queried for cap reasons: accept/reject/decline/exposition menu strings, `homestead`-adjacent pigeon board strings, naval band `0x105xxxx–0x134xxxx` lookup, per-address string xrefs.
