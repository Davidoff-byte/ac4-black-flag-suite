# NATIVE-SEAM-AUDIT — AC4 Living Caribbean plugin -> vanilla engine seam map

- Task: `NATIVE-SEAM-AUDIT` (static source/doc audit only; no game launch/install/screen input; no edits to existing files).
- Scope: `src\AC4LivingCaribbean\*`, `src\overlay\overlay.cpp` (read-only, cited), `work\SPEC-NATIVE-INTEGRATION.md`, `work\phase3\CORE-V4-P5C-report.md`, `work\phase4\hud-re\IMPLEMENTATION-NOTES.md`, `work\phase3\IMPLEMENTATION-NOTES.md`, `work\phase2\core\CORE-V2-NOTES.md`.
- Method: read + ripgrep over the working tree at the time of this audit. No test/build was re-run; every "verified" build/selftest number below is **as recorded in docs** (re-execution NOT done here).
- Labels: **[CODE]** = directly readable in current sources; **[DOC]** = recorded in a doc only; **UNPROVEN / UNVERIFIED** = not established by readable code or docs.

---

## 1. Notices & panel text: production and rendering

### 1.1 Feature notice path (currently ImGui-only) — [CODE]

| Stage | Location | Notes |
|---|---|---|
| Single choke point | `src\AC4LivingCaribbean\features.cpp:478` `Feature_Notify(feature, check, code, text, colorRgb, durationMs)` (decl `features.h:121-122`) | All four features emit through this one function. |
| Sanitize | `features.cpp:484-493` | One line, `<=191` bytes, control chars -> space. |
| Dedupe | `features.cpp:495-518` | `(feature, code)` within 2000 ms returns `false` (no notice). |
| Overlay push | `features.cpp:524-527` | `shown = g_overlayOk`; if shown -> `Overlay_PushNotice(clean, durationMs/1000.0f, colorRgb)`. **This is the only render sink today.** |
| Journal + log | `features.cpp:528-550` | `++g_noticeSeq`; `Feature_EmitEvent(Feature_CardForFeature(feature), check, "feature_notice", shown?"info":"fail", ...)`; `Log_Plain("[Notify] ...")`. If `!g_overlayOk` adds `"reason":"overlay_unavailable"`. |
| Overlay-unavailable one-shot | `features.cpp:161-175` `FeatureEmitOverlayUnavailable` | `feature_notice` fail `code:"overlay_unavailable"`. |
| Overlay init gate | `probe.cpp:2675-2709` | `Overlay_Init` only when `gateMatch && !allFeatureSubsystems && (p5Enable || featureAny)`; feature defaults at `probe.cpp:2689-2692` (`default_seconds = featureNoticeDurationMs/1000`, `fade_seconds = featureNoticeFadeMs/1000`, `panel_toggle_vk = featurePanelKeyVk`); `Overlay_Init` result at `probe.cpp:2703`. |
| Overlay status poll | `probe.cpp:1791-1833` `Overlay_PollStatus`; on overlay exception -> `Features_SetOverlayOk(false)` `probe.cpp:1801`; called every 50 ms tick only when `!g_cfg.p5cEnable` `probe.cpp:3010`. |

Callers of `Feature_Notify` (producers of user-facing text) — [CODE]:
- Manhunt `feature_manhunt.cpp:350` (resolution), `:409` (dispatch), `:497` (hunter lost / world change), `:667` (dispatch/tier notice).
- Nemesis `feature_nemesis.cpp:236` (promote), `:312` (escape on world leave), `:455`, `:543`, `:634` (resolution / ambush dispatch).
- Contracts `feature_contracts.cpp:165` (fail), `:232` (complete), `:336` (offers generated), `:605` (accept).
- Empire `feature_empire.cpp:347` (flip).

### 1.2 Panel text path (currently ImGui-only) — [CODE]

| Stage | Location | Notes |
|---|---|---|
| Line production | `features.cpp:203` `BuildPanelLines(...)` | Builds up to 64 lines (config `Feature_PanelLines`, `common.h:137`, parsed `log.cpp:701`); `Manhunt_DescribePanel` `feature_manhunt.cpp:892`, `Nemesis_DescribePanel` `feature_nemesis.cpp:654`, `Contracts_DescribePanel` `feature_contracts.cpp:766`. |
| Rebuild to overlay | `features.cpp:267-284` `RebuildPanelIfDirty` | Only if `g_overlayOk`: `Overlay_PanelClear` `:277`, `Overlay_PanelSetTitle` `:278`, `Overlay_PanelAddLine` `:279` (loop). |
| Panel event | `features.cpp:186` `EmitPanelEvent` | `feature_panel` journal event. |
| Show request | `features.cpp:470-475` `Feature_RequestShowPanel` | `Overlay_SetPanelVisible(1)` `:474` (used on empire flip `feature_empire.cpp:350`). |
| Toggle key | `features.cpp:1074-1079` (in `Features_LoopTick`, `:1065-1105`) | `Feature_HotkeyStep(..., &g_keyWasPanel)` -> `Overlay_TogglePanel()` `:1078`. Also overlay's own `panel_toggle_vk` poll (comment `features.cpp:1075-1076`). |
| Accept/Abandon/Cycle keys | `features.cpp:1084-1096` | Edge flags consumed by modules (`Feature_ConsumeKeyEdge`, `features.cpp:436`). |
| Visibility log | `features.cpp:1098-1104` | `Overlay_IsPanelVisible()` change -> panel event. |

