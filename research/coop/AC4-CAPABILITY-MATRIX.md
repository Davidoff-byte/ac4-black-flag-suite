# AC4 Black Flag — Capability Matrix

*What we can actually build, given the full RE corpus. Ranked by novelty × feasibility, with a PASS/FAIL
oracle per idea. Written 2026-10-17.*

> **Rule (AGENTS.md):** no offset, vtable, field or signature ships until it is decompile-verified against
> the binary (`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe`, IDA `.i64`
> present) and confirmed by a live probe. Every row below states its confidence.

## Legend

- **Confidence**: `[V]` decompile-verified **and** live-probed · `[D]` decompile-verified only (strings /
  function presence / call-edges) · `[P]` proposed — unverified, hypothesis to test.
- **Effort**: `S` ≤ a day · `M` days · `L` weeks · `XL` months.
- **Uniqueness**: higher = fewer/no people can do it (our corpus is the moat).
- **Oracle**: the automated/reproducible signal that decides PASS or FAIL **without human opinion**.

## Corpus & verification assets

| Asset | Detail |
|---|---|
| `bf4_re\sp_src` | AC4BFSP.exe — 134,020 fns, 12,845 strings, 361,841 edges (gamedb-indexed) |
| `bf4_re\mp_src` | AC4BFMP.exe — 106,269 fns, 15,463 strings, 283,506 edges (indexed) |
| `ac4-decomp\` | 128,343 per-function `.c` |
| IDA | `AC4BFSP.exe.i64` (450 MB) — live decompile/probe target |
| Ghidra | `ghidra-bf\AC4BFMP.rep`, `ghidra-bf4sp\BF4SP.rep` |
| Live mod install | `AC4Coop.asi` + `dinput8.dll` ASI loader already in the game root |
| Oracle harness | `bf-coop\tools\verify_rvas.py` (byte-verifies engine RVAs; 8/8 PASS currently) |

> 99.3% of functions are `FUN_xxxxxxxx` (stripped). ~850–1030 assert/log **string literals carry qualified
> names** (`::Ai::Mission::MissionManager::Update`) — usable to label a `FUN_*` **by xref**, which is
> inference and must be confirmed before use.

---

## A. Netplay (highest uniqueness — our decompiled MP binary is the moat)

| # | Idea | RE basis | Oracle (PASS/FAIL) | Effort | Nexus gap | Main blocker |
|---|---|---|---|---|---|---|
| A1 | **SP co-op campaign** | [V/P] Netcode (UDP P2P, 20 Hz) done two machines; puppet spawn renders a 2nd Edward; guard mirror self-tested; ship-hull mirror two machines; action replication `SetTargetAction 0x6625D0`; MP `M2R_ReplicateEnter/ExitCustomActionState` as the scheme reference | Two machines: guest sees host's puppet + guards at **matching world positions** (delta < threshold) for N minutes with no desync; scripted walk/kill log matches | XL | **100%** (none) | Combat depth (pad-state struct unpinned), world-object replication, mission/save sync |
| A2 | **MP private/dedicated servers** | [D] MP exe ships own **UDP + PRUDP transport** (`OnlineCore/Transport/PRUDP`), RDV middleware, `ubiServices` websocket, `gamenet/replication/netproxy.cpp`; session natives `createLobbySession`, `WaitToJoinLobbySession`; `MATCHMAKING_START/UPDATE/LAUNCH` | Two clients connect to a self-hosted endpoint and finish a match with identical scoreboard; winsock trace shows traffic to **our** host, not Ubisoft | XL | 100% | RDV matchmaking / address-book / login layer must be replaced (spike `JobBackEndServicesLoginRDV::ConnectEndPoint`, `mp_src/part_00193.c:31046`) |
| A3 | **LAN / direct-connect** | [D] subset of A2 (`prudp:/address=`) | Direct-IP connect, no RDV login, session join succeeds | L | 100% | Same as A2, narrower scope |
| A4 | **Ship-passenger co-op** | [V] `ShipPassenger` mode built (peer puppet on local deck) | Guest puppet stands on host's deck while host sails; pitch/roll tracks within tolerance | S | 100% | — (already prototyped) |
| A5 | **Spectator / replay of peer** | [P] world-tick + camera control [V] from ScriptEngine | Second client renders peer's view from host snapshot stream | L | 100% | Needs full state replication (superset of A1) |

## B. Content injection ("what CAN we do" — the ceiling-break)

| # | Idea | RE basis | Oracle (PASS/FAIL) | Effort | Nexus gap | Main blocker |
|---|---|---|---|---|---|---|
| B1 | **Scripted new encounters / ambush generator** | [D] `Ai::Mission::MissionManager::Update 0x633480` (part_00025.c:12146), trigger/condition entry `FUN_00623aa0`; MissionStep/Condition save vocabulary | Load a custom encounter def, trigger fires in-game, spawned enemies attack; deterministic replay of the trigger | L | **0** (no new-mission mods exist) | Objective/spawn API is stripped — must map callees; entity-injection runtime limits (see B2) |
| B2 | **"Spawn anything" sandbox** | [V] spawn route proven live (`World::GetPlayer 0x30E810` → `EntityBuilder::BuildEntityWithSelector 0x1FAC00` → `World::AddEntity 0x30E860`); pad fix `0x344CF0` | Menu spawns N entities of a chosen archetype at the crosshair; all render + persist 60 s without crash | M | 0 | **Specific** template ids are runtime-only (B5); works with archetypes the loader already has |
| B3 | **Custom objective markers / HUD for new content** | [D] `MARKER_ADD`/`MARKER_REMOVE`/`PLAYER_MARKER_ADD` (part_00133.c:10712, part_00139.c:9890); script table `placeCustomMarker` (part_00171.c:9118) | Add a marker via hooked op; in-game HUD shows it at the world position; remove clears it | M | 0 | Payload 0x28B layout to map |
| B4 | **Data-driven mission framework** | [P] Mission save-data vocabulary exists (`MissionSaveData`, `MissionStepSaveData`, `OBJECTIVE_START/STOP` strings) | Author a mission in data → it runs end-to-end (start → objects → complete) with logged step transitions | XL | 0 | Deep; depends on B1+B2 |
| B5 | **Specific branded NPC / boss spawn** | [V] dead end | Spawn "a Spanish officer of type X" reliably | XL | 0 | **BLOCKED** — template id absent from all 62 forges + 274M CRC tests; visual list only filled by stream loader |
| B6 | **Rideable / tameable animals & mounts** | [P] entity spawn [V]; animal archetypes present | Mount an animal and control it; player position follows mount transform | M | 0 | Mount/ride controller semantics unverified |
| B7 | **Fleet / large-scale naval battle spawner** | [P] ship structs [V]; spawn route [V] | Spawn M hostile ships; all sail, fire, take damage; performance within budget | L | 0 | Ship AI + combat replication |
| B8 | **Crowd / ambient-life density control** | [D] crowd ctl `vt 0x026E34D8`; `CrowdHerder` absent by name; `SpawningManagerUpdate 0x70e800`/`0x455310` | Density knob changes visible crowd count; frame time stays under cap | M | 0 | Crowd anim not transplantable (mapped, not proven drivable) |
| B9 | **Weather & time-of-day scripting** | [D] `TimeOfDayManager` acquired via `FUN_00a1c970` (part_00036.c:12604); MP `S2C_NotifySetTimeOfDay`; `SeasonWeatherSaveData` | Script sets time to dusk + a storm; sky/lighting/wind change and persist | S–M | **0** | No `SetTimeOfDay`/`SetWeather` setter by string — must find the script binding |
| B10 | **Brand-new maps** | [V] forge format mapped, re-import **same-size only** | Replace a map zone with new geometry that loads | XL | 0 | **BLOCKED** — forge offset table not rewritten on re-import |

## C. Characters & assets

| # | Idea | RE basis | Oracle (PASS/FAIL) | Effort | Nexus gap | Main blocker |
|---|---|---|---|---|---|---|
| C1 | **Playable any character** | [V] puppet spawn + action replication; pose override injection [P] | Spawn a copy of character X, take control, parkour/fight as X | M | Partial (ships/outfits only) | Player-action state ownership (`+0x8D4..+0x8E4`) |
| C2 | **Outfit additions (not just replacements)** | [V] forge pipeline (`tools\ac4_forge.py`, v26/v27) | New outfit selectable **alongside** existing ones (not overwriting) | L | High (all Nexus outfit mods replace) | UI/menu list is fixed-size; needs list extension |
| C3 | **Weapon/pistol additions** | [P] AC4 Tweaker already unlocks (replacement) | Add a weapon to the roster without removing another | L | Medium | Same fixed-roster problem as C2 |
| C4 | **Proper HD texture pack** | [V] ResoRep proxy method (render-API detail **conflicting** — AC4 ships D3D11; a d3d9 proxy claim is unverified) | Pack installs and swaps textures via proxy; visual diff passes | M | High (thin, painful today) | Proxy collides with ReShade/DXVK |
| C5 | **Custom animations / new parkour moves** | [P] pose-override: detour `FUN_00769420` (rewrite LOCAL `+0x134`) or `FUN_0075d700` (rewrite WORLD `+0x138` at renderer read); do **not** write WORLD before `FUN_0042b970` | Injected clip plays on the player; blend tree stays stable; no crash | L | 0 | Skeleton/pose buffer semantics partly UNKNOWN (ANIM-PIPELINE §6) |
| C6 | **New mesh import** | [P] mesh/skeleton/texture format mapped (`RE\09`) | A new mesh renders in a forge slot | XL | 0 | Same-size reimport + format edge cases |

## D. Gameplay systems

| # | Idea | RE basis | Oracle (PASS/FAIL) | Effort | Nexus gap | Main blocker |
|---|---|---|---|---|---|---|
| D1 | **Stealth / AI-behaviour overhaul** | [D] `Ai::MissionManager`, detection + FOV/vision strings; Steam guide confirms AI behaviour is moddable | New detection parameters change guard reaction distance measurably in a scripted scene | L | 0 (no AI mods) | Detection scalars not yet located |
| D2 | **Naval combat overhaul / drive any ship** | [V] ship vt `0x01E4A128`, HP `GcLShip+0xD0` / max `+0xB4` (CRC-named 2026-11-16, reflection dump; the old `*(*(ship+0x5C)+0x84)` is dead - it regenerates +6/tick), type enum (Gun Boat→Man O' War), ship list `[mgr+0x3E8]` stride 0xD0 | Player drives ship type T; HP read/write changes marth on hit/repair | L | Ships is the #1 category | Sail/mast second transform path (blocks full render override) |
| D3 | **Difficulty / NG+ / scaling** | [P] combat + health `CSrvNPCHealth` [V] | Difficulty multiplier changes enemy damage/HP in a scripted fight | M–L | 1 stale mod | Balance values not mapped |
| D4 | **Economy / loot / resources** | [P] | Hotel/resources scale as scripted | M | 0 | Money/inventory structures unmapped |
| D5 | **Hardcore / survival mode** (no HUD, limited heals) | [V] HUD toggle (ScriptEngine), health [V] | Enabling the mode removes HUD + caps health regen; verified in-session | M | 0 | Needs a settings surface (E1) |

## E. Presentation & performance

| # | Idea | RE basis | Oracle (PASS/FAIL) | Effort | Nexus gap | Main blocker |
|---|---|---|---|---|---|---|
| E1 | **Engine settings menu (LOD/DoF/MoB/CA/FOV/shadows)** | [V] settings singleton `DAT_02abe4c8` (+0x08 AA, +0x14 EnvQuality, +0x38 Shadow, +0xf0 VSync, +0xf1 MoB, +0xf2 VolFog); LOD `FUN_0079BD30`; DoF `FUN_0040C0D0`; CA id `0xef8`; FOV `FUN_005B25A0`; hidden ShadowQuality 5/6 accepted | Toggle each in the menu; the renderer state changes and is visibly/measurably different | M | Nexus = patched exes + ReShade only | M1/M2 **built but never in-game verified**; CA not statically resolvable (heap registry) |
| E2 | **SSAA / resolution scale** | [V] needs `CreateSwapChain`/`ResizeBuffers` hook (no engine knob exists) | Enabling SSAA changes rendered resolution; IQ improves; no crash | M | Partial | Swapchain hook stability |
| E3 | **FPS-cap unlock / frame pacing** | [D] frame pacer `FUN_00834510`; Nexus 240 FPS patch proves demand | Cap set to N; measured FPS respects it | S | Popular (patched exe) | Physics coupling above 60 may misbehave |
| E4 | **Frame-drop / stutter fix** | [D] | 99th-percentile frame time improves on a scripted route | M | Popular (590) | Root cause (streaming?) not yet RC'd |
| E5 | **Photo mode / freecam / replay** | [V] free cam + world stop + slow-mo (ScriptEngine camera tool) | Enter photo mode, move camera freely, capture; world frozen | S | Exists (ScriptEngine) | — (prior art) |
| E6 | **Colour grading / LUT control** | [D] colour correction exposed by camera tool | LUT toggle visibly changes grade | S | ReShade does it | Engine-side LUT path |
| E7 | **VR mode** | [P] **D3D11** AnvilNext (corrected — see perf note); VR analysis prior art exists in workspace | Head tracking + stereo render, no nausea-level judder | XL | 0 | 32-bit D3D11 + deferred pipeline; very high risk |

## F. Tooling (multipliers)

| # | Idea | RE basis | Oracle | Effort | Nexus gap | Main blocker |
|---|---|---|---|---|---|---|
| F1 | **Forge injector / mod manager** | [V] `tools\ac4_forge.py`, AnvilToolkit present | Install a mod pack → data changes → uninstall restores | M | AnvilToolkit exists (1.8k) | Same-size reimport limits |
| F2 | **Live offset verifier / oracle harness** | [V] `tools\verify_rvas.py` 8/8 PASS | Every shipped RVA byte-verified in CI; a tampered checker fails | S | 0 | — (extend) |
| F3 | **Save editor** | [P] save format unmapped | Edit a value in save → loads in-game | M | Save files exist (564) | Format RE |
| F4 | **Cheat/trainer menu** | [V] in-engine cheat/debug menu strings (`Cheat Debug Menu`, ghost/debug menus) | Menu opens, cheats apply | S | AC4Tools exists | — |
| F5 | **Mission/script modding kit** | [P] wraps B1–B4 | Third party authors a mission with the kit and it runs | XL | 0 | Depends on B4 |

---

## Ranked shortlist (novelty × feasibility)

1. **A1 SP co-op** — highest realized value, already ~60% shaped, unique.
2. **B1/B2 content injection** — the single biggest ceiling-break; shares A1's hooks.
3. **E1+E3+E6 engine menu / perf** — fast, high Nexus demand, low risk.
4. **B9 weather/TOD** — tiny effort, zero competitors, big "wow".
5. **D2 ships** — highest-demand category, done with real additions.
6. **A2 MP private servers** — biggest headline, gated on the RDV spike.
7. **C2 outfit *additions*** — high demand, medium risk (fixed roster list).
8. **D1 stealth/AI overhaul** — zero competition, medium research.

## Do-not-promise (blocked, evidence-backed)

- New maps (forge same-size re-import).
- Specific branded NPC spawn (runtime-only template id).
- Full ship sync incl. masts/sails (second transform path).
- Adding (vs replacing) outfits/weapons at scale (fixed-size rosters) — until the list is extended.
