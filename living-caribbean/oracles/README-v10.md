# AC4 Living Caribbean — oracle cards v10 (frozen: P5c-v1 native-HUD probe on CORE-V4-P5C)

- **Frozen UTC:** `2026-12-21T05:59:05Z` (shared by the P5c-v1 card, `oracles\README-v10.md` and `oracles\FREEZE-v10.json`).
- **Build under test (CORE-V4-P5C probe build):** `AC4LivingCaribbean.asi` **729,600 bytes**, sha256
  **`4e114198c498b87bc69fb992c0d1003857cbc6cc7cb73633d88fc6950052f011`** (cached copy
  `work\phase2\build-cache\AC4LivingCaribbean-CORE-V4-P5C-4e114198.asi`; abbrev `4e114198…52f011`). CORE-V4-P5C =
  CORE-V3E + default-off P5c native-HUD probe mode (config keys `P5c_*`, static byte table, hook at `0x0045C130`,
  direct call/one-shot state machine, journal events `p5c_*`; overlay/P5/features/observer/P1/P2/P4/P6 remain off
  by default and are refused when combined with `P5c_Enable=1`). Exe gate: `AC4BFSP.exe` sha256
  `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150` (45,056,040 B). The prior CORE-V3E cached
  copy (`work\phase2\build-cache\AC4LivingCaribbean-CORE-V3E-fd28d87a.asi`, 717,824 B, `fd28d87a…6687ea`) stays
  untouched; prior feature cards **O2-v4 PASS / O3-v5 PASS / O5-v4 pending** remain current on that CORE-V3E
  cached build (this card does not run on it — CORE-V3E has no P5c mode).
- **User requirement being tested:** the final UI must be drawn in the game's own in-game HUD, **not** the ImGui
  overlay. `P5c-v1` is a binary probe only: one one-shot direct native call to `HudMessageComponent` message
  handler `sub_12AD960` + up to 8 self-driven `sub_12AD750` update calls on the engine step thread
  (`Engine::StepDispatchEvents` thunk hook `0x0045C130`, HUD manager slot 29, vtable `0x026A95E8`, listener vtable
  `0x026A9108`, raw wide text `WANTED: Tier 1 heat 19`, 4.0 s), with the ImGui/DXGI overlay never initialized or
  drawn. PASS proves only the observed one-shot native readiness/call/queue-drain/visibility evidence; it ships no
  feature and does not by itself remove or replace the overlay anywhere.
- **Files frozen in `oracles\FREEZE-v10.json` (3 files = 1 card + this README + 1 template):**
  - `oracles\P5c-native-hud-v1.md` — Card ID `P5c-v1`, Version `v1`, Phase `4`, Status `PENDING`, title
    `Native In-Game HUD Notice Probe (frozen native-HUD probe card, v1; CORE-V4-P5C)`. Finalized against the actual
    implementation (not the draft): exact keys/defaults/clamps and conflict rule from `log.cpp`, exact event names
    and fields from `probe.cpp`, hook/bytes facts from `hooks.cpp` (`0x0045C130`, `8B 0D C4 EA AB 02`, stolenLen 6,
    trampoline target `0x0045C136`, original `E9 85 99 FF FF` untouched, 16-entry byte table), and the exact
    `p5c_result` status/outcome/reason strings for success/timeout/fault/bytes-hook failure/config conflict/
    incomplete. PASS criteria P5c-1..P5c-8, procedure, FAIL/stop, deferred/UNPROVEN, evidence artifacts and result
    table are self-contained. `work\phase4\hud-re\P5C-CARD-DRAFT.md` remains an unfrozen draft and is not covered.
  - `work\phase3\templates\v10\P5c.ini` — authoritative P5c-only template: `[Core]` `ExpectedExeSha256`,
    `GateTestMismatch=0`, `LogDir=LOGDIR_PLACEHOLDER`, `StatePath=STATE_PLACEHOLDER` (optional/unused in P5c-only
    mode); `[Probe]` `Card=P5c`, `P1_1_Enable=0`, `P1_2_GateMismatch=0`, `P1_3_Candidate=none`, `P1_4_Enable=0`,
    `AllFeatureSubsystems=0`, `ActionKeyVK=0`, `P2_Enable=0`, `P4_Enable=0`, `P6_Enable=0`, `P6_AutoSave=0`,
    `Observe_Enable=0`, `Observe_EventSend=0`, `Snapshot_Enable=0`, `P5_Enable=0`, `Overlay_Enable=0`,
    `P5_Adapter=none`, `P5c_Enable=1`, `P5c_Text=WANTED: Tier 1 heat 19`, `P5c_DurationSec=4.0`,
    `P5c_DelayAfterWorldSec=3`, `P5c_ReadyTimeoutSec=120`, `P5c_HookSite=0x45C130`,
    `P5c_ScreenshotNote=P5c native HUD notice shot at notice+~1.5s`; `[Features]` `Manhunt_Enable=0`
    `Nemesis_Enable=0` `Contracts_Enable=0` `Empire_Enable=0`; no `[Display]` section. Every conflicting toggle is
    explicitly 0/off/none so the derived `p5c_config` is `conflict:0`; do NOT add `P6_TriggerKey`/
    `P6_SidecarPath`/`P6_1_StateWrite`/`P6_3_SaveSlotHint`/`P6_4_HashOnly`/`P2_AutoSpawn` (they force P6/P2 on and
    would derive `config_conflict`).
  - This README and `oracles\FREEZE-v10.json`. The manifest does not hash itself; sha256+bytes must match before
    any live run.