### 1.3 Overlay rendering (ImGui) — [CODE, `src\overlay\overlay.cpp`]

- Swap-chain vtable patch (`Present` idx 8, `ResizeBuffers` idx 13): `overlay.cpp:46`, `AttachSwapChainImpl` `:691-734`, `h_Present` `:848-858`, `h_ResizeBuffers` `:861`.
- `OnPresent` `:486-640`: `DrawNotices` `:387-446` (`AddRect` `:444`, `AddRectFilled` `:445`, `AddText` `:446`), `DrawPanel` `:458-483` (`ImGui::Begin` `:479`, `ImGui::End` `:483`); calls at `:629` (notices via `GetForegroundDrawList`) and `:632` (panel); `ImGui_ImplDX11_RenderDrawData` `:640`.
- Pending notice ring cap 32 / panel snapshot: `overlay.cpp:51`, `:108-113`.
- Fade/duration for feature notices are overlay-config floats (`default_seconds`, `fade_seconds` from `Feature_NoticeDurationMs`=4000 / `Feature_NoticeFadeMs`=500, `common.h:135-136`, `log.cpp:695,698`); the overlay itself owns timing (its own state machine in `overlay.cpp`, exact line not captured -> UNVERIFIED line).
- Note: `Feature_NoticeFadeMs` is passed only to overlay config (`probe.cpp:2691`); `Feature_Notify` has no fade parameter.

### 1.4 Legacy P5 notice probe (ImGui) — [CODE]

- `P5_PushNotice` `probe.cpp:277-294`: calls `Overlay_PushNotice(text, seconds, 0x66FF66)` `:280`; emits `notice_show` `:288`, `overlay_notice_push` `:292`, `[P5] notice_show` `:293`.
- State machine: `P5_RecordShow` `probe.cpp:1836-1850`; `P5_Tick` starts `probe.cpp:~1855` (checks `p5Enable && g_overlayOk` `:1856`; trigger key `:1897-1899`; fade-start `:1939-1946` -> `notice_fade_start`; hide detect `:1949+`). Fade/hide detail: [DOC] `CORE-V2-NOTES.md:458-467`.
- Call site in 50 ms loop: `P5_Tick(...)` just before feature loop tick (block `probe.cpp:3400-3425`, exact line ~3409 — UNVERIFIED exact).

### 1.5 P5c native-HUD probe mode (only native HUD seam that exists) — [CODE]

- Config fields `common.h:94-102`; helpers `common.h:204-238` (`P5c_ClampDurationSec`, `P5c_ClampDelaySec`, `P5c_ClampReadyTimeoutSec`, `P5c_PhaseNext`); globals `common.h:333-334`.
- Config parse `log.cpp:588-609` (`P5c_Enable`, `P5c_Text`, `P5c_DurationSec`, `P5c_DelayAfterWorldSec`, `P5c_ReadyTimeoutSec`, `P5c_ScreenshotNote`, `P5c_HookSite`); conflict derivation `log.cpp:859+`; config echo `probe.cpp:1634-1642`.
- Static byte table `kP5cExpected` (16 entries) `probe.cpp:2159-2174`; atomics/snapshot `probe.cpp:2177-2209`.
- Event emitters: `P5c_EmitConfigEvent` `probe.cpp:2229-2249` (`p5c_config`), `P5c_EmitResultOnce` `:2251` (`p5c_result`), `P5c_EmitCallEventOnce` `:2278` (`p5c_call`), `P5c_EmitFaultResult` `:2306`.
- Readiness sample on hook thread: `P5c_SampleAndPublish` `probe.cpp:2316-2354` (reads `mgr`, slot 29 via `0x01311470`, vtbl `0x026A95E8`, listener `0x026A9108`, wrapper `+0x1C`, state `+0x08`, queue `+0x6A`; encoded in the 16-entry table `:2159-2174`).
- Direct engine call: `P5c_ExecuteDirectCall` `probe.cpp:2357-2414` (`sub_12AD960` handler, then up to 8x `sub_12AD750`).
- Hook callback: `P5c_OnStepDispatch` `probe.cpp:2417-2444`; naked stub `P5c_EventPumpStub` `probe.cpp:2446-2452` (`call P5c_OnStepDispatch` `:2449`).
- Worker tick: `P5c_WorkerTick` `probe.cpp:2489-2606` (seqlock read only, no engine calls on worker); called `probe.cpp:3418` when `g_cfg.p5cEnable`.
- Conflict abort: `P5c_ConfigConflictAbort` `probe.cpp:2608`; called `probe.cpp:2664-2667` before overlay/hook init.
- Hook install: `probe.cpp:2743` `if (g_cfg.p5cEnable) p5cVr = Hooks_VerifyAndInstallTarget(HT_P5C_EVENT_PUMP);`; hook candidate `hooks.cpp:33-35`; trampoline `g_p5cPumpTrampoline` `probe.cpp:2177`, set by `Hooks_VerifyAndInstallTarget` (`hooks.cpp:657` switch case).
- Rules/limits: [DOC] `CORE-V4-P5C-report.md:21` (P5c-only conflict: any feature/P2/P4/P6/Observe/Snapshot/overlay/hook-site != `0x45C130` refuses), `:31` (no overlay in P5c mode), `:43` (one 0x1C stack event `+0x08` text ptr, `+0x0C` duration, `+0x10` -1, `+0x14/0x18` 0), `:88-93` (live-unverified; no claim for multi-line/fade/world reload).
- **Not wired to features**: `Feature_Notify` never touches the P5c path; P5c is a separate one-shot probe mode disabled by default and incompatible with `featureAny` — [CODE] `probe.cpp:2664-2667`, `log.cpp` conflict block (`CORE-V4-P5C-report.md:21`).

