# CORE-V4-P5C report — P5c native-HUD probe mode (code + offline verify only)

- Task: `P5C-IMPLEMENT` (no game launch/install/screen input; no edits to `oracles\*`, `work\phase1\*`, `work\phase2\runs\*`, `work\phase2\build-cache\*`).
- Design inputs: `work\phase4\hud-re\P5C-PROBE-DESIGN.md`, `work\phase4\hud-re\P5C-CARD-DRAFT.md`, `work\phase4\hud-re\HUD-RE-PHASE0.md`.
- **Final binary:** `build\AC4LivingCaribbean.asi` — **729,600 bytes**, SHA-256 **`4e114198c498b87bc69fb992c0d1003857cbc6cc7cb73633d88fc6950052f011`** (CORE-V3E was 717,824 B `fd28d87a...66687ea`; cached CORE-V3E copy untouched). No rebuild after verification. PE check: `work\phase3\pe_check_v4_p5c.log` (machine 0x014C, magic 0x010B, chars 0x2102, nsec 6, imports unchanged, commit/tree markers True).

## 1. What was implemented

### 1.1 Config keys (`[Probe]`, parsed in `log.cpp`; default off)

| Key | Default / clamps | Notes |
|---|---|---|
| `P5c_Enable` | `0` | `1` = P5c-only native-HUD probe mode (default off). |
| `P5c_Text` | `WANTED: Tier 1 heat 19` | Wide UTF-16LE raw notice text; empty -> default; truncated to 120 wchar_t + NUL (buffer 128). |
| `P5c_DurationSec` | `4.0` | Float via `IniFloatW`; clamped `[0.5, 30.0]`; NaN -> 4.0. Mapped to `float durationSec` and rounded `duration_ms`. |
| `P5c_DelayAfterWorldSec` | `3` | Clamped `[0, 120]`; worker waits this long after first active-world detection before arming one-shot fire (also requires ready snapshot). |
| `P5c_ReadyTimeoutSec` | `120` | Clamped `[10, 600]`; from worker loop start; on expiry emits `p5c_result` fail `readiness_timeout`/`hook_no_claim_timeout` with no engine call if not already called. |
| `P5c_ScreenshotNote` | `P5c native HUD notice shot at notice+~1.5s` | Executor metadata only; echoed in `p5c_config`/`p5c_call`/`p5c_result`; probe takes no screenshots. |
| `P5c_HookSite` | `0x45C130` | Optional; any value other than `0x45C130` (case-insensitive) -> derived config conflict `hook_site_not_allowed`; fallback `0x455AC0` is NOT auto-switched. |

- **Conflict refusal:** when `P5c_Enable=1`, derived `p5cConfigConflict=1` for any of: `AllFeatureSubsystems != 0`, `P5_Enable/Overlay_Enable/P5_Adapter` overlay enabled, any `[Features]` enable, `P2_Enable`, `P4_Enable`, `P6_Enable`, `Observe_Enable`/`Snapshot_Enable`, `P1_1_Enable`/`P1_4_Enable`/`P1_3_Candidate != none`, hook site != `0x45C130`, empty text. Conflict path (`P5c_ConfigConflictAbort`) opens log/journal, emits `p5c_config` fail + `p5c_result` fail `config_conflict`, closes logs, returns **before overlay init / any hook / any engine call**.
- **Default-off equality:** with `P5c_Enable=0`, all new runtime branches are gated false; existing config parse, overlay init condition string, features/probes, schema v1/v2, journal event order and thresholds are unchanged. Selftest checks default-off parsing + P5c-off equivalence with legacy `P5_Enable/P5_Adapter` parsing. (Binary layout/size necessarily differs from CORE-V3E because new code exists; runtime off-path behavior is identical and existing selftests pass.)
- Config line (`EmitConfigLine`) appends `P5c_Enable=1 P5c_Text=... P5c_DurationSec=... P5c_DelayAfterWorldSec=... P5c_ReadyTimeoutSec=... P5c_HookSite=...` only when `P5c_Enable=1`; plain log adds `[P5c] config ...` when enabled.

### 1.2 Hook target `0x0045C130` (`hooks.cpp` + `probe.cpp`)

