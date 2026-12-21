# OVERLAY-P5 — integration instructions for the plugin core

Self-contained Dear ImGui 1.92.6 notice + panel overlay module in `src\overlay\`.
**Compile-only task:** nothing here was installed into the game dir and the game was not launched. The
module has been compiled/linked as `work\phase2\overlay\build\overlay_test.dll` and exercised offline by
`work\phase2\overlay\build\overlay_selftest.exe`; the DXGI Present/render path is **not** live-tested
(see `OVERLAY-NOTES.md` for risks). Source provenance and full evidence: `OVERLAY-NOTES.md`,
`TASK-REPORT.md`.

---

## 1. Files to add to the build

Module sources (already in the repo, nothing generated at build time):

| Path (relative to project root) | Role |
|---|---|
| `src\overlay\overlay_api.h` | public C/C++ API for the plugin core (include from `probe.cpp` / `common.h`) |
| `src\overlay\overlay.cpp` | implementation: IAT/vtable capture, Present hook, ImGui render, notice/panel model |
| `src\overlay\imgui\imgui.cpp`, `imgui_draw.cpp`, `imgui_tables.cpp`, `imgui_widgets.cpp` | Dear ImGui 1.92.6 core (unmodified) |
| `src\overlay\imgui\backends\imgui_impl_dx11.cpp` | Dear ImGui DX11 renderer backend (unmodified) |
| `src\overlay\imgui\*.h` (`imgui.h`, `imgui_internal.h`, `imconfig.h`, `imstb_*.h`), `LICENSE.txt`, `VERSION.txt` | headers + MIT license/provenance (not compiled) |

`imgui_impl_win32.cpp` is **NOT** needed: the module has no platform backend (no WndProc subclass, no
window creation, no input capture). `imgui_impl_dx11` only needs `imgui.h`, which the include dir below
provides.

### 1.1 `src\AC4LivingCaribbean\AC4LivingCaribbean.vcxproj` (owned by the core owner; NOT edited here)

Add to both Debug and Release `<ItemDefinitionGroup>` → `<ClCompile>`:

```xml
<AdditionalIncludeDirectories>$(ProjectDir)..\overlay\imgui;%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories>
```

(`$(ProjectDir)` is `src\AC4LivingCaribbean\`, so `..\overlay\imgui` resolves to `src\overlay\imgui`;
`overlay.cpp`'s own includes are relative to `src\overlay\`, e.g. `"imgui/imgui.h"`.)

Add to both Debug and Release `<Link>` → `<AdditionalDependencies>` (existing `bcrypt.lib;user32.lib` kept):

```xml
<AdditionalDependencies>bcrypt.lib;user32.lib;d3d11.lib;dxgi.lib;d3dcompiler.lib;%(AdditionalDependencies)</AdditionalDependencies>
```

(`imgui_impl_dx11.cpp` also carries `#pragma comment(lib, "d3dcompiler")`, so `d3dcompiler.lib` is linked
either way; it calls `D3DCompile`, giving the test DLL a static import of `D3DCOMPILER_47.dll` — same as
the live-proven prior-art `AC4Gfx.asi` build.)

Add to the `<ItemGroup>` with `ClCompile` entries:

```xml
<ClCompile Include="..\overlay\overlay.cpp" />
<ClCompile Include="..\overlay\imgui\imgui.cpp" />
<ClCompile Include="..\overlay\imgui\imgui_draw.cpp" />
<ClCompile Include="..\overlay\imgui\imgui_tables.cpp" />
<ClCompile Include="..\overlay\imgui\imgui_widgets.cpp" />
<ClCompile Include="..\overlay\imgui\backends\imgui_impl_dx11.cpp" />
```

And to `ClInclude` (optional, IDE/IntelliSense only):

```xml
<ClInclude Include="..\overlay\overlay_api.h" />
```

No other project changes are needed. Requirements already satisfied by the plugin vcxproj:
`DynamicLibrary`, `PlatformToolset v143`, Win32/x86, `/MT` (MultiThreaded), **`/EHa` (ExceptionHandling
Async — required for the `__try/__except` guards)**, `/W4` (the module and all five ImGui TUs compiled
with zero warnings at `/W4`), `/Brepro`. Leave `OVERLAY_API` undefined in the plugin build: the API
functions are linked directly into `AC4LivingCaribbean.asi`; nothing is exported. (The verification DLL
defines `OVERLAY_API=__declspec(dllexport)` only in `work\phase2\overlay\build.cmd` for `dumpbin`.)

