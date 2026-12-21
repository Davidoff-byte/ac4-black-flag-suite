# OVERLAY-P5 — implementation notes, provenance, build evidence, limitations

**Scope:** COMPILE-ONLY. Built a self-contained in-ASI notice + panel overlay module under `src\overlay\`
(Dear ImGui 1.92.6 + DXGI Present capture, source-pattern ported from the live-proven prior art
`D:\Work\gh\ac4-black-flag-suite\graphics\src\overlay.cpp`) and verified it by compiling/linking under
`work\phase2\overlay\build\`. **Not installed into the game dir, the game was not launched, and no files
outside `src\overlay\` and `work\phase2\overlay\` were modified** (read-only: `oracles\P5-ui-notifications.md`,
`PLAN.md`, `work\phase1\reads-summary.md`, `src\AC4LivingCaribbean\*`, prior-art source). The plugin build `build\AC4LivingCaribbean.asi` was
untouched by this task (`21b9eca9…54180` at the time of this task's check; note another session editing
the core rebuilt it concurrently at 18:46:26 — see `TASK-REPORT.md`). This task's `build.cmd`/`verify.cmd`
only write under `work\phase2\overlay\build\`.

---

## 1. What was copied from where (Dear ImGui provenance)

Copied verbatim (byte-identical, verified by SHA-256) from the prior-art graphics project's vendored
Dear ImGui tree into `src\overlay\imgui\`:

- Source tree: `D:\Work\gh\ac4-black-flag-suite\graphics\third_party\imgui\`
- Version: **Dear ImGui 1.92.6** — `imgui.h`: `#define IMGUI_VERSION "1.92.6"`,
  `#define IMGUI_VERSION_NUM 19261`; `VERSION.txt` (176 B) reads:
  `1.92.6 - copied from Kamzik123/AC4BFCommunityPatches external/imgui (083a777) on 2026-12-14 so our panels can draw in its ImGui context (same version and layout). Was 1.91.5.`
- License: **MIT** (`LICENSE.txt`: `The MIT License (MIT) / Copyright (c) 2014-2026 Omar Cornut`), copied as
  `src\overlay\imgui\LICENSE.txt`.
- Nothing was downloaded. The module does not link, load or copy any prior-art binary or prior-art
  `overlay.cpp`/`AC4Gfx.asi` code; only the capture *technique* was re-implemented (as frozen in the P5
  card, Adapter A).

Also checked (read-only) for a matching tree: `D:\AC4-RE\refs\AC4BFCommunityPatches\external\imgui\imgui.h`
is also 1.92.6; its `imgui.h`, `imgui.cpp`, `imgui_draw.cpp`, `imgui_tables.cpp`, `imgui_widgets.cpp`,
`imgui_internal.h`, `imconfig.h`, `imstb_textedit.h`, `imstb_truetype.h`, `backends\imgui_impl_dx11.{cpp,h}`
and `LICENSE.txt` are byte-identical to the graphics copy (the CP copy has no `VERSION.txt`, and its
`imstb_rectpack.h` is 20,971 B vs 20,344 B in the graphics copy). The graphics copy was used because the
prior-art `AC4Gfx.asi` overlay was compiled against it (`graphics\build.bat`: `imgui.cpp imgui_draw.cpp
imgui_tables.cpp imgui_widgets.cpp backends\imgui_impl_dx11.cpp`, `/O2 /MT /EHa /W3 /LD`, `d3dcompiler.lib
dxguid.lib`). Other trees on disk (coop, map-studio, ac4-suite-export) are 1.91.5 — not used.

### Copied files (`src\overlay\imgui\`)

