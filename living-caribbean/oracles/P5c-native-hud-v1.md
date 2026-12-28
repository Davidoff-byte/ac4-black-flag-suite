# P5c-v1 - Native In-Game HUD Notice Probe (frozen native-HUD probe card, v1; CORE-V4-P5C)

| Field | Value |
|---|---|
| **Card ID** | `P5c-v1` |
| **Title** | Native In-Game HUD Notice Probe - one-shot direct native call to the `HudMessageComponent` message handler `sub_12AD960` + self-driven update `sub_12AD750` on the engine step thread (`Engine::StepDispatchEvents` thunk hook `0x0045C130`, HUD manager slot 29) in a P5c-only no-overlay probe build; binary probe only (raw wide-string notice, fixed duration; no feature delivery, no overlay release claim) |
| **Phase** | `4` (native-HUD exploration; run root `work\phase2\runs\`) |
| **Version** | `v1` (frozen) |
| **Frozen UTC** | `2026-12-21T05:59:05Z` |
| **Status** | `PENDING` (authoring state; never claim passed in a card) |
| **Executor** | role / session (filled by executor) |

> **Live executor rule:** explicit **user approval** recorded in the run `notes.md` (who/when/scope) is required
> before installing `AC4LivingCaribbean.asi` + `AC4LivingCaribbean.ini`, launching `AC4BFSP.exe` offline SP,
> loading the Havana land save, capturing screenshots, and closing the game. Offline single-player only;
> `AC4BFMP.exe` is out of scope; never touch anti-cheat/DRM/ownership/online; never edit the exe, saves or
> prior-art files (`dinput8.dll`, `AC4Coop.*`, `coop_ui\`, `ZZ_AC4Mods*`, Community Patches, `*.forge`). Install
> only our own `.asi` + `.ini`; back up saves and write pre/post manifests; kill only by recorded PID. Every VA
> and static fact below is **STATIC / UNVERIFIED LIVE** (from `work\phase4\hud-re\HUD-RE-PHASE0.md`,
> `work\phase4\hud-re\P5C-PROBE-DESIGN.md`, `work\phase3\CORE-V4-P5C-report.md`) unless marked as observed by
> this run. PASS criteria are binary; never edit this frozen card or its template after a result (version a new
> card instead).
>
> **User requirement being tested:** the final UI must be drawn in the game's own in-game HUD, **not** the ImGui
> overlay. This card is a binary probe only: one raw wide-string native notice of fixed duration in one active
> world. A PASS proves only the observed one-shot native call/readiness/queue-drain/visibility evidence; it ships
> no feature and does not by itself remove or replace the ImGui overlay anywhere.
>
> **No-overlay rule (P5c-only mode):** the build/config must ensure the ImGui/DXGI overlay is **never
> initialized and never drawn** in this run. With a valid P5c-only config (`P5_Enable=0`, `Overlay_Enable=0`,
> `P5_Adapter=none`, all `[Features]` enables 0, `P2_Enable=0`, `P4_Enable=0`, `P6_Enable=0`, `Observe_Enable=0`,
> `Snapshot_Enable=0`, P1 probes off, `AllFeatureSubsystems=0`) the overlay init condition
> (`p5Enable || featureAny`) is false, `Overlay_PollStatus()` is skipped when `P5c_Enable=1` and `g_overlayOk`
> stays false, so no ImGui window/notice/panel is created or drawn. Any `overlay_init`/`overlay_capture`/
> `imgui_ready`/`overlay_present_first_seen`/`notice_show`/`overlay_notice_push` event, or any visible ImGui
> overlay window/notice box/panel in the screenshot, makes the run invalid = **FAIL**.
>
> **Scope honesty:** the probe's single engine action is one direct native call sequence on the engine step
> thread: `sub_12AD960(inst,&ev)` (HudMessageComponent raw wide-text message handler, `ev+0x10=-1` = no
> localization id) followed by up to 8 self-driven `sub_12AD750(inst)` update calls until the component queue
> count reaches 0. No engine event-queue call (`sub_649FE0`/`sub_4545A0`), no listener registration
> (`sub_796370`), no localization resolver (`sub_6CB050`), no engine stat/economy/weapon/faction/ship writes, no
> save/state writes (P6 off; no state file is loaded or written; `[Core] StatePath` is optional and unused in
> P5c-only mode). State machine is one-shot: terminal DONE/FAULT never re-arms.

## Prerequisites (all must be true or card is BLOCKED)
- [ ] **User approval** recorded in `notes.md`: explicit OK to install only our `.asi`+`.ini`, launch
      `AC4BFSP.exe` offline SP, load the designated Havana land save (Edward at the dock / town), let the
      one-shot probe run, capture screenshots, close the game.
- [ ] **Co-op baseline:** accepted baseline **`coop_state = inert_unarmed`** (recorded from `oracles\results\P1.md`
      P1-1 v1 run: `[Init] not started by the co-op launcher - inert`). No co-op file is armed/edited/launched.
- [ ] **Prior recorded results (context only; never assumed PASS for this card):** **P1-2 PASS**, **P1-3 PASS**;
      **P5-1 PASS** (v2, CORE-V2B), **P6-1 PASS** (v2, CORE-V2B); **P4-v4 FAIL** (notoriety fields never change);
      **P2-v2 FAIL** on CORE-V2B; feature cards on the separate CORE-V3E build (`fd28d87a…6687ea`, cached copy
      `work\phase2\build-cache\AC4LivingCaribbean-CORE-V3E-fd28d87a.asi`, untouched): **O2-v4 PASS**, **O3-v5
      PASS**, **O5-v4 pending** — none of these is evidence for this card. This card runs on the separate
      CORE-V4-P5C probe build (`4e114198…52f011`, below) and makes no feature claim; its own journal events
      (`p5c_*`, `hook_verify`/`hook_installed`, `clean_exit`) + screenshot are the live evidence.
- [ ] **Static references recorded:** `work\phase4\hud-re\HUD-RE-PHASE0.md` (static evidence),
      `work\phase4\hud-re\P5C-PROBE-DESIGN.md` (design), `work\phase3\CORE-V4-P5C-report.md` (implementation
      report), `work\phase4\hud-re\IMPLEMENTATION-NOTES.md` + `work\phase3\IMPLEMENTATION-NOTES.md` §14 —
      sha256 of each recorded in the run `notes.md` / manifest.
- [ ] **Backup + hash manifest:** save folder backed up (`tools\save-backup.py backup` pattern); pre-run sha256
      manifest of the save folder and game-dir baseline (`dinput8.dll`, `AC4Coop.*`, `known_builds.txt`,
      `*.forge`, `ZZ_AC4Mods*`, `coop_ui\`) written to `work\phase2\runs\<run-id>\manifest-pre\`. Fresh run dir
      created (e.g. `work\phase2\runs\P5c-v1-1\`) with absent/empty `state\`, outside the game dir/saves.
- [ ] **Exe sha gate:** `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`
      (45,056,040 B); journal `exe_gate` verdict `MATCH`; `AC4BFMP.exe` not involved.
- [ ] **Build under test (CORE-V4-P5C):** `AC4LivingCaribbean.asi` **729,600 bytes**, sha256
      **`4e114198c498b87bc69fb992c0d1003857cbc6cc7cb73633d88fc6950052f011`** (cached at
      `work\phase2\build-cache\AC4LivingCaribbean-CORE-V4-P5C-4e114198.asi`; default borderless display; P5c
      probe mode default off; no build after this pin). Journal header/`asi_sha256` and `[Build] asi=<sha>` must
      show this sha; any other build = BLOCKED (do not run this card against another build; the CORE-V3E
      feature build has no P5c mode and is not valid here).
- [ ] **Run root / paths / state gate:** `[Core] LogDir` absolute under `work\phase2\runs\<run-id>\`;
      `[Core] StatePath` is **optional/ignored** in P5c-only mode (P6 off + features off -> no `state_load`/
      `state_save`/`sidecar_path_check` events, no state file loaded or written; the template still renders
      `STATE_PLACEHOLDER` to a path under the run dir by convention only, never into the game dir/saves; the
      plugin default `<asi dir>\state\...` is never used); `AllFeatureSubsystems=0`; only our `.asi`+`.ini`
      installed in the game dir.
- [ ] **Config / template:** copy `work\phase3\templates\v10\P5c.ini` next to the `.asi` as
      `AC4LivingCaribbean.ini`, replace `LOGDIR_PLACEHOLDER` and `STATE_PLACEHOLDER` with absolute run-dir paths,
      keep every other key exactly; copy the rendered ini + sha256 into the run dir. `[Features]` has all four
      enables at 0; `[Probe]` has `P5c_Enable=1` with every conflicting toggle at 0/off/none (see template
      comments for the conflict rule; do NOT add `P6_TriggerKey`/`P6_SidecarPath`/`P6_1_StateWrite`/
      `P6_3_SaveSlotHint`/`P6_4_HashOnly`/`P2_AutoSpawn` — presence/nonzero of those forces P6/P2 on and would
      derive `config_conflict`).
- [ ] **Capture / executor:** continuous 2 fps `ffmpeg gfxcapture` window frames as used in the O2/O3/O5 runs
      (the probe takes no screenshots itself); read the growing journal with PowerShell `Get-Content -Raw`
      (not `[System.IO.File]::ReadAllText`); copy the frame closest to the detected `p5c_call` event timestamp
      + 1.5 s to `screenshots\P5c-native-hud.png`; inspect it visually; external watchdog for hang/crash; no
      menu/UI interaction beyond loading the save/world to the active state; no feature hotkeys/panel, no
      `um win` synchronous screenshot calls inside the loop.
- [ ] **Active world:** after boot, the user loads the Havana land save; journal shows `world_transition` →
      `active_world_enter{...}` (and the plain `[Hotkeys] armed after first in-world poll` line). The probe
      worker waits for active world (`inWorld && everActive && activeWorldPtr != 0 && activeWorldPtr !=
      startWorldPtr`) + `P5c_DelayAfterWorldSec` (3 s) + readiness before arming the one-shot fire. Features tick
      only in the active world. No second launch is needed for this card.
- [ ] **Frozen check:** sha256 of this card equals the `oracles/P5c-native-hud-v1.md` entry in
      `oracles\FREEZE-v10.json`; template sha256 equals the `work/phase3/templates/v10/P5c.ini` entry. Never edit
      this card; copy the result table to `oracles\results\P5c-v1.md`.

## Config / template (authoritative copy: `work/phase3/templates/v10/P5c.ini`)
`LOGDIR_PLACEHOLDER` → absolute run LogDir; `STATE_PLACEHOLDER` → absolute run StatePath (optional/unused in
P5c-only mode). `[Display]` omitted (build default `Fullscreen=0 Borderless=1` is borderless windowed).
```ini
[Core]
ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150
GateTestMismatch=0
LogDir=LOGDIR_PLACEHOLDER
StatePath=STATE_PLACEHOLDER
[Probe]
Card=P5c
P1_1_Enable=0
P1_2_GateMismatch=0
P1_3_Candidate=none
P1_4_Enable=0
AllFeatureSubsystems=0
ActionKeyVK=0
P2_Enable=0
P4_Enable=0
P6_Enable=0
P6_AutoSave=0
Observe_Enable=0
Observe_EventSend=0
Snapshot_Enable=0
P5_Enable=0
Overlay_Enable=0
P5_Adapter=none
P5c_Enable=1
P5c_Text=WANTED: Tier 1 heat 19
P5c_DurationSec=4.0
P5c_DelayAfterWorldSec=3
P5c_ReadyTimeoutSec=120
P5c_HookSite=0x45C130
P5c_ScreenshotNote=P5c native HUD notice shot at notice+~1.5s
[Features]
Manhunt_Enable=0
Nemesis_Enable=0
Contracts_Enable=0
Empire_Enable=0
```
Key/conflict notes (all keys parsed in `log.cpp`; defaults shown; every conflicting toggle is 0/off/none so the
derived conflict is 0):
- `P5c_Enable=1` (default `0`) = P5c-only native-HUD probe mode. `P5c_Text` default `WANTED: Tier 1 heat 19`
  (raw UTF-16LE, max 120 wchar_t, empty → default). `P5c_DurationSec=4.0` (float clamp `[0.5, 30.0]`, NaN→4.0;
  `duration_ms` = rounded `sec*1000` = **4000**). `P5c_DelayAfterWorldSec=3` (clamp `[0, 120]`).
  `P5c_ReadyTimeoutSec=120` (clamp `[10, 600]`). `P5c_HookSite=0x45C130` (only this value allowed; any other
  value, including fallback `0x455AC0`, derives `hook_site_not_allowed`; no auto-switch).
  `P5c_ScreenshotNote` is executor metadata only (echoed in `p5c_config`/`p5c_call`/`p5c_result`).
- Conflict rule (`log.cpp`, only when `P5c_Enable=1`): conflict if `AllFeatureSubsystems != 0`
  (`allfeaturesubsystems_nonzero`), `P5_Enable`/`Overlay_Enable`/`P5_Adapter` overlay on
  (`p5_overlay_enabled`; `P5_Adapter=none` forces `p5Enable=0`), any `[Features]` enable (`features_enabled`),
  `P2_Enable` (`p2_enabled`), `P4_Enable` (`p4_enabled`), `P6_Enable` (`p6_enabled`), `Observe_Enable`/
  `Snapshot_Enable` (`observer_enabled`), P1 probes (`P1_1_Enable`/`P1_4_Enable`/`P1_3_Candidate != none` →
  `p1_probe_enabled`), hook site != `0x45C130` (`hook_site_not_allowed`) or empty text (`empty_text`). Exact
  `conflict_reason` strings: `allfeaturesubsystems_nonzero`, `p5c_overlay_enabled`, `features_enabled`,
  `p2_enabled`, `p4_enabled`, `p6_enabled`, `observer_enabled`, `p1_probe_enabled`, `hook_site_not_allowed`,
  `empty_text`. Conflict path (`P5c_ConfigConflictAbort`) opens log/journal, emits `p5c_config` fail +
  `p5c_result` fail `config_conflict`, closes logs and returns **before overlay init / any hook / any engine
  call**.
- Do NOT add `P6_TriggerKey`, `P6_SidecarPath`, `P6_1_StateWrite`, `P6_3_SaveSlotHint`, `P6_4_HashOnly` or
  `P2_AutoSpawn` to the ini: `log.cpp` forces `p6Enable=1` when `P6_TriggerKey >= 0` or `P6_SidecarPath` is
  present (or the other P6 aliases are nonzero), and `P2_AutoSpawn` present can auto-set `P2_Enable` — either
  would derive `config_conflict`. The template omits them.
- `ActionKeyVK=0` disables the optional F9 `scenario_action` marker; `Feature_PanelKeyVK`/feature keys are
  absent (features off). `[Core] StatePath` is parsed but unused in P5c-only mode (no P6/features).
- `[Display]` omitted: build defaults are borderless (`Fullscreen=0 Borderless=1`, style patch at attach; plain
  log line `[Display] windowed=1 borderless=1 style_patch=... force_ms=... host_ac4=...`).

## Source facts used (CORE-V4-P5C static; `src\AC4LivingCaribbean\log.cpp`, `probe.cpp`, `hooks.cpp`, `display.cpp`, `state.cpp`, `common.h`)
- **Hook target `0x0045C130` (`hooks.cpp` candidate `p5c_event_pump`, `HT_P5C_EVENT_PUMP = 6`):** expected first
  **6** bytes **`8B 0D C4 EA AB 02`** (`mov ecx, dword_2ABEAC4`), `stolenLen = 6`; full thunk
  `8B 0D C4 EA AB 02 E9 85 99 FF FF`; trampoline copies the 6 bytes and appends `E9 rel32` to **`0x0045C136`**
  (the original 5-byte `E9 85 99 FF FF` jmp to `0x00455AC0` at `0x45C136` stays untouched); `PatchE9` writes
  `E9 rel32` at `0x45C130` + `0x90` at `0x45C135`. Detour target = probe-local naked stub
  `P5c_EventPumpStub` (`pushfd; pushad; call P5c_OnStepDispatch; popad; popfd; jmp dword ptr
  [g_p5cPumpTrampoline]`; preserves all registers/flags). Hook installed only when `gateMatch && P5c_Enable=1`;
  restored by `Hooks_Restore()`; until `p5c_bytes_check` passes `g_p5cDisable=1` so the stub only increments a
  hit counter. Fallback `0x00455AC0` (`53 8B DC 83 EC 08`, len 6) is verified as a provenance row only and is
  never hooked or auto-switched.
- **Static byte table `kP5cExpected` = 16 entries** (`p5c_get_slot_1311470` `0x01311470` len16,
  `p5c_factory_12B1870` `0x012B1870` len11, `p5c_ctor_12AF6A0` `0x012AF6A0` len16, `p5c_handler_12AD960`
  `0x012AD960` len16, `p5c_update_12AD750` `0x012AD750` len16, `p5c_settext_59E9C0` `0x0059E9C0` len16,
  `p5c_script_801560` `0x00801560` len16, `p5c_baseinit_14F16D0` `0x014F16D0` len16, `p5c_listener_tramp_17DBEC0`
  `0x017DBEC0` len14, `p5c_event_ctor_FE4B00` `0x00FE4B00` len16, `p5c_event_post_649FE0` `0x00649FE0` len16,
  `p5c_queue_append_4545A0` `0x004545A0` len16, `p5c_listener_reg_796370` `0x00796370` len16,
  `p5c_event_multi_796470` `0x00796470` len16, `p5c_hook_45C130` `0x0045C130` len6, `p5c_fallback_455AC0`
  `0x00455AC0` len6). `p5c_bytes_check` passes iff `failed == 0 && hook_installed && verified`. If a non-hook
  byte check fails or the hook is not installed: `p5c_bytes_check` fail + `p5c_result` fail
  `bytes_or_hook_failed`, hook restored, logs closed, no engine call.
- **Direct call sequence (only after readiness + atomic one-shot fire, on the hook/step thread):**
  `mgr = *(void**)0x04DE3788`; `inst = sub_1311470(mgr, 29)` (`__thiscall`, slot < 0x40); zeroed 0x1C stack
  `P5cHudMessageEvent` (`+0x08` = `(wchar_t*)g_cfg.p5cText`, `+0x0C` = float `durationSec`, `+0x10 = -1`
  (loc id / raw-text path), `+0x14 = 0`, `+0x18 = 0`); `qBefore = *(u16*)(inst+0x6A)`; **`sub_12AD960(inst,&ev)`**
  (`__thiscall`) inside `__try`; `qAfter = *(u16*)(inst+0x6A)`; emit `p5c_call`; if `qAfter == 0` → `p5c_result`
  fail status `executed`, reason `queue_after_zero`; else loop
  `for (updates = 0; updates < 8; ++updates) { if (*(u16*)(inst+0x6A) == 0) break; sub_12AD750(inst); }`
  (`__thiscall`) inside `__try`, read `qFinal = *(u16*)(inst+0x6A)`; `p5c_result` journal outcome `pass` iff no
  fault and `qFinal == 0` (status `executed`, outcome `pass`, reason `""`, `updates` 1..8, `queue_final:0`,
  `queue_drained:1`); else fail (`queue_not_drained` or `engine_exception`). SEH exception captures
  `GetExceptionCode()`, sets `g_p5cDisable=1`, phase FAULT, emits `p5c_call` fail (handler fault) + `p5c_result`
  fail (`engine_exception`), never rethrows. One-shot: terminal DONE/FAULT never re-arms. Addresses via
  `VaFromAbs(0x0012AD960u)`/`VaFromAbs(0x0012AD750u)`.
- **Worker thread (existing 50 ms loop):** never calls engine/Flash; reads the hook-published seqlock snapshot
  only. Emits `p5c_readiness` (outcome `info`) on first sample, on `ready` transition and at 1 Hz while phase
  IDLE, with `manager, slot29, vtbl, vtbl_ok, listener_vtbl, listener_vtbl_ok, wrapper_ptr, state,
  queue_count, hook_hits, hook_tid, worker_tid, ready, in_world, active_world, delay_ms, elapsed_ms`.
  `active_world` = `inWorld && everActive && activeWorldPtr != 0 && activeWorldPtr != startWorldPtr` (1/0); once
  active, waits `P5c_DelayAfterWorldSec` (3000 ms) and, when `ready == 1` and not yet fired, sets the atomic
  one-shot fire (plain log `[P5c] fire_requested ...`). On `P5c_ReadyTimeoutSec` expiry without a result: sets
  disable, emits `p5c_result` **fail** with `status:"readiness_timeout"`, `reason:"readiness_timeout"` (never
  fired) or `"hook_no_claim_timeout"` (fired/claimed without result), no engine call if never claimed.
- **Readiness predicate (hook thread, SEH-guarded `P5c_SampleAndPublish`):** `mgr = *(u32*)0x04DE3788` non-zero;
  `inst = sub_1311470(mgr,29)` non-zero; `*(u32*)inst == 0x026A95E8` (`vtbl_ok:1`); `*(u32*)(inst+0x58) ==
  0x026A9108` (`listener_vtbl_ok:1`); `*(u32*)(inst+0x1C) != 0` (`wrapper_ptr` non-zero); `*(u32*)(inst+0x08)`
  in {2,3} (`state`); `*(u16*)(inst+0x6A) == 0` (`queue_count:0`); `ready = 1` iff all hold. Any sampling
  exception → disable, FAULT, `p5c_result` fail `status:"fault"`, `outcome:"fail"`, `reason:
  "readiness_exception"`, `fault_code:"0x%08X"` non-zero.
- **Journal events (check `"P5c"`; legacy card field unchanged):**
  - `p5c_config` outcome `info` (or `fail` on conflict): `enable` (1), `text`, `duration_sec`, `duration_ms`,
    `delay_after_world_sec`, `ready_timeout_sec`, `hook_site`, `screenshot_note`, `conflict` (0/1),
    `conflict_reason`.
  - `p5c_bytes_check` outcome `pass`/`fail`: `hook_site:"0x45C130"`, `hook_expected:"8B0DC4EAAB02"`,
    `hook_stolen_len:6`, `hook_installed`, `entries:16`, `failed`, `failed_names`, `exe_sha256` (plain log has
    per-entry `[P5c] bytes_check` lines).
  - `hook_verify` (existing schema): `va:"0x0045C130"`, `bytes`, `expected`, `match:1`, `stolen_len:6`,
    `candidate:"p5c_event_pump"`; `hook_installed`: `va:"0x0045C130"`, `method:"e9_trampoline"`, `stolen_len:6`,
    `candidate:"p5c_event_pump"`, `installed_hooks:1` (check `"P5c"`; record actual byte hex/case).
  - `p5c_readiness` outcome `info`: fields listed above (addresses as `"0x%08X"` strings; counts/ids decimal).
  - `p5c_call` outcome `pass` (or `fail` if the handler faulted): `va:"0x0012AD960"`, `update_va:"0x0012AD750"`,
    `thread:"event_pump_step"`, `tid`, `worker_tid`, `tid_is_worker` (0/1), `text`, `duration_ms`, `loc_id:-1`,
    `interrupt:0`, `ok` (1/0), `queue_before`, `queue_after`, `state_before`, `wrapper_ptr` (`"0x%08X"`),
    `hook_hits`, `fault_code` (`"0x%08X"`). Emitted once (`g_p5cCallEmitted`).
  - `p5c_result` journal `outcome` = field `outcome` (`pass`/`fail`); emitted once (`g_p5cResultEmitted`); fields
    `status, outcome, reason, hook_installed, hook_hits, call_ok, updates, queue_final, queue_drained,
    elapsed_ms, duration_ms, overlay_used (literal 0), screenshot_note, fault_code ("0x%08X"), call_started`.
    Exact strings/values by path (from `probe.cpp`):
    - **success:** journal outcome `pass`; `status:"executed"`, `outcome:"pass"`, `reason:""` (empty),
      `hook_installed:1`, `call_ok:1`, `updates` in 1..8, `queue_final:0`, `queue_drained:1`, `overlay_used:0`,
      `fault_code:"0x00000000"`, `call_started:1`, `duration_ms:4000`, `hook_hits` ≥ 1, `elapsed_ms` ≥ 0,
      `screenshot_note` = configured `P5c_ScreenshotNote`.
    - **timeout:** journal outcome `fail`; `status:"readiness_timeout"`, `outcome:"fail"`, `reason:
      "readiness_timeout"` (never fired) or `"hook_no_claim_timeout"` (fired/claimed, no result), `call_ok:0`,
      `updates:0`, `queue_final:0`, `queue_drained:0`, `fault_code:"0x00000000"`, `call_started:0|1`,
      `hook_installed:1`, `overlay_used:0`.
    - **fault:** journal outcome `fail`; `status:"fault"`, `outcome:"fail"`, `reason:"engine_exception"` (call or
      update fault; `fault_code` non-zero `"0x%08X"` e.g. `0xC0000005`, `call_ok:0` for handler fault with
      `call_started:1`, or `call_ok:1`/`call_started:1` for update fault; `queue_final:-1`) or
      `reason:"readiness_exception"` (sampling fault; `call_ok:0`, `updates:0`, `queue_final:-1`,
      `call_started:0`, `fault_code` non-zero).
    - **bytes/hook failure:** journal outcome `fail`; `status:"bytes_or_hook_failed"`, `outcome:"fail"`,
      `reason:"bytes_mismatch"` (hook installed but a static byte row failed) or `"hook_not_installed"`,
      `call_ok:0`, `updates:0`, `queue_final:-1`, `queue_drained:0`, `fault_code:"0x00000000"`, `call_started:0`,
      `hook_installed:0|1`, `overlay_used:0`.
    - **config conflict (short form; emitted by `P5c_ConfigConflictAbort` after `p5c_config` fail):**
      `status:"config_conflict"`, `outcome:"fail"`, `reason:"config_conflict:<reasons from template comments>"`,
      `enable:1`, `hook_installed:0`, `overlay_used:0` (no other `p5c_result` fields).
    - **worker exit before result:** journal outcome `fail`; `status:"incomplete"`, `outcome:"fail"`,
      `reason:"worker_exit"`, `call_ok:0`, `updates:0`, `queue_final:-1`, `queue_drained:0`,
      `fault_code:"0x00000000"`, `call_started:0`.
    - **executed but not drained / queue zero:** `status:"executed"`, `outcome:"fail"`, `reason:"queue_after_zero"`
      (`updates:0`, `queue_final:0`, `queue_drained:0`, `call_ok:1`, `call_started:1`) or
      `reason:"queue_not_drained"` (`updates:8`, `queue_final` > 0, `queue_drained:0`, `call_ok:1`,
      `call_started:1`).
  - `clean_exit` (existing): graceful worker stop emits `reason:"detach"` with `hooks_restored:1` after the P5c
    hook restore; the detach-direct fallback (observed in prior O2/O3/O5 runs) emits
    `reason:"process_detach_direct"`, `hooks_restored:0`, `ring_dropped:0` — accepted as normal-close evidence
    (the in-process hook detour vanishes on process exit); record actual fields.
  - **No overlay events in P5c mode:** `overlay_init`, `overlay_capture`, `imgui_ready`,
    `overlay_present_first_seen`, `notice_show`, `overlay_notice_push` are never emitted; `overlay_used` is
    literal `0` in `p5c_result`. Overlay init condition `gateMatch && !allFeatureSubsystems && (p5Enable ||
    featureAny)` is false with the template; `Overlay_PollStatus()` is skipped when `P5c_Enable=1`;
    `Overlay_Shutdown` is not called (`g_overlayOk` false).
  - **No sidecar events in P5c-only mode:** P6/features off → no `state_load`, no `state_save`, no
    `sidecar_path_check`; no state file is opened/written; `[Core] StatePath` is optional/ignored.
  - **Other engine writes:** none; only the single direct call sequence `sub_12AD960` + up to 8 `sub_12AD750`
    calls on the step thread; no `sub_649FE0`/`sub_4545A0`/`sub_796370`/`sub_6CB050`, no engine stat/economy/
    weapon/faction/ship writes, no save writes. No localization check is needed for this card (raw-text path
    `ev+0x10 = -1`).

## Procedure (numbered; deterministic; executor steps)
1. **Setup.** Verify this card's sha256 vs `oracles\FREEZE-v10.json` and the template sha256 vs the
   `work/phase3/templates/v10/P5c.ini` entry; record sha256 of the static reference docs (Prerequisites);
   back up saves; write `manifest-pre\`; create a fresh run dir with absent/empty `state\`; render
   `work\phase3\templates\v10\P5c.ini` (`LOGDIR_PLACEHOLDER`/`STATE_PLACEHOLDER` → absolute paths under the run
   dir); copy the rendered ini + sha256 into the run dir; record tool versions, run ID, UTC start in `notes.md`.
   Install only the user-approved `AC4LivingCaribbean.asi` (CORE-V4-P5C sha `4e114198…52f011`, 729,600 B) +
   rendered `AC4LivingCaribbean.ini`. Start the continuous 2 fps capture executor/watchdog before launch.
   Launch `AC4BFSP.exe` offline SP; record PID/UTC; confirm `exe_gate` `MATCH` with `asi_sha256` = CORE-V4-P5C
   sha and the plain line `[Display] windowed=1 borderless=1 style_patch=... host_ac4=...` (borderless default;
   no `[Display]` section in the ini).
2. **Init / config / bytes / hook evidence (before any engine call).** In `oracle-journal.jsonl` confirm:
   - `sidecar_path_check` is NOT expected in P5c-only mode (P6 off; no state file loaded/written) — if
     `state_load`/`state_save`/`sidecar_path_check` appear, record a deviation and verify no path is inside the
     game dir/saves;
   - `p5c_config` with outcome `info`, `enable:1`, `text:"WANTED: Tier 1 heat 19"`, `duration_sec:4.000`,
     `duration_ms:4000`, `delay_after_world_sec:3`, `ready_timeout_sec:120`, `hook_site:"0x45C130"`,
     `conflict:0`, `conflict_reason:""`, `screenshot_note` = configured note; plain log `[P5c] config ...` +
     `[Config]` line containing the `P5c_*` summary; NO `p5c_config` fail;
   - `p5c_bytes_check` outcome `pass` with `hook_site:"0x45C130"`, `hook_expected:"8B0DC4EAAB02"`,
     `hook_stolen_len:6`, `hook_installed:1`, `entries:16`, `failed:0`, `failed_names:""`, `exe_sha256` =
     exe gate sha; plain log contains the per-entry `[P5c] bytes_check ...` lines (record that all 16 rows
     matched, e.g. `match=1`);
   - `hook_verify{va:"0x0045C130",candidate:"p5c_event_pump",stolen_len:6,match:1}` (expected bytes
     `8b0dc4eaab02`-style 6 bytes `8B0DC4EAAB02`) and `hook_installed{va:"0x0045C130",method:"e9_trampoline",
     stolen_len:6,candidate:"p5c_event_pump",installed_hooks:1}` (record actual hex/case); no other hook targets
     installed in P5c mode (no `health_setter`/`player_health_setter`/`event_send`/pad hooks);
   - `[Features]`/observer/P6/P4/P2 off: no `feature_config`, `manhunt_config`, `nemesis_config`,
     `contracts_config`, `empire_config` events; no `state_load`; `AllFeatureSubsystems=0`;
   - **no overlay evidence:** no `overlay_init`, `overlay_capture`, `imgui_ready`,
     `overlay_present_first_seen`, `notice_show`, `overlay_notice_push` events anywhere in the journal/plain log.
   - If `p5c_config` shows `conflict:1`, or `p5c_bytes_check` is `fail`, or `hook_installed` is absent, or a
     `p5c_result` with `status:"config_conflict"`/`"bytes_or_hook_failed"` appears → stop; record FAIL
     P5c-1/P5c-2 with measured values (no retune; no alternate hook site).
3. **Enter the active world.** User loads the Havana land save (Edward at the dock / town). Confirm
   `world_transition` → `active_world_enter{...}` and the plain log `[Hotkeys] armed after first in-world poll`.
   Wait ≥5 s; confirm baseline no `p5c_call` yet (probe waits for active world + `P5c_DelayAfterWorldSec` (3 s)
   + readiness). Record UTC and baseline HUD state (optional baseline screenshot `P5c-0-baseline.png`).
4. **Readiness.** Expect `p5c_readiness` events (outcome `info`, at 1 Hz / on transitions). Record all fields of
   the final pre-call `p5c_readiness` event with `ready:1` and verify: `manager` non-zero `"0x…"`, `slot29`
   non-zero `"0x…"`, `vtbl:"0x026A95E8"`, `vtbl_ok:1`, `listener_vtbl:"0x026A9108"`, `listener_vtbl_ok:1`,
   `wrapper_ptr` non-zero `"0x…"`, `state` in {2,3}, `queue_count:0`, `hook_hits` > 0 (and increasing),
   `hook_tid` non-zero, `worker_tid` non-zero, `ready:1`, `in_world:1`, `active_world:1`, `delay_ms:3000`,
   `elapsed_ms` ≥ 0 — record actual values and the plain
   `[P5c] readiness ...` lines. The worker sets `[P5c] fire_requested ...` and the hook thread claims the
   one-shot and makes the call only after `ready == 1` and the active-world delay elapsed. If `p5c_result`
   arrives with `status:"readiness_timeout"` (`reason:"readiness_timeout"` or `"hook_no_claim_timeout"`) →
   record FAIL P5c-3 with the last `p5c_readiness` fields and stop (no engine call was made if never claimed).
5. **Single direct native call.** Expect **exactly one** `p5c_call` event (outcome `pass`). Record ALL fields
   and verify: `va:"0x0012AD960"`, `update_va:"0x0012AD750"`, `thread:"event_pump_step"`, `tid` non-zero and
   `tid == p5c_readiness.hook_tid`, `worker_tid` non-zero and `tid != worker_tid`, `tid_is_worker:0`, `text`
   equals the configured `P5c_Text` (`WANTED: Tier 1 heat 19`), `duration_ms:4000` (≈ `DurationSec*1000`),
   `loc_id:-1`, `interrupt:0`, `ok:1`, `state_before` in {2,3}, `wrapper_ptr` non-zero `"0x…"` (matching the
   readiness snapshot), `hook_hits` ≥ 1, `fault_code:"0x00000000"`, `queue_before:0` expected (record actual),
   `queue_after` ≥ 1. Record the `p5c_call` journal timestamp (UTC) as `T_call` and the plain `[P5c] call ...`
   line. If `p5c_call` has `ok:0`/`fault_code != "0x00000000"`/outcome `fail`, or a second `p5c_call` appears,
   or `tid_is_worker:1` → record FAIL P5c-4 with measured values and stop (probe is one-shot; do not retry).
6. **Screenshot capture (executor; probe takes no screenshots).** The continuous 2 fps `gfxcapture` window
   frames run for the whole session. Detect `p5c_call` in the journal via `Get-Content -Raw` polling; copy the
   captured frame closest to **`T_call` + 1.5 s** (executor tolerance; record the source frame file, its
   write/mtime and delta vs `T_call`) to `screenshots\P5c-native-hud.png`; inspect it visually and record in
   `notes.md` whether the configured text (`WANTED: Tier 1 heat 19`) is legible inside the game's own in-game
   HUD, where it appears (describe actual location/area/line if known), and whether **no ImGui overlay
   window/notice box/panel** is drawn. Optional extra frames: pre-call control frame and post-expiry frame at
   `T_call` + `duration + ~2 s` (do not substitute them for the +1.5 s frame). If the +1.5 s frame does not
   show the text, or shows an ImGui overlay/panel/notice box → FAIL P5c-6 (do not re-run with overlay to rescue
   PASS inside this card). Do not press hotkeys / open menus; no `um win shot` synchronous calls in the loop.
7. **Result / queue drain.** Expect one `p5c_result` with journal outcome `pass` and fields `status:"executed"`,
   `outcome:"pass"`, `reason:""`, `hook_installed:1`, `call_ok:1`, `updates` in 1..8 (record exact; loop bound
   is 8 self-driven `sub_12AD750` calls), `queue_final:0`, `queue_drained:1`, `overlay_used:0`,
   `fault_code:"0x00000000"`, `call_started:1`, `duration_ms:4000`, `hook_hits` ≥ 2 expected (record actual),
   `elapsed_ms` ≥ 0, `screenshot_note` = configured note; plain `[P5c] result ...`. Any other status/outcome
   (`fault`, `readiness_timeout`, `bytes_or_hook_failed`, `incomplete`), any `reason` other than `""`, any
   `fault_code` other than `"0x00000000"`, any `[P5c]` FAULT/exception indication, or `queue_drained:0` →
   record FAIL P5c-5/P5c-7 with the exact fields and stop.
8. **Responsive window + clean exit.** Confirm the game stays responsive through the notice/update window
   (executor/watchdog: window alive, no crash dump; optionally check the post-expiry frame shows the notice
   gone). Wait ≥7 s after `p5c_call` (or after `p5c_result`, whichever is later; ≥ `duration + 3 s`) for the
   notice/queue window to complete. Then close the game window normally (`WM_CLOSE`; do not kill by name unless
   hung per watchdog procedure). Record close UTC; expect exit ≤20 s, no crash dump; expect `clean_exit{...,
   ring_dropped:0,...}` with `hooks_restored:1` (graceful `reason:"detach"`) or the accepted detach-direct
   fallback `reason:"process_detach_direct"`, `hooks_restored:0` (record actual fields; check `"P1"`; if the
   event is absent, accept normal-close evidence = last journal timestamp + process exit observed in notes,
   recorded honestly, per project precedent). No second launch is required or part of this card.
9. **Post-run manifest / artifacts / scope.** Write `manifest-post\`; verify exe/prior-art/co-op/`coop_ui`/
   `*.forge` hashes identical to `manifest-pre\` with only our `.asi`+`.ini` added to the game dir; compare the
   save folder and list every changed/added/removed file (attribute game-owned updates to the game's own
   load/exit; the plugin has no save-write path); confirm no state/sidecar file was created by the probe
   (P6 off); unless a crash/hang occurred, remove our `.asi`/`.ini` from the game dir per run procedure (record
   it); copy the result table + verdict + evidence paths + deviations + measured values into
   `oracles\results\P5c-v1.md`; record deferred/UNPROVEN items as not claimed.
10. **Rollback on failure.** If the probe faulted/hung/crashed: stop, capture journal/plain log/any screenshot
    frames for the FAIL report, kill the hung game process by recorded PID only if needed, restore saves from
    the pre-run backup if changed/corrupted, verify the game install manifest unchanged (hook restored on
    clean detach or restored by process termination), remove our `.asi`/`.ini` if the run procedure requires,
    and write **FAIL** with the exact criterion, measured values and paths in `oracles\results\P5c-v1.md`; do
    not retune text/duration/timing, do not switch to hook `0x455AC0` or the event-queue route inside this card.

## PASS criteria (numbered binary statements; all required for P5c-v1 PASS)
1. **P5c-1 Gate, config, template, byte checks:** `exe_gate` `MATCH` with journal `asi_sha256` = CORE-V4-P5C sha
   `4e114198c498b87bc69fb992c0d1003857cbc6cc7cb73633d88fc6950052f011` (729,600 B); run dir under
   `work\phase2\runs\<run-id>\` with the rendered `P5c.ini` keys (LogDir absolute under the run dir; StatePath
   rendered under the run dir or absent — optional/unused in P5c-only mode); card sha = `FREEZE-v10.json` entry
   and template sha = `work/phase3/templates/v10/P5c.ini` entry; user approval + save backup + `manifest-pre\`
   recorded; plain `[Display] windowed=1 borderless=1 ...`; `p5c_config` outcome `info` with `enable:1`,
   `text:"WANTED: Tier 1 heat 19"`, `duration_sec:4.000`, `duration_ms:4000`, `delay_after_world_sec:3`,
   `ready_timeout_sec:120`, `hook_site:"0x45C130"`, `conflict:0`, `conflict_reason:""`, `screenshot_note` =
   configured note; `p5c_bytes_check` outcome `pass` with `hook_site:"0x45C130"`,
   `hook_expected:"8B0DC4EAAB02"`, `hook_stolen_len:6`, `hook_installed:1`, `entries:16`, `failed:0`,
   `failed_names:""`, `exe_sha256` = the exe gate sha; `hook_verify{va:"0x0045C130",candidate:"p5c_event_pump",
   stolen_len:6,match:1}` and `hook_installed{va:"0x0045C130",method:"e9_trampoline",stolen_len:6,
   candidate:"p5c_event_pump",installed_hooks:1}` present; plain log per-entry `[P5c] bytes_check` lines present
   with all 16 rows matched; no `feature_error`/`p5c_config` fail.
2. **P5c-2 P5c-only config + no overlay:** the rendered ini equals the template except `LOGDIR_PLACEHOLDER`/
   `STATE_PLACEHOLDER` (`P5c_Enable=1`, `P5_Enable=0`, `Overlay_Enable=0`, `P5_Adapter=none`, `P2_Enable=0`,
   `P4_Enable=0`, `P6_Enable=0`, `Observe_Enable=0`, `Snapshot_Enable=0`, `P1_1_Enable=0`, `P1_4_Enable=0`,
   `P1_3_Candidate=none`, `AllFeatureSubsystems=0`, all four `[Features]` enables 0); journal has NO
   `overlay_init`, `overlay_capture`, `imgui_ready`, `overlay_present_first_seen`, `notice_show`,
   `overlay_notice_push` events (plain log has no overlay init/present lines) and no `feature_config`/
   `manhunt_config`/`nemesis_config`/`contracts_config`/`empire_config` events; no hook target other than
   `0x0045C130` installed (no `health_setter`/`player_health_setter`/`event_send`/pad hooks); `p5c_result`
   carries `overlay_used:0`; no `state_load`/`state_save`/`sidecar_path_check` events and no state file created
   by the probe (P6 off); no overlay/ImGui window/notice box/panel is visible in the screenshot (P5c-6).
3. **P5c-3 Readiness before the call:** at least one `p5c_readiness` event (outcome `info`) exists before
   `p5c_call`, and the final pre-call readiness event with `ready:1` shows: `manager` non-zero, `slot29`
   non-zero, `vtbl:"0x026A95E8"`, `vtbl_ok:1`, `listener_vtbl:"0x026A9108"`, `listener_vtbl_ok:1`,
   `wrapper_ptr` non-zero, `state` in {2,3}, `queue_count:0`, `hook_hits` > 0, `hook_tid` non-zero,
   `worker_tid` non-zero, `in_world:1`, `active_world:1`, `delay_ms:3000`, `elapsed_ms` ≥ 0; record all actual
   field values (and earlier readiness samples). If readiness never reached `ready:1` within
   `P5c_ReadyTimeoutSec` (120 s), `p5c_result` fail `status:"readiness_timeout"` is FAIL P5c-3 (with no call
   attempted).
4. **P5c-4 Single direct native call on the event-pump/step thread:** exactly one `p5c_call` event in the run
   (one-shot), outcome `pass`, with `va:"0x0012AD960"`, `update_va:"0x0012AD750"`, `thread:"event_pump_step"`,
   `tid` non-zero and equal to `p5c_readiness.hook_tid`, `worker_tid` non-zero and `tid != worker_tid`,
   `tid_is_worker:0`, `text:"WANTED: Tier 1 heat 19"` (= configured `P5c_Text`), `duration_ms:4000`,
   `loc_id:-1`, `interrupt:0`, `ok:1`, `state_before` in {2,3}, `wrapper_ptr` non-zero, `hook_hits` ≥ 1,
   `fault_code:"0x00000000"`, `queue_before` recorded (0 expected), `queue_after` ≥ 1; record all actual
   field values and `T_call`.
5. **P5c-5 Queue drain + result success:** exactly one `p5c_result` event, journal outcome `pass`, with
   `status:"executed"`, `outcome:"pass"`, `reason:""` (empty string), `hook_installed:1`, `call_ok:1`,
   `updates` in 1..8 (record exact), `queue_final:0`, `queue_drained:1`, `overlay_used:0`,
   `fault_code:"0x00000000"`, `call_started:1`, `duration_ms:4000`, `hook_hits` recorded, `elapsed_ms` ≥ 0,
   `screenshot_note` = configured note; no other/duplicate `p5c_result`.
6. **P5c-6 Native HUD text visible in screenshot with no ImGui overlay:** `screenshots\P5c-native-hud.png`
   (frame captured closest to `T_call` + 1.5 s from the continuous 2 fps gfxcapture window frames; source frame,
   timestamp and delta vs `T_call` recorded in `notes.md`) visually shows the configured text (e.g. `WANTED:
   Tier 1 heat 19`) legibly rendered **inside the game's own in-game HUD** (describe observed location/area;
   executor notes `visible=1`), with **no ImGui overlay window/notice box/panel drawn** in the frame and no
   overlay/notice events in the journal (P5c-2); baseline/pre-call frame (optional control) does not show the
   probe text; the text is attributable to the native call (`T_call` < frame time, no overlay notice events, no
   other probe drawing path in the manifest).
7. **P5c-7 Responsive gameplay + clean exit + manifest/scope:** the game remains responsive through the notice
   window (window alive, no hang, no crash dump; post-expiry optional frame shows the notice gone or no
   fault); first launch closes via `WM_CLOSE` and exits within ≤20 s; `clean_exit` present with `ring_dropped:0`
   (graceful `reason:"detach"` with `hooks_restored:1`, or accepted detach-direct/normal-close evidence
   `reason:"process_detach_direct"`/absent event recorded honestly per Procedure step 8; record actual
   fields); no `fault_code` other than `"0x00000000"` and no FAULT/`engine_exception`/
   `readiness_exception` events; `manifest-post\` shows exe/prior-art/co-op/`coop_ui`/`*.forge` identical to
   `manifest-pre\` with only our `.asi`+`.ini` added; save-folder changes listed and explained as game-owned;
   no state/sidecar path inside game dir/saves.
8. **P5c-8 Honesty / deferred items recorded:** the result file and notes record that this is a single one-shot
   direct-call native-HUD notice probe only (raw wide text, fixed duration, one active world, no overlay
   initialized) and explicitly list as deferred/UNPROVEN (NOT PASS): engine self-driving slot-29 queue/fade
   cleanup beyond the probe's drain loop, localization-id path (`ev+0x10 >= 0` / `sub_6CB050`), multi-line info
   panel/menu/custom Flash widgets, `CriticalMessageComponent`, event-queue `sub_649FE0`/`sub_4545A0`/
   `Listener` registration route (`sub_796370`), `MenuManager` slots 2/14/23, `FireData` SWF decode/load,
   fallback hook site `0x455AC0`, thread-safety/cadence beyond the observed one-shot, fade-curve fidelity,
   non-ASCII text, world reload/long soak, general feature integration or overlay removal; evidence saved under
   `work\phase2\runs\<run-id>\` and the result copied to `oracles\results\P5c-v1.md`.

## FAIL / stop criteria & rollback
- Any static byte check mismatch (`p5c_bytes_check` `failed > 0`), hook not installed/verified
  (`hook_installed:0`) → stop before engine calls: `p5c_result` fail `status:"bytes_or_hook_failed"` with
  `reason:"bytes_mismatch"`/`"hook_not_installed"`; record FAIL P5c-1 with `failed_names`/bytes; no alternate
  hook site (`0x455AC0` not used).
- `p5c_config` fail / `p5c_result` fail `status:"config_conflict"` → invalid run FAIL P5c-1/P5c-2; record
  `conflict_reason`; stop before any hook/engine call (never add P6/P2/P5/overlay/feature keys to rescue).
- Readiness never reaches `ready:1` within `P5c_ReadyTimeoutSec` → `p5c_result` fail `status:"readiness_timeout"`
  (`reason:"readiness_timeout"` or `"hook_no_claim_timeout"`) = FAIL P5c-3 with the last `p5c_readiness` fields;
  do not force a call.
- `p5c_call` with `ok:0`/outcome `fail`/`fault_code != "0x00000000"`, `tid_is_worker:1`, `tid != hook_tid`, or a
  second `p5c_call` → FAIL P5c-4; stop.
- Any fault: `p5c_result` fail `status:"fault"` with non-zero `fault_code` (`reason:"engine_exception"` or
  `"readiness_exception"`) or any `[P5c]` exception/FAULT indication → FAIL P5c-5/P5c-7; record `fault_code`
  and last state/queue; probe sets disable/FAULT and stops calling; keep the game alive if possible.
- Crash, hang, unresponsive game, abnormal termination (no `clean_exit`/watchdog timeout) → FAIL P5c-7; stop,
  capture whatever logs/screenshots exist (continuous frames), kill a hung process by recorded PID per
  automation procedure if needed; restore saves from backup if changed/corrupted.
- `p5c_result` with `queue_after_zero` or `queue_not_drained` (or `updates` > 8/`queue_drained:0`) → FAIL
  P5c-5; record fields; no retry.
- Native HUD text not visible in the `T_call`+1.5 s screenshot, or visible only with an ImGui overlay/panel/
  notice box, or any overlay event/config present → FAIL P5c-6 (and P5c-2); do not re-run with overlay or a
  different timing inside this card.
- Any PASS criterion not met → record FAIL for that check with the measured value; do not relax criteria.
- Rollback: restore saves if changed/corrupted or on user request; remove only our `.asi`/`.ini` if the user/
  run procedure asks (record post-run hash manifest); prior-art untouched. Never edit this card after results.

## Fallback card if FAIL
- No fallback result is implied by this card. Any revision (different hook site such as fallback `0x455AC0`,
  event-queue route, localization-id path, different text/duration/timing, multi-shot/retry loop) requires a
  newly frozen card version (`oracles\P5c-native-hud-v2.md` + new `FREEZE-vN.json`) approved before it is run.
  Do not add retries, alternate hook sites or the event-queue route inside this card.

## Deferred / UNPROVEN (NOT part of P5c-v1 PASS; do not claim)
- **Engine self-driving slot-29 invocation / automatic fade/queue cleanup** (`sub_12AD750` caller not found
  statically): the probe self-drives up to 8 update calls; whether the game itself ever calls slot 29 or cleans
  up the notice after the probe's drain loop is UNPROVEN. The drain loop stopping at `queue_final:0` is a
  probe-side observation only; visual expiry timing/fade is not asserted by this card beyond the optional
  post-expiry frame.
- **Localization-id path** (`ev+0x10 >= 0`, resolver `sub_6CB050`): not tested; raw wide text only (`loc_id:-1`).
- **Event-queue route** (`sub_649FE0` post / `sub_4545A0` append / HudMessageEvent heap event / listener
  registration `sub_796370` / multicast `sub_796470`): UNPROVEN; not called by the probe.
- **Multi-line info panel / menu / board / custom Flash widget / `FireData` SWF decode-load** (`ci 0x027BE960`,
  id `0xAF43CA83`, factory `0x00801720`): UNPROVEN; single-line raw text notice only.
- **`CriticalMessageComponent`** (slot 24), **`MenuManager` slots 2/14/23**, **fallback hook site `0x455AC0`**
  and sibling step `0x5A6120`: not used/tested in this card; require a new frozen revision if needed.
- **Fade/visual styling fidelity, max text length, non-ASCII/UTF-16 rendering, world reload/menu transitions,
  long-run stability, HUD feature-mask gating effects (`dword_4DEEDDC+88` bit 29), thread-safety beyond the
  observed one-shot, per-step cadence:** untested/deferred; one shot in one active world only.
- **General feature integration / overlay removal:** swapping final notice/panel sinks behind `Feature_Notify`
  or removing the ImGui overlay from any shipped release path is out of scope until this probe and follow-up
  cards pass; the probe ASI is temporary test tooling only.
- **Engine behavior unknown:** if the engine itself also calls slot 29, the probe's self-driven update could
  race that path; only observed ordering is reported. If `HudMessageComponent` is uninstantiated in SP HUD the
  probe safely logs `readiness_timeout` and FAILs.

## Evidence artifacts (paths + must-contain fields in JSONL)
- `work\phase2\runs\<run-id>\oracle-journal.jsonl`: base header `ts_utc,pid,module,asi_sha256,exe_sha256,card,
  check,event,outcome`; lines with `event=module_loaded|exe_gate|hook_verify|hook_installed|world_transition|
  active_world_enter|p5c_config|p5c_bytes_check|p5c_readiness|p5c_call|p5c_result|clean_exit` (check `"P5c"`) and
  the fields listed in Source facts; NO `overlay_init`/`overlay_capture`/`imgui_ready`/
  `overlay_present_first_seen`/`notice_show`/`overlay_notice_push`; NO `feature_config`/`*_config` feature
  events; NO `state_load`/`state_save`/`sidecar_path_check`.
- `work\phase2\runs\<run-id>\AC4LivingCaribbean_<pid>.log`: plain `[P5c] config ...`, `[P5c] bytes_check ...`
  (per-entry lines + result), `[P5c] readiness ...`, `[P5c] fire_requested ...`, `[P5c] call ...`,
  `[P5c] result ...`, `[Hook] verify/installed ... candidate=p5c_event_pump`, `[Build]`, `[Gate]`, `[Config]`,
  `[Display] windowed=1 borderless=1 ...`, `[Hotkeys] armed after first in-world poll`; no `[Overlay]`/
  `[Notify]`/ImGui init/present lines.
- `work\phase2\runs\<run-id>\screenshots\P5c-native-hud.png` (frame closest to `p5c_call` + 1.5 s from the
  continuous 2 fps gfxcapture frames; source frame path, write/mtime and delta vs `T_call` recorded in
  `notes.md`); optional pre-call control (`P5c-0-baseline.png`) and post-expiry frames.
- `manifest-pre\`, `manifest-post\`, `notes.md` (user approval, static reference doc sha256, tools/run ID/UTC
  start, capture method, visibility judgment `visible=1`, observed text location, close UTC/exit time, deferred
  items, deviations), rendered `AC4LivingCaribbean.ini` + sha256, static reference docs' hashes.
- `oracles\results\P5c-v1.md`: copied result table + verdict + evidence paths + deviations + measured values.

## Result table (to be copied to `oracles\results\P5c-v1.md`; do NOT edit here)
| Check | Verdict (PENDING/PASS/FAIL/BLOCKED) | Evidence (journal lines/files/screenshot) | Measured value / reason |
|---|---|---|---|
| P5c-1 Gate, config, template, byte checks | PENDING | | |
| P5c-2 P5c-only config + no overlay | PENDING | | |
| P5c-3 Readiness before call | PENDING | | |
| P5c-4 Single direct native call on event-pump thread | PENDING | | |
| P5c-5 Queue drain + result success | PENDING | | |
| P5c-6 Native HUD text visible, no ImGui overlay (screenshot) | PENDING | | |
| P5c-7 Responsive + clean exit + manifest/scope | PENDING | | |
| P5c-8 Honesty / deferred items recorded | PENDING | | |
