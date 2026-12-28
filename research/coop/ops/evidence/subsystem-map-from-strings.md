# Subsystem map from strings — AC4BFSP.exe vs AC4BFMP.exe

**Date:** 2026-11-10 · **Tier:** @medium · **Script:** `ops/tools/strings_subsystem_map.py`
**Raw artifacts:** `ops/evidence/_strings/` (`paths_{sp,mp}.tsv`, `dirs_{sp,mp}.tsv`, `tree{1,2,3}_{sp,mp}.tsv`,
`diff.txt`, `classes_{sp,mp}.json`, `allstrings_{sp,mp}.txt`)

**Question asked:** do the binaries name engine subsystems the way the MP build named
`scimitar\engine\gamenet\replication\netproxy.cpp`? Answer, up front: **yes, but far more thinly than hoped, and
almost entirely in the MP build.** The MP strings also expose a whole protocol alphabet (`S2C_*`, `C2S_*`,
`M2R_*`) and the player-slot asserts — that is the real prize here, not the directory tree.

---

## 0. Method — and exactly what it can miss

| Item | Value |
|---|---|
| Files read | `D:\Games\Assassins's Creed 4 - Black Flag\AC4BFSP.exe` (45,123,288 B), `...\AC4BFMP.exe` (30,242,720 B) — opened **`'rb'`, read-only**. Nothing written to the install. |
| Extraction | every run of ≥5 printable ASCII bytes, **plus** UTF-16LE runs of the same — 40,899 distinct strings (SP), 42,853 (MP) |
| Path regex | `(dir\\)+name.(cpp|cxx|cc|hpp|hxx|h|inl|c)`, case-insensitive; `..`/`.` segments stripped; depot prefixes cut at the first anchor segment in `{scimitar, external, techgroup}` so `work\acga\pcdlc\source\scimitar\...` and `c:\work\wks\ac4_mp\acga_code\official\main_pc\source\scimitar\...` collapse to one key |
| Case sensitivity | **all substring census and all class extraction is case-insensitive** (`bytes.lower()` / `re.IGNORECASE`). A case-sensitivity miss is ruled out for the counts below. The one place literal case is preserved is the quoted `dirs_*.tsv` columns, which is why `scimitar\online\fleet` appears lower-case (that is how the string is stored). |
| Raw census cross-check | `scimitar` 42× SP / 20× MP; `\engine\` 102× SP (most are OpenSSL `crypto\engine`, not engine code) / 113× MP; `.cpp` 549× SP / 976× MP |

**What this method cannot see (state it, don't paper over it):**

1. A path whose *directory* contains a space or a non-`[\w.-]` character is not matched.
2. A **bare filename with no directory** — e.g. `hkpWorld.cpp`, `nb_celp.c` — is dropped by the regex because it
   requires a separator. There are hundreds of these (Havok especially). They add no subsystem information that the
   pathed copies do not already give, but the count of "paths" below is a lower bound on `.cpp` occurrences.
3. Assert strings compiled out of a release build are simply not there. This is the dominant limitation and it is
   *the* finding (see §1).
4. Strings are data, not code. A name proves the *source tree* had a subsystem; it does not prove the code
   survived linking, and it says nothing about behaviour. Every entry below is a **lead**, not a fact about runtime.

---

## 1. Headline findings

1. **The SP build's own assert/source-path surface is nearly stripped.** 476 distinct source paths exist in
   `AC4BFSP.exe`, but **424 of them are third-party** (OpenSSL, Ubisoft OnlineSDK/RendezVous, UbiServices) and
   13 directories' worth are Havok 2011_3_1. Only **33 distinct `scimitar\...` source paths** survive — 29 of them
   under `online\` (fleet, commerce, DDL types), and one each in `engine\textengine`, `graphic\common`,
   `system\containers`, `online\unlockables` and `assassin2\ai\...\homestead\minigame`.
   **No SP source path names a gameplay subsystem such as naval, mission, entity, AI perception, animation, HUD,
   markers or scripting.** That is a *negative about SP's string surface*, not about the engine — see the
   METHOD/COVERED/NAMES block in §5. (Sounds are named only as containers — `.bnk`, `.wem` — and save only by the
   string `::Debug::PreCheatSaveGame`; neither is a source path.)
2. **The MP build does name engine subsystems, including the network one.** 16 distinct `scimitar\...` paths,
   concentrated in `engine\gamenet\replication`, `engine\physic`, `engine\collision`, `engine\onlineservices`,
   `assassin2\gamenet` and `online\matchmaking`.
3. **The MP build carries a wire-protocol vocabulary**: 23 `S2C_*` hits, 19 `C2S_*` hits (several of these are
   `AC2…` false positives — `AC2SingleEntityTargetTracker` and friends — the genuine `C2S_` names start at
   `C2S_ChangeSingleTarget`), 5 `*Replicat*`, and 311 strings containing `Session`, including
   `GameSessionProtocol::MigrateHost_V1` and `SplitSession_V1`. This is a message-name alphabet we can map onto the
   existing protocol ledger for free.
4. **The MP build carries player-slot asserts**: `at least 1 public slot should be used`, `max private slot not
   found`, `current public slot not found`, `public slots parameters not found`. Slot code exists and asserts —
   that is the "player N" subsystem RULES-RE §4 predicted.
5. **`.p3d` and `.rcf` are absent from both binaries** (0 occurrences, case-insensitive); the data containers named
   are `.forge`, `.bik`, `.bnk`, `.wem`, `.xml`, `.ini`, `.dds`. AC4 is a `.forge` game, as expected.

---

## 2. `AC4BFSP.exe` — directory table

Third-party and Havok trees, with distinct file counts (`dirs_sp.tsv`, full list):

| Directory | Files | Example literal |
|---|---|---|
| `external\dependencies\openSSL\pc\crypto\**` (asn1 43, x509v3 25, ssl 25, bn 15, evp 15, x509 12, ec 11, rsa 9, engine 8, …) | 216 total | `external\dependencies\openSSL\pc\crypto\bn\bn_add.c` |
| `techgroup\onlinesdk\onlinecore\src\platform\core` | 25 | `…\OnlineCore\src\Platform\Core\BadEvents.cpp` |
| `techgroup\onlinesdk\onlinecore\src\core` | 24 | `…\OnlineCore\src\Core\BitStream.cpp` |
| `techgroup\onlinesdk\onlinecore\src\transport\interface` | 11 | `…\src\Transport\Interface\ConnectionManager.cpp` |
| `techgroup\onlinesdk\rendezvous\core\src\common` | 10 | `…\RendezVous\Core\src\Common\AnyDataAdapter.cpp` |
| `techgroup\ubiservices\client-sdk\private\ubiservices\core\http` | 10 | `…\ubiservices\core\http\httpClientInternal.cpp` |
| `techgroup\onlinesdk\rendezvous\core\src\client` | 8 | `…\Core\src\Client\BackEndServices.cpp` |
| `techgroup\onlinesdk\onlinecore\src\parseTree` | 7 | `…\OnlineCore\src\ParseTree\ClassDeclaration.cpp` |
| `techgroup\onlinesdk\onlinecore\extern\miniupnp` | 6 | `…\Extern\MiniUPnP\logger.c` |
| `techgroup\onlinesdk\onlinecore\src\upnp` | 5 | `…\src\UPnP\JobLaunchUPnPThread.cpp` |
| `techgroup\onlinesdk\onlinecore\src\transport\udp` | 4 | `…\Transport\UDP\PacketIn.cpp` |
| `techgroup\onlinesdk\rendezvous\facade\src\client` | 4 | `…\Facade\src\client\Facade.cpp` |

Scimitar + Havok (the game-side surface — 33 Scimitar paths, 29 of them in `online\`):

| Directory | Files | Literal files |
|---|---|---|
| `scimitar\online\fleet` | 8 | `fleetboatddl.cpp`, `fleetmissionddl.cpp`, `fleetplayerddl.cpp`, `fleetprotocolddl.h`, `fleetresourceddl.cpp`, `fleetrewardddl.cpp`, `fleetrouteddl.cpp`, `onlinefleetmanager.cpp` |
| `scimitar\online\commerce` | 4 | `commercemanager.cpp`, `commerceprotocolddl.h`, `offerddl.cpp`, `productddl.cpp` |
| `scimitar\online\commerce\wallet` | 2 | `walletoperations.cpp`, `walletprotocolddl.h` |
| `scimitar\online\connection` | 2 | `authenticationoperations.cpp`, `authenticationoperations_win32.cpp` |
| `scimitar\online\globalevents` | 3 | `globaleventddl.cpp`, `globaleventsmanager.cpp`, `globaleventsprotocolddl.h` |
| `scimitar\online\playerstatistics` | 3 | `leaderboardmilestoneddl.cpp`, `playerstatisticsprotocolddl.h`, `playerstatsmanager.cpp` |
| `scimitar\online\sharing` | 3 | `shareitemddl.cpp`, `sharingmanager.cpp`, `sharingprotocolddl.h` |
| `scimitar\online\tracking` | 3 | `trackingextensionprotocolddl.h`, `trackingmanager.cpp`, `trackingoperations.cpp` |
| `scimitar\online\unlockables` | 1 | `privilegesoperations.cpp` |
| `scimitar\engine\textengine` | 1 | `fontmanager.cpp` |
| `scimitar\graphic\common` | 1 | `turbulencemanager.cpp` |
| `scimitar\system\containers` | 1 | `sparsehash.cpp` |
| `scimitar\assassin2\ai\gamesystems\coordinator\logic\homestead\minigame` | 1 | `weldingutility.cpp` |
| Havok (`BroadPhase\TreeBroadPhase`, `Collide\StaticCompound`, `Dispatch`, `Dynamics\Inertia`, `GeometryProcessing\{ConvexHull,Mesh}`, `Reflection\Util`, `System\Error`, `System\IO\Socket\BSD`, `Util\Welding`, `World`, `World\Simulation\{Continuous,Multithreaded}`) | 13 | `hkpWorld.cpp`, `hkpCollisionDispatcher.cpp`, `hkpInertiaTensorComputer.cpp`, … |
| `perforce\depot\Release\2011_3_1\...\Source\...` (Havok SDK internal) | 5 | `hkgpConvexHullInternals.h`, `hkpStaticCompoundShape_Internals.inl`, … |

The full literal prefix of every Scimitar SP path is `work\acga\pcdlc\source\scimitar\…` — i.e. the SP build was
compiled from depot `work\acga\pcdlc` (patch/DLC workspace), the MP build from `work\wks\ac4_mp\acga_code\official\main_pc`.

---

## 3. `AC4BFMP.exe` — directory table

Third-party trees are the same families (OnlineSDK/RendezVous/UbiServices) but reached through a different depot,
so the path prefixes differ (`playground\pc\extern\online\middleware\ubiservices\…`, `acbf\official`, `ac3\acga_code`,
`private\services`, `_work\ac3`). After anchor normalisation the two binaries share most SDK directories; the
remaining "MP-only" SDK entries are depot-prefix variants, **not** evidence of extra SDK features. Do not read
§4's SDK rows as findings.

Game-side surface — 16 Scimitar paths (10 directories):

| Directory | Files | Literal files |
|---|---|---|
| `scimitar\engine\physic` | 5 | `charactercontroller.cpp`, `rigidbody.cpp`, `rigidbody.h`, `rigidbodycomponent.cpp`, `suspendedobjectcomponent.cpp` |
| `scimitar\engine\physic\report` | 1 | `contactpoint.cpp` |
| `scimitar\engine\physic\utils` | 1 | `ragdollpenetrationsolver.cpp` |
| `scimitar\engine\gamenet\replication` | 2 | **`netproxy.cpp`**, **`netproxyclass.cpp`** |
| `scimitar\engine\collision` | 1 | `collisionfilterinfo.cpp` |
| `scimitar\engine\onlineservices` | 1 | `privilegesmanager.cpp` |
| `scimitar\engine\onlineservices\tracking` | 1 | `trackingextensionprotocolddl.h` |
| `scimitar\assassin2\gamenet` | 2 | `geospace.cpp`, `netstaticobjectspace.cpp` |
| `scimitar\assassin2\ui\menu` | 1 | `onlinemenucontroller.cpp` |
| `scimitar\online\matchmaking` | 1 | `reservationmanager.cpp` |
| Havok | 13 | same set as SP |
| `libspeex` | 1 | `nb_celp.c` — Speex narrowband codec → **voice chat** |

---

## 4. Binary-to-binary difference (the actual diff)

Full output: `_strings/diff.txt` (SP-only 84 dirs, MP-only 151). The large majority of both are **noise**: SDK
directories reached through different depot prefixes (`techgroup\onlinesdk\…` in SP vs
`playground\pc\extern\online\middleware\…` in MP) and Havok's differing root names (`world` in SP vs `aworld` in
MP). The **game-side** difference, which is the meaningful one:

| SP-only (game-side) | MP-only (game-side) |
|---|---|
| `scimitar\online\fleet` (8) | `scimitar\engine\gamenet\replication` (2) |
| `scimitar\online\commerce` (4) + `commerce\wallet` (2) | `scimitar\engine\physic` (5) + `physic\report` + `physic\utils` |
| `scimitar\online\connection` (2) | `scimitar\engine\collision` |
| `scimitar\online\globalevents` (3) | `scimitar\engine\onlineservices` + `onlineservices\tracking` |
| `scimitar\online\playerstatistics` (3) | `scimitar\assassin2\gamenet` (`geospace.cpp`, `netstaticobjectspace.cpp`) |
| `scimitar\online\sharing` (3) | `scimitar\online\matchmaking` (`reservationmanager.cpp`) |
| `scimitar\online\tracking` (3) | `scimitar\assassin2\ui\menu` (`onlinemenucontroller.cpp`) |
| `scimitar\online\unlockables` (1) | `libspeex` (`nb_celp.c`) |
| `scimitar\engine\textengine` (`fontmanager.cpp`) | |
| `scimitar\graphic\common` (`turbulencemanager.cpp`) | |
| `scimitar\system\containers` (`sparsehash.cpp`) | |
| `scimitar\assassin2\ai\...\homestead\minigame` (`weldingutility.cpp`) | |

Reading the diff: the SP build's retained asserts are its **online-services/DDL** layer (fleet, commerce, sharing,
tracking, leaderboards) — SP is the one with the companion-app/online-economy code. The MP build's retained asserts
are **netcode + physics + collision + matchmaking** — exactly the stack a co-op mod needs, and exactly the stack
whose absence from SP was previously read as "the engine cannot do it". Consistent with RULES-RE §4.

---

## 5. SP coverage gaps — which named subsystems our RE has *not* touched

Mapping the 13 SP Scimitar directories (33 files) + Havok against `ops/evidence/` topics (naval, ai, health,
animation, entity, marker, hud, mission, faction, skeleton, water, save, streaming, audio, physics, ui, scripting —
plus the actual file list in `ops/evidence/`).

| SP Subsystem dir | String that names it | Our RE | Verdict |
|---|---|---|---|
| `scimitar\online\fleet` | `work\acga\pcdlc\source\scimitar\online\fleet\fleetplayerddl.cpp` | none | **uncovered** |
| `scimitar\online\commerce` (+`wallet`) | `…\scimitar\online\commerce\wallet\walletoperations.cpp` | none | **uncovered** |
| `scimitar\online\connection` | `…\scimitar\online\connection\authenticationoperations.cpp` | none | **uncovered** |
| `scimitar\online\globalevents` | `…\scimitar\online\globalevents\globaleventsmanager.cpp` | none | **uncovered** |
| `scimitar\online\playerstatistics` | `…\scimitar\online\playerstatistics\playerstatsmanager.cpp` | none | **uncovered** |
| `scimitar\online\sharing` | `…\scimitar\online\sharing\sharingmanager.cpp` | none | **uncovered** |
| `scimitar\online\tracking` | `…\scimitar\online\tracking\trackingmanager.cpp` | none | **uncovered** |
| `scimitar\online\unlockables` | `…\scimitar\online\unlockables\privilegesoperations.cpp` | none | **uncovered** |
| `scimitar\engine\textengine` | `…\scimitar\engine\textengine\fontmanager.cpp` | none (hud-marker-seam is markers, not text) | **uncovered**, low co-op value |
| `scimitar\graphic\common` | `…\scimitar\graphic\common\turbulencemanager.cpp` | none | **uncovered**, low co-op value |
| `scimitar\system\containers` | `…\scimitar\system\containers\sparsehash.cpp` | n/a | not a gameplay subsystem |
| `scimitar\assassin2\ai\…\homestead\minigame` | `…\assassin2\ai\gamesystems\coordinator\logic\homestead\minigame\weldingutility.cpp` | `ai-alert-state.md`, `perception-*.md` cover AI perception, not `gamesystems\coordinator\logic` | **partially uncovered** — the coordinator/logic branch is not in our RE |
| Havok physics/collision/world | `hkpCollisionDispatcher::debugPrintTable`, `hkpWorld.cpp`, `hkpInertiaTensorComputer.cpp` | `interpolation-and-clock.md`, `on-ship-transforms.md` touch transforms, no physics doc | **uncovered as a subsystem** (and MP names the *game-side* wrappers: `charactercontroller.cpp`, `rigidbodycomponent.cpp`) |
| Audio containers | `.bnk`, `Init.bnk`, `%u.wem`, `SFX_%u.wem` | no audio evidence file | **uncovered** |
| AFS action scripting | `AFSLinkActionCheatsMenu`, `MissionActionUnlockCheat`, `AFSLinkActionCheatsMenu` | no scripting evidence file | **uncovered** |
| Save | `::Debug::PreCheatSaveGame` | no save evidence file | **uncovered** (thin: one string) |

**Uncovered-in-our-RE count: 15** (8 online-services dirs, textengine, graphic\common, AI coordinator logic,
Havok physics/collision, audio containers, AFS scripting, save).

### The SP negative, stated properly (RULES-RE §6)
**Claim:** `AC4BFSP.exe` contains no source-path string naming naval, mission, entity, animation, HUD, marker,
perception, save or scripting code.
- **METHOD:** substring census case-insensitive over all ≥5-byte printable ASCII *and* UTF-16LE runs; 476 path
  strings extracted; depot prefixes normalised so `e:\work\acga\pcdlc\source\scimitar\…` is recognised.
- **COVERED:** `.cpp/.cxx/.cc/.hpp/.hxx/.h/.inl/.c` filenames that carry at least one directory separator.
- **SKIPPED:** bare filenames with no directory; paths with spaces in the directory; any string that is not
  plain printable ASCII/UTF-16 at ≥5 bytes; code that has no path string at all.
- **NAMES:** binary = `AC4BFSP.exe` only (45,123,288 B, SHA-256 not computed). This is **not** a claim about the
  engine, and it does **not** contradict the MP findings.
- **Notable counter-signal:** the SP build *does* keep gameplay **event names** (`NavalCrewSwitchToStateEvent`,
  `PlayerShipSpawnEvent`, `ShipDestructionEvent`, `MissionOnRetryEvent`, `FactionStatusChangedEvent`, …) even
  where it drops the corresponding paths. Use event names, not paths, for SP subsystem discovery.

---

## 6. Twenty other string finds (promising, one line each)

| # | String (binary) | Why it matters |
|---|---|---|
| 1 | `scimitar\engine\gamenet\replication\netproxy.cpp` (MP) | The object-replication proxy — the one class that must know how to serialise an arbitrary game object; the single most valuable netcode target. |
| 2 | `scimitar\engine\gamenet\replication\netproxyclass.cpp` (MP) | Companion of the above: `NetProxyClass` is normally the per-type serialiser registry — that is the table a mod would add an archetype to. |
| 3 | `scimitar\assassin2\gamenet\geospace.cpp` (MP) | `GeoSpace` = the spatial container that decides relevance/scope per entity; the "what does the other player get told about" layer. |
| 4 | `scimitar\assassin2\gamenet\netstaticobjectspace.cpp` (MP) | Networked static-object space — precedent for streaming *world* objects over the wire, which SP never needed. |
| 5 | `S2C_SetMoveReplicationMode` (MP) | Names a *mode switch* for move replication — presupposes several modes; the exact knob the interpolation work wants. |
| 6 | `M2R_ReplicateEnterCustomActionState` / `…ExitCustomActionState` (MP) | "Master-to-replica" replication of animation/custom-action state — precedent for puppeting an NPC's action state. |
| 7 | `C2S_NeedsResynchro` (MP) | Confirms a full-state resync request path exists (client→server) — reusable for ghost repair after desync. |
| 8 | `NetSoundReplicator` (MP) | Sound replication as a first-class component — a worked example of a small, low-risk replicated component. |
| 9 | `at least 1 public slot should be used` / `max private slot not found` / `public slots parameters not found` (MP) | Player-slot configuration asserts; "public/private slot" is the lobby-seat model the co-op session needs. |
| 10 | `GameSessionProtocol::MigrateHost_V1` (MP) | Host migration exists in the protocol — directly relevant to who owns state when a player leaves. |
| 11 | `GameSessionProtocol::SplitSession_V1` / `…::JoinSession_V1` / `…::CreateSession_V1` (MP) | The complete session RPC surface, named. Free map for a session layer. |
| 12 | `scimitar\online\matchmaking\reservationmanager.cpp` (MP) | "Reservation" = seat booking before spawn; the seam between lobby and in-world player creation. |
| 13 | `scimitar\engine\physic\charactercontroller.cpp` (MP) | Character movement controller on the MP side — where movement authority (server vs client) is decided. |
| 14 | `scimitar\engine\physic\rigidbodycomponent.cpp` / `rigidbody.cpp` (MP) | Physics-component replication; ships and ragdolls are rigid bodies, so this is the ghost-ship motion path. |
| 15 | `scimitar\engine\collision\collisionfilterinfo.cpp` (MP) | Collision filtering is how a proxy keeps ghosts from blocking the local player — the "ghost has no collision" answer. |
| 16 | `PLAYER_ASKFORSPAWN` / `PLAYER_SPAWN` / `PLAYER_REVIVE` (MP) | Spawn and revive are *client-requested* (`ASKFORSPAWN`) in MP — a deliberate, protocol-level spawn request, unlike anything in SP. |
| 17 | `game:multi\gamemode_%s.xml` / `game:multi\dnastats.xml` / `game:multi\gameplaystats.xml` (MP) | Named data files: per-mode config XML. Cheap to open with ACExplorer/AnvilToolkit. |
| 18 | `multi\Data%s.forge` (MP) vs `Data%s.%sforge` (SP) | The forge naming scheme per build (MP has a separate `multi\` data root) — the asset surface for mode data. |
| 19 | `Naval Invisible:` (SP) + `Cheat Debug Menu` / `Fleet Manager Debug Menu` (SP) | Debug-menu item labels name dev-togglable subsystems; `Naval Invisible:` confirms the dead naval debug item is a *labelled* menu entry, which pins the string's xref to a menu table. |
| 20 | `AFSLinkActionCheatsMenu`, `MissionActionUnlockCheat`, `CheatManager`, `MissionDebugHelper` (SP) | The AFS action-script system is a named subsystem (`AFS…Action`) our RE has never mapped; it is how missions/cheats are data-driven. |

Runners-up worth having on record: `scimitar\engine\onlineservices\privilegesmanager.cpp` (MP) — privilege gating
of online features; `voiceChatStatus`, `WaitingMorePlayers_voice`, `WelcomeToTheAnimus_voice` (MP) — the MP lobby
voice layer; `scimitar\engine\textengine\fontmanager.cpp` (SP) — text rendering, needed if a co-op HUD draws text;
`NavalMeshDebugPath` (SP) — a debug-only config path for naval meshes.

---

## 7. Ranked RE targets discovered by strings

Rank by (co-op value × cheapness of first probe). "Cheapest probe" all assume the `.i64` for that binary is open
in IDA via MCP and the string VA is found with a string search — no new tooling.

| # | Target | Named by | Why co-op | Cheapest first probe |
|---|---|---|---|---|
| 1 | `NetProxy` / `NetProxyClass` | `…\engine\gamenet\replication\netproxy.cpp`, `netproxyclass.cpp` (MP) | Serialisation of game objects; the protocol's core abstraction. **Check `ops/evidence/mp-binary-first-pass.md` first — do not re-do work already filed there.** | `xrefs_to` the `netproxy.cpp` string → the assert site → its enclosing function; that function names the caller API. Then list xrefs to that function. |
| 2 | `S2C_*` / `C2S_*` / `M2R_*` alphabet | `S2C_SetMoveReplicationMode`, `C2S_NeedsResynchro`, `M2R_ReplicateEnterCustomActionState`, 23+19+5 strings (MP) | Gives the wire message names — map them onto `PROTOCOL-LEDGER.md` and any gap is a message we have never seen on the wire. | Dump the 47 message strings with `allstrings_mp.txt` (already extracted) → `xrefs_to` 3–4 of the highest-value ones (`SetMoveReplicationMode`, `NeedsResynchro`, `NotifyDamageKill`) to find the dispatch switch. |
| 3 | Player-slot table | `at least 1 public slot should be used`, `max private slot not found` (MP) | The seat/spawn-slot model; answers "how many players, and what is a slot". | `xrefs_to` the three slot asserts; the containing function is the slot-config parser (`public slots parameters not found` strongly suggests an INI/XML parser). |
| 4 | Movement authority | `scimitar\engine\physic\charactercontroller.cpp`, `rigidbody.cpp` (MP) | Who owns the local character's transform; decides whether a puppet is driven or simulated. | `xrefs_to` the `rigidbody.cpp` string → the assert in `RigidBody`; then look for a `bNetworked`/ownership flag near it. |
| 5 | Session/host migration | `GameSessionProtocol::MigrateHost_V1`, `SplitSession_V1` (MP) | Defines ownership transfer; without it the co-op session dies when the host leaves. | String search `MigrateHost` → xref → the protocol table (adjacent strings are the full RPC list, so the table is one object). |
| 6 | `ReservationManager` | `scimitar\online\matchmaking\reservationmanager.cpp` (MP) | Lobby→world handoff; the point where a seat becomes a spawned player. | `xrefs_to` string → assert → the reservation struct; then `list_funcs` in that band and read the reservation field layout. |
| 7 | Net-space/relevance | `scimitar\assassin2\gamenet\geospace.cpp`, `netstaticobjectspace.cpp` (MP) | Scope/relevance = why the other player's NPCs vanish or appear; also static-object streaming precedent. | `xrefs_to` `geospace.cpp` string → claim/remove functions; look for the "is relevant to player" predicate (already a known SP-side concept in `perception-predicate.md`). |
| 8 | Collision filtering for proxies | `scimitar\engine\collision\collisionfilterinfo.cpp` (MP) | Ghosts must not block the player; filter info is the mechanism. | `xrefs_to` string → the filter enum; compare against the ghost spawn path already filed. |
| 9 | Havok character/physics wrappers in SP | `hkpCollisionDispatcher::debugPrintTable`, `hkpWorld.cpp` (SP), `charactercontroller.cpp` (MP only) | SP names only Havok internals — so SP's own character controller has **no** string. Probe the MP one and cross-map by signature to SP. | In MP: assert-site decompile. In SP: `lookup_funcs` for Havok `hkpCharacterRigidBody`/`hkpCharacterProxy` vtable, then find the wrapper that owns it. |
| 10 | Mode data XML + `multi\Data%s.forge` | `game:multi\gamemode_%s.xml`, `multi\Data%s.forge` (MP) | Data-driven mode definitions — the cheapest possible "read the rules off disk" target, no IDA. | List the `multi` forge with ACExplorer/AnvilToolkit and grep for `gamemode_*.xml`; no binary work at all. |
| 11 | AFS action scripting | `AFSLinkActionCheatsMenu`, `MissionActionUnlockCheat` (SP) | Missions/cheats are AFS actions; a co-op objective is likely an AFS action too. | `xrefs_to` the `AFSLinkAction` strings → the action registry; expect a name→handler map. |
| 12 | Audio container surface | `Init.bnk`, `%u.wem`, `SFX_%u.wem` (both) | Not co-op-critical, but `Init.bnk` names the Wwise init bank — a data surface nobody has opened. | Enumerate the sound forge contents; zero RE cost. |
| 13 | Debug menus | `Cheat Debug Menu`, `Fleet Manager Debug Menu`, `Naval Invisible:` (SP), `TOOGLE_DEBUG_MENU` (MP) | Each debug menu is a dev-authored handle on a subsystem — free documentation of what was tunable, including the dead naval item. | `xrefs_to` `Naval Invisible:` → the menu-item table; adjacent strings give the rest of that menu. |

### What I would do first, if only one probe is funded
Target **1** (NetProxy), but *before* it, spend ten minutes on target **2**: 47 message names already extracted, and
`xrefs_to` on three of them probably lands in one dispatch function that reveals the whole replication taxonomy.
That is cheaper than NetProxy and constrains it.

---

## 8. Reproduce

```
& "C:\Users\Administrator\.ida-mcp\venv\Scripts\python.exe" ops/tools/strings_subsystem_map.py
```
Writes/refreshes everything in `ops/evidence/_strings/`. Helper dumps used while writing this note:
`ops/tools/_probe_strings.py` (raw census), `ops/tools/_digest_strings.py`, `ops/tools/_classes_dump.py`,
`ops/tools/_targeted_dump.py`. The script only ever opens the executables with `'rb'`.