### 1.6 Reroute points for a native HUD sink (what would have to change)
1. `Feature_Notify` (`features.cpp:526`) — swap/augment `Overlay_PushNotice` with a native-sink call; keep sanitize/dedupe/journal (`:484-550`).
2. `FeatureEmitOverlayUnavailable` (`features.cpp:161-175`) — semantics of "shown" (`g_overlayOk` `features.cpp:524`, `1801`) would need a native-sink-ready flag.
3. Panel: `RebuildPanelIfDirty` (`features.cpp:267-284`), `Feature_RequestShowPanel` (`:470-475`), `Overlay_TogglePanel` fallback (`:1078`), overlay `DrawPanel` (`overlay.cpp:458-483`) — either native multi-line/label sink or keep panel on ImGui and route only notices.
4. Overlay init/config coupling: `probe.cpp:2675-2709` (starts overlay whenever `featureAny`); a native-only build would have to decouple `g_overlayOk` from the native sink status.
5. P5c path itself: `P5c_ExecuteDirectCall` (`probe.cpp:2357`) is the only proven-shape call; a general sink needs a safe per-frame/UI-thread anchor (P5c uses the `0x45C130` hook thread, which [DOC] `SPEC-NATIVE-INTEGRATION.md:31` and `CORE-V4-P5C-report.md:89` warn is a multi-TID step-pool callback, not proven UI-thread-safe).

---

## 2. Feature state machines, journal events, persistence, engine writes

Common plumbing in `features.cpp`: `Feature_EmitEvent` `:408`, `Feature_QueueEvent` `:419`, `Feature_EventCount/At` `:425/:430`, `Feature_MarkDirty` `:459`, `Feature_MarkPanelDirty` `:465`, `Feature_IsEnabled` `:395`, `Features_Tick` (1 Hz ordered Manhunt->Nemesis->Contracts->Empire) `:1011-1063`, `Features_LoopTick` (50 ms) `:1065-1106`, `Features_ProcessDeferred` `:1108+`, `Feature_OnHookRecord` `:554`, `Features_Init` `:652` (calls `State_PeekFeatures`/`State_LoadFeatures` in block `:676-678`), `Features_OnExit` `:1003-1009`.
Persistence: `State_LoadAndLog` `state.cpp:1399`, `State_Save` `:1612`, `State_LoadFeatures` `:1663`, schema v1 writer `state.cpp:929`, schema v2 writer `:1106`, atomic write temp+`MoveFileExW` `:1303/:1313`, corrupt quarantine `:1253`; feature-health queue drain in `Features_Tick` (`features.cpp:1022-1033`).
Sidecar gate: `P6_Enable=1` + explicit `[Core] StatePath` under run dir + `[Core] LogDir` required (`features.cpp:679-691`). State structs/caps in `state_features.h:10-14` (roster 64, offers 16, territories 16).

### 2.1 Manhunt (O2) — `feature_manhunt.cpp` (+ `state_features.h:34-51`) — [CODE]
- **Pure sidecar**: heat (`double heat`), tier via `MhCalcTier` `:72-78`, max-active `MhMaxActive` `:80-85`, heat update events `MhEmitHeatUpdate` `:95-111` / `MhEmitHeatUpdateHp` `:115-138`, delta clamp `MhApplyHeatDelta` `:268-274`, runtime hunter slots `MhHunterRT` `:34` + pending HP queue `:27-33,63-67`, mirror `MhMirrorState` `:231-260`, panel `Manhunt_DescribePanel` `:892`.
- **Heat source**: `MhObserverHpSource` `:156-158` (`observer_hp` default vs `notoriety`); `Manhunt_OnHealthRecord` `:515-560` consumes queued records (`cand==observer health_setter`, life drop, `:522`); `notoriety` legacy path in `Manhunt_Tick` `:561+`.
- **Dispatch**: `MhDispatchHunter` `:359-413` (`manhunt_dispatch` `:405`, notify `:409`); conscript from snapshot soldiers `:848` (template/pool from snapshot, e.g. `world_npc`/`bound_npc`, `:401`); clone branch `:784-797` (`Feature_TakeCloneSpawnResult` `:784`, `Feature_BeginCloneSpawn(REQ_CLONE_MANHUNT,...)` `:797`, alive check `:796`); skip event `:871`. Dispatch skip when resolution occurred same tick [DOC] `feature_manhunt.cpp:8-12`.
- **Resolution**: `MhResolveOne` `:276-357`; drops `kMhKillHeatDrop=10` `:23`, `kMhSurviveHeatDrop=5` `:24`; queues `FeatureEvent` `:304,:328`; `MhEmitResolution` `:184-207` (`manhunt_resolution` `:203`); `manhunt_heat_update` `:337`; notify `:350`; clone despawn `Probe_FeatureDespawnClone` `:353`.
- **World leave**: `Manhunt_OnWorldLeave` `:466+` (result `lost`, notify `:497`); init/restore `Manhunt_Init` `:430-463` (`manhunt_restore` `:459`).
- **Engine touch (only if `Manhunt_HunterSource=clone` and P2 enabled)**: `Probe_FeatureCloneAlive/DespawnClone/BeginCloneSpawn`; otherwise sidecar only.

