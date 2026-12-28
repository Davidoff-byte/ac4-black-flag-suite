# P5-v2 — Overlay notice displays/fades in SP and 20 show/hide cycles stay stable (frozen probe card, v2)

| Field | Value |
|---|---|
| **Card ID** | `P5-v2` |
| **Title** | Adapter A (own in-ASI Dear ImGui 1.92.6 + DXGI Present notice layer): P5-1 single notice displays on screen and fades within configured time (`notice_show`/`notice_fade_start`/`notice_hide`, `input_probe`, `notice_path`, screenshots); P5-2 20 auto show/hide cycles with input intact, no crash, no leak (`cycle_result`/`cycle_input`/`leak_check`) |
| **Phase** | `1` (runtime probe pack; phase-2 run root `work\phase2\runs\`) |
| **Version** | `v2` (frozen) |
| **Frozen UTC** | `2026-12-20T16:23:14Z` |
| **Status** | `PENDING` (authoring state; never claim passed in a card) |
| **Executor** | role / session (filled by executor) |

> **Live executor rule:** explicit **user OK** required before installing `AC4LivingCaribbean.asi`/`.ini`
> or launching `AC4BFSP.exe` (recorded in the run `notes.md`). Offline single-player only; `AC4BFMP.exe`
> out of scope; never touch anti-cheat/DRM/ownership/online; never edit the exe, saves or prior-art files
> (`dinput8.dll`, `AC4Coop.*`, `coop_ui\`, `ZZ_AC4Mods*`, Community Patches, `*.forge`). Install only our
> `.asi` + `.ini`; back up saves and write pre/post manifests; kill only by recorded PID. Do not install
> `AC4Gfx.asi`/`ZZ_AC4Mods.dll`/Community Patches for this card (Adapter B/C are out of scope). Every
> address below is **STATIC (UNVERIFIED LIVE)** unless marked prior-art live-proven. PASS criteria
> binary; never edit this frozen card after a result (version a new card instead).
>
> **v2 scope (PM decision, CORE-V2B build):** IN SCOPE = **P5-1** and **P5-2** on Adapter A as implemented
> in CORE-V2B (the build integrates the existing `src\overlay\` module — Dear ImGui 1.92.6 + DXGI Present
> capture — into the core ASI and adds the P5 state machine and frozen-card events; verified compile +
> offline selftest only, **live rendering/capture is unverified until this run**). Adapter B/C are NOT
> run inside this card. The v1 card `oracles\P5-ui-notifications.md` is untouched (never run).

## Prerequisites (all must be true or card is BLOCKED)
- [ ] **User approval** recorded in `notes.md`: explicit OK to install our `.asi`+`.ini`, launch
      `AC4BFSP.exe` offline SP, load the designated save, draw a test notice on screen, take screenshots,
      and perform W-hold movement probes.
- [ ] **Co-op prerequisite waived (PM decision; `MODLOG.md` §6/§9):** offline SP mod, no co-op features;
      `AC4Coop.asi`/co-op code are prior-art environment only. Accepted baseline **`coop_state =
      inert_unarmed`** (`oracles\results\P1.md` P1-1 v1, PID 9804). P1-1 PASS is **not** required; do not
      re-arm/edit co-op files. Record observed co-op state in notes.
- [ ] **Prior Phase-1 results (v1, build `21b9eca9…54180`):** **P1-2 PASS** and **P1-3 PASS** (candidate
      `event_send` `0x00A014A0`) in `oracles\results\P1.md`. P1-4 v1 FAIL is expected for the old build;
      the P1-4 fix run is separate and not a prerequisite here.
- [ ] **Backup + hash manifest:** save folder backed up (`tools\save-backup.py backup` /
      `AC4Coop_save_backup` pattern); pre-run sha256 manifest of save folder and game-dir baseline
      (`dinput8.dll`, `AC4Coop.*`, `known_builds.txt`, `*.forge`, `ZZ_AC4Mods*`, `coop_ui\`) in
      `work\phase2\runs\<run-id>\manifest-pre\`; run dir created (e.g. `work\phase2\runs\P5-v2-1\`).
- [ ] **Exe sha gate:** `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`
      (45,056,040 B); journal `exe_gate` verdict `MATCH`; `AC4BFMP.exe` not involved.
- [ ] **Build under test (CORE-V2B):** `AC4LivingCaribbean.asi` **618,496 bytes**, sha256
      **`307bdb5bce92acb7d8aa9b157a3b33612a283acaeea79c93a636d3ea1c20d107`** (commit `4d2f0b7`, tree
      `8d3e4e8`; imports include `D3DCOMPILER_47.dll`, `d3d11.lib`, `dxgi.lib`). Journal
      `asi_sha256`/`[Build]` must show it; any other build = BLOCKED.
- [ ] **Run root:** `[Core] LogDir` absolute under `work\phase2\runs\<run-id>\` (rendered from
      `LOGDIR_PLACEHOLDER`); `AllFeatureSubsystems=0`; P6 off (no `StatePath` used; plugin default
      `<asi dir>\state\...` never used).
- [ ] **Config / template:** copy `work\phase2\templates\P5-1.ini` (P5-1) or
      `work\phase2\templates\P5-2.ini` (P5-2) as `AC4LivingCaribbean.ini`, replace `LOGDIR_PLACEHOLDER`,
      keep all other keys exactly (listed below); copy rendered ini + sha256 into the run dir.
      `P5_Adapter=imgui_present` is fixed for this card (Adapter A in-ASI; any other value is a
      fail-config → `overlay_capture patched:0`/`overlay_init ok:0` → FAIL).
- [ ] **Frozen check:** sha256 of this card equals `oracles\P5-ui-notifications-v2.md` in
      `oracles\FREEZE-v2.json` (v1 files/`FREEZE-v1.json` untouched). Copy the result table to
      `oracles\results\P5-v2.md`; never edit this card.

## Config / templates
`work\phase2\templates\P5-1.ini` (P5-1 single notice) — keys:
```ini
[Core]
ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150
GateTestMismatch=0
LogDir=LOGDIR_PLACEHOLDER
[Probe]
Card=P5
P5_Adapter=imgui_present
P5_1_AutoTriggerAtInWorldMs=0
P5_TriggerKey=0x4E
P5_NoticeText=LC-P5-NOTICE-01
P5_NoticeDurationMs=3000
P5_NoticeFadeMs=500
P5_2_Cycles=0
P5_2_NoticeDurationMs=1500
P5_2_NoticeFadeMs=300
AllFeatureSubsystems=0
```
`work\phase2\templates\P5-2.ini` (P5-2 20 cycles) is identical except **`P5_2_Cycles=20`**.
Key behaviour (CORE-V2B, verified in `log.cpp`/`probe.cpp`/`configs\P5.ini`):
- `P5_Adapter=imgui_present` enables P5 (Adapter A). `P5_Enable=1` / `Overlay_Enable=1` are accepted
  aliases (if `P5_Adapter` is absent, the adapter defaults to `imgui_present`); `none`/`off`/`disabled`
  disables; any other value enables P5 with fail-config (`overlay_capture patched:0`,
  `overlay_init ok:0` + `detail`).
- `P5_1_AutoTriggerAtInWorldMs`: `0` = hotkey only (P5-1) / 1500 ms first-cycle delay (P5-2); `>0` =
  auto-push one notice (P5-1) or first-cycle delay (P5-2) that many ms after active-world enter.
- `P5_TriggerKey=0x4E` (hex VK accepted): single-notice trigger requires **Ctrl+Alt+VK** held (card:
  Ctrl+Alt+N), edge-triggered in the worker while in active world, game window focused. Ignored in
  cycle mode.
- `P5_NoticeText`: P5-1 notice text (`LC-P5-NOTICE-01`); P5-2 cycles the trailing two digits
  (`LC-P5-NOTICE-01` → `-02` … `-20`), notice_id = cycle.
- `P5_NoticeDurationMs`/`P5_NoticeFadeMs` = 3000/500 (P5-1 full-opacity duration / module-level fade).
  `P5_2_NoticeDurationMs`/`P5_2_NoticeFadeMs` = 1500/300 (P5-2).
- `P5_2_Cycles=0` = single-notice mode; `N>0` = auto-run N cycles.
- Overlay lifecycle: `Overlay_Init` is called on the worker thread **after gate MATCH and before any
  engine hook / log open**, only when `gateMatch && !AllFeatureSubsystems && P5 enabled && adapter
  supported`; notice-only config (`panel_toggle_vk=0`: no panel key poll, no input capture, no WNDPROC
  subclass / DirectInput hook). Graceful stop calls `Overlay_Shutdown()` before `clean_exit`/log close.
- Screenshots are always **executor-captured**; the plugin only lists expected paths (P5-1
  `notice_path`) or emits cycle events (P5-2).

## Static inputs (all addresses STATIC / UNVERIFIED LIVE unless marked prior-art live-proven)
- Source of truth: `work\phase2\core\CORE-V2-NOTES.md` §9 (P5 overlay integration), §2, §4, §11 (P5-1/
  P5-2 rows), §12 (live-run risks); `work\phase2\gap` (v1 P5 skipped — implemented per frozen card);
  v1 card `oracles\P5-ui-notifications.md` (adapter audit + IAT/overlay citations); `src\overlay\overlay.cpp`
  (module, unchanged) and `work\phase2\overlay\OVERLAY-NOTES.md`.
- Adapter A capture path (prior-art live-proven pattern from `graphics\src\overlay.cpp`, compiled into
  our ASI): IAT slot `0x01E3A618` (`__imp_CreateDXGIFactory1`) verified against
  `GetProcAddress(GetModuleHandleA("dxgi.dll"), "CreateDXGIFactory1")` before patching → factory vt[10]
  `CreateSwapChain` → swapchain vt[8] `Present` / vt[13] `ResizeBuffers`; ImGui 1.92.6 context/RTV
  created lazily; SEH-wrapped Present self-disables on exception. Cite v1 card `overlay.cpp:6-12,
  65-93, 517-624, 709-723` and `MODLOG.md` §8 (Adapter A decision). All STATIC/UNVERIFIED LIVE for
  this build until this run.
- Events emitted by the P5 state machine (`probe.cpp`, check `"P5"`): `overlay_capture`, `overlay_init`,
  `imgui_ready`, `overlay_present_first_seen`, `notice_show`, `overlay_notice_push`, `notice_fade_start`,
  `notice_hide`, `input_probe`, `notice_path`, `cycle_result`, `cycle_input`, `leak_check`,
  `overlay_exception` (outcome fail); plain lines `[Overlay] …`, `[P5] …`.
- Honest implementation notes: P5 arms only on `active_world_enter` (boot/front-end world never
  triggers); notice duration equals the configured duration, hide is detected via
  `Overlay_Status.notices_hidden` + 50 ms worker tick, timeout `duration+fade+1000` logs
  `overlay_exception{seh_code:"0x00000000",detail:"notice_hide_timeout",notice_id,elapsed_ms}` (outcome
  fail) and never fakes `notice_hide`; `input_probe`/`cycle_input` compare player position sampled at
  show/hide (`curPlayer`, `ReadEntityPos`), so the W-hold must fall inside the sampled windows;
  `leak_check.plugin_alloc_outstanding` is a constant 0 field in this build, `handle_count` =
  `GetProcessHandleCount`, `private_bytes` = `K32GetProcessMemoryInfo` PrivateUsage,
  `imgui_context_count` = `Overlay_IsImGuiReady() ? 1 : 0`.

## Procedure — P5-1 (single notice displays in SP and fades within configured time)
1. **Setup.** Verify card sha256 vs `FREEZE-v2.json`; back up saves; write `manifest-pre\`; render
   `P5-1.ini`; copy rendered ini + sha256 to run dir; install user-approved `.asi` (CORE-V2B sha) +
   `.ini`; launch `AC4BFSP.exe` offline SP; record PID/UTC and tool versions.
2. **Overlay init evidence (right after gate MATCH; before `in_world_enter`).** Confirm `exe_gate` MATCH
   and journal: `overlay_capture{iat_slot:"0x01E3A618",patched:1,real_ptr:"0x…"(non-null),
   adapter:"imgui_present",factory_hooked,swapchain_hooked,present_seen}` (outcome info) and
   `overlay_init{ok:1}` (outcome pass). If `patched:0` or `overlay_init{ok:0}` (+`detail`) → P5-1
   **FAIL** (record `detail`); stop, do not switch adapters.
3. **User loads the designated save.** Journal `world_transition` → `active_world_enter{world_ptr,
   player_ptr,start_world_ptr,world_seq}`; keep the game window focused. Before/around the trigger,
   confirm `imgui_ready{adapter:"imgui_present",imgui_version:"1.92.6",imgui_context_count:1}` and
   `overlay_present_first_seen{present_seen:1,present_count,factory_hooked,swapchain_hooked,
   imgui_ready}` are logged once the game is rendering (if no `present_seen`/`imgui_ready` appears, the
   notice cannot render — record and expect FAIL/timeout).
4. **Trigger the notice (one notice per run).** With `P5_1_AutoTriggerAtInWorldMs=0`, the user presses
   **Ctrl+Alt+N** once while in active world with the window focused (single edge). *(Declared
   alternative, chosen before launch and recorded in notes: set `P5_1_AutoTriggerAtInWorldMs=3000` so the
   notice auto-pushes 3000 ms after active-world enter; only one trigger method per run.)* The user
   stands still at trigger; during the notice window (between show and hide) the user holds **W** for
   ~300–500 ms (movement probe; position is sampled at show and at hide). Expected on push:
   `notice_show{notice_id:1,text:"LC-P5-NOTICE-01",duration_ms:3000,fade_ms:500,
   adapter:"imgui_present",seconds:3.000}` (outcome info) + `overlay_notice_push{notice_id:1,text,
   seconds,duration_ms,fade_ms}` + plain `[P5] notice_show …`.
5. **Screenshots & timeline.** At ≈1.0 s after the notice appears, take
   `screenshots\P5-1-show.png` (game viewport with the notice text `LC-P5-NOTICE-01` clearly visible);
   record UTC. Expected: `notice_fade_start{notice_id:1,elapsed_ms,duration_ms:3000,fade_ms:500}` at
   elapsed ≥3000 ms; `notice_hide{notice_id:1,elapsed_ms,duration_ms:3000,fade_ms:500,text}` when hidden;
   then `input_probe{phase:"during_notice",moved_m,input_ok,elapsed_ms,pos_readable,player_ptr,note}`
   and `notice_path{path:<LogDir>,journal:<LogDir>\oracle-journal.jsonl,
   screenshot_show:<LogDir>\screenshots\P5-1-show.png,
   screenshot_after:<LogDir>\screenshots\P5-1-after.png,notice_text,duration_ms,fade_ms,note}`. At
   hide+1 s take `screenshots\P5-1-after.png` (notice gone, normal game view, no residual panel/cursor);
   record UTC + descriptions of both screenshots in notes.
6. **Stability & exit.** Wait ≥5 s after hide; verify no `overlay_exception` (outcome fail) anywhere in
   the run, only one `notice_show`/`notice_hide` pair for `notice_id:1`; close the game window normally
   (WM_CLOSE; never kill by name). Record close UTC, exit time (≤20 s, no crash dump), confirm plain
   `[Overlay] shutdown` line and `clean_exit{...}` (check `"P1"`; if absent, accept normal window-close
   with last journal event timestamp + exit evidence in notes).
7. **Manifests / notes.** Write `manifest-post\`; verify prior-art/exe/co-op/`coop_ui`/`*.forge`
   identical to `manifest-pre\` (only our `.asi`+`.ini` added); compare save folder + attribute
   game-owned save updates honestly; record trigger method/UTC, `elapsed_ms`, `moved_m`,
   `input_probe.input_ok`, `present_seen`/`imgui_ready` fields, screenshot paths/UTCs/descriptions,
   exit evidence in `notes.md`.

### PASS criteria P5-1 (binary; all required)
1. **Prerequisites:** gate MATCH with journal `asi_sha256` =
   `307bdb5bce92acb7d8aa9b157a3b33612a283acaeea79c93a636d3ea1c20d107` (618,496 B build), card sha256
   equals `FREEZE-v2.json`, run dir under `work\phase2\runs\<run-id>\` with rendered `P5-1.ini` keys
   (`P5_Adapter=imgui_present`, `P5_2_Cycles=0`, durations 3000/500, text `LC-P5-NOTICE-01`,
   `AllFeatureSubsystems=0`); user approval + backup + `manifest-pre\` recorded; active world entered via
   `world_transition` → `active_world_enter` after the user loaded the save; co-op baseline
   `inert_unarmed` recorded.
2. **Overlay setup:** `overlay_capture` with `patched:1`, `adapter:"imgui_present"`,
   `iat_slot:"0x01E3A618"`, non-null `real_ptr`; `overlay_init{ok:1}` outcome pass; `imgui_ready` with
   `adapter:"imgui_present"`, `imgui_version:"1.92.6"`, `imgui_context_count:1`;
   `overlay_present_first_seen` with `present_seen:1`; **no** `overlay_exception` (outcome fail) at any
   time in the run.
3. **Notice journal:** one `notice_show` with `notice_id:1`, `text:"LC-P5-NOTICE-01"`,
   `duration_ms:3000`, `fade_ms:500`, `adapter:"imgui_present"`; matching `overlay_notice_push` for
   `notice_id:1`; `notice_fade_start` for `notice_id:1` with `elapsed_ms >= 3000`; `notice_hide` for
   `notice_id:1` with `elapsed_ms` within **[3000, 3750] ms** (duration 3000 + fade 500 + 250 ms
   scheduling tolerance); all carry the same `pid`/`asi_sha256` (journal header fields).
4. **Screenshots:** `screenshots\P5-1-show.png` exists non-empty and visibly shows the exact configured
   text `LC-P5-NOTICE-01` over the live SP game; `screenshots\P5-1-after.png` exists non-empty and shows
   the notice gone (normal game view, no residual panel/cursor); UTCs + descriptions recorded in notes;
   `notice_path` records the journal path, both screenshot paths (`<LogDir>\screenshots\P5-1-show.png`,
   `<LogDir>\screenshots\P5-1-after.png`), `notice_text`, `duration_ms:3000`, `fade_ms:500`.
5. **Input not lost:** `input_probe` with `phase:"during_notice"`, `pos_readable:1`, `moved_m >= 0.1`
   and `input_ok:1` logged for `notice_id:1`; notes confirm the W-hold occurred in the show→hide window
   and the game stayed responsive/in-world. (`pos_readable:0` or W-hold outside the window → probe
   invalid → FAIL.)
6. **No crash / clean exit:** no crash dump/hang; normal close and exit within ≤20 s; `clean_exit`
   (outcome info) or, if absent, last journal event timestamp + normal WM_CLOSE exit evidence in notes.
7. **Manifests / saves:** prior-art/exe/co-op/`coop_ui`/`*.forge` hashes identical to `manifest-pre`
   (only our `.asi`+`.ini` added); save-folder changes listed in notes and attributed to game-owned
   load/exit updates (no unexplained change; restore on crash/corruption/user request); plugin wrote
   only run-dir logs (no game-dir state; P6 off).

## Procedure — P5-2 (20 show/hide cycles: no input loss, no crash, no leak; fresh run after P5-1)
1. **Run order.** Fresh run **after P5-1 PASS is recorded** in `oracles\results\P5-v2.md` (if P5-1 FAIL,
   record P5-2 as **BLOCKED**; do not run it). Verify card sha256, backup, `manifest-pre\`, render
   `P5-2.ini` (`P5_2_Cycles=20`, `P5_2_NoticeDurationMs=1500`, `P5_2_NoticeFadeMs=300`,
   `P5_Adapter=imgui_present`, `P5_NoticeText=LC-P5-NOTICE-01`, `P5_1_AutoTriggerAtInWorldMs=0`); new
   run dir; install `.asi` + `.ini`; launch offline SP; record PID/UTC. Confirm `exe_gate` MATCH,
   overlay setup events as P5-1 criterion 2 (`overlay_capture patched:1`, `overlay_init ok:1`,
   `imgui_ready`, `overlay_present_first_seen`).
2. **Load save → active world.** The user loads the designated save → `world_transition` →
   `active_world_enter`; keep the window focused. The cycle runner auto-runs 20 cycles (hotkey ignored
   in cycle mode; first cycle pushes 1500 ms after active-world enter; texts `LC-P5-NOTICE-01` …
   `LC-P5-NOTICE-20`; `notice_id = cycle`). Timing per cycle: show 1500 ms → fade 300 ms → hide →
   fixed 3 s post-hide input-probe window → next cycle starts immediately at the input-probe instant;
   total ≈ 96 s + 2 s to the final leak check. Before cycle 1 expect
   `leak_check{phase:"before",plugin_alloc_outstanding:0,handle_count,private_bytes,
   imgui_context_count,pid}`.
3. **Per-cycle observation & movement probes.** For each cycle i=1..20 the user holds **W** for
   ~300–500 ms during the 3 s after each `notice_hide` (the hide→next-cycle window; player position is
   sampled at `notice_hide` and 3 s later → `cycle_input`), keeping the game window focused; do not
   press other keys; do not attack. Expected per cycle: `notice_show` + `overlay_notice_push`
   (`notice_id:i`, `text:"LC-P5-NOTICE-%02d"`), `notice_fade_start`, `notice_hide` (`notice_id:i`,
   `elapsed_ms`), `cycle_result{cycle:i,notice_id:i,show_ts,hide_ts,elapsed_ms,duration_ms:1500,
   fade_ms:300,text}`, and 3 s after hide `cycle_input{cycle:i,moved_m,input_ok,pos_readable,note}`.
   After the final cycle: `leak_check{phase:"after",plugin_alloc_outstanding:0,handle_count,
   private_bytes,imgui_context_count,pid}` and plain `[P5] cycles_finished cycles=20`.
4. **Screenshots during/after cycles.** While the notice is visible take `screenshots\P5-2-1.png`
   (cycle 1), `screenshots\P5-2-10.png` (cycle 10), `screenshots\P5-2-20.png` (cycle 20: full-opacity
   window is 1500 ms, so take promptly after the corresponding `notice_show`; record UTC and which
   notice text/cycle it shows); after the final hide/leak check take `screenshots\P5-2-final.png`
   (notice gone). Record paths, UTCs, descriptions in notes. Prepare to capture these before launch
   (screenshot hotkey/window capture); if a scheduled cycle shot is missed, record it honestly (missing
   required screenshot → FAIL; do not substitute a different cycle's image).
5. **Exit & compare.** Wait ≥5 s after `leak_check phase:"after"`; verify no `overlay_exception`
   (outcome fail) across all cycles; close the game window normally (WM_CLOSE). Record close UTC, exit
   ≤20 s, no crash dump, `clean_exit` (or normal window-close evidence per P5-1 criterion 6),
   `[Overlay] shutdown` line. Write `manifest-post\`; verify prior-art/exe/co-op/forges identical to
   `manifest-pre`; compare save folder and attribute game-owned updates honestly. Compute handle delta
   (after − before), private_bytes delta, and list all 20 `elapsed_ms` values in notes.

### PASS criteria P5-2 (binary; all required)
1. **Prerequisites:** P5-1 PASS recorded in `oracles\results\P5-v2.md` (P5-2 is a fresh run); gate MATCH
   with journal `asi_sha256` = CORE-V2B sha, card sha256 equals `FREEZE-v2.json`, run dir under
   `work\phase2\runs\<run-id>\` with rendered `P5-2.ini` keys (`P5_2_Cycles=20`, durations 1500/300,
   `P5_Adapter=imgui_present`, `AllFeatureSubsystems=0`); user approval + backup + `manifest-pre\`
   recorded; active world entered after the user loaded the save; overlay setup events as P5-1
   criterion 2 (`overlay_capture patched:1`, `overlay_init ok:1`, `imgui_ready`,
   `overlay_present_first_seen{present_seen:1}`); no `overlay_exception` (outcome fail) at any time.
2. **20/20 cycles:** journal contains `cycle_result` for every cycle 1..20 (no missing cycle, no
   duplicate cycle index), each with `notice_id == cycle`, `text` = `LC-P5-NOTICE-01` …
   `LC-P5-NOTICE-20` respectively (unique per cycle), non-empty `show_ts`/`hide_ts`, and a matching
   `notice_show` + `notice_fade_start` + `notice_hide` for that `notice_id`; `elapsed_ms` in
   `cycle_result`/`notice_hide` within **[1500, 2050] ms** (1500 + 300 + 250) on every cycle.
3. **Input not lost:** 20/20 `cycle_input` lines (cycle 1..20, no missing/duplicate) with
   `input_ok:1`, `moved_m >= 0.1`, `pos_readable:1`; notes confirm the W-hold occurred in each 3 s
   post-hide window and the game remained responsive/in-world throughout (no stuck input/capture
   state).
4. **No crash / clean exit:** no crash, hang, abnormal exit or `overlay_exception` across all 20
   cycles; normal close and exit within ≤20 s; journal `clean_exit` (outcome info) or, if absent, last
   journal event timestamp + normal WM_CLOSE exit evidence in notes.
5. **No leak:** `leak_check phase:"before"` (before cycle 1) and `leak_check phase:"after"` (5 s after
   cycle 20 hide) both present, one each; `plugin_alloc_outstanding == 0` on both;
   `handle_count` delta (after − before) ≤ 5; `private_bytes` delta (after − before) ≤ 16,777,216 B
   (16 MiB); `imgui_context_count` equal before and after.
6. **Screenshots:** `screenshots\P5-2-1.png`, `screenshots\P5-2-10.png`, `screenshots\P5-2-20.png`
   exist non-empty and show the notice visible over the live game (notes record the visible text/cycle,
   ideally `LC-P5-NOTICE-01`/`-10`/`-20`); `screenshots\P5-2-final.png` exists non-empty and shows no
   notice; UTCs + descriptions in notes.
7. **Manifests / saves:** prior-art/exe/co-op/`coop_ui`/`*.forge` hashes identical to `manifest-pre`
   (only our `.asi`+`.ini` added); save-folder changes listed in notes and attributed to game-owned
   load/exit updates (no unexplained change; restore on crash/corruption/user request); plugin wrote
   only run-dir logs (no game-dir state; P6 off).

## FAIL / stop criteria & rollback
- Crash/hang/abnormal exit/exception in the Present hook/input loss/timing out of range/leak threshold
  exceeded → stop at the first failing cycle/check, capture logs/screenshots, restore saves from backup
  if needed, write **FAIL** with measured values in `oracles\results\P5-v2.md`; do not retune thresholds
  or retry for green.
- Overlay self-disable (`overlay_exception` outcome fail) or `notice_hide_timeout` counts as FAIL for the
  check being run; do not fake `notice_hide`.
- `overlay_init ok:0` / `overlay_capture patched:0` → P5-1 FAIL (P5-2 BLOCKED); do not switch adapters
  inside this card.
- Rollback: restore save folder from backup if crash/corruption; remove only our `.asi`+`.ini` if the
  user requests; prior-art files must remain hash-identical to `manifest-pre`. Adapter B/C are NOT run
  inside this card.

## Deferred / UNPROVEN (NOT part of v2 PASS; BLOCKED/UNPROVEN — do not run inside this card)
- **Adapter B (hosted panel via `ac4mods_host.h`; needs Community Patches + `ZZ_AC4Mods.dll`)** and
  **Adapter C (vanilla HUD/Flash static seams; v1 claims M13-*; M13-044 UNVERIFIED runtime safety)** —
  require separately frozen P5b/P5c cards; not run here. UNPROVEN/BLOCKED.
- **Panel/input-capture modes** (`panel_toggle_vk`/WNDPROC/DirectInput) — not implemented in this
  notice-only integration (`panel_toggle_vk=0`); out of scope. UNPROVEN.
- **Live overlay rendering/capture for CORE-V2B** — compiled + offline selftest only before this run
  (`CORE-V2-NOTES.md` §12 risks: present capture timing, swap-chain creation order, D3DCOMPILER_47
  import, worker poll/`notices_hidden` hide detection). The live result decides; no claim is made
  before the run.
- v1 P5 card was never run (PENDING); no v1 result is implied or reused. `plugin_alloc_outstanding` is
  a constant-0 field in this build (recorded as the build's leak indicator alongside `handle_count`/
  `private_bytes`/`imgui_context_count`); no separate plugin-allocator accounting exists.

## Fallback card / next card
- On P5-1 FAIL (`overlay_init ok:0`/no present capture/no on-screen text/timing out of range): record
  FAIL with `detail`; **P5b-hosted-panel** (Community Patches hosted panel via `ac4mods_host.h`,
  requires user OK to install CP + `ZZ_AC4Mods.dll`; panel only, no transient notice) and
  **P5c-hud-flash** (vanilla HUD/Flash static seams with byte-verify criteria; M13-044 UNVERIFIED) must
  each be frozen as new cards before use. On P5-2 FAIL: a new P5b stability card (e.g. longer spacing /
  leak diagnosis) must be frozen; no cycle result is implied by this card.

## Evidence artifacts
- `work\phase2\runs\<run-id>\oracle-journal.jsonl` — base fields + events: `exe_gate`,
  `overlay_capture` (`iat_slot:"0x01E3A618"`, `patched`, `real_ptr`, `adapter`, `factory_hooked`,
  `swapchain_hooked`, `present_seen`), `overlay_init` (`ok`), `imgui_ready` (`adapter`,
  `imgui_version:"1.92.6"`, `imgui_context_count`), `overlay_present_first_seen` (`present_seen`,
  `present_count`, `factory_hooked`, `swapchain_hooked`, `imgui_ready`), `notice_show` (`notice_id`,
  `text`, `duration_ms`, `fade_ms`, `adapter`, `seconds`), `overlay_notice_push` (`notice_id`, `text`,
  `seconds`, `duration_ms`, `fade_ms`), `notice_fade_start` (`notice_id`, `elapsed_ms`, `duration_ms`,
  `fade_ms`), `notice_hide` (`notice_id`, `elapsed_ms`, `duration_ms`, `fade_ms`, `text`), `input_probe`
  (`phase:"during_notice"`, `moved_m`, `input_ok`, `elapsed_ms`, `pos_readable`, `player_ptr`, `note`),
  `notice_path` (`path`, `journal`, `screenshot_show`, `screenshot_after`, `notice_text`,
  `duration_ms`, `fade_ms`, `note`), `cycle_result` (`cycle`, `notice_id`, `show_ts`, `hide_ts`,
  `elapsed_ms`, `duration_ms`, `fade_ms`, `text`), `cycle_input` (`cycle`, `moved_m`, `input_ok`,
  `pos_readable`, `note`), `leak_check` (`phase`, `plugin_alloc_outstanding`, `handle_count`,
  `private_bytes`, `imgui_context_count`, `pid`), `overlay_exception` (must be absent), `clean_exit`.
- `work\phase2\runs\<run-id>\AC4LivingCaribbean_<pid>.log` (plain `[Overlay] …`, `[P5] …`),
  `screenshots\P5-1-show.png`, `P5-1-after.png` (P5-1 run); `P5-2-1.png`, `P5-2-10.png`, `P5-2-20.png`,
  `P5-2-final.png` (P5-2 run); rendered ini (+sha256), `manifest-pre\`, `manifest-post\`, `notes.md`
  (approval, co-op baseline, PID, timeline/UTCs, trigger method, `elapsed_ms`, `moved_m`/input probe
  window, screenshot descriptions, leak numbers, exit evidence, save-diff attribution).
- `oracles\results\P5-v2.md`: copied result table + verdicts + evidence paths + deviations (v1 card
  and v1 results untouched).

## Result table (to be copied to `oracles\results\P5-v2.md`; do NOT edit here)
| Check | Verdict (PENDING/PASS/FAIL/BLOCKED) | Evidence (journal lines/files/screenshot) | Measured value / reason |
|---|---|---|---|
| P5-1 notice displays in SP and fades within [3000, 3750] ms; `input_probe` input intact; screenshots `P5-1-show.png`/`P5-1-after.png`; no exception/crash; clean exit | PENDING | | |
| P5-2 20/20 cycles `elapsed_ms` in [1500, 2050] ms; 20/20 `cycle_input` `input_ok=1` `moved_m>=0.1`; `leak_check` before/after within limits; screenshots `P5-2-1/10/20/final.png`; no crash; clean exit | PENDING | | |
| Adapter B (hosted panel) / Adapter C (HUD-Flash) | BLOCKED (not run in this card — separate frozen cards required) | | |