| File | Bytes | SHA-256 |
|---|---:|---|
| `LICENSE.txt` | 1,104 | `f20418b409e53c8c9f4e90917ff395554a60320d4dfbf833da89b339cad8628a` |
| `VERSION.txt` | 176 | `e2b96e5c55c83894bfa36b8383434d37e7d4d75276de637035577a018bc187ec` |
| `imgui.h` | 424,406 | `6396772b479bc43b3645c23f1aa2221e3b9b348858dec52348cc8e32fe27e288` |
| `imgui.cpp` | 968,746 | `31147c3abd02d318b97acf894226bf16814fb647626cd2175d1cded97125b07f` |
| `imgui_internal.h` | 304,934 | `b2060958168b57220bfd71f378db21a2808dd2c257f821daaa4027c4886640cb` |
| `imgui_draw.cpp` | 383,908 | `7a487ea565d39680351c8ee3ca21bac9ddc73b7b7280551755fe7c309c57d460` |
| `imgui_tables.cpp` | 255,907 | `395c54507cc0fc50a8d4ee2069579f1cb588238b7a6a282054a17d83de5820e7` |
| `imgui_widgets.cpp` | 550,196 | `5360ea34c9e192d4662032511b135b43a487e0914605a31d55966b11baa866f5` |
| `imconfig.h` | 12,320 | `6e46e4e949b57c82a581e88a5eaba2d70980039911af8322daa5cfe494e8d739` |
| `imstb_rectpack.h` | 20,344 | `2efa3d5f7d003c19743b15155dad9f46d9f9fc783a18893d703b431d3c990972` |
| `imstb_textedit.h` | 61,638 | `24a8db00354af8f4057417841635a1b6dfd8986f1608336fe6f10d6fd9769aaa` |
| `imstb_truetype.h` | 204,588 | `37aa1d602706262bf94da2f83efaa8175ebc2202ede13da96b692fbcf8b4427b` |
| `backends\imgui_impl_dx11.cpp` | 35,879 | `67c62f84fe424d4a5310a2485b75c14c7ca2a5712951d8e04e97006c9353041a` |
| `backends\imgui_impl_dx11.h` | 2,813 | `b7845492e21a06feb3af94d1e9d5b68065d37e54000337fbce97721ec583479b` |

All 14 files are unmodified copies. `imgui_impl_win32.*` is intentionally **not** copied or compiled
(no platform backend; no input capture).

### Module files created

| File | Bytes | SHA-256 |
|---|---:|---|
| `src\overlay\overlay_api.h` | 9,095 | `9dc6fea6445b8587d8b9e591f2509c515d6a8c2d4042fb8a9934ea309086a7db` |
| `src\overlay\overlay.cpp` | 46,579 | `c3a42b57c5ddfe1dfba7479071492765e4cd56418a221ea266a0ef9f76d4b407` |

