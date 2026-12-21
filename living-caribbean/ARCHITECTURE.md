# ARCHITECTURE - AC4 Living Caribbean

Status: design scaffold, 2026-12-20. No live probe or build yet; all runtime behavior is UNVERIFIED. Addresses below are **Code-RE verified-binary (static)** candidates only, not live-proven; hook safety, calling convention details, structure layouts and side effects must be confirmed by probe cards P1-P6 in `PLAN.md`.

## 1. Constraints and design rules

- SP offline only; `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`; `AC4BFMP.exe` out of scope.
- Build intel (KB notes, `work\live-proven-kb-notes.md`): x86, image base `0x400000`, no ASLR (RVA = VA - 0x400000; Code-RE addresses are VAs - never mix VA/RVA); loader route identified as Ultimate ASI Loader v9.7.4 x86 as `dinput8.dll` + `plugins\<Mod>.asi`; do first in-world init on first in-world frame, not `DllMain` (launch-chain processes load the ASI).
- exe-sha gate at init: expected sha from config compiled default; mismatch -> log and stay inert (install no hooks).
- Never anti-cheat, DRM, ownership or online bypass; do not patch MP code paths.
- One plugin, working name `AC4LivingCaribbean.asi` (MSVC v143 x86, DynamicLibrary), loaded by existing `dinput8.dll` ASI loader alongside `AC4Coop.asi`; prior-art files read-only.
- Feature flags in `AC4LivingCaribbean.ini`; each subsystem defaults off until its card passes; any init/hook/scan failure logs and disables that system (polling fallback where defined), never crashes the game.
- Fail-safe unhook: install detours only after pattern-scan + expected-byte verification; keep original bytes/trampoline state; unhook/restore on unload/detach where feasible; a hook card FAIL leaves the game untouched.
- Own state never touches retail forge (`*.forge`) unless the ModPackages path is validated in a later phase; never edit `assassin.sav` in MVP (own sidecar state file only).
- Static-first: every address is a candidate until its probe card passes; cite Code-RE claim IDs where known.
- Logging is oracle evidence: timestamped, build sha, module/feature, entity handles, event ids; versioned sidecar schema.

## 2. Component map (shared Director core)

```
                         +-------------------------+
                         |  AC4LivingCaribbean.asi |
                         |  bootstrap + exe-sha    |
                         |  gate + ini config      |
                         +------------+------------+
                                      |
                 +--------------------+--------------------+
                 |             DIRECTOR CORE (shared)         |
                 |  Observer | Actor | AI | World | Contracts |
                 |  Empire state | UI adapter | Persistence  |
                 +----+--------+--------+--------+------+-----+
                      |        |        |        |      |
                 +----v---+ +--v----+ +-v------+ +v-----+ +v-----------+
                 |Observer| | Actor | |AI svc  | |World | |Contracts   |
                 |events, | |spawn/ | |percep- | |notori| |engine (O4) |
                 |damage, | |despawn| |tion,   | |ety,  | |+ Empire    |
                 |death,  | |census,| |guard,  | |fact- | |state (O5)  |
                 |poll    | |templ. | |FightMgr| |ions, | |            |
                 +---+----+ +---+---+ +---+----+ |time, | +-----+------+
                     |          |         |      |region|       |
                     |          |         |      +--+---+       |
                 +---v----------v---------v---------v-----------+------+
                 |      Config | Logging/telemetry (oracle journal)     |
                 |      UI/notification adapter (overlay first)        |
                 |      Persistence (versioned JSON sidecar)           |
                 +------------------------------------------------------+
```

## 3. Module specifications

### 3.1 Observer (event/damage/death taps + polling fallbacks)
- Role: normalized stream of gameplay facts: damage dealt/taken, deaths, kills, escapes/despawn, player-transform samples, contract objective hits, time/region changes.
- Static candidates (UNVERIFIED LIVE): event send wrapper `0x00A014A0` (SYN-024 join from health setter `0x019FB4C0`); messenger dispatch `0x018BA200`/`0x18B9EA0`/`0x18B9FE0`; combat reaction handler `0x0173E190` (calls `Combat_SeamPredicate 0x017106C0`; SYN-023); damage compute `0x0173E7C0`; health funcs `0x019FB4C0`/`0x0115ACC0`/`0x01BFF520`/`0x01BFF530`; event class rows `WitnessEvent`/`FightDamageEvent` in S-M07/S-M11/S-M18.
- Polling fallbacks: HandleContainer census (`0x9F0B50` -> `0xA200D0`/`0xA1C9A0`/`0xA1F160`/`0x9F0AB0`; M03-045), `Entity 0x0984415E` slot 21 `0x5131F0` (component virtual +144 OnAddToWorld), world stream reader `0x72B8E0`; co-op entity census `entity+0x9C` heuristic hint.
- Outputs: typed events to Contracts/Empire/Nemesis/Manhunt + oracle journal.

