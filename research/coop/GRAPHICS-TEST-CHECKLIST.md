# AC4 Graphics Tuner — In-Game Verification Checklist (v1, prepared 2026-10-09)

Run after the M2 build is deployed. One session verifies: FPS cap 144, LOD scale, DoF/MB removal,
FOV, supersampling; the CA mapping is the optional debugger plan at the bottom.

## Prep (before launch)

- [ ] **Ask the user before driving input** (the session takes over mouse/keyboard).
- [ ] Back up saves: `um backup create "<save folder>" --name ac4-saves-pre-graphics`
      (existing safety copies: `bf-coop\saverbak-*`, `saves_backup_20261009`; restore with `um backup restore`).
- [ ] Verify exactly ONE `*.asi` under the game's `plugins\` recursively; deployed ASI hash == latest build hash.
- [ ] Review deployed ini `[Graphics]`: FpsCap=144, LodScale=1.5, Supersample=1.5, SsFullscreen=false,
      RemoveDof/MotionBlur=true, FovDeg=0, FovMode=0.
- [ ] Launch `AC4BFSP.exe -uplay_steam_mode` (Ubisoft Connect optional on this install). Load a save, get in-world.
- [ ] The game **pauses when unfocused** — keep it focused. Screenshots: `CopyFromScreen` of the window rect
      (PrintWindow is stale for this game).

## Log to watch

`<game>\plugins\AC.BlackFlag.PatchFix.log` (rotates ~1 MB). Expected lines:
per-second `[Graphics] FPS=... period=...ms p94=...ms mode=...`; once per swapchain create/`ResizeBuffers`:
`[Graphics] SS x1.50: WxH -> W'xH' (windowed=..., swapeffect=...)`.

## 1. FPS cap = 144

- With FpsCap=144: FPS should climb toward ~144 (or the display/vsync limit).
- **Field check** (hot-reload the ini — no restart): set `FpsCap=0` → `period`/`p94` should drop and FPS rise;
  set `FpsCap=60` → ~60. Whichever of `period`/`p94` tracks `1000/cap` (6.94 ms at 144) is the effective
  pacer field — record it in the MODLOG.
- **Physics sanity at high FPS**: sails/ship cloth, water, NPC animations. If anything breaks: test 120/90;
  last resort keep the stock cap.

## 2. LOD / draw distance (LodScale, default 1.5)

- Pick a fixed viewpoint (port town or island viewed from mast/viewpoint).
- Screenshots at `LodScale=1.0` vs `LodScale=2.0` (live): more detail + pop-in pushed further = correct
  direction. If detail gets WORSE above 1.0, the multiplier is inverted — flip the one-line factor in
  `graphics.cpp` and rebuild.
- Watch the perf delta while panning (adjust to hit the fps target).

## 3. DoF / MotionBlur

- MotionBlur: rotate the camera quickly; `RemoveMotionBlur=true` → no smearing. Flip live to compare.
- DoF: a scene with near/far depth (crowd + distant ships); `RemoveDof` on → flat focus. Check cutscenes.
- Log check: no errors from `GraphicsDof`; no crash on world load.

## 4. FOV (FovDeg, default 0 = off)

- Live A/B: `FovDeg=52` with `FovMode=1` (projection only), then `FovMode=2` (base only) — one widens the
  view; record which. Set `FovMode=0` (both) with the winning field and pick a value (vanilla vertical ≈44.7°;
  try 52–58).
- Verify aiming/cutscenes/menus unaffected.

## 5. Supersampling (Supersample, default 1.5)

- At startup expect the SS log line. **Windowed-only by default**; if the game is exclusive-fullscreen and the
  log says it was skipped → set `SsFullscreen=true` (restart) or switch the game to windowed/borderless.
- Visual: crisper edges/shader AA. Perf: compare 1.0 vs 1.5 vs 2.0 — runtime changes only apply on the next
  swapchain create (resolution change/restart) for a clean A/B.
- HUD may look slightly softer (rendered big, downscaled at present) — expected.

## Tuning targets

- Floor for play feel at the demanding spots (Havana/Nassau, big ship battles): **≥60 fps**, cap ceiling 144.
  Adjust Supersample/LodScale until it holds.

## Chromatic aberration — live mapping plan (no static patch exists)

The consumer is not statically resolvable (heap registry `*(owner+0xC)`; `+0xC4` slot aliasing). With a
debugger capable of hard read-watchpoints (this machine: **Cheat Engine 7.5** installed at
`C:\Program Files\Cheat Engine 7.5`; no x64dbg/WinDbg found; `bf-coop\tools\watch-writer.ps1` does write
watchpoints only):

1. Break at the registration block inside `FUN_008f0bd0` (VA `0x008F0BD0`, the store `*(reg+0xC4)=handle`
   near `part_00054.c:14589`); record `reg = *(owner+0xC)`.
2. Hardware **read** watchpoint on `[reg+0xC4]` and `[reg+0xC8]`; trigger a scene with visible CA. First hit =
   the dispatcher — record its RVA.
3. Watchpoint the handle record (12-byte object from `FUN_0096d150`): per-frame `call [handle+...]` reveals the
   bind/enable path and the weight.
4. Cross-check with a technique with a known consumer (BokehDOF id `0xf1c`, slot `reg+0xB8`).
5. Then implement `RemoveChromaticAberration` via the found flag/weight in the plugin.

## After the session

- [ ] Lock winning values into code defaults + deployed ini.
- [ ] Update `GRAPHICS-MODLOG.md`; commit the repo (graphics files only, e.g. `git -C ac-rogue\AC.PatchFix add games/ac/blackflag` + commit).
- [ ] Kill the game by exact PID; verify no crash-reporter processes linger.
- [ ] Optional: field note (`um kb new`).