Do **not** add a `DllMain` from `work\phase2\overlay\overlay_test_dll.cpp` — that file is test-harness
only.

---

## 2. Calling the module from the plugin core

Include the header from `common.h` or `probe.cpp`:

```cpp
#include "..\overlay\overlay_api.h"
```

### 2.1 `Overlay_Init` — worker thread, after exe gate MATCH, as early as possible

Call once from `ProbeThreadEntry` (`src\AC4LivingCaribbean\probe.cpp`), after the exe basename check,
config load, gate decision and the existing gate/AllFeatureSubsystems refusal paths, i.e. after
`EmitBuildAndGateLines(...)` / `EmitConfigLine(...)` and **before** entering the probe loop (around the
`InterlockedExchange(&g_gateMatched, 1);` in the task-time snapshot of `probe.cpp`; line numbers may have
shifted because the core is being edited concurrently). The worker thread already returns
early for every process that is not `AC4BFSP.exe`, so the IAT slot is only ever touched inside the game
process. `Overlay_Init` makes **no engine calls** — only `GetModuleHandleA("dxgi.dll")`,
`GetProcAddress`, one SEH-guarded read of IAT slot `0x01E3A618`, `VirtualProtect` and the pointer check.

```cpp
// P5 Adapter A: own Dear ImGui notice layer on the proven DXGI Present capture path.
OverlayConfig ocfg;
Overlay_DefaultConfig(&ocfg);            // enabled=1, x=0.02, y=0.10, font_scale=1.5, max=8,
                                         // default_seconds=4.0, fade_seconds=0.5, vk=VK_F10, debug_log=0
ocfg.notice_x_pct = 0.02f;               // top-left; use 0.98f for top-right
ocfg.notice_y_pct = 0.10f;
ocfg.font_scale   = 1.5f;
ocfg.max_notices  = 8;
ocfg.default_seconds = (float)P5_NoticeDurationMs / 1000.0f;  // or 4.0f default
ocfg.fade_seconds    = (float)P5_NoticeFadeMs / 1000.0f;      // per run: P5-1 500 ms, P5-2 300 ms
ocfg.panel_toggle_vk = 0;                // P5 is notice-only: disable even the GetAsyncKeyState poll
                                         // (or VK_F10 / another VK if the panel hotkey is wanted)
ocfg.debug_log = 0;                      // 1 = OutputDebugStringA("[aclc-overlay] ...")
const bool overlayOk = Overlay_Init(self /* HMODULE from DllMain */, &ocfg);
```

Then journal the capture result (card evidence: `overlay_capture` with `iat_slot`, `patched`,
`real_ptr`; `overlay_init` is our suggested name for the overall init result):

```cpp
char of[320];
if (overlayOk) {
    // real ptr for evidence: same query the module verifies against
    HMODULE dx = GetModuleHandleA("dxgi.dll");
    void* real = dx ? (void*)GetProcAddress(dx, "CreateDXGIFactory1") : nullptr;
    _snprintf_s(of, sizeof(of), _TRUNCATE,
                "\"iat_slot\":\"0x01E3A618\",\"patched\":1,\"real_ptr\":\"0x%08X\",\"adapter\":\"imgui_present\"",
                (unsigned)(uintptr_t)real);
    Journal_Emit("P5", "overlay_capture", "info", of, nullptr);
    Journal_Emit("P5", "overlay_init", "pass", "\"ok\":1", nullptr);
    Log_Plain("[Overlay] capture patched iat=0x01E3A618 adapter=imgui_present");
} else {
    char esc[256];
    JsonEscape(Overlay_GetLastError(), esc, sizeof(esc));
    _snprintf_s(of, sizeof(of), _TRUNCATE,
                "\"iat_slot\":\"0x01E3A618\",\"patched\":0,\"real_ptr\":\"0x00000000\",\"detail\":\"%s\"", esc);
    Journal_Emit("P5", "overlay_capture", "fail", of, nullptr);
    Journal_Emit("P5", "overlay_init", "fail", "\"ok\":0", nullptr);
    Log_Plain("[Overlay] init failed: %s", Overlay_GetLastError());
}
```