- `common.h`: `HT_P5C_EVENT_PUMP = 6`; `extern "C"` probe stub/trampoline decls; Config P5c fields; pure inline helpers `P5c_ClampDurationSec`, `P5c_ClampDelaySec`, `P5c_ClampReadyTimeoutSec`, `P5c_PhaseNext` + enums.
- `hooks.cpp` `kCand` new entry: `{ "p5c_event_pump", 0x0045C130u, { 0x8B, 0x0D, 0xC4, 0xEA, 0xAB, 0x02 }, 6 }`; expected bytes = `mov ecx, dword_2ABEAC4` (6 bytes); **stolenLen = 6**; `DecodeStolenLen` accepts (`0x8B` + ModRM `0D` mod=00 rm=5 -> disp32; no rel32/rel8). `BuildTrampoline` copies 6 bytes and appends `E9 rel32` to `0x0045C136` (original `E9 85 99 FF FF` jmp `loc_455AC0` there stays untouched). `PatchE9` writes `E9 rel32` at `0x45C130` + `0x90` at `0x45C135`. Hook target = probe-local naked stub `P5c_EventPumpStub`; `g_p5cPumpTrampoline` is set by `Hooks_VerifyAndInstallTarget`; reset in failure path and `Hooks_Restore`.
- Stub (in `probe.cpp`, `extern "C" __declspec(naked)`): `pushfd; pushad; call P5c_OnStepDispatch; popad; popfd; jmp dword ptr [g_p5cPumpTrampoline]`. Preserves all registers/flags; no incoming-register/return-ABI assumptions; pump returns EAX untouched through trampoline. Build + link succeeded with 0 warnings (`/W4`).
- Hook installed only when `gateMatch && g_cfg.p5cEnable` so non-P5c runs get zero new hooks. Until `p5c_bytes_check` passes, `g_p5cDisable=1` so the stub only increments a hit counter and returns. If static non-hook byte check fails or hook not installed: emit `p5c_bytes_check` fail + `p5c_result` fail; `Hooks_Restore()` if installed; close logs; return 0 with no engine call.
- **No overlay in P5c mode:** valid P5c config has `P5_Enable=0`/`Overlay_Enable=0`/`P5_Adapter=none`/no features, so overlay init condition is false; `Overlay_PollStatus()` is additionally skipped when `g_cfg.p5cEnable`; `g_overlayOk` stays false so `Overlay_Shutdown` not called; conflict path returns before overlay init. No ImGui notice/panel draw path runs in P5c mode.
- **Fallback `0x455AC0`:** not hooked and not auto-switched. Its 6 expected bytes (`53 8B DC 83 EC 08`) are present in the static check table for provenance; any other `P5c_HookSite` is refused.

### 1.3 Probe behavior / thread marshal (`probe.cpp`)

- **Worker thread** (existing 50 ms loop): unchanged world poll tracks `inWorld` / `activeWorldPtr` / `everActive`; new `P5c_WorkerTick(now, inWorld, everActive, activeWorldPtr, startWorldPtr)` runs when `P5c_Enable=1`:
  - reads hook-published snapshot through a seqlock (`g_p5cSnapSeq`, atomic `InterlockedCompareExchange` fields) — worker never dereferences game pointers and never calls engine/Flash code;
  - emits `p5c_readiness` on first sample, on `ready` transition, and at 1 Hz while phase IDLE, with exact fields `manager, slot29, vtbl, vtbl_ok, listener_vtbl, listener_vtbl_ok, wrapper_ptr, state, queue_count, hook_hits, hook_tid, worker_tid, ready, in_world, active_world, delay_ms, elapsed_ms`;
  - starts active-world delay when `inWorld && everActive && activeWorldPtr != 0 && activeWorldPtr != startWorldPtr`; when `ready==1` and delay elapsed and not yet fired, sets atomic `g_p5cFire=1` once (`fire_requested` log);
  - on `P5c_ReadyTimeoutSec` expiry without a result: sets disable, emits `p5c_result` fail (`status:"readiness_timeout"`, `reason:"readiness_timeout"` or `hook_no_claim_timeout`) with no engine call if never claimed.
