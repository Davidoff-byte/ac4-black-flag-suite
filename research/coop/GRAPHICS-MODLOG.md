# AC4 Graphics Mod — MODLOG (started 2026-10-09)

**Goal:** one combined graphics mod for AC4 Black Flag SP, targeting improvements 1, 2, 3, 4, 6
(1 = FPS cap, 2 = LOD/draw distance, 3 = DoF/motion blur/chromatic aberration off, 4 = supersampling/AA,
6 = FOV). Target: **60–90 fps on the user's machine**. Route: extend the existing
`AC.BlackFlag.PatchFix.asi` (x86, Ultimate ASI Loader). Everything else (colour/ReShade, shadows,
textures, streaming) is explicitly out of scope for now — though a freebie was found: hidden shadow tiers
`ShadowQuality=5/6` in `Assassin4.ini` (engine accepts them; not clamped).

## Build / deploy / run

- **Canonical source tree (build + git):** `C:\Users\Administrator\Documents\Default Project\ac-rogue\AC.PatchFix\`
  (the `assassins-creed-modding-kit\plugin\` copy is a build-less snapshot).
  - Black Flag target: `games\ac\blackflag\` — add `src\hooks\graphics.cpp`; register in
    `include\games\ac\blackflag\registry.hpp` (`AllHooks`). CMake globs `src/` (`patchfix_add_game(ARCH x86)`).
- **Build:** from `ac-rogue\AC.PatchFix`:
  `cmake --build build-x86 --config Release --target ac-blackflag`
  → output `build-x86\bin\Release\AC.BlackFlag.PatchFix.asi`
  (exact match to deployed: 1,341,440 B, 2026-10-09 17:09:54).
- **Deploy:** copy ASI into `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\plugins\`.
  Loader `dinput8.dll` (Ultimate ASI Loader x86) in game root. **Never leave `.asi.bak` files in `plugins\`
  — the loader recurses.** Ini is live-reloaded (file watcher); missing keys = defaults.
- **Run:** `AC4BFSP.exe -uplay_steam_mode`; Ubisoft Connect optional on this install. Game **pauses when
  unfocused** (scans see a frozen world). Screenshots: `CopyFromScreen` of window rect (PrintWindow is stale).
- **Log:** `plugins\AC.BlackFlag.PatchFix.log` (rotates at ~1 MB).
- **Safety:** back up saves (`um backup`) before any in-game session; ask user before driving input.

## Engine facts (corpus `C:\Users\Administrator\bf4_re\sp_src`, base 0x400000; RVA = VA-0x400000)

Settings singleton `DAT_02abe4c8` (RVA 0x26BE4C8) — CFG `[Graphics_DX11]` / `Assassin4.ini`:
+0x08 AntiAliasingMode (int) · +0x14 EnvironmentQuality (0–4, **clamped**, `FUN_0082B940`) ·
+0x18/+0x1c DisplayWidth/Height · +0x20/+0x24 RefreshRate/DisplayableRefreshRate · +0x28 AA sample count (≤8) ·
+0x30 TextureQuality · +0x38 ShadowQuality · +0x3c SSAO · +0x40 GodRays · +0x44 ReflectionQuality ·
+0xe7..+0xec six effect bools (master switch `FUN_0077AB50`) · +0xf0 VSync · **+0xf1 MotionBlur (VA 0x02ABE5B9)** ·
+0xf2 VolumetricFog.

- **LOD selector:** `FUN_0079BD30` (RVA 0x39BD30): `level(param_1, param_2)`, `X = param_1 * param_2`
  (`param_2` = r² from entity world struct; `param_1` = entity+0x74). Threshold table `DAT_027b0d8c` =
  [FLT_MAX, FLT_MAX, 400, 144, 64, 16]; linear equivalent 4/8/12/20. Thresholds init `FUN_0079BD90`
  (RVA 0x39BD90), reset by preset change `FUN_0077A960`. **Larger X → lower index → higher detail.**
  Caller chain: `FUN_00526590` → `FUN_00522610` (apply, RVA 0x122610) → `FUN_0079bd30`.
- **Frame pacer (FOUND):** object-based frame timing. Period float at instance **+0x90** (ms); per-frame
  update `FUN_00834510` (RVA 0x434510) computes `deadline = (int)period + now`; a vsync-rate clamp comes
  from `FUN_00833600` (RVA 0x433600, `count × 1000/rate`, guarded by a flag at +0xA0); timing mode at
  +0x9C. Period seeded once from `settings+0x4CC` by `FUN_0084BD10` (RVA 0x44BD10). Rogue-style static
  `mulss` float does NOT exist in AC4 (byte-scanned: 1395 abs-mulss hits, no match). Plugin plan: mid-hook
  0x434510 entry → write `[ecx+0x90] = 1000/FpsCap` (or 0). Reference: `ac-rogue\...\rogue\src\hooks\fps_unlock.cpp`.
- **DoF:** `FUN_0040C0D0` (RVA 0xC0D0) computes blur radii; dof obj = `[ecx+0x68]`; +0xcc aperture,
  +0xd8 near radius, +0xdc far radius. No INI toggle.
- **ChromaticAberration:** effect **id 0xef8** (radial 0xf34), registered via `FUN_008efbe0`; no setting.
  Master switch `FUN_0077AB50` is the sole writer of `+0xe7..+0xec` (six unnamed postfx flags); per-flag
  mapping + CA dispatcher under recon C3 (live watchpoint fallback).
- **FOV:** converter `FUN_005B25A0` (RVA 0x1B25A0, radians). Candidates: camera obj `[mgr+0x4c]` **+0xC8**
  (feeds projection term; primary) and `*(DAT_02abe514)+0x40` (base = 0.7799 rad ≈ 44.7° vertical, written
  once). Cam mgr global RVA 0x26BE588; camera obj global ptr RVA 0x26BE514. Plan: write both (config
  FovMode), A/B live.
- **AA:** mode `+0x08` → caps vtable `FUN_00842ec0()+0x24` (mode→samples)/+0x28 (quality). **No engine SSAA /
  resolution-scale knob exists.** Plan: function-level hook on `IDXGIFactory::CreateSwapChain` (+`ResizeBuffers`)
  to scale BufferDesc W/H; DXGI presents stretched. Mirror `overlay.cpp`'s dummy-device technique.
  Factory site `FUN_00819150`; import thunks 0x00976214 (D3D11CreateDevice) / 0x00976220 (CreateDXGIFactory1).
- **Present hook (existing):** `games\ac\blackflag\src\coop\overlay.cpp` — dummy device+swapchain to resolve
  `IDXGISwapChain::Present` (vtable slot 8), then SafetyHook mid-hook on the function. Reuse for FPS counter.

## Plugin config (`[Graphics]` section — implemented in M1; ini live-reloads)

```
[Graphics]
Enabled=true
LogFps=true           ; log FPS once per second to plugin log (for tuning)
FpsCap=144            ; 0 = uncapped; user request 2026-10-09 (was 90)
LodScale=1.5          ; multiply LOD metric X (extends high-detail distance); 1.0 = off
RemoveDof=true
RemoveMotionBlur=true
FovDeg=0              ; 0 = vanilla; vertical degrees
FovMode=0             ; 0 = write both FOV spots, 1 = projection only, 2 = base only
; Supersample + RemoveChromaticAberration land in M2 (swapchain hook / live mapping)
```

## Verification plan

1. Build + deploy; in-game world (load save), keep focused.
2. Compare screenshots (DoF off / CA off / FOV change / LOD pop-in distance).
3. FPS: log-based (LogFps) at several spots; tune Supersample/LodScale to 60–90.
4. Physics sanity at raised cap (sails/cloth/water) before shipping defaults.

## Status — round 2 (2026-10-09 evening)

Hardware target: **i7-12700 (12c/20t) · RTX 3060 Ti 8 GB · 32 GB RAM · 1920×1080 @ 144 Hz** (game ini
currently 60 Hz). FpsCap default **144** (user request 2026-10-09; was 90). Supersample ~1.5 (tune live), LodScale 1.5.

- [x] Recon (integration, engine addrs, config, build/deploy)
- [x] Pacer / LOD / DoF / MotionBlur mapped; CA + FOV need live A/B
- [x] M1 implemented/built/deployed (asi 1,352,192 B; FpsCap+LOD+DoF+MotionBlur+FOV+FPS log)
- [x] FpsCap 90 → 144 + `p94` diagnostic log: built + deployed (backups `*.pre144`; M2 also fixed the `g_fps_cap` initializer to 144).
- [x] M2: Supersampling implemented/built/deployed (asi 1,365,504 B, sha256 `D9C7C424…B33A8`; ini +`Supersample=1.5`, `SsFullscreen=false`). DXGI methods are **stdcall** (`this`@[esp+4]) — code uses the capstone-verified offsets; fullscreen scaling off by default.
- [x] CA static pass 2: **not statically resolvable** (heap registry `*(owner+0xC)`, `+0xC4` slot aliasing; registration/handles confirmed HIGH, consumer unresolved). Live watchpoint plan recorded in `GRAPHICS-TEST-CHECKLIST.md` → `RemoveChromaticAberration` lands after that.
- [ ] In-game verify (checklist ready; ask user before driving input; back up saves): cap field (+0x90 vs +0x94), LOD direction, FOV A/B, SS log; tune for ≥60 fps floor. CE 7.5 available for the CA mapping.
- Note (2026-10-09 ~20:15): game running (PID 26136) with the **pre-graphics** build loaded (log shows only PlayerTransform) — all new features take effect on next launch. Saves (real path): `C:\Program Files (x86)\Ubisoft\Ubisoft Game Launcher\savegames\21c1f16e-0809-4b61-a68d-a5c2aff0e8c8\437\*` (game id 437; `um scan`'s Documents suggestion is wrong). Run `um backup create "<that folder>" --name ac4-saves-pre-graphics` before the session.
- [ ] Commit + README/install docs; optional kb field note (`um kb new`)