Notes:
- **Call it early.** The IAT hook only captures factories created after the patch; if the game had already
  created its DXGI factory/swap chain before `Overlay_Init`, `Overlay_Init` still returns true (slot
  patched) but `factory_hooked` / `present_seen` stay 0 and nothing is drawn. In practice the worker runs
  at process attach (`DllMain` → `_beginthreadex`) while the game is still loading, so calling right after
  the gate decision is well before D3D device creation.
- `Overlay_Init` is idempotent (second call returns true without re-patching). It returns `false` and
  stays inert on: `cfg.enabled == 0`, `dxgi.dll` not loaded, IAT slot unreadable (SEH), IAT value !=
  `dxgi!CreateDXGIFactory1`, or `VirtualProtect` failure. `Overlay_GetLastError()` gives the reason.
- If `overlayOk == false`: P5 FAIL (stays inert; no crash). Keep the rest of the probe running as the core
  sees fit; the card says Adapter A init failure = FAIL for P5.

### 2.2 Worker-loop status polling (journal `imgui_ready`, `overlay_exception`, resize log)

`imgui_ready` and "first present seen" happen on the game thread inside Present, so poll the lock-free
status snapshot from the worker loop (e.g. inside the 50 ms tick, cheap):

```cpp
OverlayStatus ost;
if (overlayOk && Overlay_GetStatus(&ost)) {
    static int wasImGuiReady = 0, wasPresent = 0, wasDisabled = 0;
    static unsigned wasResize = 0;
    if (ost.self_disabled && !wasDisabled) {
        wasDisabled = 1;
        char f[384];
        _snprintf_s(f, sizeof(f), _TRUNCATE,
                    "\"seh_code\":\"0x%08X\",\"detail\":\"overlay self-disabled\"", ost.seh_exception_code);
        Journal_Emit("P5", "overlay_exception", "fail", f, nullptr);
        Log_Plain("[Overlay] exception 0x%08X: %s", ost.seh_exception_code, ost.last_error);
    }
    if (ost.imgui_ready && !wasImGuiReady) {
        wasImGuiReady = 1;
        Journal_Emit("P5", "imgui_ready", "info", "\"adapter\":\"imgui_present\",\"imgui_version\":\"1.92.6\"", nullptr);
        Log_Plain("[Overlay] imgui_ready im=1.92.6");
    }
    if (ost.present_seen && !wasPresent) {
        wasPresent = 1;
        // Optional (not in the frozen P5 evidence list): first Present reached our hook.
        Journal_Emit("P5", "overlay_present_first_seen", "info", "\"present_seen\":1", nullptr);
        Log_Plain("[Overlay] present_first_seen");
    }
    if (ost.resize_buffers_count != wasResize) {
        wasResize = ost.resize_buffers_count;
        Log_Plain("[Overlay] ResizeBuffers count=%u (RTV released, recreated next Present)", wasResize);
    }
}
```

If neither `imgui_ready` nor `present_seen` shows up within a few seconds after the first in-world entry
and a notice push, the capture path did not engage (e.g. init ran too late, or the exe build differs from
the IAT assumption) — journal `overlay_init fail` / diagnosis and treat P5 as FAIL per card, do not
silently pass.

### 2.3 `Overlay_Shutdown` — graceful stop path only

In `ProbeThreadEntry` after the loop exits, before `Log_Close()` (near `probe.cpp:608-631`), call
`Overlay_Shutdown();`. It restores the IAT slot, factory and swap-chain vtable entries **only if they
still hold our pointers**, then tears down the RTV/ImGui state if no Present is in flight, and is a
harmless no-op if never initialised. Do **not** call `Overlay_Shutdown`/`Overlay_Init` from `DllMain`
(loader lock). Leaving hooks installed on an abrupt `ExitProcess` is fine — the process is going away.
After `Overlay_Shutdown`, `Overlay_Init` may be called again.

---

## 3. Probe-side usage for P5 (core-owned trigger + journaling; module only draws)

The module is the **notification adapter** only. The card's trigger, timers, input probe and journal
events stay in the plugin core. Suggested mapping of the frozen P5 card keys:

| Card ini key (`[Probe]`) | Core behaviour | Module call |
|---|---|---|
| `P5_Adapter=imgui_present` | select Adapter A; anything else → fail config | `Overlay_Init` |
| `P5_NoticeDurationMs` | P5-1 full-opacity duration | push `seconds = ms/1000.0f`; `ocfg.default_seconds` |
| `P5_NoticeFadeMs` | P5-1 fade time | `ocfg.fade_seconds = ms/1000.0f` at Init (module-level, set per run) |
| `P5_NoticeText` | text shown (unique per run/cycle) | `Overlay_PushNotice(text, duration_s, 0x66FF66u)` |
| `P5_TriggerKey=0x4E` | Ctrl+Alt+N edge in worker via `GetAsyncKeyState` | — |
| `P5_1_AutoTriggerAtInWorldMs` | 0 = hotkey; >0 = auto push that many ms after `in_world_enter` | push notice |
| `P5_2_Cycles` | 0 = P5-1 single notice; 20 = P5-2 loop | 20 pushes, text `LC-P5-NOTICE-01`…`-20` |
| `P5_2_NoticeDurationMs` / `P5_2_NoticeFadeMs` | P5-2 durations | `seconds = ms/1000.0f`; `ocfg.fade_seconds = ms/1000.0f` |

Per-push sequence in the worker (P5-1 single, P5-2 loops cycles 1..20):

1. Compute `duration_s`, `fade_s` for the run; ensure `ocfg.fade_seconds == fade_s` was used at
   `Overlay_Init` (fade is a module-level config value; P5-1 = 500 ms, P5-2 = 300 ms are separate runs).
2. Record `pushMs = GetTickCount64()`, `notice_id = cycle` (1 for P5-1), call
   `Overlay_PushNotice(text, duration_s, 0x66FF66u)` (thread-safe; copies text). Journal
   `notice_show` with `notice_id`, `text`, `duration_ms`, `fade_ms`, `adapter:"imgui_present"` and plain
   log line. The module timestamps the notice on its **first Present frame after the push** (so visible
   time is `duration + fade` from that frame, fresh every cycle).
3. When `GetTickCount64() - pushMs >= duration_ms`, journal `notice_fade_start` once (the module starts
   fading at `seconds` after its start frame; host timing is within one frame).
4. Hidden = module removed it at `duration + fade`. Detect via `Overlay_GetStatus`:
   `ost.notices_hidden` incrementing (and elapsed ≥ duration+fade); then journal `notice_hide
   notice_id=<id> elapsed_ms=<now - pushMs>`. Expected value ≈ `duration_ms + fade_ms` + ≤ 2 frames, which
   is inside the card windows `[3000, 3750] ms` (P5-1) and `[1500, 2050] ms` (P5-2). Fallback if status
   polling is awkward: wait until `elapsed >= duration+fade` plus one worker tick. (Timeouts: if
   `notices_hidden` does not advance within duration+fade+1000 ms → log `overlay_exception`-style
   diagnostic; treat as FAIL, do not fake `notice_hide`.)
5. P5-1 screenshots at ≈1.0 s after `notice_show` (`screenshots\P5-1-show.png` — the notice is fully
   opaque for the whole `duration_ms`, so 1.0 s is well inside) and at hide+1 s (`P5-1-after.png`).
   P5-2 screenshots at cycles 1, 10, 20 and after final hide. The core's movement probe (`W` hold) is
   unaffected: the module installs no WndProc subclass, no DirectInput hook, feeds ImGui no input events,
   and consumes no input — `panel_toggle_vk = 0` removes even the optional key poll during P5 runs.
6. `leak_check` before/after (card): `imgui_context_count` can be reported as `Overlay_IsImGuiReady()`
   (0 or 1; the module creates exactly one ImGui context, never per-notice). Notices allocate nothing per
   push beyond fixed static buffers; the pending ring and active array are fixed-size statics (no heap
   growth per cycle). First notice creates the ImGui context/backend/font atlas once; after the first
   cycle no further ImGui context/RTV is created.
7. Panel APIs (`Overlay_PanelSetTitle/AddLine/SetLines/Clear`, `Overlay_TogglePanel`,
   `Overlay_SetPanelVisible`) are available for later phases (board/config panel) but are **not** used by
   P5; with `panel_toggle_vk = 0` and no `SetPanelVisible(1)` the panel is never drawn.

### Suggested P5 probe config keys for the core (new fields in `Config` / `Config_Load`, core-owned)