### 3.2 Actor service (spawn/despawn/identity/templates/entity browser)
- Role: find entities, spawn/despawn actors, assign roles/identity, carry templates (elite stats via `FightSettings`-style data).
- Static candidates (UNVERIFIED LIVE): spawn chain `0x569560` -> manager `dword_2AC1E88` vt+132 factory `0xF72ED0` -> `0x5B06B0` -> owner `0x79C6C0` -> `0x79B8D0` -> build job `0x5C5770` -> `0x46D8E0` -> EntityBuilder `0x5FAC00`; spec ctor/arm/params `0x501D70`/`0x6B0570`/`0x4FEE80`; unspawn `0x79B920`; frame jobs `0x455240`/`0x455310`.
- Classes (static): `SpawningSpecification` ci `0x0275C168` vt `0x01E4A278` size `0x60` factory `0x00504550`; `SpawnCharacterParams` ci `0x02A191A0` size `0xE4`; `SpawnNPCParams` ci `0x02A19260` size `0xE4`; `SpawnPlayerParams` ci `0x02A19200` size `0x100`; `SpawnObjectParams` ci `0x028CA1A8` size `0xA8`; `SpawnShipParams` ci `0x02A4A208` size `0x98`; `SpawnPlayerShipParams` ci `0x028F1078` size `0xA4`; `DominoSpawningSpecification` ci `0x02777170` size `0x64` factory `0x005D2480`.
- Entity browser: HandleContainer `0x9F0B50` -> `0xA200D0`/`0xA1C9A0`/`0xA1F160`/`0x9F0AB0`; census hint from co-op (`entity+0x9C`, heuristic, identity fragile).
- Spawn route decision deferred to Phase 1: read KB live-proven spawn notes + co-op source first; code-re addresses are fallback/confirmation only.
- KB route (condensed in `work\live-proven-kb-notes.md`): live-proven spawn is cached-EntityBuilder second-player clone - `DuplicationManager::Begin(1,0)` `0x00A2D5A0` -> `Duplicate(0,0)` `0x007A3BD0` -> `End()` `0x00A2F320` -> `BuildEntityWithSelector` `0x005FAC00` -> `world->AddEntity` `0x0070E860`; mandatory pad force via `PlayerPadManager::GetUnusedPadID` VA `0x00744CF0`/RVA `0x344CF0` (Code-RE M16-012 `sub_744CF0` matches this VA; adjacent `sub_734500` is the separate 3-line pad-slot setter wrapped by co-op as `RegisterPlayer`, M16-013 — not GetUnusedPadID) or body joins player's gamer and player loses inventory. Chosen different character NOT proven (crowd hosts ignore override; mission/domino spawners honour choice, mission-gated).
- Player/camera read (KB live-proven working): per-frame hook `Ai::UpdateCamera` VA `0x0063BBB0`/RVA `0x23BBB0`; camera manager global `0x02ABE588` -> `+0x4C` -> `+0x68` -> target `+0x50` body pos; camera obj `+0x10` pos, `+0x20` orientation; camera pos globals `0x02ABE530`/`0x02ABE540`; alt-tab unfocus zeroes camera.