- **Hook thread** `P5c_OnStepDispatch` (called via naked stub on `Engine::StepDispatchEvents` thread): increments `g_p5cHookHits`; returns immediately if disabled or phase DONE/FAULT. In IDLE phase, `P5c_SampleAndPublish` (all engine reads inside `__try/__except`) reads `mgr=*(u32*)0x04DE3788`, calls `sub_1311470(mgr,29)` via `__thiscall` typedef, reads `inst+0x00` vtable, `inst+0x58` listener vtable, `inst+0x1C` wrapper, `inst+0x08` state, `inst+0x6A` queue count, computes `ready = inst && vtbl==0x026A95E8 && listenerVtbl==0x026A9108 && wrapper!=0 && state in {2,3} && queue==0`, publishes snapshot. Any sampling exception -> disable, phase FAULT, emit `p5c_result` fail `readiness_exception`.
  - When `ready==1` and `g_p5cFire==1`: atomically claims (`InterlockedExchange(&g_p5cFire,0)`), phase IDLE→DRIVING via `P5c_PhaseNext`, sets `g_p5cCallStarted`/hook TID, executes `P5c_ExecuteDirectCall`.
  - `P5c_ExecuteDirectCall`: builds zeroed 0x1C stack `P5cHudMessageEvent` (`static_assert(sizeof==0x1C)`; `+0x08 = g_cfg.p5cText`, `+0x0C = p5cDurationSec`, `+0x10 = -1`, `+0x14 = 0`, `+0x18 = 0`; `+0/+4` zero). `__try`: reads queue count before, calls `sub_12AD960(inst,&ev)` (`__thiscall`), reads queue after. Emits `p5c_call` once (pass if no fault, fields below). If `qAfter==0`: phase→DONE via BOUND, `p5c_result` fail `queue_after_zero`. Otherwise second `__try`: loop `for updates=0; updates<8; ++updates { if (queue==0) break; sub_12AD750(inst); }`, reads `qFinal`; SEH fault -> disable + phase FAULT + emit `p5c_result` fail `engine_exception`; else phase→DONE via `QUEUE_DRAINED` if `qFinal==0` else `BOUND`, emit `p5c_result` (`outcome:"pass"` iff call no fault + `qFinal==0`; else fail `queue_not_drained`). One-shot only; terminal DONE/FAULT never re-arms.
  - `sub_12AD960`/`sub_12AD750` addresses via `VaFromAbs(0x0012AD960u)`/`VaFromAbs(0x0012AD750u)`; typedefs `__thiscall`; text buffer `g_cfg.p5cText` stays alive for process lifetime; handler copies text before update loop. No event-queue `sub_649FE0` call, no stack-event posting, no `sub_796370`.
- **Shutdown:** if loop exits before a result, worker emits `p5c_result` fail `status:"incomplete", reason:"worker_exit"`; existing cleanup drains ring, `Hooks_Restore()` restores `0x45C130` (reports `hooks_restored:1`), existing `clean_exit` emitted, logs closed. `Overlay_Shutdown` only if `g_overlayOk` (false in P5c mode). `dllmain.cpp` unchanged.
- **P5c static byte table (`kP5cExpected`, 16 entries):** `p5c_get_slot_1311470` 0x01311470 len16; `p5c_factory_12B1870` len11; `p5c_ctor_12AF6A0` len16; `p5c_handler_12AD960` len16; `p5c_update_12AD750` len16; `p5c_settext_59E9C0` len16; `p5c_script_801560` len16; `p5c_baseinit_14F16D0` len16; `p5c_listener_tramp_17DBEC0` len14; `p5c_event_ctor_FE4B00` len16; `p5c_event_post_649FE0` len16; `p5c_queue_append_4545A0` len16; `p5c_listener_reg_796370` len16; `p5c_event_multi_796470` len16; `p5c_hook_45C130` len6; `p5c_fallback_455AC0` len6. All expected arrays were generated from IDB `get_bytes`.

## 2. Journal events (check = `"P5c"`; legacy card field unchanged via `Journal_Emit`)