```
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

(Exactly the frozen card's contract in `oracles\P5-ui-notifications.md`; the core must implement/enable
its config parsing for these keys. This task did not modify `src\AC4LivingCaribbean\*`.)

### Expected journal evidence (for executor / results writer)

- `overlay_capture{iat_slot:"0x01E3A618", patched:1, real_ptr:"0x..."}` and `overlay_init{ok:1}` right
  after gate MATCH (before `in_world_enter`).
- `imgui_ready` on first Present with something visible (first notice push / panel visible).
- `notice_show{notice_id,text,duration_ms,fade_ms,adapter:"imgui_present"}`,
  `notice_fade_start`, `notice_hide{notice_id,elapsed_ms}` within card windows.
- No `overlay_exception` event; optional plain log lines `[Overlay] ResizeBuffers ...` if alt-tab/resize
  happens.
- Screenshots per card; see `oracles\P5-ui-notifications.md` for the full PASS criteria (not modified).

---

## 4. Integration checklist (ordered)

1. Edit `src\AC4LivingCaribbean\AC4LivingCaribbean.vcxproj`: include dir `..\overlay\imgui` (Debug +
   Release), libs `d3d11.lib;dxgi.lib;d3dcompiler.lib` added to existing `bcrypt.lib;user32.lib`, six
   `ClCompile` entries (`..\overlay\overlay.cpp` + 5 imgui TUs), optional `overlay_api.h` include entry.
   Keep `/EHa`, `/MT`, Win32, v143. Do not define `OVERLAY_API`.
2. Add `#include "..\overlay\overlay_api.h"` to the core (e.g. `common.h`) and `OverlayConfig` fields /
   `P5_*` ini parsing to `Config`/`Config_Load`.
3. In `ProbeThreadEntry` after gate MATCH (+ `EmitBuildAndGateLines`, `AllFeatureSubsystems` check),
   before the probe loop: `Overlay_Init(self, &ocfg)` with init options from the run config
   (`default_seconds`/`fade_seconds` from `P5_*` ms values; `panel_toggle_vk = 0`); journal
   `overlay_capture` + `overlay_init`.
4. In the worker tick: poll `Overlay_GetStatus` for `imgui_ready` / `self_disabled` / `present_seen` /
   `resize_buffers_count` transitions and journal them; implement the P5 trigger/notice timers calling
   `Overlay_PushNotice` and journaling `notice_show`/`notice_fade_start`/`notice_hide`.
5. In the graceful stop path before `Log_Close()`: `Overlay_Shutdown()`.
6. Rebuild `AC4LivingCaribbean.asi` with `src\AC4LivingCaribbean\build.cmd Release`; confirm zero new
   warnings; then follow the frozen P5 card for live install/run (separate user OK; not part of this
   task).

## 5. Common pitfalls

- **Calling `Overlay_Init` late** (e.g. on `in_world_enter`): the game has already created its DXGI
  factory/swap chain → IAT patch lands too late, `present_seen` stays 0. Call it right after gate MATCH.
  If a later retry is wanted, the module allows `Overlay_Init` again (it does not stick a failure), but
  the swap chain would already exist — only fix is calling early.
- **Calling from `DllMain` or the game thread**: don't; worker thread only (as above). Present callback
  does the rest.
- **Expecting per-notice fade**: `fade_seconds` is module config (set at `Overlay_Init`); `PushNotice`'s
  `seconds` is only the full-opacity time. Set `fade_seconds` per run from `P5_NoticeFadeMs` /
  `P5_2_NoticeFadeMs`.
- **Not journaling `imgui_ready`**: it only appears after the first Present that has work; push the
  notice then poll status. Journaling it immediately after `Overlay_Init` would be wrong.
- **Panel key conflicts**: default `panel_toggle_vk = VK_F10`; for P5 set `0` (notice-only). The card's
  hotkey `Ctrl+Alt+N` is the core's trigger key, not the overlay panel key.
- **Do not add WndProc/DirectInput code** around this module for P5; the module deliberately has none.
- **Do not include `imgui_impl_win32.*`** or any ImGui examples/demo; only the six TUs above.
- **Single `Overlay_Init` per run**: second calls are no-ops returning true; changing config requires
  Shutdown then Init (not needed for P5).
