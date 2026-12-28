# MODLOG - AC4 Living Caribbean

- Project root: `D:\Default Project\projects\ac4-living-caribbean\`
- Intake date: 2026-12-20
- Status: **Phase 0 complete 2026-12-20** (O0-1 docs, O0-2 x86 v143 stub build, O0-3 save-backup tool dry-run, O0-4 P1-P6 frozen v1 cards at `2026-12-20T13:20:38Z` in `oracles\FREEZE-v1.json` — all PASS). **Phase 1 in progress**: reads done (`work\phase1\reads-summary.md`, `probe-targets.md`), frozen cards in `oracles\`; probe plugin built (152,576 B sha256 `21b9eca9…54180`); **P1 live runs done 2026-12-20** — P1-1 BLOCKED (coop_state=inert_unarmed per card criterion 4; other criteria pass), P1-2 PASS, P1-3 PASS (candidate event_send 0x00A014A0), P1-4 FAIL (census_hc_count=0 vs list count; samples in boot world); full results in `oracles\results\P1.md`; P2-P6 cards still PENDING. Our `.asi`+`.ini` (P1-4 config) remain installed in game dir pending user request to remove.
- Recon source: `work/recon-2026-12-20.md` (captured 2026-12-20; facts copied from prior recon, not re-run in this scaffold step).

## 1. Intake

- Game: Assassin's Creed IV: Black Flag, Steam single-player, offline.
- Target build: `AC4BFSP.exe` 45,056,040 B, sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150` (called deployed-2026-10-25 by `D:\AC4-RE\clone-final\repo\known_builds.txt`; co-op README calls it PC 1.05).
- Out of scope for first build: `AC4BFMP.exe` 30,269,344 B, sha256 `1aa1e505d953eb0f9657fe3e151854f97d403c05e3e21e6ff4c6ddc9307fc70a`.
- Hard limits: offline/single-player only; **no co-op features** (user direction 2026-12-20; existing co-op plugin/source in workspace is environment/prior-art reference only and stays untouched); never anti-cheat, DRM or ownership bypass; back up saves first (`AC4Coop_save_backup` exists in game dir; also `um backup`).
- Four features (working capture):
  1. **Nemesis Captains** - persistent procedurally promoted land + ship captains who remember encounters (promote on defeating you / escaping; titles, traits, elite `FightSettings`-style templates; roster persistence; ambush/patrol; player kills retire them).
  2. **Wanted: Live Manhunt** - notoriety-driven hunter scheduler: tailored elite assassins and hunter ships spawn, stalk/search/attack, escalate with heat; UI warnings; first vertical slice (spine for Nemesis).
  3. **Infinite Contracts (Rumor Mill)** - procedural contract generator + 3-5 templates (assassinate/collect/hunt/ship-sink etc.) using world targets/spawns, objective tracking via events, reward payout, contract board/notification.
  4. **Empire of the Brotherhood** - living faction control map: forts/colonies/convoys flip ownership; relations, notoriety, spawns, shops/fleet/economy react; UI map/panel; persistent campaign.
- Done = working in the real game + numbered PASS/FAIL oracle (frozen before the live run) + logs/screenshots; showcase later.

## 2. Recon summary (2026-12-20)