### 3.3 AI service (perception/guard/FightManager)
- Role: register spawned actors with perception/guard/fight systems, observe and nudge aggression, patrol state, group joining.
- Static candidates (UNVERIFIED LIVE): `FightManager` lookup `0x71C1F0` (match +2268); frame nodes in `0x006626C0` (`Ai::UpdatePerceptionManager`/`PathManager`/`CoordinatorUpdate`), `0x00663590` (`Ai::AIUpdate`/`NavigationPathingUpdate`/`NavigationSteeringUpdate`/`SpawningManagerUpdate`), `0x00584DB0` (`FakeCrowdUpdate`/`UpdateAIWrapup`); sight `CSLineOfSight 0x0103EC30` -> `0x0103D5A0` -> `0x0103D760` -> `0x01039070` -> `0x0101CAA0` -> stimulus `0x010320C0`/`0x0102DD90`; hearing `0x01340E60`; reaction `0x015B37E0` -> `0x015B6CD0` -> FightParams `0x01340BD0`/`0x01343D30` -> `0x01342F70` -> `StartFight 0x01625330` -> group join `0x01622990`; patrol FSM `0x01C55910`/`0x01C55F40`/`0x01C6F350`/`0x01C6F580`; crowd vt `0x011A1C50`/`0x011B2300`; `CrowdHerder::UpdateStep1 0x019792A0`.
- Fallback: scripted aggro via FightManager/StartFight if perception registration fails (known co-op unproven item).

### 3.4 World service (notoriety, factions, time, region, naval)
- Notoriety/factions static: `dword_4DECBE0`; writers `0x127F100`/`0x1148EE0`; `WorldNotorietyValue(s)` serialisers; `ActionFactionStatus 0x01865790` (relation arrays +0x14/+0xC); `ActionNavalCrew 0x0197B110`; `ActionCrewSong 0x01652370`; `WorldUpgrade` gain `0x108EDB0` -> `0x108EBE0`; hunting `0x1800540` + `dword_4DEEDD0` + `HuntingManagerSaveData 0x12DD10`; `GcLCollectable` deserialiser `0x1A24150`; fleet op `0x9D9DF0` (`FleetProtocol::StartSession_V1`).
- Time/weather static: `TimeOfDayManager` SP ci `0x02746710` / MP ci `0x01901790`; getter `0x409AC0` (`this+0xB4`); setter `0x40D0C0` (24h wrap transition rescan — **binding to TimeOfDayManager is prior-art lead only per M18-010**; fresh auto_names has 0 rows for 0x40D0C0; byte/IDB verify at P4); cache `0x71C160` (`this+2288`, caches type id `"TimeOfDayManager"` per M18-011); globals `dword_27485B8` / `byte_2748604/8` (`0x1002C90`/`0x40AA90`/`0x408C80`).
- Ocean/naval static: ocean height `0x009556B0` (flags +0x12C6/+0x12C7, 2 layers + rogue wave `0x0094ECC0`), layer update `0x0094E320`, plane-vs-wave `0x01C4FDB0`; ship fan-out `0x01CA3C30` (buoyancy `0x01C98EE0` -> ocean `0x009556B0`; driver slots +184/+188); sail motor `0x00FE7870`/`0x00FE7640`/`0x00FE7280`/`0x01726B30`; sail cooldowns `0x01971890`; ship health/damage actions `0x01614CD0`/`0x017F8D70`; `ShipCannonBankComponent` ci `0x02D404B5`; physics frame graph `0x005863D0` -> `0x00569DD0` -> `0x0044C220`, workspace `0x6161E0`, casts `0x6133B0`/`0x6130B0`.
- Region/territory: derive from player transform + world cell/target data (streaming gaps M03-028/M03-040/M03-046/M03-050); no direct world-cell editing in MVP.

### 3.5 Contracts engine (generator, templates, objective state machine, rewards)
- Role: seeded generator + 3-5 templates (assassinate, collect, hunt, ship-sink, etc.); accept/progress/complete/fail/expire; event subscriptions from Observer; target selection via Actor/World services; reward payout via probed economy seams.
- Own state machine in the plugin (do not inject Domino scripts: operator VM/objective chain untraced). Static reference-only candidates: `Domino` singleton `0x02AC08A0` (ctor `0x648130`, embedded `0x47F6D0(this+352)` from `0x47F950`); `DominoScriptDefinition` crc `0xE802B9DA`/ci `0x027BBA78`; `DominoScriptInstance` deser `0x717770`; `PlayAlias 0x161C990` -> `0x648BA0`/`0x5200C0` -> `0x6625D0`; port lookup `0x7DD940`; context API `0x52DFF0`/`0x52C330`; `MissionRoot 0x682530` -> MissionGroup `0xC0576C2D`; `MissionManager 0x621EE0`; `MissionStepDomino 0x521900`; `MissionStateComponent` ctor `0x11769F0`.
- Reward/economy candidates (STATIC): inventory add `0x017F11E0`; `PlayerProgressionManager` ci `0x02919EA0` size `0x5A0`; `EconomicSystemSettings` ci `0x02AAC0C8`; `ShopSettings` `0x01AFACF0` -> `off_2A7D178`; `MoneyComponent` `0x0169E6F0`.
- Combat tunables: `FightSettings` ci `0x02937268` size `0x808` (counter window +1528, slow-mo +1592/+1216/+1220/+1484/+1488/+1596/+1600, double counter +2003/+2006/+2007, input hold +1604, damage bytes +1960/+2029/+2030); `WeaponComponent` `0x02A5E178`; defence `0x0184C9D0` (2/3), `0x01862530`; `WeaponType` enum `0x01310D00`.