(Hashes are of the final files as built; see `TASK-REPORT.md` for the full deliverable list and the
build/test harness files under `work\phase2\overlay\`.)

---

## 2. Design

### 2.1 DXGI Present capture (prior-art parity + runtime verification)

Ported from `graphics\src\overlay.cpp` (`PatchSlot` 36-41, hooks 65-93, `Overlay_InstallEarly` 709-720,
`OnPresent` 517-610, `SafeOnPresent`/`h_Present`/`h_ResizeBuffers` 612-624):

1. **IAT slot**: `__imp_CreateDXGIFactory1` static VA `0x01E3A618` in `AC4BFSP.exe` (non-ASLR image base
   `0x400000`, same assumption as the card/prior art). `Overlay_Init` resolves
   `real = GetProcAddress(GetModuleHandleA("dxgi.dll"), "CreateDXGIFactory1")`; reads the slot inside an
   SEH-guarded read (`SafeReadPtr`); requires `cur == real`; only then `VirtualProtect`s and writes
   `&h_CreateDXGIFactory1`, and verifies the write landed. Mismatch/unreadable/VP failure → no patch,
   `Overlay_Init` returns `false`, reason in `Overlay_GetLastError()` (fail closed). No engine calls.
2. **Factory**: `h_CreateDXGIFactory1` calls the original, then wraps `vt[10] CreateSwapChain`
   (`h_CreateSwapChain`, saving `o_CreateSwapChain`). Index 10 confirmed from the SDK `dxgi.h`
   (`IDXGIFactoryVtbl`: EnumAdapters 7, MakeWindowAssociation 8, GetWindowAssociation 9, CreateSwapChain 10).
   Bonus, additive path: if the returned factory object `QueryInterface`s for `IDXGIFactory2`, also wraps
   `vt[15] CreateSwapChainForHwnd` (`h_CreateSwapChainForHwnd`; index 15 confirmed from `dxgi1_2.h`);
   this path is not in prior art and is logged if it ever fires (`CreateSwapChainForHwnd path succeeded`).
   If the game uses a different creation path, the existing `CreateSwapChain` path still only logs the
   `DebugLog` message; nothing crashes.
3. **Swap chain**: `h_CreateSwapChain` (and `h_CreateSwapChainForHwnd`) call the original, then
   `AttachSwapChainSafe` reads the swap-chain vtable (SEH-guarded), patches `vt[8] Present` →
   `h_Present` and `vt[13] ResizeBuffers` → `h_ResizeBuffers` (saving both originals), stores `g_sc`
   and `g_hwnd = d->OutputWindow`. Indices confirmed from SDK `dxgi.h` `IDXGISwapChainVtbl`:
   `GetDevice 7, Present 8, GetBuffer 9, SetFullscreenState 10, GetFullscreenState 11, GetDesc 12,
   ResizeBuffers 13`. If either patch fails, the module self-disables (fail closed; `h_Present` still
   chains to the saved original if it was installed).
4. **Present**: `h_Present` only enters our path when `sc == g_sc`, not self-disabled and not shut down;
   it guards re-entrancy with an interlocked in-present counter, runs `SafeOnPresent(sc)` (SEH), then
   always calls `o_Present(sc, sync, flags)`. Rendering happens into the back buffer before the original
   Present, exactly as prior art.
5. **SEH**: `SafeOnPresent` wraps `OnPresent` in `__try/__except`; `SehFilterResetState` records
   `seh_exception_code`, sets `self_disabled`, restores the thread's previous ImGui context, releases the
   per-frame AddRef'd device/context, drops the RTV pointer without touching it, and records
   `last_error = "overlay exception 0x%08lX in Present - overlay disabled"`. `GetDevice` /
   `GetImmediateContext` / RTV failures also self-disable. `AttachSwapChainSafe` and `PatchFactorySafe`
   are separately SEH-wrapped.
6. **ResizeBuffers**: `h_ResizeBuffers` releases `g_rtv` and nulls it before calling the original (only if
   our swap chain and not self-disabled), counts it, then the next Present re-creates the RTV from
   `GetBuffer(0)`. `DebugLog` logs the size (plain, only when `debug_log=1`).
7. **Shutdown**: restores IAT slot / factory vt[10] / factory2 vt[15] / swap-chain vt[8],vt[13] only if
   the slot still equals our hook pointer (`RestoreSlot`), so another mod's hook is never clobbered;
   tears down RTV + ImGui only when no Present is in flight and the module did not self-disable.

Vtable/IAT memory is patched with `VirtualProtect(PAGE_EXECUTE_READWRITE)` → write → restore old
protection, like prior art's `PatchSlot`.

### 2.2 Rendering (Dear ImGui 1.92.6, DX11 backend only, no platform backend)

- **Lazy init**: ImGui context + `ImGui_ImplDX11_Init(device, immediateContext)` are created on the first
  Present that has something to draw (pending/active notice or visible panel). Nothing is created before
  a `ID3D11Device` exists, and nothing happens while idle. Device via
  `sc->GetDevice(__uuidof(ID3D11Device), …)` + `dev->GetImmediateContext(&ctx)`; our own RTV from
  `sc->GetBuffer(0, __uuidof(ID3D11Texture2D), …)` + `dev->CreateRenderTargetView(bb, nullptr, &rtv)`
  (same as prior art). Per-frame device/context references are released at the end of every frame; the
  backend AddRefs the device/context itself in `ImGui_ImplDX11_Init`.
- **Idle fast path**: if pending notices == 0, active notices == 0 and panel hidden, `OnPresent` returns
  before any D3D/ImGui call (no `NewFrame`, no render, no RTV touch). Idle cost is one SRWLOCK read, a
  pointer compare and (only if `panel_toggle_vk != 0`) one `GetAsyncKeyState` call.
- **Owner-drawn notices**: drawn on `ImGui::GetForegroundDrawList()` (no ImGui window, no input):
  rounded dark box (alpha 190) + coloured border/accent bar + text in the configured RGB colour, sized
  from `ImGui::GetFontSize()` (so it scales with `font_scale` / resolution). Positioned by
  `notice_x_pct`/`notice_y_pct` as fractions of back buffer width/height; `x_pct <= 0.5` anchors the left
  edge, `x_pct > 0.5` anchors the right edge (top-right with e.g. `0.98`). Notices stack downward with
  `gap = 0.35 * fontSize`, up to `max_notices` active (oldest active evicted when full, newest kept).
- **Panel** (optional, off by default, not used by P5): borderless-interaction ImGui window with
  `ImGuiWindowFlags_NoInputs | NoMove | NoResize | NoCollapse | NoSavedSettings | AlwaysAutoResize |
  NoFocusOnAppearing | NoNav | NoBringToFrontOnFocus`; title from `Overlay_PanelSetTitle`, lines from
  `Overlay_PanelAddLine`/`Overlay_PanelSetLines`, fixed position `(0.03 W, 0.18 H)`, background alpha
  0.84. No input events are fed to ImGui (`io.MousePos` stays at its default `-FLT_MAX`, no key events),
  so even without `NoInputs` it could not consume game input; the module never installs a WndProc
  subclass or DirectInput hook.
- **Fonts**: default is the embedded scalable Dear ImGui font (`AddFontDefaultVector`, 13 px base), or
  `cfg.font_path` via `AddFontFromFileTTF(path, 14.0f)` when the file exists (with
  `ImFontFlags_NoLoadError`; falls back to default on failure). Scaling uses **`style.FontScaleMain`**
  (`cfg.font_scale`, default 1.5, ×1.25 when backbuffer height ≥ 1400); `io.FontGlobalScale` is obsolete
  in 1.92.6 and is not used. The default font is auto-added by ImGui only if none was added; we add it
  explicitly.
- **Frame timing**: `io.DeltaTime` from `QueryPerformanceCounter`, clamped 0.0001..0.25 s; notice
  fade/expiry uses absolute QPC timestamps per notice (`startQpc`), independent of frame rate.
- **Notice lifecycle**: `Overlay_PushNotice` copies text (control chars → space, max 191 bytes), clamps
  `seconds` (≤0 → `default_seconds`, 0.05..3600), colour `0xRRGGBB` (0 → white), pushes into a 32-entry
  ring. On the next Present with work, the ring is drained into the Present-thread active list with
  `startQpc = now` (so timing starts at the first visible frame). Alpha is 1.0 while `age <= seconds`,
  then linear `1 - (age-seconds)/fade`, removed at `age >= seconds + fade` (or `age >= seconds` when
  `fade == 0`). So total visible time = `seconds + fade`, matching the card windows (3000+500 → ~3500 ms;
  1500+300 → ~1800 ms; both inside the `[duration, duration+fade+250]` bounds, +≤1 frame).
  `notices_shown` increments on activation, `notices_hidden` on expiry/eviction.
- **State isolation**: our ImGui context is saved/restored around the frame: we switch the thread's
  current context to ours before ImGui calls and restore the previous context at the end (and in the SEH
  filter), so a second ImGui user on the game thread would not have its current context clobbered.
- **Render**: `ImGui_ImplDX11_NewFrame(); ImGui::NewFrame(); …draw…; ImGui::Render();` then save the
  current render targets (`OMGetRenderTargets(8, …)`), bind our RTV, `ImGui_ImplDX11_RenderDrawData(
  GetDrawData())`, rebind the saved RTs/DSV and release the references (same pattern as prior art;
  the DX11 backend additionally backups/restores viewports, scissor, shaders, blend/depth/rasterizer
  state, etc. itself).
- **Thread safety**: `SRWLOCK g_dataLock` guards the pending ring, panel snapshot and `last_error`
  (shared reads for snapshots, exclusive for pushes). All status counters are `LONG` +
  `Interlocked*` so `Overlay_GetStatus`/getters are lock-free for counters. Present-thread-only state
  (active notices, RTV, ImGui context, device, `g_sc`) is only touched from `OnPresent`/`Shutdown`.
- **No dependencies**: overlay.cpp includes only `overlay_api.h`, Windows/D3D11/DXGI headers, CRT
  headers and the vendored ImGui headers. It does not include anything from `src\AC4LivingCaribbean\`
  and logs only via `OutputDebugStringA` when `debug_log=1` (no host logger dependency).

### 2.3 API summary (`src\overlay\overlay_api.h`)

Required by the task card, plus small read-only helpers for host journaling (no callbacks, no host
logger):

- `void Overlay_DefaultConfig(OverlayConfig* cfg)`
- `bool Overlay_Init(HMODULE selfModule, const OverlayConfig* cfg)` — idempotent, fail-closed
- `void Overlay_Shutdown()`
- `void Overlay_PushNotice(const char* text, float seconds, unsigned int color_rgb)` — thread-safe
- `void Overlay_PanelClear(); void Overlay_PanelSetTitle(const char*); void Overlay_PanelAddLine(const
  char*); void Overlay_PanelSetLines(const char* const* lines, int count)`
- `void Overlay_TogglePanel(); void Overlay_SetPanelVisible(int); int Overlay_IsPanelVisible()`
- `bool Overlay_IsInitialized(); bool Overlay_IsPresentSeen(); int Overlay_PendingNoticeCount()`
- Extras (read-only status for journaling): `bool Overlay_IsImGuiReady(); int
  Overlay_GetPanelLineCount(); bool Overlay_GetStatus(OverlayStatus* out); const char*
  Overlay_GetLastError()`

`OverlayConfig` defaults (filled by `Overlay_DefaultConfig`, sanitised/clamped by `Overlay_Init`):
`enabled=1`, `notice_x_pct=0.02`, `notice_y_pct=0.10`, `font_scale=1.5`, `max_notices=8`,
`default_seconds=4.0`, `fade_seconds=0.5`, `panel_toggle_vk=VK_F10 (0x79)`, `font_path=NULL`,
`debug_log=0`. `OverlayStatus` exposes `initialized, capture_patched, factory_hooked,
swapchain_hooked, imgui_ready, present_seen, self_disabled, present_count, notices_shown,
notices_hidden, notices_dropped, swapchain_create_count, resize_buffers_count, seh_exception_code,
last_error[160]`.

Panel hotkey is an edge-triggered `GetAsyncKeyState(panel_toggle_vk)` poll inside Present (only counted
when the game window is foreground when `g_hwnd` is known); `panel_toggle_vk=0` disables even the poll.
No WndProc subclass, no DirectInput hooking, no input capture in notice or panel mode.

---

## 3. Build verification (project-local only)

Toolchain: MSVC 19.44.35229 for x86 (toolset 14.44.35207, VS 2022 BuildTools, Windows SDK
[private address]). Flags match the plugin Release vcxproj: `/O2 /MT /EHa /W4 /DNDEBUG /DWIN32 /D_WINDOWS
/D_USRDLL`, plus `/I"src\overlay\imgui"`. **Zero compiler warnings** for `overlay.cpp` and all five
unmodified ImGui 1.92.6 TUs at `/W4`. Links with `d3d11.lib dxgi.lib d3dcompiler.lib user32.lib`
(`/Brepro`).

Commands (both under `work\phase2\overlay\`; outputs only in `work\phase2\overlay\build\`):

```
cmd /c work\phase2\overlay\build.cmd      # builds overlay_test.dll + overlay_selftest.exe
work\phase2\overlay\build\overlay_selftest.exe
cmd /c work\phase2\overlay\verify.cmd      # dumpbin headers/exports/imports + sizes + sha256
```

Build log: `work\phase2\overlay\build\build-log.txt`. Verification output:
`work\phase2\overlay\build\verify-output.txt`. Self-test output:
`work\phase2\overlay\build\selftest-output.txt`.

### Outputs

| Output | Bytes | SHA-256 | PE |
|---|---:|---|---|
| `build\overlay_test.dll` | 519,680 | `090039ef8552bd162f7785888810e6ac052b30db38e2f7036c30b0a241b070ab` | PE32 DLL, machine **`0x14C` (x86)**, `32 bit word machine`, DLL |
| `build\overlay_selftest.exe` | 529,408 | `22e64d232e9c0baa264833cbed2aa76402a72443abaab543710fe1400a038461` | PE32 console exe, machine **`0x14C` (x86)** |

(DLL includes the dummy `DllMain` from `work\phase2\overlay\overlay_test_dll.cpp` and exports the API
via `-DOVERLAY_API=__declspec(dllexport)`, test-only; it is not the plugin build and is not installed.)

`overlay_test.dll` exports — **18/18** API functions present (`dumpbin /exports`):

`Overlay_DefaultConfig, Overlay_GetLastError, Overlay_GetPanelLineCount, Overlay_GetStatus,
Overlay_Init, Overlay_IsImGuiReady, Overlay_IsInitialized, Overlay_IsPanelVisible, Overlay_IsPresentSeen,
Overlay_PanelAddLine, Overlay_PanelClear, Overlay_PanelSetLines, Overlay_PanelSetTitle,
Overlay_PendingNoticeCount, Overlay_PushNotice, Overlay_SetPanelVisible, Overlay_Shutdown,
Overlay_TogglePanel`.

Imports (`dumpbin /imports`): `D3DCOMPILER_47.dll`, `USER32.dll`, `KERNEL32.dll`, `SHELL32.dll`,
`IMM32.dll`. (`d3d11.dll`/`dxgi.dll` are not static imports: all D3D11/DXGI use goes through COM
interface calls and `GetModuleHandleA`/`GetProcAddress`; `D3DCOMPILER_47.dll` comes from
`imgui_impl_dx11.cpp`'s `D3DCompile`, exactly like the prior-art build.)

### Console self-test (`overlay_selftest.exe`, exit code 0, 39/39 PASS)

No D3D11/DXGI present is exercised; this covers the public API without a swap chain:

- Defaults + pre-init state (`Overlay_DefaultConfig`, `IsInitialized/IsPresentSeen/IsImGuiReady`,
  `PendingNoticeCount`, `GetPanelLineCount`, `IsPanelVisible`, `GetStatus`).
- Bounded queue: `PushNotice(NULL/"")` dropped; 3 valid notices queued; 4 worker threads × 500 pushes →
  pending exactly 32, `notices_dropped` exact (`2 + 2000 + 2`) with no lost/overflowed count; pushes when
  full dropped and counted; pending stays bounded after failed inits.
- Panel snapshots: `SetLines` stores 3 lines with NULL entry, `AddLine` appends, clamps at 64,
  `SetLines(NULL)`/negative clears, `PanelClear` clears, `SetTitle(NULL)` safe, `TogglePanel` /
  `SetPanelVisible` round-trip; 4 threads × 200 `AddLine` caps at 64 lines.
- Fail-closed init without a game: `enabled=0` → false/inert; default config in the console process →
  `Init(console, no dxgi) -> 0 last_error='dxgi.dll not loaded or dxgi!CreateDXGIFactory1 not found'`;
  after `LoadLibraryA("dxgi.dll")` → `Init(...) -> 0 last_error='IAT slot 0x01E3A618 unreadable in this
  process'` (exercises the SEH-guarded slot read: access violation caught, no crash); `Shutdown` no-op
  when never initialised; status after failures (`capture_patched=0`, `present_seen=0`,
  `self_disabled=0`).

---

## 4. What is verified vs NOT verified

**Verified here (offline, compile/run on this machine):**
- Dear ImGui 1.92.6 sources compile cleanly (x86 MSVC v143, `/O2 /MT /EHa /W4`, zero warnings) and link
  with `overlay.cpp` using `d3d11.lib dxgi.lib d3dcompiler.lib user32.lib`.
- `overlay.cpp` compiles/links; `overlay_test.dll` is x86 (`0x14C`) with all 18 `Overlay_*` exports;
  sizes/sha256 recorded above.
- Self-test: defaults, bounded thread-safe notice queue, panel snapshot API, fail-closed `Overlay_Init`
  including SEH-guarded IAT slot read, no-op `Shutdown`.
- Source reads: IAT slot/pattern, vtable indices (SDK headers), prior-art build flags, ImGui 1.92.6
  API details (`style.FontScaleMain`, `AddFontDefaultVector`, `ImGui_ImplDX11_*`, `GetForegroundDrawList`).

**NOT verified here (must be proven live under the frozen P5 card with separate user OK):**
- The DXGI Present capture path and ImGui rendering **in the real game**: IAT slot `0x01E3A618`
  runtime equality on the installed `AC4BFSP.exe` at the moment `Overlay_Init` runs, factory/swap-chain
  vtable patches, first-Present `GetDevice`, RTV creation, ImGui font upload via `D3DCompile`
  (`D3DCOMPILER_47.dll`), actual on-screen notice pixels/fade timing, `ResizeBuffers`/alt-tab, no crash,
  no input loss, no leak over 20 cycles.
- `Overlay_Init` timing vs the game creating its DXGI factory/swap chain (the integration recommends
  calling it right after the exe gate MATCH in the worker thread, which starts at process attach).
- Interaction with the installed prior art (`dinput8.dll`, `AC4Coop.asi` v2, `coop_ui\`): none of it is
  touched by this module; only the overlay's own IAT/vtable slots are written.

No game launch, no install into the game directory, no edit to `src\AC4LivingCaribbean\*`, `oracles\*`,
`work\phase1\*` or docs was performed by this task.

---

## 5. Limitations and risks

1. **D3D11/DXGI `CreateSwapChain` path only** (parity with prior art, plus the additive
   `IDXGIFactory2::CreateSwapChainForHwnd` wrap when the factory supports it). Direct3D 9/12, Vulkan or
   `CreateSwapChainForComposition`/`CreateSwapChainForCoreWindow` creation paths are not hooked: nothing is
   drawn, no crash (the IAT hook still forwards). If the game uses a different creation path, the first
   log line shows only the factory patch; `present_seen` stays 0.
2. **IAT VA `0x01E3A618` is a static assumption** for this `AC4BFSP.exe` (non-ASLR base `0x400000`),
   identical to the frozen card and prior art. Runtime-checked: the slot must equal
   `dxgi!CreateDXGIFactory1` or nothing is patched (`Overlay_Init` returns false). The slot read itself is
   SEH-guarded, so a different exe layout fails closed rather than crashing. It does not verify the exe
   sha256 (the plugin core's gate does that before calling `Overlay_Init`).
3. **Init timing**: if the game created its DXGI factory/swap chain before `Overlay_Init` patches the
   IAT, the capture never engages (`Overlay_Init` still returns true because the slot was patched;
   `factory_hooked`/`present_seen` stay 0). Call it early from the worker. A late retry cannot help once
   the swap chain exists.
4. **`D3DCOMPILER_47.dll` import**: `imgui_impl_dx11.cpp` calls `D3DCompile` at first frame
   (`CreateDeviceObjects`), so the module statically imports `D3DCOMPILER_47.dll` (present in System32
   on Windows 10/11). The prior-art `AC4Gfx.asi` was built the same way and is live-proven on this exe;
   not separately verified here. Shaders are compiled once, on the first visible frame.
5. **Live-unverified rendering details**: owner-drawn foreground-list notices (box + accent + AddText),
   vector default font (`AddFontDefaultVector`) and `style.FontScaleMain` look/size at 1080p/1440p, and
   the sRGB/format behaviour of the RTV created with `nullptr` desc (same as prior art) are compile-only
   here. If the first live run shows nothing, first check `Overlay_GetStatus` (`present_seen`,
   `imgui_ready`, `self_disabled`, `seh_exception_code`, `last_error`) — those distinguish "hook not
   reached" from "exception in Present".
6. **Single tracked swap chain**: `g_sc` is the most recently created swap chain from the hooked path;
   only one vtable pair is remembered for restore (`g_scVt`). Multiple swap chains on different vtables
   would leave extra patched vtables unrestored at shutdown (hooks still chain safely; `h_Present` only
   draws for `g_sc`). Not expected for this game (prior art tracks one `g_sc`).
7. **Fade is module-level config**, not per notice: `Overlay_PushNotice` carries full-opacity `seconds`
   only; `fade_seconds` comes from `OverlayConfig` at `Overlay_Init`. The core must set `fade_seconds` per
   run from the card's `P5_NoticeFadeMs` / `P5_2_NoticeFadeMs` (500 ms for P5-1, 300 ms for P5-2).
8. **Fixed-size storage**: pending queue 32 notices × 191 chars; active notices 32; panel 64 lines × 159
   chars, title 95 chars; text is truncated/control chars replaced with spaces. No dynamic allocation per
   notice/panel update (only ImGui's own first-init/context allocations).
9. **No input capture by design**: the panel is display-only (no scrolling/clicking). `panel_toggle_vk`
   polling uses `GetAsyncKeyState` (does not consume the key; the game still sees it). Default `VK_F10`
   (prior-art key); set 0 to disable. No WndProc subclass, no DirectInput.
10. **Shutdown caveats**: restoration is best-effort (only if the slot still holds our pointer); if
    `Overlay_Shutdown` runs while Present is in flight, D3D/ImGui teardown is skipped; after a runtime
    self-disable the module deliberately leaks its RTV/ImGui objects instead of touching possibly
    mid-frame state. Calling `Overlay_Shutdown` from `DllMain` is not supported (worker stop path only).
11. **Debug configuration**: only Release-equivalent flags (`/O2 /MT /EHa /NDEBUG /W4`) were compiled.
    The Debug plugin config (`/MTd`, `_DEBUG`, asserts enabled in ImGui) should compile (same sources)
    but was not built/tested; ImGui asserts are active there.
12. **Context isolation is defensive, not live-tested with a second ImGui user**: the module saves and
    restores the thread's current ImGui context around its frame. No other installed prior art uses ImGui
    in-process (AC4Gfx/CP/ZZ_AC4Mods are not installed; AC4Coop v2 uses RmlUi), so no conflict is
    expected.
13. **`Overlay_Init` ignores a second config while active** (idempotent true); changing config requires
    `Overlay_Shutdown` then `Overlay_Init` (not needed for P5). `Overlay_Init` failures do not stick: a
    later call retries.

---

## 6. Integration checklist (summary — full version in `OVERLAY-INTEGRATION.md`)

1. `AC4LivingCaribbean.vcxproj`: add include dir `..\overlay\imgui` (Debug+Release); add
   `d3d11.lib;dxgi.lib;d3dcompiler.lib` to AdditionalDependencies (keep `bcrypt.lib;user32.lib`); add
   `ClCompile` entries `..\overlay\overlay.cpp`, `..\overlay\imgui\imgui.cpp`,
   `imgui_draw.cpp`, `imgui_tables.cpp`, `imgui_widgets.cpp`, `..\overlay\imgui\backends\imgui_impl_dx11.cpp`;
   no `imgui_impl_win32`, no `OVERLAY_API` define, keep `/EHa` `/MT` Win32 v143.
2. Core: include `overlay_api.h`; call `Overlay_Init(self, &ocfg)` from `ProbeThreadEntry` right after
   gate MATCH / config checks and **before** the probe loop (early, before the game creates its swap
   chain); `ocfg.fade_seconds`/`default_seconds` from the run's P5 ms keys; `panel_toggle_vk = 0` for
   notice-only P5; journal `overlay_capture{iat_slot,patched,real_ptr}` + `overlay_init{ok}`.
3. Worker tick: poll `Overlay_GetStatus` for `imgui_ready` (journal `imgui_ready`), `self_disabled`
   (journal `overlay_exception` → FAIL), optional `present_seen`, `resize_buffers_count` (plain log).
4. Trigger: hotkey `Ctrl+Alt+N` or auto in-world ms → `Overlay_PushNotice(text, duration_s, 0x66FF66u)`,
   journal `notice_show`, then `notice_fade_start` at `duration_ms`, then when `notices_hidden` advances
   (`elapsed >= duration+fade`) journal `notice_hide` with `elapsed_ms`; 20 cycles for P5-2 with texts
   `LC-P5-NOTICE-01`…`-20`.
5. Graceful stop: `Overlay_Shutdown()` before `Log_Close()`.
6. Rebuild the plugin, then execute the frozen P5 card (separate user OK, saves backup, screenshots,
   evidence per `oracles\P5-ui-notifications.md`) — not done in this task.

## 7. Suggested P5 live run steps (for the executor, after separate user OK)

1. Build the plugin with the overlay integrated (step 6) and verify `Overlay_Init` returns true from the
   `overlay_capture patched=1` journal line before `in_world_enter`.
2. P5-1 config: `Card=P5`, `P5_Adapter=imgui_present`, `P5_NoticeText=LC-P5-NOTICE-01`,
   `P5_NoticeDurationMs=3000`, `P5_NoticeFadeMs=500`, `P5_2_Cycles=0`, trigger by `Ctrl+Alt+N`
   (`P5_TriggerKey=0x4E`) or auto at `P5_1_AutoTriggerAtInWorldMs=3000`; `AllFeatureSubsystems=0`.
   Keep the game window focused; load a town save; trigger a notice; take `screenshots\P5-1-show.png` at
   ≈1.0 s and `P5-1-after.png` at hide+1 s; hold `W` ~300 ms during the notice for `input_probe`; journal
   `notice_show`/`notice_fade_start`/`notice_hide`/`notice_path` and `input_probe`.
3. Check journal: `overlay_capture patched=1`, `overlay_init ok=1`, `imgui_ready`, `notice_show`,
   `notice_fade_start`, `notice_hide` with `elapsed_ms` ≈ 3500 (window [3000, 3750]), no
   `overlay_exception`/crash, input moved ≥ 0.1 m, screenshots show the exact green text then no residue.
4. P5-2 fresh run: `P5_2_Cycles=20`, `P5_2_NoticeDurationMs=1500`, `P5_2_NoticeFadeMs=300`, notice text
   cycling `LC-P5-NOTICE-01`…`-20`; `leak_check` before/after; 20 cycles with movement probe after each
   hide; screenshots at cycles 1/10/20 + final; `elapsed_ms` in [1500, 2050]; `imgui_context_count`
   unchanged (0→1 once, constant thereafter); no `overlay_exception`; clean exit.
5. Any FAIL per the card's stop criteria: stop at first failing check, capture logs/screenshots, restore
   saves, record measured values; do not switch adapters inside the P5 card.