### 2.2 Nemesis (O3) — `feature_nemesis.cpp` (+ `state_features.h:53-85`) — [CODE]
- **Pure sidecar**: captain roster cap 64 (`state_features.h:10,53-74`), `NmApplyTraitMods` `:87`, `NmGenerateCaptain` `:108`, `NmScheduleNextAmbush` `:130-137` (uses `director_cooldown_scale` `:134`), `NmEmitResolution` `:141-156` (`nemesis_resolution` `:153`), `NmEmitEncounter` `:160-174` (`nemesis_encounter` `:173`), panel `Nemesis_DescribePanel` `:654`.
- **Promotion**: `NmPromoteFromEvent` `:183-243` — from Manhunt resolution events (`player_died` -> `player_defeated`; `timeout/lost/despawned/escaped` -> `hunter_escaped`, `:185-193`), capped (`roster_full` `feature_error` `:195-201`), `nemesis_promote` `:231`, notify `:236`, dirty `:239`; called `:355`.
- **Ambush / reappearance**: `Nemesis_Tick` `:340+` — consumption of events `:340-463` (schedule `:435,:444,:450`, escape notice `:451-455`, clone despawn `:457`); dispatch section `:465-649` (`next_ambush_utc` `:487-489`, clone result `:499`, clone begin `:552`, distance window `:564,:582`, `nemesis_dispatch` `:537,:628`, notify `:543,:634`, dirty `:649`).
- **ship_unproven**: `features.cpp:788-790` `if (!disabled && g_cfg.nemesisShipVariant != 0) FeatureEmitError("nemesis","O3-1","ship_unproven", ...)`; config key `log.cpp:786`; field `common.h:167` (default 0). **No naval/ship/fleet code exists** — trait/stat_delta/director_mods are ledger+display only (`feature_nemesis.cpp:216-231`).
- **Engine touch**: only clone spawn/despawn via probe wrappers (P2 route), as above.

### 2.3 Contracts (O4) — `feature_contracts.cpp` (+ `state_features.h:87-115+`) — [CODE]
- **Pure sidecar**: `CtFindOffer` `:68`, `CtRemoveOffer` `:77`, `CtPickTargetSoldier` `:87`, `CtOfferExpired` `:359`, `CtEmitProgress` `:116-130`, `CtEmitFail` `:134-145`, `CtEmitError` `:342-356` (`contracts_error` `:355`), panel `Contracts_DescribePanel` `:766-779`.
- **Offer generation**: `CtGenerateOffers` `:259-340` (seeded deterministic; `contracts_generated` `:331`; notify `:336`; dirty `:338`; key `Contracts_Seed`, `Contracts_Offers` `log.cpp:790-791`). Templates only `assassinate|hunt|survive` (`state_features.h:97`; [DOC] `phase3\IMPLEMENTATION-NOTES.md:248` says `collect`/`ship_sink` deferred).
- **Accept/abandon**: hotkey edges `Feature_ConsumeKeyEdge(FEAT_KEY_ACCEPT/ABANDON)` `:499-500` (config `Contracts_AcceptKeyVK`/`Contracts_AbandonKeyVK`, `log.cpp:814-816`); accept flow `:521-610` (`contracts_accept` `:601`, notify `:605`); refusals via `CtEmitError` (`:524,:534,:548`); abandon `CtFailActive("abandoned",...)` `:619` / `no_active` `:622`; tick entry `Contracts_Tick` `:471-764` (expire `:505-511`, generate `:516-518`, accept/abandon `:499-625`, active progress/deadline `:630-760`, dirty `:761`).
- **Complete/fail**: `CtCompleteActive` `:182-257` — credits ledger only, **`"engine_reward_written":0`** `:226` (also log `:237`); `contracts_complete` `:228`; notify `:232`; queues event `:248`; `CtFailActive` `:148-180` (notify `:165`, queues event `:177`). World leave `Contracts_OnWorldLeave` `:408-430`; health records `Contracts_OnHealthRecord` `:432+`; init/restore `Contracts_Init` `:374-406`.
- **Engine touch**: none (pure sidecar + overlay).