### 2.1 Game install and existing live-proven stack (prior art, do NOT modify)
- Install: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\`.
- Loader/plugin stack in game dir: `dinput8.dll` ASI loader (+ `dinput8.dll.launcher-bak`) + `AC4Coop.asi` (781,312 B, 2026-12-08) + `AC4Coop.ini`, `AC4Coop.armed`, `coop_ui\`, `AC4Coop-2pc\`.
- AC4 Co-op plugin source: `D:\AC4-RE\clone-final\repo\` - C++, MSVC v143, x86, `DynamicLibrary`, output `.asi`; own `Hook.cpp`/`pattern_scan.cpp` (not MinHook/SafetyHook), `src\dllmain.cpp`, `phase1.cpp`, `net.cpp`, `deref_guard.cpp`, `Scimitar\...`; deps user32/ws2_32/bcrypt; README: loaded through a `dinput8.dll` ASI loader; offsets/detours against exe sha `bc11ad79...ab5150`.
- Co-op README/REVIEW live-proven: UDP P2P transport both directions over VPN ~200 ms; player puppet render-only mirror (~33 kB/s, avgD ~0.06 m); kills host->guest verified live (guest->host built, unverified); entity census role/kind from `entity+0x9C` (heuristic); death lane host->guest.
- Co-op README/REVIEW explicitly unproven: guard perception of the other player (ghost has no perception registration); spawning an enemy the guest lacks; ship sync beyond identity; second build/relocated offsets; NPC identity fragile.
- Worktrees: `C:\Users\Administrator\AC4Coop-wt\` (coophotswap, overlay, perceive, shipspawn, presence, etc.); WIP patches: `C:\Users\Administrator\AC4Coop-archive\`.

### 2.2 Community Patches framework and companion suite (prior art, do NOT modify)
- `D:\AC4-RE\refs\AC4BFCommunityPatches\` - C++ MSVC solution, `sdk\AC4`, vendored imgui/zlib. Its `ModPackages` module is the live forge-override vehicle (changed map cell loaded from a Mods forge; added props visible and solid - map-studio CLAIMS.md C74, evidence `D:\Work\gh\ac4-black-flag-suite\map-studio\docs\evidence\*`).
- `ZZ_AC4Mods` ASI host + `ac4mods_host.h` bridge live-proven stack (modules: ModPackages, WindowMode, CrashHandler, DebugTools, OfflineSaveFix, ZZ_AC4Mods).
- Companion suite: `D:\Work\gh\ac4-black-flag-suite\` (coop, combat, healing, hotswap, graphics incl. `overlay.cpp`, weapons, rope-dart, community-patches-bridge, map-studio, outfit-studio, main-bundle).

### 2.3 References (read-only)
- AC4Tweaker 2.3 ASI bundle (no source; 1.08 md5 `2058342866688f780c8b34526a65bc35`): `D:\AC4-RE\ac4tweaker\` (`AC4TWEAKER.md`, `related\`, `hashes\`, IDB). Addresses must be re-verified for our build.
- ScriptEngine artifacts only (no DLL/source): `D:\AC4-RE\scriptengine\` (.scrx + empty README).
- SafetyHook/Hooking.Patterns plugin template: `D:\Work\gh\assassins-creed-modding-kit\plugin\` (CMake; not the shipped co-op plugin).
- universal-modder KB field notes (required Phase 1 reads): `C:\Users\Administrator\universal-modder\knowledge\games\assassin-s-creed-iv-black-flag\` - `spawning-a-real-second-player-in-ac4-black-flag-the-working-.md`, `spawning-a-new-character-in-ac4-black-flag-single-player-dea.md`, `coop-ghost-avatar.md`, `coop-two-player-udp-bind-in-the-live-game.md`, `reading-the-player-s-world-transform-and-body-position-in-ac.md`.
- Condensed companion copy of those five KB notes is in-project at `work\live-proven-kb-notes.md` (present 2026-12-20; read with the originals in Phase 1). It records the live-proven second-player spawn route (`DuplicationManager` + cached EntityBuilder) and the `Ai::UpdateCamera` per-frame hook; chosen-character spawn is not proven.

### 2.4 Build environment
- MSVC Build Tools 2022 (toolset 14.44.35207, v143) + VS18 BuildTools; `msbuild`/`cl` require vcvarsall (x86).
- Also present: `cargo`/`rustc 1.99.0`, `cmake 4.4.3`, `ninja 1.13.2`, `clang 22.1.8`, `py -3.14`.

### 2.5 AC4 Code-RE static knowledge base (complete; G0-G5 static; NO live probes)
- `D:\Default Project\projects\ac4-code-re\`: `reports\SYNTHESIS.md`, `reports\GAP-REGISTER.md`, `reports\S-M01.md`..`S-M18.md`, `reports\S-parkour.md`, `claims\claims-M*.tsv` + `claims-parkour.tsv` + `claims-synthesis.tsv`, `MODULES.md`; knowledge repo `D:\Work\gh\ac4-black-flag-re\topics\code-re\`.
- Ledger totals per `GAP-REGISTER.md`: 972 claims = 844 VERIFIED-BINARY (static) + 128 UNVERIFIED; 0 VERIFIED-LIVE.
- Key gaps to respect: static-only; live hook safety untested; save stream byte layout unknown; mission operator VM/objective chain not traced; save/transition fallbacks; MP body parity; many numeric tunables unread (see `reports\GAP-REGISTER.md`).
- Candidate hook/spawn/AI/world/UI addresses are copied into `ARCHITECTURE.md` and `work\recon-2026-12-20.md`; all are static locations, live behavior UNVERIFIED until a probe passes.

## 3. Route chosen and why

- Build our own `.asi` plugin, working name `AC4LivingCaribbean`, with MSVC v143 x86 (DynamicLibrary), loaded by the existing `dinput8.dll` ASI loader alongside `AC4Coop.asi` (co-op `.asi` untouched).
- Why: loader + plugin pattern is live-proven in this exact install; one own plugin keeps the Director core, hooks, logging and sidecar state under our control; co-op source is a proven build skeleton (v143 x86 `.asi`, own `Hook.cpp`/`pattern_scan.cpp`, deps) to copy patterns from.
- Reimplement hook/pattern-scan technique in our own source; do not link or modify co-op or Community Patches.
- KB notes identify the loader route as Ultimate ASI Loader v9.7.4 x86 as `dinput8.dll` + `plugins\<Mod>.asi`; our install has `dinput8.dll` + `AC4Coop.asi` at the game dir (verify actual placement and multi-ASI load in P1).
- Phase 1 first confirms multi-ASI load (coexistence with `AC4Coop.asi`) and our own exe-sha gate before any feature hook.
- Addresses come from the Code-RE static KB plus co-op/prior-art source and KB spawn notes; each is a candidate until its probe card passes. Research/pattern-scan only for routes confirmed live-proven; unproven routes are probed explicitly, not assumed.
- Spawn route choice is deferred until the Phase 1 required reads (KB spawn notes + co-op source) are done.

## 4. Safety, backup and restore

- Never anti-cheat, DRM, ownership or online bypass; offline SP only; MP exe out of scope.
- Back up saves before any live run (`AC4Coop_save_backup` pattern / `um backup`); record pre/post hash manifest of save folder and install baseline (`dinput8.dll`, `AC4Coop.*`, `ZZ_AC4Mods*`, `*.forge`) to prove the install is unchanged.
- Real save folder located (2026-12-20, read-only): `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\saves` — 3 files, 54,151 B (`saves.ini` + `1.save`/`2.save`, newest 2026-12-13T00:45:08Z; `saves.ini` slot times match file mtimes). `AC4Coop_save_backup\` is 92 `key0_*_{read,write}.bin` dumps (4,650,867 B), not a save-folder copy. Run harness: `tools\phase1-run.ps1` (`new-run`, `backup-saves`, `manifest -Which pre|post`, `install`, `uninstall`, `status`) + `tools\game-dir-manifest.py` + `tools\freeze-verify.py`; dry-run on synthetic tree 56/56 checks OK. Game-dir `*.forge` sha256 cost measured read-only: 62 files / 26,267,041,952 B / 185.61 s in `sha` mode (card-compliant; `meta` mode also implemented). Freeze manifest verify PASS: 6/6 cards + 5/5 supporting docs.
- No writes to game dir or game launches without explicit user OK; when approved, launch offline SP, record PID, kill by PID (never blanket kill by name), restore from backup if anything changed.
- Plugin loads with exe-sha gate matching `bc11ad79...ab5150`; mismatch -> log and stay inert (no hooks).
- Init that touches the game (hooks/sockets) starts on the first in-world frame, not `DllMain`: launch-chain processes also load the ASI (KB notes). Never mix VA/RVA (image base `0x400000`, no ASLR per KB notes).
- Feature-flag all subsystems in ini; hooks fail safe (if patch/scan fails, log and fall back to polling or disable), never crash the game.
- MVP persistence is our own sidecar state file; never edit `assassin.sav`; never touch retail forge unless the ModPackages path is validated later.
- Game install is modified only by adding our own files (with user OK); prior-art loader/plugin files are read-only references.

## 5. Required Phase 1 reads (before any live run)

1. Co-op source: `D:\AC4-RE\clone-final\repo\` - `README`, `REVIEW`, `known_builds.txt`, `src\dllmain.cpp`, `src\phase1.cpp`, `src\net.cpp`, `src\deref_guard.cpp`, `Hook.cpp`, `pattern_scan.cpp`, `Scimitar\*`, project/build files.
2. universal-modder KB notes: `spawning-a-real-second-player-in-ac4-black-flag-the-working-.md`, `spawning-a-new-character-in-ac4-black-flag-single-player-dea.md`, `coop-ghost-avatar.md`, `coop-two-player-udp-bind-in-the-live-game.md`, `reading-the-player-s-world-transform-and-body-position-in-ac.md`; condensed companion `work\live-proven-kb-notes.md`.
3. Code-RE reports/claims per feature: `reports\SYNTHESIS.md` (e.g. SYN-023, SYN-024, SYN-019, SYN-021, SYN-026), `reports\S-M03.md`, `S-M06.md`, `S-M07.md`, `S-M08.md`, `S-M09.md`, `S-M10.md`, `S-M11.md`, `S-M12.md`, `S-M13.md`, `S-M18.md`, `GAP-REGISTER.md`, matching `claims\claims-*.tsv`.
4. Prior art: suite `overlay.cpp` and `coop_ui\`; map-studio `CLAIMS.md` C74; Community Patches `ModPackages` source; AC4Tweaker docs (reference only).

## 6. User decisions (2026-12-20) - all resolved

- **Offline SP mod only; forget the co-op stuff.** No co-op features in scope; existing `AC4Coop.*` / co-op source in workspace are prior-art/environment reference only and remain untouched.
- **Name confirmed:** `AC4 Living Caribbean`.
- **Install approval given:** OK to install `AC4LivingCaribbean.asi` + ini into the game dir (own files only; prior-art files untouched) and launch offline SP for live probes. Still back up saves + record pre/post hash manifests + kill by PID.
- **Sidecar default approved:** plugin-local `state\` location (`state\` next to our plugin files), configurable in ini.
- **Notification adapter approved default:** use existing overlay prior-art adapter first (suited ImGui/overlay path) if reusable per P5 audit; HUD/Flash only as fallback.
- Phase 1 read summary: the recomposed live-proven facts are in `work\live-proven-kb-notes.md`; remaining reads/cards are in progress by worker.

## 7. Next step

- Phase 1 runner prep done 2026-12-20: freeze verify PASS (6/6 cards + 5/5 docs match `FREEZE-v1.json`), real save folder located (`saves`, 54,151 B), `tools\phase1-run.ps1` harness dry-run PASS (56/56 checks), 8 P1 ini templates in `work\phase1\runs\P1\config\`, forge sha cost 185.61 s. Note: `AC4Coop.armed` is stale (2026-12-08 vs `ArmWindowSec=300`), so co-op may be `inert_unarmed` in P1-1; card says record FAIL/BLOCKED unless re-armed via its launcher with user OK. Probe plugin build still pending (worker in progress) — `install` refuses until `build\AC4LivingCaribbean.asi` exists.
- Phase 1: implement the probe plugin in `src\AC4LivingCaribbean\` to the frozen P1 contract (`oracles\P1-attach-and-events.md` + `oracles\README.md` evidence/journal contract: exe-sha gate refusal, first-in-world-frame attach-only poll, P1-3 hook candidates with byte-verify, census), build x86 v143, then perform the approved live run: verify FREEZE-v1 cards, backup saves (`tools\save-backup.py`), record pre-run manifests, install only `AC4LivingCaribbean.asi` + `AC4LivingCaribbean.ini` into game dir, launch offline SP, run P1 checks (P1-1 attach/multi-ASI, P1-2 mismatch gate, P1-3 candidate, P1-4 census), kill by PID, restore/verify, write `oracles\results\P1.md`.

## 8. PM notes after Phase 1 reads (2026-12-20)

- **Pad-hook naming reconciled:** `PlayerPadManager_GetUnusedPadID` = `sub_744CF0` VA `0x00744CF0`/RVA `0x344CF0` (Code-RE M16-012, matches KB live notes + co-op `phase1.cpp:8440`). `sub_734500` is a separate 3-line pad-slot setter wrapped by co-op as `RegisterPlayer` (M16-013) — not GetUnusedPadID; byte-verify both at P2. (Corrected in PLAN/ARCHITECTURE/live-proven notes/recon.)
- **Installed co-op baseline mismatch:** installed `AC4Coop.asi` is 781,312 B (a newer v2 build with `[Launcher] RequireArm=1`, `AC4Coop.armed` dated 2026-12-08 22:44:21) vs clone-final source snapshots 303,616 B / 305,152 B. P1-1 must record whether co-op is armed/loaded for the same PID; if inert because unarmed, record `coop_state=inert_unarmed`; re-arming via the existing co-op launcher requires user OK (no prior-art edits).
- **Overlay / notification adapter decision:** `AC4Gfx` is not installed and its ImGui+DXGI Present overlay is internal (no exported notice API); `ac4mods_host.h` is panels-only and needs `ZZ_AC4Mods.dll` (not installed). **Chosen P5 adapter = Adapter A:** own in-ASI Dear ImGui 1.92.6 + DXGI Present **notice-only** layer, source-pattern ported from the proven `D:\Work\gh\ac4-black-flag-suite\graphics\src\overlay.cpp` capture path (IAT `0x01E3A618` → factory vt[10] → swapchain vt[8] Present / vt[13] ResizeBuffers; no WNDPROC/DirectInput capture in notice-only mode; SEH-wrapped present; self-disable on exception). Fallbacks: P5b hosted panel (CP + ZZ_AC4Mods) / P5c HUD/Flash statics (unproven) as separately frozen cards before use.
- **Address/name flags for probe byte/IDB verification:** `0x5FAC00` internal `sub_A2D5A0(0,1)` (M12-017) vs KB/co-op `Begin(1,0)` around `Duplicate(0,0)`; `0x40D0C0` TimeOfDay setter binding is prior-art lead only (M18-010; 0 fresh auto_names rows); `dword_4DECBE0` class identity not localized; `0x72B8E0` is the World stream reader (not entity iterator); hunting helper `sub_12DD110` (doc shorthand `0x12DD10`); `ActionFactionStatus 0x01865790` is a candidate auto-name (`vslot_22`) with relation offsets +20/+12 decimal (=+0x14/+0xC).
- **Frozen cards v1** (`2026-12-20T13:20:38Z`, manifest `oracles\FREEZE-v1.json`): P1 `6c7b13b0…`, P2 `82c276bd…`, P3 `c32bf392…`, P4 `5728c0e8…`, P5 `9c18422d…`, P6 `1f78c1c9…` (full hashes in manifest). Never edit frozen card criteria; new version = new file + new freeze manifest.
- **Probe plugin contract:** `oracles\README.md` evidence contract + P1 card ini keys (`AC4LivingCaribbean.ini` next to `.asi`: `[Core] ExpectedExeSha256`, `GateTestMismatch`, `LogDir`; `[Probe] Card`, `P1_1_Enable`, `P1_2_GateMismatch`, `P1_3_Candidate`, `P1_4_Enable`, `AllFeatureSubsystems=0`) + journal fields (`oracle-journal.jsonl`: ts_utc, pid, module, asi_sha256, exe_sha256, card, check, event, outcome + event fields) + plain log `AC4LivingCaribbean_<pid>.log`; evidence under `work\phase1\runs\<run-id>\`; results in `oracles\results\P1.md` (never edit frozen cards).

## 9. Live Phase 1 runs - P1 results (2026-12-20)

- Full evidence and verdict table: `oracles\results\P1.md`. Runs: `work\phase1\runs\{P1-1,P1-2-mismatch,P1-3-event_send,P1-4}`.
- **Plugin build:** `build\AC4LivingCaribbean.asi` 152,576 B sha256 `21b9eca96e9e4532c55c2e08581d802342a41fb081e814a47116ad5cd9854180` (commit `4d2f0b7` tree `8d3e4e8`); only our `.asi` + `.ini` added to game dir; prior-art/exe/coop_ui/62 forges verified unchanged vs `manifest-pre` after every run (75 entries sha256).
- **P1-1 (PID 9804) - BLOCKED (not PASS):** gate MATCH `hooks_installed=0`; `in_world_enter` 14:16:41.635Z (boot/title world `0x28632DC0`) and 14:38:10.157Z (user loaded save); save-world heartbeats `world=0x2D4A2870`/`player=0x3DAC2E20` 14:38:25.246Z->14:41:26.810Z (37 samples ~185 s) then `clean_exit` 14:41:27.274Z (uptime 1,492,719 ms, 294 heartbeats total, `ring_dropped=0`); no crash. Module bases same PID: `AC4Coop.asi 0x51590000`, `AC4LivingCaribbean.asi 0x528F0000`, `DINPUT8.dll 0x53EF0000` (`module-bases.txt`). Co-op `AC4Coop_build_9804.log`: `[BG] verdict=KNOWN ... build trusted`; but `phase1_log_9804.txt`: `[Init] not started by the co-op launcher - inert` (arm file stale vs `RequireArm=1/ArmWindowSec=300`) -> card criterion 4: BLOCKED/FAIL with `coop_state=inert_unarmed`; re-arm via co-op launcher (user OK) + new run needed for PASS.
- **P1-2 (PID 6464 mismatch) - PASS:** journal exactly 3 lines (`module_loaded`, `exe_gate` MISMATCH `sha_expected=000...0`, `sha_actual=bc11...ab5150`, `hooks_installed=0`, `expected_source=mismatch_zero`, `gate_refused{action=inert}`); plain log matches; title/front-end screen 49 s; WM_CLOSE exit <20 s; no crash. Match evidence: `P1-1` gate MATCH `hooks_installed=0` (attach-only hook count) and `P1-3-event_send` gate MATCH `hooks_installed=1` (candidate installed, in-world).
- **P1-3 (PID 24228, candidate `event_send` `0x00A014A0`) - PASS:** `hook_verify` bytes `558bec83ec10` match=1 stolen_len=6; `hook_installed` `e9_trampoline` `installed_hooks=1`; 2,832 `hook_event`s source `0x00A014A0` (14:59:26.922Z->15:03:20.953Z); F9 `scenario_action`s 15:01:53.763Z / 15:01:57.517Z / 15:02:01.192Z (21/22/22 hook_events +/-1 s); `health_crosscheck` source `player_poll` (player `0x3679BC40`, max 125): `105` at 15:01:57.004Z -> `85` at 15:02:00.916Z (20-damage hit; 0.276 s before the 15:02:01.192Z F9 tap) -> regen 86,87,88,89,91,96,101; last event 79.76 s after last action; game closed via WM_CLOSE 15:03:21.089Z within 20 s, no crash, only 1 hook; no `clean_exit` line (detach lock race; end-of-observation accepted). User played the fight and tapped F9 (executor sent no input); user reported rough F9 timing but the 15:02:00.916Z HP-drop sample and 15:02:01.192Z F9 tap are 0.276 s apart.
- **P1-4 (PID 26364) - FAIL:** 5 `census` samples (15:10:33.819Z->15:10:53.925Z, ~5 s apart): `census_hc_count=0` on 5/5 vs `census_entity_list_count` 44,54,54,58,57; `census_9c_classified_count` equals list on 5/5; `id_zero` = list count; `id_roundtrip_fail=0`, `call_fail=0`, `read_errors=0`, `writes=0`; `clean_exit` 15:11:50.578Z (uptime 88,391 ms, `ring_dropped=0`). Samples were also taken in the boot/front-end world (`world=0x2BE4B5C0`, game never loaded into save during sampling) because the plugin's in-world heuristic triggers at boot and the one-shot 5-sample sequence does not reset on world change. Next: reconcile `0x9F0B50` calling convention/registry arg in plugin census path, add world-change-aware sampling; re-freeze a v2 card if procedure changes; rerun P1-4 in a new run (record this FAIL honestly for build 21b9eca9).
- Save folders: the game itself updated `1.save`/`2.save`/`saves.ini` on load/exit; per-run verified pre-run backups remain under each `saves-backup\` (no restore needed; no crash). Our `.asi`+`.ini` remain installed in game dir (currently P1-4 config); remove on user request via `tools\phase1-run.ps1 uninstall -RunId P1-4 -Yes`.

## 2026-12-22 N27a: data audit, first list
- Rule from krys: data first, code only where needed (RULES.md). Audit: work/phase7/DATA-AUDIT-2026-12-22.md.
- N27a (asi d56a7f2c, 963,072 B) = N26c minus 2 installed hooks (player health 0x0115ACC0, hunter spawner 0x013CE110), windowed mode, 4 probe hooks that an ini line could switch on, test commands and options, followers, thread census, key polling, watch-only log lines.
- Offline: sea_sim 1537 checks, 0 failed. Those tests do not cover the two replaced hooks. Not started in the game. play\set still N26c.

## 2026-12-22 N27b: single file
- N27a + cp_module.cpp: the mod is a Community Patches module itself (24013d1d, 964,096 B). module_test 14 checks, 0 failed. Not started in the game. Start file: N27a (older: N26b).