- **Results:** result table copied to `oracles\results\P5c-v1.md`.
- **No-overlay P5c-only config note:** with `P5c_Enable=1` + the template's all-off toggles, the overlay init
  condition is false, `Overlay_PollStatus()` is skipped and `g_overlayOk` stays false; no ImGui window/notice/panel
  is created or drawn. Any `overlay_init`/`overlay_capture`/`imgui_ready`/`overlay_present_first_seen`/
  `notice_show`/`overlay_notice_push` event, or visible ImGui overlay in the screenshot = invalid run FAIL. P6 and
  features are off, so no state file is loaded/written and no `state_load`/`state_save`/`sidecar_path_check` event
  is expected in P5c-only mode.
- **Capture / executor notes:** the probe takes no screenshots; use continuous 2 fps `ffmpeg gfxcapture` window
  frames (as in O2/O3/O5 runs), poll the growing journal with PowerShell `Get-Content -Raw` (not
  `[System.IO.File]::ReadAllText`), copy the frame closest to detected `p5c_call` + 1.5 s to
  `screenshots\P5c-native-hud.png` and inspect it visually (text visible in the game's own HUD, no ImGui overlay);
  keep the game responsive for ≥7 s and close with WM_CLOSE. No second launch is required.
- **Frontier:** v1–v9 cards/READMEs/templates, `FREEZE-v1..v9.json` and all recorded results under
  `oracles\results\*` remain frozen and **untouched** (`FREEZE-v9.json` 3/3, `FREEZE-v8.json` 7/7,
  `FREEZE-v7.json` 7/7, `FREEZE-v6.json` 9/9 re-verified). Do not edit any frozen card, template or manifest;
  version a new card + new `FREEZE-vN.json` for any change.
- **Borderless default:** every run is launched borderless windowed by the build (`[Display]` defaults
  `Fullscreen=0 Borderless=1`; plain log `[Display] windowed=1 borderless=1 style_patch=... host_ac4=...`); the
  v10 template omits `[Display]`.
- **Hotkey note:** P5c needs no key input (`ActionKeyVK=0`, `Feature_PanelKeyVK` absent, features off). If any
  feature hotkey were used elsewhere it is Ctrl+Alt+VK, armed after `[Hotkeys] armed after first in-world poll`,
  held ≥600 ms with the game foreground.
- **Static authoring only:** no game launch, install, screen input, source/build edits or frozen-file edits were
  performed in producing v10; validation evidence is in `work\phase3\freeze\cards-v10-validation.md` and
  `work\phase3\freeze\V10-CARDS-report.md`.