### 2.4 Empire (O5) — `feature_empire.cpp` (+ `state_features.h` territory struct) — [CODE]
- Pure sidecar/director layer (header comment `:1-6`): seeds `kEmSeeds` `:19-25`; `Empire_EnsureSeeded` `:65`; `Empire_Init` `:105-174` (`empire_state` `:150`, `empire_restore` `:170`); `Empire_OnWorldLeave` `:177`.
- **Effects consumed by other modules**: `Empire_HeatDecayMult` `:182-192` (Manhunt calm decay multiplier), `Empire_RewardMult` `:194-204` (Contracts reward multiplier), `Empire_GetCurrent` `:206-217`, `Empire_OnEffectConsumed` `:219-240` (`empire_effect` `:237`).
- **Cycle key**: `Empire_Tick` `:242-359` — `Feature_ConsumeKeyEdge(FEAT_KEY_EMPIRE_CYCLE)` `:256` (`Empire_CycleKeyVK` `log.cpp:839`), `empire_select` `:271`.
- **Influence/flip**: consumes resolved feature events `:277-312` (`empire_influence` `:310`), flips at `influence >= Empire_FlipThreshold` `:321-327`, `empire_flip` `:340`, notify `:347`, panel request `:350`, dirty `:357-358`.
- **Engine touch**: none (no entity spawn, no faction/region writes).

### 2.5 Engine writes/hooks that exist today (all files) — [CODE]

| Seam | Where | Behaviour |
|---|---|---|
| `health_setter` `0x019FB4C0` | `hooks.cpp:30` (prologue), `:178-189` `Detour_HealthSetter`, `:104` `RecordHealthEvent` | **Observer only**: records to ring (`RingPush` `:80`), forwarded to original; drained `Hooks_DrainRing` `:771` from `probe.cpp:3006`; health_bind/crosscheck events `hooks.cpp:428,478,516`. Installed when `Observe_Enable` (`probe.cpp:2738`). |
| `player_health_setter` `0x0115ACC0` | `hooks.cpp:31`, `:191-201` | Observer only; installed `probe.cpp:2739`. |
| `event_send` `0x00A014A0` | `hooks.cpp:29`, `:137-153` | Observer only; installed only if `Observe_EventSend` `probe.cpp:2740`. |
| `damage_reaction` `0x0173E190` | `hooks.cpp:28`, `:155-175` | Observer candidate (in `kCand`; not installed by feature code — UNVERIFIED whether any path installs it; no `Hooks_VerifyAndInstallTarget(HT_DAMAGE_REACTION)` found in the read ranges). |
| `pad_hook` `0x00744CF0` | `hooks.cpp:32`, `~:207-250` `Detour_GetUnusedPadID` | Slot-allocator detour: when `g_padBlock` set forces first null slot into `*out` (P2 clone route only); installed `probe.cpp:2736` only `if (g_cfg.p2Enable)`. **Not** a button/input hook. |
| `p5c_event_pump` `0x0045C130` | `hooks.cpp:33-35`, installed `probe.cpp:2743` only `if (p5cEnable)`; stub/call `probe.cpp:2417-2452`, `:2357` | **P5c-only** native HUD probe: calls `sub_12AD960`, `sub_12AD750`. Never installed with features on (P5c conflict). |
| Display style patch | `display.cpp:23-25` expected bytes at base+`0x65A0`; `DispStylePatch` `:54`; `DispStyleDetour` `:67-75` (writes `ESI=0x80000000` borderless vs `0x00CA0000`); guarded install `:191-214`; `[Display]` log `:232-240` | Only engine write outside P2/P5c; runs at DLL attach when host is `AC4BFSP.exe`. `m_FullScreen` offset `0x1B13`, option RVAs `0x26C07D3`/`0x26BECC0` [DOC] `phase3\IMPLEMENTATION-NOTES.md:20`, allowlist `verify_features.py:177-180`. |
| Feature clone spawn/despawn | `features.cpp:592` `Feature_BeginCloneSpawn`, `:1108` `Features_ProcessDeferred` -> `Probe_FeatureSpawnClone` `probe.cpp:2105-2132` -> `DoSpawn`; `probe.cpp:2100-2103` `Probe_FeatureDespawnClone` -> `DoDespawn` | Existing P2 worker spawn route; requires `p2Enable` + route verified + pad hook (`features.cpp:734,782`); deferred out of enumerating ticks (`features.cpp:597`). Only used when `Manhunt_HunterSource=clone` / `Nemesis_HunterSource=clone`. |
| Forbidden (verify gate) | `verify_features.py:159-171` | Feature modules must not contain faction/naval/upgrade, FightManager/StartFight, inventory/money/progression/shop, FightSettings/WeaponComponent, event_send VAs, or `VaFromAbs`/`WriteProcessMemory`/`CreateRemoteThread`/`InlineHook`/`Faction`/`ModPackage` tokens; no `0x0xxxxxxx` engine VAs in pure feature modules (`:172-174`). |

---

## 3. Input / hook framework — [CODE]