| Event | Outcome | Fields emitted |
|---|---|---|
| `p5c_config` | `info` (or `fail` on conflict) | `enable, text, duration_sec, duration_ms, delay_after_world_sec, ready_timeout_sec, hook_site, screenshot_note, conflict, conflict_reason` |
| `p5c_bytes_check` | `pass` iff `failed==0 && hook_installed && hookVr.verified`; else `fail` | `hook_site:"0x45C130", hook_expected:"8B0DC4EAAB02", hook_stolen_len:6, hook_installed, entries:16, failed, failed_names, exe_sha256` (plain log has per-entry `[P5c] bytes_check` lines) |
| `hook_verify` / `hook_installed` | existing schema (check `"P5c"`, candidate `p5c_event_pump`) | emitted from existing `EmitHookVerify`/`EmitHookInstalled` with `p5cVr` when P5c enabled; hook bytes captured pre-patch |
| `p5c_readiness` | `info` | `manager, slot29, vtbl, vtbl_ok, listener_vtbl, listener_vtbl_ok, wrapper_ptr, state, queue_count, hook_hits, hook_tid, worker_tid, ready, in_world, active_world, delay_ms, elapsed_ms` (1 Hz / transitions while IDLE) |
| `p5c_call` | `pass` if handler no fault; else `fail` | `va:"0x0012AD960", update_va:"0x0012AD750", thread:"event_pump_step", tid, worker_tid, tid_is_worker, text, duration_ms, loc_id:-1, interrupt:0, ok, queue_before, queue_after, state_before, wrapper_ptr, hook_hits, fault_code:"0x%08X"` |
| `p5c_result` | `pass` iff call ok + queue_final==0; else `fail` | `status(ex: executed|fault|readiness_timeout|bytes_or_hook_failed|config_conflict|incomplete), outcome, reason, hook_installed, hook_hits, call_ok, updates, queue_final, queue_drained, elapsed_ms, duration_ms, overlay_used:0, screenshot_note, fault_code, call_started` |
| `clean_exit` | existing `info` | unchanged existing schema; `hooks_restored:1` after P5c hook restore |
| `module_loaded`, `exe_gate`, `[Config]` | existing | existing schema/order preserved; `[Config]` appends P5c summary only when `P5c_Enable=1` |

- SEH guards every engine read (`P5c_SampleAndPublish`) and both direct calls (`sub_12AD960`, `sub_12AD750`) and the update loop; exception -> capture `GetExceptionCode()`, disable (`g_p5cDisable=1`), phase FAULT, emit call/result fail, return to trampoline; no rethrow. SEH cannot catch hangs; external card watchdog handles no `clean_exit`.
- No overlay events (`overlay_init`, `overlay_capture`, `imgui_ready`, `overlay_present_first_seen`, `notice_show`, `overlay_notice_push`, etc.) are emitted in P5c mode.

## 3. Offline verification (all run on final sources; no rebuild after verification)

- **Plugin build:** `src\AC4LivingCaribbean\build.cmd Release` -> `build\AC4LivingCaribbean.asi`, exit 0, **0 warnings /W4**; log `work\phase3\build_core_v4_p5c.log`; size **729,600 B**, SHA-256 **`4e114198c498b87bc69fb992c0d1003857cbc6cc7cb73633d88fc6950052f011`**.
- **PE check:** `py -3 work\phase1\plugin\pe_check.py` -> `work\phase3\pe_check_v4_p5c.log`: `machine=0x014C nsec=6 magic=0x010B chars=0x2102 (DLL=1, 32BIT=1)`; imports unchanged (`bcrypt.dll, USER32.dll, D3DCOMPILER_47.dll, KERNEL32.dll, SHELL32.dll, IMM32.dll`); commit_marker True, tree_marker True.
- **Legacy selftest:** `work\phase2\core\build_selftest.cmd` + `selftest.exe` -> `work\phase2\core\selftest_run.log`: **pass=91 fail=0** (unchanged 91/0; added inert `g_p5cPumpTrampoline`/`P5c_EventPumpStub` stubs in `selftest_main.cpp` because it links `hooks.cpp` without `probe.cpp`; no new legacy checks).
- **Feature selftest:** `work\phase3\verify\build_selftest_features.cmd` + `selftest_features.exe` -> `work\phase3\verify\selftest_features_run.log`: **pass=202 fail=0** (CORE-V3E 186 + 16 new CORE-V4 P5c checks: default-off Config_Load defaults, P5c-off legacy P5/P5_Adapter equivalence, valid P5c-only config parse, clamp high/low, long text truncation + NaN/default clamp helpers, conflicts `p5_overlay_enabled`/`features_enabled`/`hook_site_not_allowed`, state machine IDLE ignore/claim/queue-not-empty/queue-drained/DONE-terminal/bound/FAULT-terminal).
- **verify_features.py:** `work\phase3\verify\verify_features.log`: **fail=0** (prints ASI size=729600 sha256=4e114198...2f011); script has no hard size/sha pin, so no pin edit required.
- **verify_source.py:** `work\phase2\core\verify_source.log`: **fail=0** (prints same size/sha; expects 6 existing prologue literals incl all 5 original targets unchanged; no pin edit required).
- **test_v3c_format.py:** `work\phase3\verify\test_v3c_format.log`: **fail=0**.
- **test_v3d_format.py:** `work\phase3\verify\test_v3d_format.log`: **fail=0**.
- **Cached build-cache untouched:** `work\phase2\build-cache\...AC4LivingCaribbean-CORE-V3E-fd28d87a.asi` 717,824 B remains; no writes to `oracles\*`, `work\phase1\*`, `work\phase2\runs\*`, `work\phase2\build-cache\*`.
- **Live tests:** none (code + offline verify only; no game launch/install/screen input).