### 3.6 Empire state (territory graph, ownership, reactive effects)
- Role: territory nodes (forts/colonies/convoys), ownership, relations, campaign flags; persists in sidecar; applies effects at probed seams (spawn faction, notoriety/faction state, shop/fleet/economy) and exposes read model to panel/Contracts/Nemesis/Manhunt.
- Effects backed by World/Contracts/Actor/AI services; no retail forge writes in MVP; map/panel purely data-driven overlay first.
- Campaign stored in sidecar with schema version; ownership changes journaled for oracle evidence.

### 3.7 UI / notification adapter
- Audit first (P5): reuse existing overlay prior art (suite `overlay.cpp`, `coop_ui\`) vs vanilla Flash/AS2 HUD.
- Vanilla HUD static candidates (UNVERIFIED LIVE): UI event pump `0x45C130`, listener `0x796370`, multicast `0x796470`, dispatcher `dword_2ABEAC4` via `0x450EA0`, enqueue `0x4545A0`/`0x649FE0`; `MenuManager` slots 2/14/23 `0x1037810`/`0x1034AC0`/`0x1030E70`; `HUDModuleComponent` ctor `0x1505D90`/init `0x14F16D0` 64-entry slot table/ticks `0x17F7F00`/`0xFAA350`; embedded Flash/AS2 runtime (both binaries; no Scaleform); `FireData` class `0xAF43CA83`; 0x1C-byte menu requests `0xFF7100`/`0xFA2180`; `localization.lang`.
- MVP plan: notification API (`Notify`, `ShowPanel`) with overlay backend first; HUD/Flash backend only after audit + probe; must not capture/lose game input.

### 3.8 Persistence (own sidecar state file)
- JSON, versioned schema: `schema_version`, `build_sha256`, `save_slot_hint`, `world`, `manhunt` (heat, cooldown, tier), `nemesis` (roster: id, name, title, trait, template, encounters, status), `contracts` (active/seed/history), `empire` (territories, ownership, relations), `settings`, `journal_seq`.
- Write on meaningful event + clean exit (atomic temp+rename); backups of last N; corrupt/truncated -> fallback clean with warning; never write into vanilla save/forge.
- Save-slot association heuristic (P6-3) using static candidates: `SaveGameManager` ctor `0x447990`/bootstrap `0x447DB0`/getter `0x4242C0`/update `0x43DDF0`/`SaveToFile 0x43D1B0`; `assassin.sav` helpers `0x5F20E0`/`0x5FB4B0`/`0x5F3D50`. AC4 save stream byte layout is a known gap -> no AC4 save integration in MVP.

### 3.9 Config and Logging/telemetry
- Config: `AC4LivingCaribbean.ini` (feature flags, probe card toggles, spawn tier tables, sidecar path, log level, expected sha256, overlay settings, durations/caps), defaults safe (probes off except logger).
- Logging: rolling log file + JSONL oracle journal (ts, pid, build sha, feature, event, handle ids, outcome); probe cards assert against journal entries; screenshot paths referenced by oracle results.

## 4. Data-flow diagrams

### 4.1 Wanted: Live Manhunt (first vertical slice)
```
[World: notoriety dword_4DECBE0] --> (Hunter scheduler: heat -> tier/cooldown)
        |                                      |
        |                              (Template: elite FightSettings-style)
        |                                      v
        |                              [Actor: spawn via proven route] --> [AI: perception/guard/FightManager]
        |                                      |                                   |
        |                                      | (stalk -> search -> attack)       |
        |                                      v                                   v
        +<-- [Observer: damage/death/escape] <------------------------------------+
                 |  (update heat, despawn/retire)
                 +--> [UI: warning notice] + [Persistence: heat/cooldown] + [Journal: oracle]
```

### 4.2 Nemesis Captains
```
[Observer: player death / captain escape] --> (Promotion: name, title, trait, template)
        --> [Persistence: roster] --> (Scheduler: ambush/patrol) --> [Actor: spawn veteran]
        --> encounter --> [Observer outcomes] --> (update memory/stats) --(player kill)--> (Retire)
        --> [UI: title/warning card] + [Journal]
```

### 4.3 Infinite Contracts (Rumor Mill)
```
(Generator: seed + world state) --> (Template: assassinate/collect/hunt/ship-sink)
        --> [Contracts engine: objective state machine] --> [Actor/World: targets/spawns]
        --> [Observer events] --> (progress/complete/fail/expire) --> (Rewards: money/inventory/progression)
        --> [UI: contract board/notice] + [Persistence] + [Journal]
```

### 4.4 Empire of the Brotherhood
```
[Policy/Brotherhood actions] + [Observer events] --> (Empire state: territory graph) <--> [Persistence: campaign]
                                                           |  ownership flip
                                                           v
[World service: faction relations, notoriety, shops/fleet/economy, spawns] --> [UI: map panel]
        ^                                                                          |
        +--> effects consumed by Manhunt / Nemesis / Contracts <--------------------+
```

## 5. Hook map (candidate addresses are STATIC / UNVERIFIED LIVE)

| Feature | Needed capability | Candidate verified-static address(es) | Live-proven prior art? | Probe card | Risk / gap (UNVERIFIED) |
|---|---|---|---|---|---|
| All | ASI load + exe-sha gate | existing `dinput8.dll` ASI loader; our `AC4LivingCaribbean.asi` (MSVC v143 x86) | YES: co-op `.asi` loads this way; `ZZ_AC4Mods` ASI host live | P1 | Multi-ASI coexistence with `AC4Coop.asi` untested; second-build offsets unproven |
| All | Per-frame tick + player/camera read | KB live-proven: `Ai::UpdateCamera` VA `0x0063BBB0`/RVA `0x23BBB0` (Code-RE SYN-004 functor `0x63BBB0`); camera manager global `0x02ABE588` -> `+0x4C` -> `+0x68` (target `+0x50` body pos); camera obj `+0x10` pos/`+0x20` orientation; globals `0x02ABE530`/`0x02ABE540`; task registrars `0x00470B00`/`0x00663590` | YES (KB notes live) | P1 | Camera/target offsets are in-progress KB notes; alt-tab unfocus zeroes camera; reconcile with Code-RE static map |
| All | Event/damage/death observation | `0x00A014A0` (event send), `0x018BA200`/`0x18B9EA0`/`0x18B9FE0` (messenger dispatch), `0x0173E190` (combat reaction; calls `Combat_SeamPredicate 0x017106C0`), `0x0173E7C0` (damage compute), `0x019FB4C0`/`0x0115ACC0`/`0x01BFF520`/`0x01BFF530` (health); `WitnessEvent`/`FightDamageEvent` rows S-M07/S-M11/S-M18 | Partial: co-op death lane host->guest and kills host->guest live | P1-3 | Hook safety + event record layout unverified live; SYN-023 maps reaction->dispatch statically |
| All | Entity browser / census / identity | `0x9F0B50` -> `0xA200D0`/`0xA1C9A0`/`0xA1F160`/`0x9F0AB0` (HandleContainer); `0x72B8E0` (world stream reader); Entity `0x0984415E` slot 21 `0x5131F0` (+144 OnAddToWorld); M03-045 | Partial: co-op census role/kind from `entity+0x9C` heuristic | P1-4 | Identity heuristic fragile; iteration/ownership semantics unverified |
| All | Spawn / despawn actor | `0x569560` -> `dword_2AC1E88` vt+132 factory `0xF72ED0` -> `0x5B06B0` -> `0x79C6C0` -> `0x79B8D0` -> `0x5C5770` -> `0x46D8E0` -> `0x5FAC00` (EntityBuilder); `0x501D70`/`0x6B0570`/`0x4FEE80` (spec ctor/arm/params); `0x79B920` (unspawn); `0x455240`/`0x455310` (frame jobs); classes `SpawningSpecification` ci `0x0275C168` vt `0x01E4A278` size `0x60` factory `0x00504550`, `SpawnCharacterParams` ci `0x02A191A0` size `0xE4`, `SpawnNPCParams` ci `0x02A19260` size `0xE4`, `SpawnPlayerParams` ci `0x02A19200` size `0x100`, `SpawnObjectParams` ci `0x028CA1A8` size `0xA8`, `SpawnShipParams` ci `0x02A4A208` size `0x98`, `SpawnPlayerShipParams` ci `0x028F1078` size `0xA4`, `DominoSpawningSpecification` ci `0x02777170` size `0x64` factory `0x005D2480` | Route from KB live-proven spawn notes (read first); co-op source; not proven in our plugin/build | P2 | Despawn cleanup, identity stability, ship spawn, second build unproven |
| Manhunt / Nemesis / Contracts / Empire | AI perception, guard, FightManager | `0x71C1F0` (FightManager lookup, match +2268); frame nodes `0x006626C0`/`0x00663590`/`0x00584DB0`; sight `0x0103EC30` -> `0x0103D5A0` -> `0x0103D760` -> `0x01039070` -> `0x0101CAA0` -> stimulus `0x010320C0`/`0x0102DD90`; hearing `0x01340E60`; reaction `0x015B37E0` -> `0x015B6CD0` -> FightParams `0x01340BD0`/`0x01343D30` -> `0x01342F70` -> `StartFight 0x01625330` -> group join `0x01622990`; patrol FSM `0x01C55910`/`0x01C55F40`/`0x01C6F350`/`0x01C6F580`; crowd vt `0x011A1C50`/`0x011B2300`; `0x019792A0` | NO (co-op ghost perception explicitly unproven) | P3 | Highest risk; fallback scripted FightManager/StartFight aggro |
| Manhunt / Nemesis / Empire | Elite combat templates / weapons | `FightSettings` ci `0x02937268` size `0x808` (offsets seen: counter window +1528, slow-mo +1592/+1216/+1220/+1484/+1488/+1596/+1600, double counter +2003/+2006/+2007, input hold +1604, damage bytes +1960/+2029/+2030); `WeaponComponent 0x02A5E178`; defence `0x0184C9D0` (2/3), `0x01862530`; `WeaponType` enum `0x01310D00` | NO | P2-2 | ~200 offsets read only; applying template to spawned NPC unverified |
| Contracts / Nemesis / Empire | Rewards: money, inventory, progression, shops | inventory add `0x017F11E0`; `PlayerProgressionManager` ci `0x02919EA0` size `0x5A0`; `EconomicSystemSettings` ci `0x02AAC0C8`; `ShopSettings` `0x01AFACF0` -> `off_2A7D178`; `MoneyComponent 0x0169E6F0` | NO | P4 / Phase 4 | Side effects on save/UI unverified; reward payout card needed |
| Manhunt / Nemesis / Empire | Notoriety / heat read-write | `dword_4DECBE0`; writers `0x127F100`/`0x1148EE0`; `WorldNotorietyValue(s)` serialisers; hunting `0x1800540` + `dword_4DEEDD0` + `HuntingManagerSaveData 0x12DD10`; `GcLCollectable` deser `0x1A24150`; fleet op `0x9D9DF0` | NO | P4-1, P4-2 | Direct write vs HUD/vanilla systems unverified; save interaction |
| Empire / Nemesis | Faction relations / crew / upgrades | `ActionFactionStatus 0x01865790` (relation arrays +0x14/+0xC); `ActionNavalCrew 0x0197B110`; `ActionCrewSong 0x01652370`; `WorldUpgrade` gain `0x108EDB0` -> `0x108EBE0` | NO | P4-3 | No live probe; mapping to territory ownership unverified |
| Empire / Manhunt / Nemesis | Time, weather, ocean, ship world state | `TimeOfDayManager` SP ci `0x02746710` / MP ci `0x01901790`; getter `0x409AC0` (`this+0xB4`); setter `0x40D0C0` (24h wrap rescan); cache `0x71C160` (`this+2288`); globals `dword_27485B8`/`byte_2748604/8` (`0x1002C90`/`0x40AA90`/`0x408C80`); ocean `0x009556B0` (flags +0x12C6/+0x12C7, rogue wave `0x0094ECC0`), `0x0094E320`, `0x01C4FDB0`; ship fan-out `0x01CA3C30`, buoyancy `0x01C98EE0`, sail `0x00FE7870`/`0x00FE7640`/`0x00FE7280`/`0x01726B30`, cooldowns `0x01971890`, health/damage actions `0x01614CD0`/`0x017F8D70`, `ShipCannonBankComponent` ci `0x02D404B5`; physics `0x005863D0` -> `0x00569DD0` -> `0x0044C220`, `0x6161E0`, casts `0x6133B0`/`0x6130B0` | NO (co-op ship sync beyond identity unproven) | P4-4 (time); ship sub-card later | Static only; hunter ship / ship-captain spawn high risk -> land-only fallback |
| Contracts | Objective tracking (own state machine; no Domino injection) | Own engine; reference-only statics: Domino `0x02AC08A0` (ctor `0x648130`, `0x47F6D0(this+352)` from `0x47F950`), `DominoScriptDefinition` crc `0xE802B9DA`/ci `0x027BBA78`, `DominoScriptInstance` deser `0x717770`, `PlayAlias 0x161C990` -> `0x648BA0`/`0x5200C0` -> `0x6625D0`, port lookup `0x7DD940`, context `0x52DFF0`/`0x52C330`, `MissionRoot 0x682530` -> MissionGroup `0xC0576C2D`, `MissionManager 0x621EE0`, `MissionStepDomino 0x521900`, `MissionStateComponent` ctor `0x11769F0` | NO; operator VM/objective chain not traced (GAP-REGISTER) | not used in MVP | Domino script injection avoided; event coverage from Observer is the dependency |
| All | HUD warnings, contract board, empire panel | Overlay prior art (suite `overlay.cpp`, `coop_ui\`); HUD statics: `0x45C130` (UI event pump), `0x796370` (listener), `0x796470` (multicast), `dword_2ABEAC4` via `0x450EA0` (dispatcher), `0x4545A0`/`0x649FE0` (enqueue), `MenuManager` slots 2/14/23 `0x1037810`/`0x1034AC0`/`0x1030E70`, `HUDModuleComponent` ctor `0x1505D90`/init `0x14F16D0` 64-slot table/ticks `0x17F7F00`/`0xFAA350`, `FireData` `0xAF43CA83`, 0x1C-byte menu requests `0xFF7100`/`0xFA2180`, `localization.lang`; embedded Flash/AS2 (no Scaleform) | Partial: existing overlay prior art live; HUD/Flash hook unproven | P5 | Audit overlay-first; don't assume HUD path; input capture risk |
| All (later, Empire map changes) | Forge/map override | external Community Patches `ModPackages` (live: changed map cell loaded from Mods forge, added props visible & solid; map-studio CLAIMS.md C74) + `ZZ_AC4Mods` ASI host + `ac4mods_host.h`; vanilla binary has no ModPackage mechanism (M02-020) | YES (ModPackages live-proven) | Not in Phase 1-2; only after validation | Separate path; never touch retail forge directly |
| All | Sidecar persistence + save-slot hint | `SaveGameManager` ctor `0x447990`/bootstrap `0x447DB0`/getter `0x4242C0`/update `0x43DDF0`/`SaveToFile 0x43D1B0`; `assassin.sav` helpers `0x5F20E0`/`0x5FB4B0`/`0x5F3D50` | NO; save stream byte layout explicitly unknown gap | P6 | MVP uses own sidecar only; no AC4 save edits |

## 6. Proven vs unproven (as of recon 2026-12-20)

| Item | Status | Source |
|---|---|---|
| `dinput8.dll` ASI loader + `AC4Coop.asi` in install | LIVE-PROVEN prior art | install files; co-op README |
| UDP P2P transport both directions over VPN ~200 ms | LIVE-PROVEN | co-op README/REVIEW |
| Player puppet render-only mirror (~33 kB/s, avgD ~0.06 m) | LIVE-PROVEN | co-op README/REVIEW |
| Kills host->guest | LIVE-PROVEN (guest->host built, unverified) | co-op README/REVIEW |
| Entity census role/kind from `entity+0x9C` | LIVE-PROVEN heuristic | co-op README/REVIEW |
| Death lane host->guest | LIVE-PROVEN | co-op README/REVIEW |
| Guard perception of the other player (ghost has no perception registration) | UNPROVEN | co-op README/REVIEW |
| Spawning an enemy the guest lacks | UNPROVEN | co-op README/REVIEW |
| Ship sync beyond identity | UNPROVEN | co-op README/REVIEW |
| Second build / relocated offsets | UNPROVEN | co-op README/REVIEW |
| NPC identity | FRAGILE / UNPROVEN | co-op README/REVIEW |
| ModPackages forge override (changed map cell; added props visible & solid) | LIVE-PROVEN | map-studio CLAIMS.md C74, `docs\evidence\*` |
| `ZZ_AC4Mods` ASI host + `ac4mods_host.h` bridge | LIVE-PROVEN stack | recon / suite |
| Overlay prior art (`coop_ui\`, suite `overlay.cpp`) | LIVE-PROVEN prior art | recon / suite |
| Per-frame hook `Ai::UpdateCamera` VA `0x0063BBB0` + camera manager chain (`0x02ABE588` -> `+0x4C` -> `+0x68` -> `+0x50`) | LIVE-PROVEN working (KB notes) | `work\live-proven-kb-notes.md` |
| Ghost avatar crowd-character hijack (vtable `0x01E4CE90`, `0x100` B alloc, UDP pose 20 Hz) | LIVE-PROVEN working (KB notes 2026-10-06) | same |
| Second-player spawn via cached EntityBuilder (`DuplicationManager` + `0x005FAC00` + `world->AddEntity` `0x0070E860`, pad hook) | LIVE-PROVEN (KB notes verified 2026-10-11, two Edwards) | same |
| Spawning a chosen different character / custom-template NPC | UNPROVEN (crowd hosts ignore override; only mission/domino spawners honour choice, mission-gated) | same |
| `FightDamageEvent`/`ShipInfoEvent`/`ShipDamageEvent` as event sources (KB: no listener; Code-RE static handlers exist) | UNPROVEN live; probe targets | same + Code-RE |
| World clock / time of day / HUD | unverified prior art (ScriptEngine only) | same |
| AC4Tweaker 2.3 addresses (1.08 md5 `2058342866688f780c8b34526a65bc35`) | REFERENCE-ONLY; re-verify for our build | `D:\AC4-RE\ac4tweaker\` |
| Code-RE KB (972 claims: 844 VERIFIED-BINARY static, 128 UNVERIFIED, 0 VERIFIED-LIVE) | STATIC ONLY; live safety/behavior UNVERIFIED | `ac4-code-re\reports\SYNTHESIS.md`, `GAP-REGISTER.md` |
| Save stream byte layout | UNKNOWN GAP | `GAP-REGISTER.md` |
| Mission operator VM / objective chain | NOT TRACED GAP | `GAP-REGISTER.md` |
| Vanilla ModPackage mechanism | NEGATIVE (absent in binary) | M02-020 |
| Our plugin `AC4LivingCaribbean.asi` | NOT BUILT / NOT RUN | this scaffold |

## 7. Open architectural gaps (track in `PLAN.md`)

- Live hook safety untested for every Code-RE address; must pass P1-P6 before feature use.
- Static traces vs live gaps: `SYN-023` maps combat reaction -> messenger dispatch; `SYN-024` maps health setter -> event send; naval links `SYN-019`/`SYN-021`/`SYN-026` are static, while `SYN-027`/`SYN-028`/`SYN-029` remain UNPROVEN.
- World streaming/territory data gaps M03-028/M03-040/M03-046/M03-049/M03-050; handle identity heuristic.
- Save layout + mission operator VM gaps -> sidecar persistence, own objective engine.
- MP body parity, save/transition fallbacks, unread numeric tunables (see `reports\GAP-REGISTER.md`).
- Chosen-character/NPC spawn is unproven (only cached-builder second-player clone is live-proven); pad hook `GetUnusedPadID` is mandatory (inventory-loss hazard).
- Moving characters' transforms are overwritten by the movement system; spawned body has no walk skeleton (`c14+0x134 == 0` -> bone mirror no-op); alt-tab unfocus zeroes camera (KB notes).
- Post-Phase-1-reads flags (2026-12-20): installed `AC4Coop.asi` is a newer v2 binary (781,312 B) than the clone-final source snapshot (303,616/305,152 B), `RequireArm=1` with stale arm file → P1-1 must record armed/loaded state; `0x5FAC00` internal `sub_A2D5A0(0,1)` (M12-017) vs KB/co-op `Begin(1,0)` (verify arg order in P2); `dword_4DECBE0` class identity not localized; `0x72B8E0` is the World stream reader, not an entity iterator; hunting helper `sub_12DD110`; `ActionFactionStatus 0x01865790` is a candidate auto-name (`vslot_22`) with relation offsets +20/+12 decimal (=+0x14/+0xC).
