# Our AC4 mods + Kamzik123's AC4 Community Patches — compatibility (2026-12-14)

Community Patches: https://github.com/Kamzik123/AC4BFCommunityPatches at **083a777**, built here from source
(`D:\AC4-RE\refs\AC4BFCommunityPatches\bin\Release`, MSBuild Release|x86). All 24 modules + RayTracingWorker.exe
built and installed.

**2026-12-14 12:45 — now built with v145, the toolset the repo asks for.** Installed Visual Studio Build Tools 2026
18.13 (winget `Microsoft.VisualStudio.BuildTools`, installer from download.microsoft.com, hash verified by winget;
workload VCTools + recommended: MSVC 14.52.37025, Windows SDK 10.0.26100; VS 2022 / v143 kept). Disk: 3.5 GB in
`C:\Program Files (x86)\Microsoft Visual Studio\18`, 1.3 GB package cache; C: 51.5 → 43.7 GB free. The installer
says a restart finishes the install; the build ran without one. Rebuilt the unmodified solution (083a777, its own
v145 setting) with VS 18 MSBuild: 0 errors, linker 14.52 (the v143 build was 14.44). Replaced `dinput8.dll`,
`CommunityPatches.dll` and the 25 module files in `D:\AC4-MAIN\game` (hash-checked; `data\` identical, ZZ_AC4Mods.dll
untouched, it is our own build.bat, not his solution). v143 copies: `D:\AC4-MAIN\backup-cp-v143-20261214-124543\`
and `D:\AC4-RE\refs\CP-bin-v143-20261214\`. Roll back: copy that backup's `dinput8.dll` and `CommunityPatches\`
over the game folder.

Nothing was launched. Everything below is from source reading, builds and file checks; the live check is the
test checklist at the end.

## What changed in D:\AC4-MAIN\game

| file | before | now |
|---|---|---|
| `dinput8.dll` | Ultimate ASI Loader 9.7.4 | Community Patches proxy (UAL moved to the backup, `removed-from-game\`) |
| `CommunityPatches\` | — | core, 24 modules, data (all modules on: no `CommunityPatches.ini` yet, the core's default is on) |
| `CommunityPatches\modules\ZZ_AC4Mods.dll` | — | **new, ours**: loads `*.asi` from the game root, `plugins\`, `scripts\` after every CP module |
| `plugins\AC4Main.asi` | gfx f62dd2c + combat a629e07 | gfx **3c44384** (master) + combat a629e07, sha256 6EF9916B8F57A7E9…, built by `Sync Mods` |
| `plugins\AC4Weapons.asi` | a4f2a1a7… | 747395DA09648906… (pump chaining + real-time pump) |
| `plugins\AC4Gfx.ini` | `[Overlay] Key=121` (F10) | `Key=119` (F8) |
| `plugins\AC4Main.ini` | `PanelKey=120` (F9) | `PanelKey=114` (F3) |
| `plugins\AC4Hotswap.ini` | `Key=122` (F11) | `Key=112` (F1) |
| `plugins\AC4Weapons.ini` | — | `[General] PumpMinMs=33` |
| `version.dll` (AC4MultiInstance) | unchanged | unchanged (CreateMutexW IAT slot; CP does not touch it) |
| AC4Hotswap.asi, AC4Rope.asi | unchanged | unchanged (both already chain at 0x016FAACD) |
| `D:\AC4-MAIN\tools\sync.ps1` | — | new `-ProjRoot` switch (build from a branch worktree) |
| `D:\AC4-MAIN\README.txt`, `Launch AC4 Main.bat` | — | key notes (bat: comment line only) |

**Backup:** `D:\AC4-MAIN\backup-pre-kamzik-20261214-012147\` (dinput8.dll, version.dll, all of `plugins\` with inis,
README, sync.ps1, and `removed-from-game\dinput8.dll (Ultimate ASI Loader 9.7.4)`).

## Conflict table

Sources: `kamzik_inventory.md` (192 patch rows from CP source) and `our_mods_inventory.md` / `coop_inventory.md`
(every hook of AC4Main, Hotswap, Weapons, Rope, Healing, MultiInstance, AC4Coop v2), compared with a script for any
two sites within 0x30 bytes. Code sites that overlap: **only 0x016FAACD** (plus 0x4065A0 for co-op).

| # | address / key / hook | our mod | CP module | severity | fix |
|---|---|---|---|---|---|
| 1 | proxy name `dinput8.dll` | UAL (loads all our ASIs) | proxy + core | **blocker**: only one can exist | UAL removed; our CP module `ZZ_AC4Mods.dll` loads the ASIs. CP loads modules in sorted order (Modules.cpp LoadAll), `ZZ_` is last, so every CP patch is in place before our first ASI runs. Same moment as UAL (CRT entry, before WinMain) |
| 2 | 0x016FAACD Human update, 6 B | Hotswap, Rope, Weapons, Healing, Co-op | Cheats (jmp+nop, expected-bytes check; Cheats fails to load if the bytes are not the game's) | **high** | CP Cheats goes first (load order). Hotswap/Rope/Healing already chain. **Weapons**: refused silently → now chains (rel32 compare-exchange). **Co-op**: refused → no tick → now chains (branch). Also fixes a bug already live before CP: Rope took the site first in the 00:59 run, so Weapons' L/P keys and refills never ran |
| 3 | 0x004065A0 window style | Co-op boot detour | WindowMode (same site + call 0x406610) | medium (co-op only) | co-op skips its detour when `WindowMode.dll` is loaded (branch) |
| 4 | F9 | combat panel | Cheats ToggleNoclip | **high** (opening the panel toggled noclip) | combat panel → **F3** (ini) |
| 5 | F10 | graphics panel | DebugTools debug menu | high | graphics panel → **F8** (ini) |
| 6 | F11 | hot-swap panel | DebugTools Wwise monitor | high | hot-swap → **F1** (ini) |
| 7 | Ctrl+F2, F4..F7, F9..F12 | gfx switches | CP keybinds ignore Ctrl (Gui.cpp WndProc → RunKeybinds on the bare key): Ctrl+F9 = noclip, Ctrl+F4 = HUD, Ctrl+F5 freecam, Ctrl+F6 time scale, Ctrl+F7 first person, Ctrl+F12 screenshot | high | with `CommunityPatches.dll` loaded only Ctrl+F1/F3/F8 stay keys; the others are in the panel. `[Keys] SwitchKeys=1` forces the old keys. Numpad was rejected: the game's "Keyboard" binding set uses Numpad0..9 (DefaultBindings.map) |
| 8 | renderer settings bytes (0x69..0x1E9) | gfx switches (entry hook 0x008A26A0) | Graphics writes 19 bytes every frame at 0x008A2713, later in the same function | medium: those 15 of our 17 switches do nothing while Graphics.dll is loaded | no code fight to fix; gfx logs which bytes CP owns. Set those in CP's Graphics panel (Insert). krys's inis force none of them today (all -1) |
| 9 | D3D Present | AC4Main, Hotswap, Rope: swap-chain vtable slot 8 (chain) | core: call-site rewrite at 0x00944D42, its PresentHook then calls `swapChain->Present` through the vtable | none | chains: CP draws, then our hooks run, then dxgi. No change |
| 10 | WndProc | AC4Main, Hotswap subclass on first panel open | core subclasses on first Present | none | ours sit outside CP's; both call the previous proc. No change |
| 11 | game input while a panel is open | DirectInput device slots 9/10 (System32 dinput8) | pads locked via Pad::Lock 0xA38F50 | none | different layers. No change |
| 12 | deferred contexts | gfx lighting Map/Unmap hooks | Performance turns on MT rendering (deferred contexts on worker threads) | medium (wrong buffer edited when two contexts map one buffer) | pending maps keyed by (context, resource) |
| 13 | frame-counted timers | Weapons (ticks ≈ 30/s), Co-op | FrameRate removes the 60 FPS cap | medium (waits up to ~5x shorter at 144 FPS) | Weapons pump runs at most every `PumpMinMs`=33 ms real time. Co-op: not changed (see open items) |
| 14 | IAT 0x01E3A600 D3D11CreateDevice | gfx shader layer (refuses if not original) | Profiler D3D debug layer | low: Profiler's is off by default | none; if the debug layer is turned on, our shader/lighting layer logs "off" |
| 15 | crash handling | Co-op vectored handler (records only) | CrashHandler SetUnhandledExceptionFilter | none | — |
| 16 | H | Healing rum key (not in MAIN) | Cheats ToggleHood | medium when Healing is installed | not changed: set `AC4Healing.ini [Rum] Key` to another key when it goes into MAIN |
| 17 | F6 / F7 / F8 / F9 / F11 | Co-op RegroupKey, lobby, TravelKey, hotswap (not in MAIN) | Cheats time scale F6, FirstPerson F7, noclip F9, DebugTools F11 | medium in a co-op install with CP | **fixed 12-14**: defaults Page Up / Page Down / Home / End / Delete (co-op branch c93b1fa); existing inis keep their keys |
| 18 | `dinput8.dll` in co-op / test installs (MOVESDK, SHIPS, HEAL, ROPE) | UAL | — | n/a until CP goes there | the same swap (CP proxy + ZZ_AC4Mods.dll) works there; not done |

Other CP sites (0x40661D DebugTools, 0x272D230 ModPackages vtable, 0x5D5E5D / 0x92EB7B / 0x92EC23 / 0x8A4C8B
LoadingRange, 0x7AAC83 OfflineSaveFix, 0xA047EA Cheats time scale, 0xA04745 / 0xA0471D FrameRate) have no hook of
ours within 0x30 bytes.

## Commits (none pushed)

| repo / folder | branch | commits | ahead of remote |
|---|---|---|---|
| `D:\Default Project` (worktree `D:\Work\dp-kamzik`) | `compat/kamzik-2026-12-14`, **fast-forwarded into local `master`** | **989ee1b** loader module + gfx keys + lighting (ctx, res); **6aad21a** gfx logs CP Graphics bytes; **8458872** loader: names must end in .asi; **3c44384** gfx leaves CP Graphics' bytes to it + 0x7B evidence | no remote configured |
| `bf-coop\ref\AC4Coop-sail` (worktree `D:\Work\coop-kamzik`) | `compat/kamzik-2026-12-14` (from rewrite/v2 f23c9f6) | **f633b6b** tick chains at 0x016FAACD, window style skipped with WindowMode.dll; **c93b1fa** default keys off CP / AC4-MAIN keys; **268f618** shipped ini + overrides. Builds (Release). Not installed anywhere | 3 ahead of `fork/rewrite/v2` |
| `D:\AC4-WEAPONS` | `main` **43cbc13** (pre-kamzik source), `compat/kamzik-2026-12-14` **b62f152** (compat) | new repo (`git init` 2026-12-14) | no remote |
| `D:\AC4-HEAL` | `main` **d61f911** (pre-kamzik source), `compat/kamzik-2026-12-14` **82d3d28** (keys O / I, pump chain, HUD owners) | new repo | no remote |
| `D:\AC4-MAIN\tools\sync.ps1` | not a git repo | `-ProjRoot`; old copy in the backup | — |

`Sync Mods.bat` builds from `D:\Default Project` master. I fast-forwarded local master to the compat branch
(9020a9b → 3c44384, no merge commit, nothing pushed), so plain `Sync Mods.bat` now builds the compat gfx; it did, at
02:41 (AC4Main.asi 6EF9916B8F57A7E9). `-ProjRoot` stays for building from another worktree.

## Second round (2026-12-14, 02:20-02:45)

| item | result |
|---|---|
| 0x7B / 0x7C / 0x7E | **Ours are right, CP's labels are one slot off.** `sub_8A3C40` (the planar-reflection pass) returns at once when settings +0x7B is set and reads +0x84 / +0x88 (the reflection floats both sides agree on) → +0x7B = NoReflections. The class reflection records (exe .data 0x27D0F80..) list NoBulks, NoReflections, NoWorldLightMap, NoWorldAO, NoWeatherExposed, NoSSAO in order. So CP "NoWorldLightmap" sets NoReflections, "NoWorldAO" sets NoWorldLightMap, "NoSSAO" sets NoWeatherExposed. +0x7C / +0x7E rest on table order only (no direct code read found). Evidence: `bf-gfx\SWITCHES.md`. Kamzik's code not edited — worth telling him |
| F8 panel vs CP Graphics | With `Graphics.dll` loaded, AC4Gfx no longer writes the 16 bytes CP rewrites each frame; the F8 panel shows them greyed with CP's label (and what it really sets) and points to Insert > Graphics. Ctrl+F1 (NoWorldLightMap 0x7C) and Ctrl+F8 (CloudShadows 0x6B) are therefore CP's too; Ctrl+F3 (NoSSAO 0x7F) stays ours. Ours keep 0x7D 0x7F 0x80 0x81 0x90 |
| Healing | rum key H → **O**, test hurt key J → **I** (source + both inis); pump chains at once with compare-exchange; flask HUD also chains behind AC4Rope. Built + deployed to the test copy `D:\AC4-HEAL\game` only, not to main |
| Co-op keys | regroup F6 → **Page Up**, travel F9 → **Page Down**, lobby copy F7 → **Home**, join F8 → **End** (new `[Net] CopyCodeKey` / `JoinCodeKey`), hotswap panel F11 → **Delete** (no toggle while typing in a panel field). Existing player inis keep their values |
| Combat "Krys Current" | the preset was older than your live `AC4Combat.ini` (06:39 vs 20:53); both preset copies now = the live ini; `run_tests.cmd` PASS, PASS |
| AC4-WEAPONS in git | done (see table) |
| v145 | installed 12-14 12:45 and CP rebuilt + installed with it (see top) |


## Third round: one menu, the Community Patches window (2026-12-14 17:05)

krys: "merge EVERYTHING into the com patches insert menu. we don't need diff buttons; just integrate them".

**Layout** — Insert opens the Community Patches window; its sidebar has a group **AC4 Mods**:

| page | what it is | saves to |
|---|---|---|
| Graphics | the AC4Gfx panel itself (presets, tonemap, lighting, world, switches; Save / Revert / Undo / Redo / Reset in its top bar). Switches CP Graphics owns show greyed with CP's label | `AC4Gfx.ini`, `presets\*.ini` |
| Combat | the combat panel itself (presets incl. "Claude - Krys Current"; live) | `AC4Combat.ini`, `presets\combat\*.ini` |
| Weapons | every key of `AC4Weapons.ini`, comments as tooltips, key codes named; Save / Revert / Reload | `AC4Weapons.ini` (applies at next start) |
| Rope | same, `AC4Rope.ini` | `AC4Rope.ini` (next start) |
| Hot-swap | the hot-swap panel itself (all tabs incl. Characters) | game actions / `AC4Hotswap.ini` |
| Healing | same as Weapons, `AC4Healing.ini`; works when the mod is not loaded, says so when the ini is missing | `AC4Healing.ini` (live, ~1 s) |

**How** (nothing of Kamzik's code changed): his `CP_Api::AddPanel` + the ImGui `CommunityPatches.dll` exports (how his
own modules draw). `ZZ_AC4Mods.dll` 1.1 registers the pages. Our ASIs' panels draw into his ImGui context: both now
use ImGui **1.92.6** (his copy, unmodified; ours was 1.91.5), and `ac4mods_host.h` checks version + 6 struct sizes,
then `SetCurrentContext` + `SetAllocatorFunctions` (in ImGui 1.92.6 the only per-DLL globals are `GImGui` and the
3 allocator statics: imgui.cpp 1420, 1433-1435). With `ZZ_AC4Mods.dll` loaded our overlays never open: F8 / F3 / F1
and the Ctrl+F / Ctrl+T / Ctrl+L / Ctrl+Backspace graphics keys are off. Their Present hooks stay in place (the rope
crosshair and the flask HUD chain onto them). Without Community Patches (the test copies) everything is as before.

**Installed** (game closed, 17:05): `plugins\AC4Main.asi` 7A16872F2F4A9DF4 (Sync Mods: gfx 5794542 + combat 139fb3e
+ `src\main` glue), `plugins\AC4Hotswap.asi` AC9CF03276924F49 (branch `compat/kamzik-hotswap-2026-12-14` f1284ec),
`CommunityPatches\modules\ZZ_AC4Mods.dll` D04861351B3777A9, README. Healing was already installed by the healing
thread (2:34 build, keys O / I) and was not touched. Backup: `D:\AC4-MAIN\backup-pre-cpmenu-20261214-170533\`
(plugins asi/ini, `src\main`, sync.ps1, README, old ZZ_AC4Mods.dll). Roll back: copy its `plugins\*`,
`ZZ_AC4Mods.dll` and `src-main\*` back.

**Commits** (none pushed): Default Project `master` = `compat/kamzik-2026-12-14`: 5794542 (menu, gfx, loader),
82e16e6 (`bf-kamzik-compat/ac4main-main`: the `src\main` glue, since AC4-MAIN is not git). AC4Coop-sail:
`compat/kamzik-hotswap-2026-12-14` f1284ec (from feature/coop-hotswap 461c8dc).

**Test checklist (krys)**

| # | do | PASS if |
|---|---|---|
| M1 | start, press Insert | the sidebar shows **AC4 Mods**: Graphics, Combat, Weapons, Rope, Hot-swap, Healing |
| M2 | F8, F3, F1 with the window closed | nothing of ours opens |
| M3 | Graphics: move a slider, Save | the look changes live; `AC4Gfx.ini` time changes; `*unsaved*` goes away |
| M4 | Graphics: load a preset | look changes; switches greyed for CP-owned bytes |
| M5 | Combat: load "Claude - Krys Current", Save | `AC4Combat.ini` written; fight feels the same |
| M6 | Hot-swap: Refresh, wear an outfit | list fills; outfit changes |
| M7 | Healing: set `[Rum] Heal` to 1.0, Save; press I twice, then O | O heals to full (live reload); set Heal back to 0.5 |
| M8 | Weapons / Rope pages | values listed with `(?)` help; Save writes the ini |
| M9 | close Insert, play | rope crosshair (G) and flask HUD still show; game input normal |
| M10 | `CommunityPatches.log` | `AC4 Mods menu: 6 page(s)`, no `did not draw` line |

## Main did not start after the healing install (2026-12-14 17:08)

Cause: AC4Healing's `hud::FindPresentSlot` (D:\AC4-HEAL\src\hud.cpp 161-176) hooked the wrong dxgi slot. It accepts any 4-byte slot `a` in dxgi that points into AC4Rope/AC4Hotswap/AC4Main when the 12 slots around `a-32` point into dxgi. AC4Gfx (in AC4Main) wraps `IDXGIFactory::CreateSwapChain` (factory slot 10) before the swap chain exists (AC4Gfx.log "factory CreateSwapChain wrapped=1"). That slot, at dxgi 0x705D1234, passes the test with "vt" = factory vtable + 8. Healing's thread found it first and wrote `h_Present` there (log: "Present chained at dxgi slot 705D1234 in front of AC4Main.asi"); AC4Rope then chained in front of it. The game's `CreateSwapChain(factory, device, desc, &sc)` (4 args) then ran a 3-arg `Present` hook that treats the factory as a swap chain. The stack ended up off by 4 → `__security_check_cookie` fast-fail 0xC0000409 at AC4Rope+0x3EB14 (`OnPresent` epilogue at +0x72F3, called from `h_Present` +0x73F7, from the game at 0x94A386), or at AC4Healing+0x43564 when rope was removed. The real swap-chain Present slot is 0x705D20E4 (vtable 0x705D20C4, dump: `dxgi!CDXGISwapChain::Present`); 0x705D1234 sits between `CDXGIFactory::GetWindowAssociation` and `CreateSoftwareAdapter` (dump AC4BFSP.exe.19116.dmp).

Method: 5 launches (all installed: crash; no healing: OK; healing without rope: crash in healing; healing + the pre-menu AC4Main/Hotswap/ZZ: crash; menu build without healing: OK), plus cdb on the dump (stack, cookie slot = return address, i.e. esp +4; vtable dump).

Fix (healing thread): in `FindPresentSlot`, also require slot 13 (`ResizeBuffers`) of the candidate vtable to be outside dxgi. AC4Main and AC4Hotswap hook Present and ResizeBuffers of the real swap-chain vtable; factory slot 15 (`CreateSwapChainForHwnd`) is in dxgi. So the loop becomes `for k in 0..13`, with k==8 → in owner and k==13 → not in dxgi; otherwise → in dxgi. Then, like AC4Rope, do not take AC4Main as the owner while AC4Hotswap is loaded. AC4Rope has the same `FindPresentSlot` test. It is only safe now because it skips AC4Main when AC4Hotswap is loaded; it would hit the same slot with AC4Main alone. Main runs with `AC4Healing.asi.off` until then.

## Roll back

1. Close the game.
2. Delete `D:\AC4-MAIN\game\CommunityPatches\` and `D:\AC4-MAIN\game\dinput8.dll`.
3. Copy `backup-pre-kamzik-20261214-012147\removed-from-game\dinput8.dll (Ultimate ASI Loader 9.7.4)` to
   `D:\AC4-MAIN\game\dinput8.dll`.
4. Copy `backup-pre-kamzik-20261214-012147\plugins\*` over `D:\AC4-MAIN\game\plugins\` (old asi files and inis).

## Test checklist (krys)

Start with `Launch AC4 Main.bat`. A first CP run writes `game\CommunityPatches\CommunityPatches.ini` and `config\`.

Logs after reaching the title:
1. `CommunityPatches\CommunityPatches.log`: `Loaded AC4Mods 1.0`, four `Loaded plugins\AC4….asi at …` lines,
   `4 ASI loaded, 0 failed`. No `expected … found … skipped` and no `did not load` line for Cheats.
2. `plugins\AC4Gfx.log`: `switch keys: Ctrl+F1/F3/F8 only…` and `Community Patches Graphics.dll is loaded…`.
3. After loading the save:
   - `AC4Hotswap.log`: `pump chained at 0x016FAACD … in Cheats.dll` (or in another of ours)
   - `AC4Rope.log`: its pump chain line, not `site bytes unknown - mod off`
   - `AC4Weapons.log`: `pump chained at 0x016FAACD: our pump, then the jump that was there (… in …)`, then
     `pump: player in world`
   - `AC4Gfx.log`: `[light] context vt … hooked (deferred)` (Performance MT rendering on)

Keys in game:

| press | expect |
|---|---|
| Insert | Community Patches window |
| F8 | graphics panel (no debug menu) |
| F3 | combat panel |
| F1 | hot-swap panel |
| F9 | noclip only (CP Cheats); no combat panel |
| F10 | CP debug menu only |
| Ctrl+F3 | NoSSAO switch toggles (AC4Gfx.log `key Ctrl+F3`); Ctrl+F1 / Ctrl+F8 do nothing (those bytes are CP Graphics'; F8 panel shows them greyed) |
| Ctrl+F9 | noclip only, no fog switch |
| L / P | weapons actions run (broken before today; now fixed) |
| G with the rope dart | aim, crosshair, rope |

Play: lethal combat and parry, infinite knives, rope dart refill, one sword (L/P), at a high frame rate (FrameRate
uncaps it; check the FPS counter in CP Settings). The window opens borderless (CP WindowMode default).

PASS = every log line above, every key row, no crash. A crash writes `CrashReport.log` (CP CrashHandler); send that
plus the `plugins\*.log` files.

## Open items / not fixed

- **Untested live** (nothing launched): the loader order, the chains and the keys are from source.
- Hotswap, Rope and Healing chain at 0x016FAACD with a plain write. Weapons and Co-op now swap with a
  compare-exchange, but two other mods writing at the same instant could still lose one chain (each logs its chain line,
  so a missing line shows it).
- Co-op tick counts are not changed for FrameRate; co-op clocks the game by its own tick, and that touches its sync
  design. Its keys and its `dinput8.dll` loader are listed above (items 17-18).
- CP Graphics labels 0x7B / 0x7C / 0x7E one slot off (see Second round); on screen UNVERIFIED.
- CP core, for Kamzik: a module whose ModuleLoad returns false after some patches is freed, but its patches stay
  (Modules.cpp 265-271); ModPackages has the most such paths.
- Healing (test copy only) and Co-op (branch build only) are not in AC4-MAIN; MOVESDK, SHIPS installs not changed.
- Hotswap and Rope still chain 0x016FAACD with a plain write (their source was not in scope this round).
