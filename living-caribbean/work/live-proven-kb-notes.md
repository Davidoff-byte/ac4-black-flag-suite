# Live-proven AC4 modding field notes (universal-modder KB) — condensed for Living Caribbean

Source root: `C:\Users\Administrator\universal-modder\knowledge\games\assassin-s-creed-iv-black-flag\`
Notes read: `reading-the-player-s-world-transform-and-body-position-in-ac.md`, `coop-ghost-avatar.md`,
`spawning-a-real-second-player-in-ac4-black-flag-the-working-.md`, `spawning-a-new-character-in-ac4-black-flag-single-player-dea.md`,
`coop-two-player-udp-bind-in-the-live-game.md`; plus `assassin-s-creed\community-modding-toolkit-and-prior-art-across-the-assassin-.md`.
Status tags are the notes' own (working / in-progress / dead-end).

## Target facts (all AC4 notes)
- Steam `AC4BFSP.exe`, **x86**, MD5 `2058342866688F780C8B34526A65BC35`, 45,056,040 B, image base `0x400000`, **no ASLR**; RVA = VA - 0x400000; `.text` file offset = RVA - 0xC00. Matches AC4Tweaker 1.08 md5 and installed exe sha256 `bc11ad79…ab5150`.
- Anti-cheat: none (SP). Ubisoft Connect (`upc.exe`) must run or game silently exits. `AC4BFMP.exe` never run/injected in KB.
- Loader route (live-proven): **Ultimate ASI Loader v9.7.4 x86 as `dinput8.dll`** (32-bit) + `plugins\<Mod>.asi` (+ INI, hot reload). Framework prior art: AC.PatchFix x86 port (SafetyHook + registry + config), AC4Coop VS2022/MSBuild x86 release. A **plugin** loaded as ASI; fixed RVAs preferred over pattern scans.
- **Launch-chain trap:** several AC4 launch-chain processes load the ASI in `DllMain`; do first in-world init on the first in-world frame, not in `DllMain`. `WSAEADDRINUSE`/`10048` came from transient launcher processes; kill only by live PID of `AC4BFSP.exe`.

## Live-proven per-frame hooks / task graph
- `Ai::UpdateCamera` VA `0x0063BBB0` / RVA `0x23BBB0` (first callee `FUN_0063BA70`) — hooked live to read camera/player state each frame.
- AC4Coop hook RVA `0x12FAACD` / VA `0x016FAACD` (Human update).
- Task-graph registrars: engine-frame `FUN_00470B00`, AI-world `FUN_00663590` (matches Code-RE frame-graph builder `0x470B00`, AI node `0x663590`).
- Camera slot accessor `FUN_004EE120`. Camera manager pointer sequence below.

## Player / camera / body read (in-progress working)
- Hook `base+0x23BBB0`; `mgr = *(u32*)(base+0x26BE588)` (VA global `0x02ABE588`); `idx = *(u32*)(mgr+0x130) % 5`.
- Position `mgr+0x90+idx*0x10` (writer `FUN_005062E0`); quaternion `mgr+0xE0+idx*0x10`. Logged pos `(-536.8,281.0,2.8) → (-490.3,358.7,3.3)`, quat `(-0.019,-0.018,0.675,0.738)`.
- Camera pos vec4 globals `0x02ABE530`/`0x02ABE540` (`FUN_0040BEA0`).
- Camera object `camobj = **(u32**)(manager+0x4C)`; `FUN_00417650` writes cam pos; `camobj+0x10` pos, `+0x20` orientation; `camobj+0x68` → camera target object, **`+0x50` = player world body position**.
- `0x26ABE588` is a wrong RVA (null manager, silent). Reflection type names (`EntityActor`, `AnimatedEntityComponent`, `CameraTargetTracker`, `SpawnPlayerParams`) have no xrefs; RTTI partial.
- Full camera→target chain: global `0x02ABE588` → `+0x4C` → `+0x68` → target block; `+0x174` provider, provider `+0x100` quaternion / `+0x110` feet; block `+0x50` smoothed eye copy.

## Ghost avatar (crowd-character hijack; working, 2026-10-06)
- Hijack a **crowd character** and drive from UDP. Authoritative character root node: class vtable `0x01E4CE90`, alloc exactly `0x100` B. Fields: `+0x00` vtable, `+0x04` id, `+0x08` player-only identity-matrix ptr, `+0x10` 4x4 matrix (row 3 `+0x40` feet position), `+0x60` children ptr, `+0x66` child count, `+0x68` handle marker `0x04DD5F8C`, `+0x7C` == `-0.50` humanoid, `+0xC8` per-char obj, `+0xE8` behaviour controller.
- Body filter: `f7c == -0.50` AND children >= 16, exclude within ~2.5 m of player. Player rig 27 parts, crowd 18–20, inactive proxies 1 or 8–14 (never render).
- Per-frame matrix write wins render; yaw by rewriting rows 0/1 as Z-rotation. 72-byte UDP pose packets at 20 Hz, lerp ~0.3/frame, snap >20 m, release on 2 s timeout.
- Verifications: INT3 oracle feet match 0.04 m, +20 m teleport eyeballed, fake-peer circle 2,839/2,839 packets, two-PC Radmin VPN (~105 ms) both bodies + facing.
- Caveats: moving character's transform rewritten by movement system (derived copies snap back); HW write BP on visible pos never fires; fields ≥ `0x100` are neighbour objects; alt-tab unfocus zeroes camera; socket on first in-world frame not `DllMain`. **Not verified:** animation/parkour replication, true model swap (`CharacterSkinsComponent`, `ActionSwapSkin`; `HIJACK_SKIN` only in MP exe).

## Working second-player spawn (Kamzik123 AC4Coop method; verified live 2026-10-11, "two Edwards on the Havana dock")
- `World::GetCurrentWorld()` `0x0054D4D0` → `world->GetPlayer()` `0x0070E810`.
- `selector = *(void**)0x04DEEF90`; `builderHC = *(void**)0x04DEEF94`; `builder = deref(builderHC)`.
- `DuplicationManager::Begin(1,0)` `0x00A2D5A0`; `dupSel = selector->Duplicate(0,0)` `0x007A3BD0`; `DuplicationManager::End()` `0x00A2F320` (always in finally); `builder->BuildEntityWithSelector(&entity, dupSel)` `0x005FAC00`; `world->AddEntity(entity)` `0x0070E860`.
- Builder release/reload: `HandleManager::CreateReference` `0x00A0BE50` → `LoadingThread::AddLoadTask_Callback` `0x00A2A6C0` → `LoadingThread::GetWaitTasks` `0x00A278F0`.
- **Pad hook:** `PlayerPadManager::GetUnusedPadID` VA `0x00744CF0` / RVA `0x344CF0` — while puppet flag set, force empty pad slot; else body enrolls on player's gamer and **player loses inventory**. (Reconciled: Code-RE M16-012 names `GetUnusedPadID = sub_744CF0` at 0x00744CF0, matching KB/co-op; the adjacent `sub_734500` is a separate 3-line pad-slot setter wrapped by co-op as `RegisterPlayer`, M16-013 — not `GetUnusedPadID`. Byte-verify both before hook/call.)
- Live log: `builderID = 0x2C0A3FCE0` (Edward) → `rc=0 entity=0x… added=1` → `pad forced to empty slot 1`.
- Spawned body has no walk skeleton (`c14+0x134 == 0`) → bone mirror silent no-op. Action replication: `SetTargetAction` `0x6625D0`, `GetCurrentAction` `0x666C80`, `SetCurrentActionRatio` `0x652640`, `ActivateCharacterActionSet` `0x651840`, `SimpleAnimBlender<46>` blend tree, `HybridLoco=1`.
- Engine facts: renders only with render record at `Entity+0xB0` (`+0x60` = Visual list appended by `Entity::addVisual` `0x00528300`; `+0xAC` flag high half). Class registry: vtable `+0x14` → descriptor (`+0x0C` name, `+0x18` size, `+0x30` ctor), id = CRC32(name); 1376 classes dumped.
- Spawners: crowd-life hosts ignore character override; **only mission/domino spawners honour chosen character** (mission-gated). Debug "Spawn Dude" posts `NavigationDudeEvent` (type id once, dropped).
- Gotchas: never VA/RVA mix; `Entity::clone` lacks `+0x5C`/`+0xB0` → invisible; `Duplicate` null-derefs outside Begin/End; travel survival unverified.

## Dead ends + AnvilNext spawn system
- Class descriptors CRC32 ids: `Entity` `0x0984415E` (size `0x100`, vtable `0x1E4CE90`), `EntityBuilder` `0x971A842E` (`0xA0`), `EntityGroupBuilder` `0xAADF2263`, `SpawningSpecification` `0xFC668456`, `SpawnNPCParams` `0x94D05600`, `DynamicReference` `0x9F1640AF` (`[u8 flag][u32 lo][u32 hi]`), `ProgressionCharacterSelector` `0x9F1F876B`, `Human` (`0xE30`).
- Spawn chain `SpawningSpecification → SpawnNPCParams → DynamicReference (+ProgressionCharacterSelector)`: loader reads but crowd overrides; `find-or-create(id)` → empty shell → null deref; appearance filled only by loader/deserializer from streamed descriptor; `.forge` edits read live but no retarget (crowd hosts); assets declared → normal render.
- Cheat strings shipped: `Spawn Follow/Fight/Still/RedBall/Ship Dude`, `Change Debug Dude Type`, `Teleport Character`; `NavigationDudeEvent` `0x5B446C0C` no listener; `ShipInfoEvent` same queue.
- Event classes (not actors): only three large fixed allocations — `ShipInfoEvent` (0xDD0), `FightDamageEvent` (0x170), `ShipDamageEvent` (0x160) — deferred event queue (`Channel`) drained every frame, dispatched by type-id lookup. KB found no listener; Code-RE S-M07/S-M11 has static handlers (`0x0173E190` damage reaction etc.) — probe targets.
- Multi-player structure: growable player-object array w/ active index (`-1` = none); session ctor builds 10 embedded player slots; Frida saw append reach 2 at load.
- Set-world-transform cheat path: component holder → interface id `0xD` → can-set(mtx), set-world-transform(mtx), gate, commit; row-major float[16], translation `[12..14]`, `[15]=1` (not called from plugin yet).
- MP `NetPlayer` replication offsets `0x80/0xE8/0x128/0x1F8/0x170`, move-mode `+0x398` = design reference only.
- `.forge` re-serialize Adler-32 init 0; edit binary not ATK XML.

## UDP/co-op proven details (for later sync)
- Two PCs over Radmin VPN: each spawns + animates peer puppet (walk/run matched) after removing `Net::Init()` from `DLL_PROCESS_ATTACH` and initialising once on first in-world frame + `SO_REUSEADDR` before `bind()`; `PeerPort 47801` = `LocalPort`.
- AC4Coop has `DisableSpawns` ambient spawn suppression. No license file (all rights reserved: use method, credit Kamzik123, ask before sharing modified build).
- Not verified: >2 players, long-session stability, packet-loss fidelity.

## ScriptEngine (prior art, separate DLL; unverified here)
- Controls camera, world clock (world stop, slow motion, time of day), DoF/FOV/HUD on Black Flag (UC 1.07) and Rogue (UC 1.1.0); `.scrx` binary; API surface unconfirmed; no first-party source in workspace (`D:\AC4-RE\scriptengine\` artifacts only).

## Coverage of the 4 planned features
- Live-proven already: ASI route + per-frame hook; player read; authoritative node write; spawned rendered second player body from cached EntityBuilder; animation via action replication; class-descriptor naming (1376 classes); RVA oracle; engine set-world-transform path known (not called from plugin yet); camera manager/position read.
- Named but NOT driven/proven: spawning a *chosen different* character (only cached-builder Edward works; mission/domino spawners honour choice); `SetTargetAction`/`SetCurrentActionRatio`/`ActivateCharacterActionSet` from own plugin; `FightDamageEvent`/`ShipInfoEvent`/`ShipDamageEvent` as event sources (no listener in KB; Code-RE has static handler candidates); entity 64-bit id as persistence key (open question); world-clock/time-of-day (only unverified ScriptEngine); HUD (ScriptEngine README only).
- Not mentioned anywhere in KB (start from Code-RE descriptors + live probes): damage/death/kill event detection; guard/AI perception control; notoriety/legend/faction state; weather; UI notification/Flash/HUD injection; persistence/save hooks; ship spawning or ship AI; procedural contracts.

## Key live hazards / rules
- 32-bit loader only (`x64 dinput8` silently won't load). VA/RVA mix is the top bug source.
- Back up saves before any run (`AC4Coop_save_backup` exists in install). Never kill by wildcard/PID-less.
- No anti-cheat; still stay offline SP only, no DRM/ownership bypass, no redistribution of game files/decompiled source.