- Hook target ids: `common.h:24-28` (`CAND_*`) and `common.h:34-40` (`HT_NONE=0, HT_EVENT_SEND=1, HT_DAMAGE_REACTION=2, HT_NPC_HEALTH=3, HT_PLAYER_HEALTH=4, HT_PAD=5, HT_P5C_EVENT_PUMP=6`).
- Candidate table `hooks.cpp:26-37` (name, abs VA, expected bytes, stolenLen 6 each); `HookSlot` `:39-48`; `kMaxSlots=8` `:50`; `g_slots` `:51`; original fn pointers `:57-61`; hook record ring `HookRec` `:65`, `kRingCap=512` `:74`, `RingPush` `:80`, `Hooks_RingDropped` `:766`, `Hooks_DrainRing` `:771`.
- Length decoder/trampoline/patch: `ModRmEnd` `hooks.cpp:254`, `DecodeStolenLen` `:272-321`, `BuildTrampoline` `:323-334`, `PatchE9` `:336-355`, `HexOfBytes` `:357`.
- Install/restore: `Hooks_TargetInstalled` `:568`, `Hooks_VerifyAndInstallTarget` `:576-715` (decode check `:615`, trampoline `:628`, detour switch `:637-660` incl. `HT_PAD` `:653` and `HT_P5C_EVENT_PUMP` `:657`, `PatchE9` `:668`), `Hooks_VerifyAndInstall` `:717`, `Hooks_Restore` `:728`, `Hooks_InstalledCount` `:753`.
- Install order at startup (after gate MATCH): `probe.cpp:2728-2743` — P1-3 candidate, `HT_PAD` iff `p2Enable` `:2736`, observer `HT_NPC_HEALTH` `:2738` / `HT_PLAYER_HEALTH` `:2739` / `HT_EVENT_SEND` `:2740` iff `observeEnable`, `HT_P5C_EVENT_PUMP` `:2743` iff `p5cEnable`. `Hooks_Restore` at exit (`probe.cpp:3432+` cleanup block, exact line UNVERIFIED; [DOC] report `:45`).
- Hotkeys (keyboard only): 50 ms worker loop (`probe.cpp:3001-3425`, `Sleep(10)` x5 `:3422-3425`); `GetAsyncKeyState` polls `probe.cpp:3014` (ActionKeyVK), `:3034` (P2 spawn), `:3039` (P2 despawn), `:3044` (P4 read), `:3049-3053` (P6 save + Ctrl+Alt), edge re-arm `:3073-3084`; `Features_LoopTick` `features.cpp:1065-1096` uses Ctrl+Alt+VK modifier-held check via `Feature_HotkeyStep` `features.cpp:450-457` (verify assertion `verify_features.py:281`).
- Config keys (`*_KeyVK` / `*_Key`): `ActionKeyVK` `log.cpp:384`; `P2_SpawnKeyVK` `:413` (and `P2_DespawnKeyVK` nearby `:415-430` — exact line UNVERIFIED); `P5_TriggerKey` `:570` (default 0x4E); `Feature_PanelKeyVK` `:693`; `Contracts_AcceptKeyVK` `:814`; `Contracts_AbandonKeyVK` `:816`; `Empire_CycleKeyVK` `:839`; `P6_SaveKeyVK` (line in `:500-535`, UNVERIFIED exact). Fields `common.h:134,191` (feature keys); contracts key fields `common.h:175-176` (block `common.h:165-177`, UNVERIFIED exact lines).
- **LB / pad-button input**: nothing exists. The only controller-related code is the `HT_PAD` slot allocator (`hooks.cpp:~207-250`) and its `P2` role; no XInput/joypad button read, no input mapping table, no `PadManager` button poll. For LB (hold-to-dismiss) call-in one would need (leads only, all **UNVERIFIED**):
  1. Static RE in IDA of the pad/action mapping for AC4BFSP (find where LB maps to an action/toggle; check AC4BFMP for absence claims per `SPEC:35`).
  2. A new hook candidate in `hooks.cpp:kCand` (room: `kMaxSlots=8`, currently 6 entries incl. `none`; 5 real targets + p5c) with 6-byte decodable prologue, or reuse `HT_PAD` detour extension for button state.
  3. A hold-vs-tap timing edge in the existing 50 ms loop (`probe.cpp:3001+`) or a new edge in `Features_LoopTick`; note `Detour_GetUnusedPadID` runs in engine thread and currently only writes a slot id (`hooks.cpp:~207-250`) — any added logic must stay inside `__try`.
  4. Gamepad-vs-keyboard gating for existing feature hotkeys (today Ctrl+Alt+VK only, `features.cpp:1068-1070`, `verifier :281`).

---

## 4. Build / verify chain — [CODE]/[DOC]

