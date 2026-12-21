# PLAN - AC4 Living Caribbean

Status: 2026-12-20 — **user decisions recorded in `MODLOG.md` §6** (offline SP only/no co-op features, name confirmed, install+offline-launch approved). **Phase 0 complete (O0-1..O0-4 PASS; P1-P6 frozen v1 at `2026-12-20T13:20:38Z`, `oracles\FREEZE-v1.json`); Phase 1 in progress** (reads done, probe plugin build next). All live items are **planned / not yet run** until their card records a result. Status values: `todo` / `in-progress` / `done`.

User decisions (2026-12-20): offline single-player mod only, no co-op/MP features (existing co-op plugin/source is prior-art reference only, untouched); name **AC4 Living Caribbean**; install of our own `.asi` + ini and offline-SP live launch approved (backup + pre/post hash manifests still mandatory); sidecar default `state\` next to plugin; notification adapter defaults to existing overlay prior-art path per P5 audit.
ID scheme: probe cards `P1`-`P6` (Phase 1 runtime probes); phase/feature oracles `O0`-`O6`.

## Rules (apply to every phase)

1. Static-first: read Code-RE reports/claims + prior-art source/KB before any live probe; every address is UNVERIFIED-LIVE until its probe card passes.
2. Oracle frozen before live run: commit numbered PASS/FAIL cards in `oracles/` before launch; never edit PASS criteria after seeing results (version new cards instead).
3. No checker weakening: FAIL is reported as FAIL; never relax criteria, drop items or retest until it looks green.
4. Back up saves first: `AC4Coop_save_backup` pattern / `um backup`; pre/post hash manifest of saves and game-dir baseline.
5. User OK for our own `.asi`/ini install + offline-SP launches granted 2026-12-20; still back up saves, record pre/post hash manifests, launch offline SP, record PID, kill by PID (never blanket kill by name), leave prior-art install files unchanged.
6. Keep prior-art untouched: `dinput8.dll`, `AC4Coop.*`, `coop_ui\`, `ZZ_AC4Mods*`, Community Patches. Only add our own files (`.asi` + ini) after OK.
7. One variable at a time; crash/abnormal exit -> stop, restore from backup, write the FAIL log.
8. Never anti-cheat/DRM/ownership/online bypass; offline SP only; MP exe out of scope.
9. Cite Code-RE claim IDs where possible (e.g. SYN-023, SYN-024, SYN-019, SYN-021, SYN-026, M03-045, M01-055, M02-020); Code-RE facts are VERIFIED-BINARY (static), 0 VERIFIED-LIVE.

## Phase table

| Phase | Focus | Status | Exit gate |
|---|---|---|---|
| 0 | Setup & lab | done | Docs + oracle template + O0-2 stub build + O0-3 backup tool + O0-4 frozen P1-P6 cards (`FREEZE-v1.json`, `2026-12-20T13:20:38Z`) PASS |
| 1 | Runtime probe pack (frozen cards P1-P6) | in-progress | All P1-P6 cards frozen before first live run; each has PASS/FAIL evidence |
| 2 | Vertical slice: Wanted: Live Manhunt | todo | Phase 2 oracles PASS in live SP |
| 3 | Nemesis Captains | todo | Phase 3 oracles PASS in live SP |
| 4 | Infinite Contracts (Rumor Mill) | todo | Phase 4 oracles PASS in live SP |
| 5 | Empire of the Brotherhood | todo | Phase 5 oracles PASS in live SP |
| 6 | Integration / polish / showcase / packaging / field note | todo | Phase 6 oracles PASS; artifacts archived |

## Phase 0 - Setup & lab (`done` 2026-12-20: O0-1 docs, O0-2 stub build, O0-3 backup tool, O0-4 frozen P1-P6 cards all PASS)
- Goal: lab ready to build our `.asi`, back up/restore, and freeze oracle cards before any live run.
- Tasks:
  - ~~Finish `MODLOG.md` open questions with user~~ done 2026-12-20 (decisions recorded in `MODLOG.md` §6: offline SP only/no co-op features, name confirmed, install+launch OK, sidecar `state\`, overlay-first adapter).
  - Add oracle template + result-log format in `oracles/`; backup/hash-manifest script in `tools/` (planned).
  - x86 v143 DynamicLibrary stub build smoke in `src/` (planned / not yet run).
  - Collect Phase 1 required reads (co-op source, KB notes, Code-RE reports).
- Oracle:
  - O0-1 PASS: docs exist with exact target build facts/paths (done 2026-12-20; this scaffold).
  - O0-2 **PASS** (2026-12-20): x86 v143 stub `.asi` builds via vcvarsall x86 + MSBuild 17.14.60.43110 / cl 19.44.35229 (toolset 14.44.35207, SDK [private address]) — `build\AC4LivingCaribbean.asi` 84,992 B, sha256 `3f6b3325715006ad69c157b463cf2db2728a2e2cc8d51f7c0a28b649de486400`, PE machine `0x14C` DLL PE32, imports KERNEL32.dll only, identical hash across 3 rebuilds (incl. from `C:\`); DllMain-only stub (logs attach/detach to `work\lab\stub-attach.log`, no hooks/game/network), never loaded/installed/run in-game; source `src\AC4LivingCaribbean\` + `build.cmd`; log `work\lab\lab-log.md`.
  - O0-3 **PASS** (2026-12-20): `tools\save-backup.py` (`manifest`/`backup`/`verify`/`restore`, `-Force`/`--force`, exit 0/1, corrupt+missing handling, overlap guards, deterministic sorted JSON) dry-run on synthetic 4-file/425-byte tree under `work\lab\`: 26 steps, 0 unexpected exit codes, 11/11 checks PASS, `DRYRUN: PASS`; tamper (same-size changed 256→256 / missing / extra) → verify exit 1 with detail; restore + re-verify PASS; truncated/missing/bad-schema manifest and tampered backup payload restore refused; transcript `work\lab\dryrun-transcript.txt`; usage `tools\README.md`. No real saves/game dir touched.
  - O0-4 **PASS** (frozen `2026-12-20T13:20:38Z`): `oracles\README.md` + `TEMPLATE.md` + 6 frozen v1 cards + `FREEZE-v1.json`; manifest verified 6/6 cards + 5/5 supporting docs; card sha256: P1 `6c7b13b0786848a3176aa530fc753951b4db1f1177b292e3fcd82b0cbfdad7a9`, P2 `82c276bdd43637c7331fdaf3a82cd72252c1ec5ead3f70e8e5688960c5e8bbba`, P3 `c32bf392d8dde4f0d11f85a7a9ab1823e59f21d51031b6ed5b5227fdb4927caf`, P4 `5728c0e805168f9d7fb67882cfaf87c03ad8375c497ae0910036a77331252b49`, P5 `9c18422d20e51d9b107a7751aa82aa2ca418cbec4353f5b05f724e0920846e64`, P6 `1f78c1c926d738abbd09262ca56ca62fe52117ed681cfea37f0cc4bcb253dd36`; Phase 1 reads `work\phase1\reads-summary.md` + `probe-targets.md`; all results PENDING.
- Inputs: `work\recon-2026-12-20.md`; co-op build files (`D:\AC4-RE\clone-final\repo\`); template `D:\Work\gh\assassins-creed-modding-kit\plugin\`.
- Risks/gaps: naming/open questions unresolved; new `.asi` install needs user OK; template is CMake while co-op uses MSVC v143 x86 - copy co-op layout.

## Phase 1 - Runtime probe pack (frozen v1 cards in `oracles/`; `in-progress` 2026-12-20: Phase 1 reads done, plugin built, P1 live runs done — P2-P6 pending)

- **P1 live results (2026-12-20; full detail + evidence paths in `oracles\results\P1.md`)** — plugin build `AC4LivingCaribbean.asi` 152,576 B sha256 `21b9eca9…54180`; runs `P1-1` (PID 9804), `P1-2-mismatch` (PID 6464), `P1-3-event_send` (PID 24228), `P1-4` (PID 26364):
  - **P1-1 BLOCKED** (`FAIL/BLOCKED` per card criterion 4, `coop_state=inert_unarmed`, not PASS): criteria 1 & 3 PASS (gate MATCH hooks_installed=0; boot-world and save-world `in_world_enter` 14:38:10.157Z; 294 heartbeats; save-world `world=0x2D4A2870`/`player=0x3DAC2E20` 14:38:25.246Z→14:41:26.810Z ≥120 s; `clean_exit` 14:41:27.274Z uptime 1,492,719 ms; no crash). Module bases same PID: `AC4Coop.asi 0x51590000`, `AC4LivingCaribbean.asi 0x528F0000`, `DINPUT8.dll 0x53EF0000` (external capture `module-bases.txt`). Co-op logs `[BG] verdict=KNOWN … build trusted` but `phase1_log_9804.txt`: `[Init] not started by the co-op launcher - inert` (stale arm file). Re-arm via existing co-op launcher (user OK, no prior-art edits) + new run needed for PASS.
  - **P1-2 PASS**: mismatch run journal exactly `module_loaded`, `exe_gate(MISMATCH, sha_expected=000…0, sha_actual=bc11…, hooks_installed=0, expected_source=mismatch_zero)`, `gate_refused(inert)`; no hook/engine-call lines; title/front-end screen 49 s; clean WM_CLOSE exit; match evidence `P1-1` gate MATCH hooks_installed=0 (attach-only hook count) and `P1-3-event_send` gate MATCH hooks_installed=1; prior-art manifest (75 entries incl. 62 forges sha256) unchanged after every run.
  - **P1-3 PASS (candidate `event_send`, `0x00A014A0`)**: `hook_verify` bytes `558bec83ec10` match=1 stolen_len=6; `hook_installed` `e9_trampoline` `installed_hooks=1`; 2,832 `hook_event`s `source=0x00A014A0`; F9 `scenario_action`s 15:01:53.763Z / 15:01:57.517Z / 15:02:01.192Z (21/22/22 hook_events within ±1 s); `health_crosscheck` player_poll max 125 — `player_hp=105` 15:01:57.004Z → `85` 15:02:00.916Z (20-damage hit, 0.276 s before F9 15:02:01.192Z) → regen 86..101; ≥79.8 s no crash after last action; only 1 hook; no `clean_exit` line (detach race; end-of-observation accepted). Deviations in results: user played the fight/F9 (executor sent no input); `scenario_action` check field `P1-1`; health from player service poll not HUD pixels; optional `ActionKeyVK=120` key; witnessed hit used (no kill marker).
  - **P1-4 FAIL**: 5 samples present (`read_errors=0`, `writes=0`, classified==list 44/54/54/58/57) but `census_hc_count=0` on 5/5 vs list 44/54/54/58/57 (`id_zero` = list count; read-only `GetObjectID(0x9F0B50)` returned 0 for all entries; `call_fail=0`, `id_roundtrip_fail=0`); samples also taken in boot/front-end world (`0x2BE4B5C0`) before any save load (one-shot 5-sample sequence not reset on world change). Needs plugin census call-path fix + world-change-aware sampling (+ card v2 if procedure changes) and rerun in a new run.
  - Side effects: our `.asi` + `.ini` (currently P1-4 config) remain installed in game dir (removal on user request only); game itself updated `1.save`/`2.save`/`saves.ini` during launches (pre-run verified backups in each `saves-backup\`); prior-art/exe/coop_ui/forges verified identical to `manifest-pre` after every run.

- **PM notes after Phase 1 reads (2026-12-20):**
  - Pad-hook naming reconciled: `PlayerPadManager_GetUnusedPadID` = `sub_744CF0` VA `0x00744CF0`/RVA `0x344CF0` (Code-RE M16-012, matches KB); `sub_734500` is a separate 3-line pad-slot setter wrapped by co-op as `RegisterPlayer` (M16-013) — not GetUnusedPadID. Byte-verify both before call/hook.
  - Installed `AC4Coop.asi` is a newer v2 binary (781,312 B) than the clone-final source snapshot (303,616/305,152 B); `AC4Coop.ini` has `RequireArm=1`, `AC4Coop.armed` dated 2026-12-08 (stale) → P1-1 must record armed/loaded state; re-arming via the co-op launcher needs user OK (no prior-art edits).
  - Flagged for probe byte/IDB checks: `0x5FAC00` claim M12-017 shows internal `sub_A2D5A0(0,1)` vs KB/co-op `Begin(1,0)` around `Duplicate(0,0)` (verify arg order); `0x40D0C0` TimeOfDay setter binding is prior-art lead only (M18-010); `dword_4DECBE0` class identity not localized (S-M18); `0x72B8E0` is the World stream reader (not an entity iterator); hunting helper is `sub_12DD110` (doc shorthand 0x12DD10); `ActionFactionStatus 0x01865790` is a candidate auto-name (`vslot_22`) with relation offsets +20/+12 decimal (=+0x14/+0xC).
  - P5 adapter chosen from the audit: **Adapter A** — own in-ASI Dear ImGui 1.92.6 + DXGI Present **notice-only** layer, source-pattern ported from the proven `D:\Work\gh\ac4-black-flag-suite\graphics\src\overlay.cpp` capture path (not module reuse; no input capture in notice-only mode); fallbacks P5b hosted panel (needs ZZ_AC4Mods, not installed) / P5c HUD/Flash statics (unproven). `AC4Gfx.asi`/`ZZ_AC4Mods.dll` are not installed; `ac4mods_host.h` is panels-only.
  - Runner prep done (2026-12-20): independent freeze verify PASS (6/6 cards + 5/5 supporting docs); real save dir located `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\save3dmgames` (3 files, 54,151 B); `tools\phase1-run.ps1` (new-run / backup-saves / manifest / install / uninstall / status) + `tools\game-dir-manifest.py` + `tools\freeze-verify.py`, synthetic dry-run 56/56 checks PASS; 8 P1 ini templates in `work\phase1\runs\P1\config\`; forge sha256 cost 62 files / 26,267,041,952 B / 185.61 s (`-ForgeMode sha` default, `meta` optional); `AC4Coop.armed` stale (2026-12-08 vs ArmWindowSec=300) → P1-1 may record `inert_unarmed` (FAIL/BLOCKED) unless re-armed via co-op launcher with user OK. Probe plugin build pending; `install` refuses until `build\AC4LivingCaribbean.asi` exists.
  - Probe-plugin contract = `oracles\README.md` evidence contract + card ini keys/journal events (`AC4LivingCaribbean.ini` next to `.asi`: `[Core] ExpectedExeSha256`, `GateTestMismatch`, `LogDir`; `[Probe] Card`, `P1_*` flags, `AllFeatureSubsystems=0`; journal `oracle-journal.jsonl` + `AC4LivingCaribbean_<pid>.log`). If implementation differs, freeze a v2 card before the live run.
- Goal: prove our plugin attaches safely alongside prior art and establish the primitives all 4 features need.
- Tasks: write cards P1-P6; build probe plugin (logger, exe-sha gate, pattern-scan, feature flags off by default; first in-world frame init, not `DllMain`; image base `0x400000`, no ASLR per KB notes; never mix VA/RVA); get user OK + backup; run cards one at a time; record evidence; annotate gaps.
- Required reads first (also `MODLOG.md` section 5):
  - Co-op source `src\dllmain.cpp`, `phase1.cpp`, `net.cpp`, `deref_guard.cpp`, `Hook.cpp`, `pattern_scan.cpp`, `Scimitar\*`, README/REVIEW/known_builds.txt.
  - KB notes: `spawning-a-real-second-player-in-ac4-black-flag-the-working-.md`, `spawning-a-new-character-in-ac4-black-flag-single-player-dea.md`, `coop-ghost-avatar.md`, `coop-two-player-udp-bind-in-the-live-game.md`, `reading-the-player-s-world-transform-and-body-position-in-ac.md` (condensed companion: `work\live-proven-kb-notes.md`).
  - Code-RE `SYNTHESIS.md`, `S-M03.md`, `S-M07.md`, `S-M09.md`, `S-M10.md`, `S-M11.md`, `S-M12.md`, `S-M13.md`, `S-M18.md`, `GAP-REGISTER.md`, claims TSVs; map-studio CLAIMS.md C74; suite `overlay.cpp`.
- Candidate probe cards (all planned / not yet run; addresses STATIC = Code-RE verified-binary, live safety unverified):
  - **P1 Attach + event observation**
    - P1-1 PASS: `AC4Coop.asi` and `AC4LivingCaribbean.asi` both load via existing `dinput8.dll` ASI loader in offline SP (log lines from both; 2+ min idle in world, no crash).
    - P1-2 PASS: exe-sha gate logs expected/actual sha256 and refuses hooks when mismatch is simulated via config/unit test (no exe edit).
    - P1-3 PASS: event send `0x00A014A0` (SYN-024) observation fires on a witnessed player-damage/kill and records a typed event matching HUD/state; unsafety -> FAIL + polling fallback card.
    - P1-4 PASS: HandleContainer census (`0x9F0B50` -> `0xA200D0`/`0xA1C9A0`/`0xA1F160`/`0x9F0AB0`; M03-045) matches co-op `entity+0x9C` census counts on repeated samples.
  - **P2 Spawn elite actor via proven route**
    - Precondition: KB live-proven spawn notes + co-op source read. Candidates: ctor/arm/params `0x501D70`/`0x6B0570`/`0x4FEE80`; chain `0x569560` -> manager `dword_2AC1E88` vt+132 factory `0xF72ED0` -> `0x5B06B0` -> `0x79C6C0` -> `0x79B8D0` -> `0x5C5770` -> `0x46D8E0` -> EntityBuilder `0x5FAC00`; unspawn `0x79B920`; `SpawningSpecification` ci `0x0275C168` vt `0x01E4A278` size `0x60` factory `0x00504550`; `SpawnNPCParams` ci `0x02A19260` size `0xE4` (all STATIC).
    - KB route note (`work\live-proven-kb-notes.md`): live-proven spawn is cached-EntityBuilder second-player clone - `DuplicationManager::Begin(1,0)` `0x00A2D5A0` -> `selector->Duplicate(0,0)` `0x007A3BD0` -> `DuplicationManager::End()` `0x00A2F320` (always in finally) -> `builder->BuildEntityWithSelector(&entity, dupSel)` `0x005FAC00` -> `world->AddEntity(entity)` `0x0070E860`; force empty pad via `PlayerPadManager::GetUnusedPadID` VA `0x00744CF0`/RVA `0x344CF0` (Code-RE M16-012 `sub_744CF0`; the adjacent `sub_734500` is the 3-line pad-slot setter wrapped by co-op as `RegisterPlayer`, M16-013 — not GetUnusedPadID) or the body enrolls on player's gamer and the player loses inventory. Chosen different character is NOT proven (crowd-life hosts ignore override; only mission/domino spawners honour choice, mission-gated).
    - P2-1 PASS: one extra NPC appears at requested position near player, renders, behaves as an actor; route matches the KB live-proven route (recorded).
    - P2-2 PASS: elite template variant (`FightSettings` ci `0x02937268` size `0x808`, STATIC) is observable without corrupting base game state.
    - P2-3 PASS: 10 spawn/despawn cycles leave census baseline unchanged; no crash.
  - **P3 AI/perception/guard**
    - P3-1 PASS: spawned actor perceives and engages player without manual fight-forcing (candidates STATIC: sight `0x0103EC30`->`0x0103D5A0`->`0x0103D760`->`0x01039070`->`0x0101CAA0`->stimulus `0x010320C0`/`0x0102DD90`; hearing `0x01340E60`; reaction `0x015B37E0`->`0x015B6CD0`->FightParams `0x01340BD0`/`0x01343D30`->`0x01342F70`->`StartFight 0x01625330`->group join `0x01622990`; `FightManager` lookup `0x71C1F0` match +2268).
    - P3-2 PASS: if perception registration fails (co-op unproven ghost perception), scripted aggro via FightManager/StartFight is demonstrated and logged; P3-1 stays recorded FAIL with reason.
    - P3-3 PASS: guard patrol state changes (FSM `0x01C55910`/`0x01C55F40`/`0x01C6F350`/`0x01C6F580`; crowd `0x019792A0`) logged; no crash.
  - **P4 Notoriety + faction + time state read/write**
    - P4-1 PASS: notoriety read at `dword_4DECBE0` (writers `0x127F100`/`0x1148EE0`; STATIC) tracks a witnessed in-game offense and matches HUD.
    - P4-2 PASS: controlled write produces expected in-game reaction and survives save/load; saves intact or restored.
    - P4-3 PASS: faction relation read via `ActionFactionStatus 0x01865790` (+0x14/+0xC) stable; controlled change observable or recorded FAIL+gap.
    - P4-4 PASS: `TimeOfDayManager` (SP ci `0x02746710`; getter `0x409AC0` `this+0xB4`; setter `0x40D0C0` 24h wrap rescan; cache `0x71C160` `this+2288`; globals `dword_27485B8`/`byte_2748604/8` at `0x1002C90`/`0x40AA90`/`0x408C80`; STATIC) round-trips time with visible change.
  - **P5 UI notification path (audit first: existing overlay vs Flash/AS2 HUD)**
    - P5-1 PASS: config-driven notice displays in SP and fades within configured time on the chosen adapter (suite `overlay.cpp`/`coop_ui\` prior art vs HUD candidates: UI event pump `0x45C130`, listener `0x796370`, multicast `0x796470`, dispatcher `dword_2ABEAC4` via `0x450EA0`, enqueue `0x4545A0`/`0x649FE0`, `HUDModuleComponent` ctor `0x1505D90`/init `0x14F16D0` 64-slot table/ticks `0x17F7F00`/`0xFAA350`, `FireData` `0xAF43CA83`, 0x1C-byte menu requests `0xFF7100`/`0xFA2180`, `localization.lang`; STATIC), with screenshot/log path.
    - P5-2 PASS: 20 show/hide cycles do not lose input, crash or leak; fallback adapter documented if first FAIL.
  - **P6 Persistence**
    - P6-1 PASS: versioned JSON sidecar written on event/exit and restored across full game restart, exact round-trip.
    - P6-2 PASS: corrupt/truncated/missing sidecar falls back clean with warning; game unaffected.
    - P6-3 PASS: save-slot association heuristic logged (`SaveGameManager` ctor `0x447990`/bootstrap `0x447DB0`/getter `0x4242C0`/update `0x43DDF0`/`SaveToFile 0x43D1B0`; `assassin.sav` helpers `0x5F20E0`/`0x5FB4B0`/`0x5F3D50`; STATIC); no AC4 save edits (byte layout unknown gap).
    - P6-4 PASS: pre/post hashes of save folder and `*.forge` unchanged by sidecar operation.
- Risks/gaps: all Code-RE addresses static, 0 VERIFIED-LIVE; save layout unknown; operator VM untraced; co-op unproven spawn-for-other/ship-sync/second-build; no ModPackage in vanilla binary (M02-020). KB spawn route only proven for cached-builder second-player clone; spawning a chosen elite NPC is the top P2/Phase 2 risk - fallbacks: reuse clone as enemy actor with AI, or probe mission/domino spec route; pad hook mandatory (inventory-loss hazard).

## Phase 2 - Vertical slice: Wanted: Live Manhunt (`todo`)
- Goal: notoriety-driven hunter scheduler: tailored elite assassin (hunter ship only if ship probe passes) spawns, stalks/searches/attacks, escalates with heat, UI warning; spine reused by Nemesis.
- Tasks: heat model off notoriety (P4); template selection (`FightSettings`-style/`WeaponComponent`); land spawn via proven route (P2); AI perception/guard or scripted aggro fallback (P3); Observer kill/death/escape events (P1); stalk/search state machine; escalation + cooldown; warning UI (P5); sidecar state (P6); tune + cards.
- Oracle:
  - O2-1 PASS: witnessed offense raises notoriety -> within N seconds a tailored hunter spawns at distance and approaches; log shows template + reason.
  - O2-2 PASS: hunter attacks and can damage/kill player or be killed; death removes it.
  - O2-3 PASS: heat escalation changes tier/count; de-escalation stops spawns.
  - O2-4 PASS: warning notification shows once per spawn/offense; no crash.
  - O2-5 PASS: cooldown/heat persists across restart.
  - O2-6 PASS: 15 min live SP run with repeated spawns/despawns: no crash/leak; evidence saved.
- Inputs: P1 results; Code-RE `S-M09.md`/claims-M09, `S-M12.md`/claims-M12, `S-M07.md`/claims-M07, `S-M13.md`/claims-M13, `S-M10.md` (ship), `SYNTHESIS.md` (SYN-023/024/019/021/026); co-op `phase1.cpp` + suite `overlay.cpp`; KB notes.
- Risks/gaps: perception of spawned actor may fail -> scripted aggro fallback; hunter ship spawn unproven -> land-only MVP; NPC identity fragile.

## Phase 3 - Nemesis Captains (`todo`)
- Goal: persistent procedurally promoted land + ship captains who remember encounters; titles, traits, elite templates; ambush/patrol; retire on player kill.
- Tasks: promotion triggers from Observer (defeats you / escapes); roster schema (name/title/trait/template/encounters/state); memory-driven stats/behavior; ambush/patrol scheduling via spawn route; reappearance; retirement; notifications; persistence; cards.
- Oracle:
  - O3-1 PASS: captain that defeats player or escapes is promoted with generated name/title/trait and recorded in sidecar.
  - O3-2 PASS: promoted captain reappears later with remembered trait and modified stats.
  - O3-3 PASS: player kill retires captain; no further spawn.
  - O3-4 PASS: roster survives restart; corrupt sidecar fallback clean.
  - O3-5 PASS: 15 min ambush/patrol cycle no crash/leak.
  - O3-6 PASS: ship captain variant only if ship path proven, else recorded FAIL/gap (land-only).
- Inputs: Phase 2 build; Code-RE `S-M07.md`, `S-M09.md`, `S-M10.md`, `S-M12.md`, `S-M18.md` + claims, `GAP-REGISTER.md`; co-op entity census (`entity+0x9C`); KB spawn notes; map-studio CLAIMS.md C74 only if forge edits considered.
- Risks/gaps: ship sync beyond identity unproven; NPC identity fragile; save-slot heuristic approximate; no AC4 save integration.

## Phase 4 - Infinite Contracts (Rumor Mill) (`todo`)
- Goal: procedural contract generator + 3-5 templates (assassinate/collect/hunt/ship-sink etc.) using world targets/spawns; event-driven objective tracking; reward payout; contract board/notification.
- Tasks: seeded generator; 3-5 templates within probed capabilities; target selection from census/world; objective state machine subscribed to Observer events; reward payout via probed economy/inventory seams; board/notification UI; accept/expire/fail; persistence; cards.
- Oracle:
  - O4-1 PASS: generator yields N valid contracts for a fixed seed (no duplicate/invalid targets).
  - O4-2 PASS: accepting registers objectives; progress updates from live events.
  - O4-3 PASS: completion pays reward with observable in-game change (money/inventory/shop).
  - O4-4 PASS: fail/expiry cleans target/objective state.
  - O4-5 PASS: board/notification shows contract text and survives reload.
  - O4-6 PASS: 30 min multi-contract live run no crash; sidecar consistent.
- Inputs: Code-RE `S-M07.md`, `S-M08.md` (inventory add `0x017F11E0`, `PlayerProgressionManager` ci `0x02919EA0` size `0x5A0`, `MoneyComponent` `0x0169E6F0`, `ShopSettings` `0x01AFACF0`->`off_2A7D178`; STATIC), `S-M09.md`, `S-M10.md`, `S-M11.md` (Domino not used: operator VM gap), `S-M12.md`, `S-M13.md`, `GAP-REGISTER.md`.
- Risks/gaps: objective chain/operator VM untraced -> own state machine, no Domino injection; reward addresses unverified; ship-sink depends on ship probes; collect depends on inventory grant probe.

## Phase 5 - Empire of the Brotherhood (`todo`)
- Goal: living faction control map: forts/colonies/convoys flip ownership; relations, notoriety, spawns, shops/fleet/economy react; UI map/panel; persistent campaign.
- Tasks: territory graph + ownership model; flip sources (actions/events; probe candidate seams); faction relations/notoriety integration (P4); reactive effects (at least two: spawn faction/guards, shop/economy/fleet, convoy/fort); map panel UI (audit overlay vs HUD); persistent campaign; cards.
- Oracle:
  - O5-1 PASS: territory graph loads/saves, shows N territories with ownership.
  - O5-2 PASS: qualifying live action flips ownership and persists across restart.
  - O5-3 PASS: faction/notoriety reaction observable in game or via validated state write without save corruption.
  - O5-4 PASS: at least two reactive effects measurably change (e.g. spawn faction, shop/fleet/economy).
  - O5-5 PASS: panel opens/closes without input loss and shows live ownership.
  - O5-6 PASS: 20 min campaign session no crash/leak.
  - O5-7 PASS: sidecar never modifies vanilla save/retail forge (hash check); no ModPackages write without separate validated path.
- Inputs: Code-RE `S-M07.md`, `S-M08.md`, `S-M09.md`, `S-M10.md`, `S-M11.md`, `S-M06.md`, `S-M13.md`, `GAP-REGISTER.md`; `ActionFactionStatus 0x01865790`, `ActionNavalCrew 0x0197B110`, `WorldUpgrade` (`0x108EDB0`->`0x108EBE0`), `0x9D9DF0` STATIC; map-studio CLAIMS.md C74/evidence, Community Patches `ModPackages`, AC4Tweaker reference, suite overlay.
- Risks/gaps: world streaming gaps (M03-028/M03-040/M03-046/M03-049/M03-050); ownership writes may affect save/stream; no ModPackage in vanilla binary (M02-020); fallback: ownership in sidecar applied via validated spawn/economy seams.

## Phase 6 - Integration / polish / showcase / packaging / field note (`todo`)
- Goal: one feature-flagged build, regression + soak, docs, packaging, showcase clip, field note.
- Tasks: merge features behind ini flags; perf/leak soak; full regression card pass; install/restore instructions; showcase video; archive logs/screenshots; write field notes + open PR (per share-field-notes, after user OK); fold KB notes.
- Oracle:
  - O6-1 PASS: all Phase 2-5 regression oracles PASS on one build.
  - O6-2 PASS: 30 min soak with all features enabled, clean log, no crash, memory/FPS within agreed budget.
  - O6-3 PASS: fresh-install instructions reproduce from clean backup.
  - O6-4 PASS: uninstall/restore returns install to hash manifest and saves intact.
  - O6-5 PASS: showcase clip + field note committed/archived.
- Inputs: all prior phases; `MODLOG.md` open questions resolved; user approval for any game-dir change/launch.
- Risks/gaps: unresolved earlier gaps must be listed explicitly as known limitations; scope creep.