## 4. Deviations from `P5C-PROBE-DESIGN.md` (all implementation-level, no behavioral contract loss)

1. Design suggested hook-thread records queued to a ring for worker journal emission; implementation emits `p5c_call`/`p5c_result` directly from the hook-thread probe function via existing `Journal_Emit` (per implementation task instructions); `p5c_readiness`/timeout/config/bytes check are worker-emitted. Hook callback does no I/O on every hit (only on claim/call/result/fault); readiness snapshot is published lock-free each hook hit.
2. Hook installation runs in the existing step-5 hook-install block before log open (like existing hooks); full 16-entry static check and `p5c_bytes_check` event run after log open, with hook bytes taken from `p5cVr` captured pre-patch. On non-hook mismatch the hook is restored and no engine call is made. This preserves existing build/gate/hook log order.
3. Timeout handling: `p5c_readiness` is emitted `info` at 1 Hz rather than a final `fail` readiness event; the failure is reported via `p5c_result` (`status:"readiness_timeout"`, `reason:"readiness_timeout"|"hook_no_claim_timeout"`).
4. Added `P5c_ReadyTimeoutSec` config key (clamped 10..600, default 120) and optional `P5c_HookSite` validation (default `0x45C130`; any other value conflict). `P5c_HookSite` fallback `0x455AC0` still not auto-switched.
5. Hook detour (`P5c_EventPumpStub`) preserves all regs/flags via naked `pushfd/pushad` and jumps to `g_p5cPumpTrampoline`; no C-ABI detour wrapper. Link/build confirmed (0 warnings).
6. Config conflict detection also rejects P1 hooks (`P1_1_Enable`/`P1_4_Enable`/`P1_3_Candidate != none`), P2/P4/P6/Observe/Snapshot enabled with `P5c_Enable=1` (design intent: P5c-only mode); P5c off path unaffected.

## 5. Risks / remaining unknowns (live-unverified)

- **No live run yet:** runtime readiness of `dword_4DE3788` slot 29, vtable `off_26A95E8`, listener vtable `off_26A9108`, wrapper `inst+0x1C`, state `inst+8` in {2,3}, queue count, and actual native HUD text rendering from `sub_12AD960`+`sub_12AD750` are all unverified live.
- **Hook thread/cadence:** `0x45C130` is statically the `Engine::StepDispatchEvents` callback stored in `sub_470B00` step table; runtime OS thread/TID and per-step cadence are logged (`hook_tid`, `hook_hits`, `tid_is_worker`) but not assumed proven until the live card.
- **Crash/hang risk:** direct calls touch unlocked component queue + Flash/script bridge `sub_59E9C0`→`sub_801560`; SEH catches exceptions in reads/calls but cannot catch hangs/deadlocks; external card watchdog/FAIL path required. Readiness checks and one-shot state machine reduce wrong-pointer risk; no engine calls if bytes/hook/readiness fail.
- **Engine behavior unknown:** if engine itself also calls slot 29 (`sub_12AD750`), probe self-driving update could race that path; static Phase 0/1 found no static caller, live logs will show queue/timing. If `HudMessageComponent` is uninstantiated in SP HUD, probe will safely log readiness timeout and FAIL.
- **Visual scope:** only one raw-wide-text notice, one duration, one shot in an active world; no claim for event queue, localization id path, multi-line panel, fade fidelity, world reload, or general feature sink integration.
- **Fallback layers:** `CriticalMessageComponent` (slot 24), `MenuManager` slots 2/14/23, and `FireData` SWF/UEF decode/load remain unproven/deferred; fallback hook site `0x455AC0` not exercised.