- Build: `src\AC4LivingCaribbean\build.cmd` (x86; `vcvarsall.bat x86` from VS2022 BuildTools; `msbuild ... /t:Rebuild /p:Configuration=Release|Debug /p:Platform=Win32 /p:PlatformToolset=v143 /m:1`; output `build\AC4LivingCaribbean.asi`; prints size + `certutil -hashfile ... SHA256`). Build script itself does not install/launch.
- Current pin — **CORE-V4-P5C**: `build\AC4LivingCaribbean.asi` **729,600 B**, SHA-256 `4e114198c498b87bc69fb992c0d1003857cbc6cc7cb73633d88fc6950052f011`; cached copy `work\phase2\build-cache\AC4LivingCaribbean-CORE-V4-P5C-4e114198.asi` present ([DOC] `CORE-V4-P5C-report.md:5,66`, `phase4\hud-re\IMPLEMENTATION-NOTES.md:6`).
- Prior pin — **CORE-V3E** (feature cards oracle): 717,824 B, `fd28d87a28e96c3925592ba8a22b95bcabf75caef41cd0ff785a6835e66687ea`; cached `work\phase2\build-cache\AC4LivingCaribbean-CORE-V3E-fd28d87a.asi` present ([DOC] report `:5`; `SPEC:3`). Build-cache also holds V2B/V2C/V3/V3-final/V3B/V3C/V3D.
- Offline verify results recorded on the CORE-V4-P5C final sources (not re-run in this audit) [DOC] `CORE-V4-P5C-report.md:66-74`, `phase4\hud-re\IMPLEMENTATION-NOTES.md:7-8`:
  - Build log `work\phase3\build_core_v4_p5c.log`, 0 warnings `/W4`, exit 0.
  - PE check `py -3 work\phase1\plugin\pe_check.py` -> `work\phase3\pe_check_v4_p5c.log`: machine `0x014C`, magic `0x010B`, chars `0x2102`, nsec 6, imports unchanged, commit/tree markers True.
  - Legacy selftest `work\phase2\core\build_selftest.cmd` -> `selftest_run.log`: **pass=91 fail=0**.
  - Feature selftest `work\phase3\verify\build_selftest_features.cmd` -> `selftest_features_run.log`: **pass=202 fail=0** (186 CORE-V3E + 16 P5c).
  - `work\phase3\verify\verify_features.py` -> `verify_features.log`: **fail=0** (prints ASI size/sha; no hard pin). Script structure: forbidden-token scan `:159-171`, no engine VAs in feature modules `:172-174`, display allowlist `:175-180`, hotkey modifier check `:281`, ASI PE check `:325-335`, result line `:337-338`.
  - `work\phase2\core\verify_source.py` -> `work\phase2\core\verify_source.log`: **fail=0** (expects 6 existing prologue literals, no pin).
  - `test_v3c_format.py`, `test_v3d_format.py`: **fail=0**.
- Build-cache copies: only `D:\...\work\phase2\build-cache\*.asi`; [DOC] report `:74` states cached V3E untouched, no writes to `oracles\*`, `work\phase1\*`, `runs\*`, `build-cache\*`.
- This audit re-ran nothing; numbers above are documentary.

---

## 5. Honest status per SPEC item

| SPEC item | VERIFIED in current code [CODE] | UNPROVEN / deferred (leads, not evidence) |
|---|---|---|
| **1. Live Manhunt (native)** | Heat from observer `health_setter` records (observer_hp) `feature_manhunt.cpp:515-525`; tier/notice/decay/cooldown `MhCalcTier` `:72`, `Manhunt_Tick` `:561+`; conscript dispatch from `entity_snapshot` soldiers `:848` (`template`/`pool` from snapshot `:401`); optional clone via P2 (`:784-797`); resolution kill/death/timeout/lost `MhResolveOne` `:276-357`, `Manhunt_OnWorldLeave` `:466+`; `Probe_FeatureDespawnClone` `:353`. No engine spawn in default conscript path. | Vanilla bounty-hunter archetype/model availability, notoriety-driven engine dispatch, "kill special NPC without alerting" identity/condition, silent-kill detection: none in code; `SPEC:7-9` explicitly "leads, not evidence", must be located in binary first. Observer hook install / NPC records / soldier binding / clone spawn live-unverified per `CORE-V2-NOTES.md:920`. |
| **2. Nemesis Captains (naval)** | Land-only promotion `NmPromoteFromEvent` `feature_nemesis.cpp:183-243`; ambush scheduling/dispatch `Nemesis_Tick` `:465-649`; roster/traits ledger `state_features.h:53-85`; `Nemesis_ShipVariant!=0` -> `feature_error{code:"ship_unproven"}` `features.cpp:788-790`; traits/stat_delta/director_mods only emitted `feature_nemesis.cpp:216-231`. | Naval Nemesis, fleet scaling (more ships/bigger fleet), engine stat/weapon/template/fleet writes, boarding-option UI/event flow, sink/despawn signals: **UNPROVEN** (`SPEC:13-15`; `CORE-V2-NOTES.md:843-848` no fleet/forge/faction writes; `phase3\IMPLEMENTATION-NOTES.md:239` land-only). |
| **3. Infinite Contracts (pigeon coop)** | Sidecar seeded offers `CtGenerateOffers` `feature_contracts.cpp:259-340`; accept/abandon edges `:499-625` (`Contracts_AcceptKeyVK`/`AbandonKeyVK` `log.cpp:814-816`); complete/fail `:182-257` / `:148-180`; templates `assassinate|hunt|survive` `state_features.h:97`; credits ledger only `engine_reward_written:0` `feature_contracts.cpp:226`; overlay notice/panel only. | Pigeon-coop entity/interaction, cutscene/popup/exposition, vanilla contract offer generation/accept/reject reuse, engine wallet payout, repeatable generation offline SP: **UNPROVEN** (`SPEC:19-21`; `CORE-V2-NOTES.md:843-844`; `collect`/`ship_sink` deferred `phase3\IMPLEMENTATION-NOTES.md:248`; only `survive` live-tested `SPEC:19`). |
| **4. Empire (LB assassin call)** | Pure sidecar influence/flip/effects/cycle `feature_empire.cpp:105-359`; heat decay x0.5 and reward x1.25 consumed by Manhunt/Contracts (`:182-240`); cycle hotkey Ctrl+Alt+F9-class key `Empire_CycleKeyVK` `log.cpp:839`; flip notice `:347` + optional panel show `:350`. No entity spawn, no follower/AI control, no controller input. | Vanilla "call assassins" ability, LB binding/pad hook, assassin archetype spawn/follow/protect/dismiss APIs, region-ownership gating, thread-safety, controller-vs-keyboard mapping: **UNPROVEN** (`SPEC:25-27`). Existing `HT_PAD` is a slot allocator (`hooks.cpp:~207-250`), not input. |
| **5. Native HUD ("where possible")** | P5c probe mode exists: `0x45C130` hook + `sub_1311470(mgr,29)` readiness + `sub_12AD960`/`sub_12AD750` direct call (`probe.cpp:2316-2452`, table `:2159-2174`), default off, P5c-only conflict (`CORE-V4-P5C-report.md:21`), static 16-entry bytes check (`:53`). All feature notices/panel are **ImGui-only** (`features.cpp:526`, `:277-279`; `overlay.cpp:387-483,629-640`). | P5c runtime readiness/slot 29/wrapper/rendering: **no live run yet** ([DOC] `CORE-V4-P5C-report.md:88-93`; `phase4\hud-re\IMPLEMENTATION-NOTES.md:63`). Not a proven general sink: fade/multi-line/world reload/event-queue unproven; `0x45C130` multi-TID step-pool callback not a safe UI/Flash-thread anchor (`SPEC:31`); fallback layers `CriticalMessageComponent` slot 24, `MenuManager` slots 2/14/23, `FireData` SWF decode deferred; event-queue `sub_649FE0` unproven (`CORE-V4-P5C-report.md:93`). |
| **Cross-cutting deferred** | — | Engine wallet/faction/stat/economy writes absent; region detection absent; no soak test recorded in the docs read; clone spawn live-unverified (`CORE-V2-NOTES.md:920`); feature HUD/panel rendering live-unverified (`phase3\IMPLEMENTATION-NOTES.md:316`); display style-site live status static/offline only (`phase3\IMPLEMENTATION-NOTES.md:144`). |

---

## Integration points (compact)

| # | Seam | File:line | Kind | For native integration |
|---|---|---|---|---|
| 1 | `Feature_Notify` | `features.cpp:478` (sink `:526`) | Text -> ImGui notice | Primary notice reroute point; keep sanitize/dedupe/journal |
| 2 | `FeatureEmitOverlayUnavailable` | `features.cpp:161-175` | Failure notice | Needs native-sink-ready flag instead of `g_overlayOk` |
| 3 | Panel build/rebuild/show/toggle | `features.cpp:203`, `:267-284`, `:470-475`, `:1074-1078`; `overlay.cpp:458-483` | ImGui panel | Native label sink or leave panel ImGui |
| 4 | Overlay Init/Poll | `probe.cpp:2675-2709`, `:1791-1833`, `:3010` | DXGI swap-chain patch | Decouple `featureAny` from overlay if native-only |
| 5 | Legacy P5 notice | `probe.cpp:277-294`, `1836-2050+` | ImGui P5 probe | Separate; overlay-only |
| 6 | P5c native HUD probe | `probe.cpp:2357`, `:2316`, `:2417-2452`, `:2489`, `:2664-2667`, `:2743`; `hooks.cpp:33-35`; `log.cpp:588-609` | Hook `0x45C130` + direct call slot 29 | Only existing native HUD shape; P5c-only, default off, live-unverified |
| 7 | Feature engines | `feature_manhunt.cpp:276/359/515/561`; `feature_nemesis.cpp:183/340/465`; `feature_contracts.cpp:148/182/259/471`; `feature_empire.cpp:242` | Pure sidecar + journal | No changes needed for HUD reroute (consume events/notices) |
| 8 | Engine write hooks | `hooks.cpp:26-37,178-201,207-250`; `probe.cpp:2736-2743` | Observe/patch | Health observers (0x019FB4C0/0x0115ACC0), pad slot allocator 0x00744CF0, P5c 0x0045C130 |
| 9 | Display borderless | `display.cpp:23-25,54,67-75,191-214` | Style patch base+0x65A0 | Only non-probe engine write; always on |
| 10 | Clone spawn | `features.cpp:592`, `:1108`; `probe.cpp:2100-2132` | Engine spawn via P2 | Requires P2 + route verify + pad hook |
| 11 | Hotkeys/input | `features.cpp:450-457`, `:1065-1096`; `probe.cpp:3001-3085`; `log.cpp:693,814,816,839` | Keyboard Ctrl+Alt+VK only | LB/pad input: no code; needs static RE + new candidate (UNVERIFIED) |
| 12 | Build/verify | `build.cmd`; `work\phase3\verify\verify_features.py:159-180,281,325-338`; `work\phase2\core\verify_source.py` | Toolchain | Pin CORE-V4-P5C 729,600 B `4e114198…52f011`; V3E cache `fd28d87a…6687ea` |
