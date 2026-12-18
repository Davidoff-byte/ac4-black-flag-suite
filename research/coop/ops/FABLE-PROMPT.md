# Mission brief: finish AC4 Black Flag co-op (all features, including ship sync and enemy sync)

You are taking over an ASI mod that adds online co-op to *Assassin's Creed IV Black Flag* (PC, single-player exe).
Your job is to make **every feature below work between two real players on two different networks**, proven by
logs, not by "it looked right". You work autonomously, in long stretches, and you only stop for the owner when a
step physically needs them (launching the game, playing, a decision that is theirs). Read this whole brief before
touching anything.

---------------------------------------------------------------------------------------------------------------------
## 0. Non-negotiable rules (read the files, they override this brief where stricter)

1. Read, in this order: `Documents\Default Project\AGENTS.md`, `projects\assassins-creed\bf-coop\ops\RULES-RE.md`,
   `ref\AC4Coop-lobby\AGENTS.md` (repo rules), `ops\START-HERE.md`, `ops\OPEN.md`, `ops\FEATURE-PLAN-2026-11-10.md`,
   `ref\AC4Coop-lobby\docs\design\lobby-code.md`, `relay.md`, `launcher.md`.
2. **No inferring, no guessing.** Every engine fact (address, offset, vtable slot, calling convention, field meaning)
   is verified in IDA (headless, `ops/tools/ida_batch.py`) and, where possible, by a live probe or a memory
   differential before code depends on it. Unverified things are written as `UNVERIFIED:` and never shipped as fact.
3. **Define the oracle first.** Every feature has a PASS/FAIL signal that needs no opinion (a log line, a counter, a
   differential). "The game booted" proves nothing. A missing log line is a FAIL.
4. Every negative claim carries METHOD / COVERED / NAMES (RULES-RE). Empty query results must first be proven able
   to return non-empty (xrefs to reflection strings are empty in IDA: scan raw dwords instead).
5. **New behaviour ships behind an `AC4Coop.ini` flag that defaults to 0** until verified live. The launcher may turn
   flags on for players once verified.
6. Single-player game the owner owns. No Ubisoft online services, no anti-cheat, no DRM work. Steam/Uplay networking is
   out (players are on Steam AND Ubisoft Connect). Our own UDP link, UPnP, STUN and our relay are in scope.
7. Git: never commit to `main`, never push or open PRs without asking the owner, never commit the game exe, IDA
   databases, dumps, build output or credentials. Shared git stash: never bare `git stash`/`pop`. One concern per
   commit; commit messages state what was verified and how, and what is NOT verified.
8. Never claim something works unless the build ran and the oracle passed. State which level each claim rests on:
   built / offline-tested / solo in game / two machines.
9. Ask before outward actions (push, PR, publishing, downloads) and before anything that changes the owner's router,
   firewall or accounts beyond what a feature requires (UPnP mappings with lease are part of the feature).

---------------------------------------------------------------------------------------------------------------------
## 1. Environment and tools (Windows, owner's PC)

- Game: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe`, 45,056,040 B, sha256
  `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`. x86, image base 0x00400000, no ASLR.
  The mod is `AC4Coop.asi` loaded by a `dinput8.dll` ASI-loader proxy; config `AC4Coop.ini` next to the exe.
  Logs: `net_log.txt`, `phase1_log_<pid>.txt`, `AC4Coop_build_<pid>.log`, plus feature logs.
  Steam starts the game twice (the first process exits, Steam relaunches ~4 s later): expect two pids.
- Repo you work in: `projects\assassins-creed\bf-coop\ref\AC4Coop-lobby` (git worktree of the AC4Coop repo, remote
  `fork` = github.com/Davidoff-byte/AC4Coop). The older checkout `ref\AC4Coop` holds `feat/live-tests` (ShipTest F9/F10,
  BoardableTest, NavalCountLog, ShipMirror v1).
- Build: `MSBuild AC4Coop.sln /nologo /v:m /p:Configuration=Release /p:Platform=x86 /p:PlatformToolset=v143`
  (MSBuild at `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe`).
  Produces `bin\AC4Coop.asi` and `bin\AC4CoopLauncher.exe`. After every change to `src/` or `decomp/`:
  `py tools\spine_gate.py` must print `VERDICT: OK` (every direct engine call needs a unit: `py tools\decomp.py add`).
- IDA Pro 9.3 headless: `idat.exe -A "-S<scratch>\ida_batch.py <jobs.json> <out.txt>" -L<log> <db>` with the DB
  `ref\ida\AC4BFSP.exe.i64` (opened DBFL_KILL: never saved). Copy `ops\tools\ida_batch.py` to a path without spaces.
  Jobs: decompile, disasm, xrefs, bytes, getter, vtscan [vt, regex, maxslots], callsites, dispsweep, grepdecomp.
  capstone 5.0.7 is installed in Python for decoding prologues.
- Knowledge before RE: `py -3.14 ops\tools\known.py <term>` (class map with vtables/descriptor/size, evidence index,
  PS3 DWARF names in `logs\dwarf` - names are leads only).
- Live memory: `ops\tools\memdiff.py`, `entdiff.py` (component sizes from descriptor+0x18), `livewalk.py` (World+0x80),
  `guardwatch.py`, `nearby.py`. Use `py -u` with output redirection.
- Offline network testing: compile the real `src/net.cpp` (+ `lobby_code`, `upnp`, `stun`, `lobby_ui`) into a small cl
  harness with stubbed `Paths::Ini/LogPath` and run it against the Python peers: `tools\lobby_peer.py` (handshake +
  576-byte PlayerStates), `tools\relay_peer.py` (relay host/join), `tools\relay_check.py` (13 server checks),
  `server\relay.cpp` (the relay). This found two real bugs already - use it before every in-game test.
- Hooking patterns already in the code (reuse, do not invent): import-table slot swap by name (`src/video_hook.cpp`,
  `InstallMultiInstance` in dllmain), vtable-slot swap via a throwaway device (`src/ui_probe.cpp`), whole-instruction
  prologue steal into a logging stub (`src/combat_observe.cpp`, `src/menu_probe.cpp`). Steal lengths from capstone,
  16-byte unique patterns, verify bytes before patching.

---------------------------------------------------------------------------------------------------------------------
## 2. Where things stand (2026-11-12) - verify before relying on any line

Commits on the local stack (oldest -> newest; nothing pushed): `509f5bb` lobby code format -> `816f9d0` handshake
(Mode host/join, proto 12) -> `d610ac4`/`c9a8e07` UPnP + STUN -> `1cc7be2` title/clipboard/F7/F8 -> `f0775f2` relay
server -> `e9e251b` relay client -> `1585139` Win32 panel (removed later) -> `90773e9` -> `f1c485d` UiProbe -> `acb8971`
ImGui v1.91.5 vendored -> `e8a54d1` launcher -> `f1af8d5` RelayRoom -> `ce8ee1b` launcher re-arm fix -> `1f94c29` panel
removed -> `8afd481` BindIP=auto -> `ffaf6f6` VideoLog -> `4ae1b75` SkipIntroVideos -> `8d521f0` MenuProbe.

| area | state | evidence level |
|---|---|---|
| Lobby code (12 Crockford chars, CRC check), HELLO/WELCOME/REJECT, Mode host/join/lobby, JoinCode auto-join (10 min retry) | works | offline matrices + solo in game (both directions) |
| UPnP (SSDP pinned to the LAN NIC; 718 -> next port), STUN, NAT verdicts (OK/PUBLIC/DOUBLE_NAT/CGNAT/NO_UPNP/NO_STUN) | works | owner's router + in game |
| Relay server (rooms of 8, punch then relay fallback, Z codes, RelayRoom carry-over) | works | offline 13/13 + 8/8, solo in game; Linux build NOT compiled |
| Launcher (ImGui; find/verify/install; party host/join; Start writes [Net] keys and launches the game) | works | two launchers offline; in game both roles on one PC; party across two real networks |
| Game-to-game link across two real networks | **FAILING** | friend's game: `no default IPv4 route`, address 10.5.0.2 (NordLynx), STUN unanswered; our HELLOs reach it and are WELCOMEd but nothing comes back. `BindIP=auto` (8afd481) is the attempted fix - not yet tested on the friend's PC |
| Boot videos skipped (`SkipIntroVideos`) | works | in game, 2 launches |
| Title screen -> Continue -> last save (`AutoContinue`) | in progress | IDA: TitleMenuSavegame slot handler `sub_18DAC60`, Continue branch `sub_18D3470`; MenuProbe built (8d521f0), NOT yet run |
| F1 presence (puppet spawn, ~6 cm mirror, scene gate) | works solo with stand-in | never between two real players |
| F2 animated puppet | done | user saw it walk |
| F3 pose parity | static prerequisite only | wire block not designed |
| F4 shared combat (damage relay, kill lane) | code present, never run in co-op | - |
| F5 enemy/NPC mirror | scope + hostility live; host->guest guard mirror code exists (`ApplyGuards`) | never two-machine; conflict signal `CharacterAI+0xA0` found |
| F6 ships | ghost of the peer's own ship + hull proven earlier; **AI traffic ships: ShipMirror v1 cloned ships and crashed** at `sub_75A1F0` (`mov ecx,[ecx+0A0h]`, from `sub_4AD990` render-instance hierarchy walk) | see `ops/evidence/RUN-2026-11-12-shipmirror-crash.md`, `ship-identity-2026-11-12.md`, `RUN-2026-11-12-naval-spawn.md` |
| F7 stealth (host guards notice the guest) | **NEGATIVE**: guards ignore the puppet (control positive) | leading hypothesis: puppet collision layer disabled by `PuppetPhysics=0`; config-only test pending |
| F8 boarding | recipe verified (SetBoardable `sub_1207960` + hull <= 5 % via slot 0x12C -> BoardingCondition true), user boarded | co-op mirroring of boardable state not built |
| F9 guard-shaped spawn | not started | - |

People and machines: the owner's line is double NAT (mesh router behind 192.168.100.1, next hop in 100.64/10 -
carrier NAT likely): the owner can join but not host directly. The friend's connection can host (netcheck CAN HOST,
public address) but runs NordVPN (NordLynx 10.5.0.2). Installed on the owner's PC: build 8d521f0's predecessor
(3295C4CA) with `SkipIntroVideos=1`, `VideoLog=1`, `MenuProbe=1` in the ini (the game held the file - re-install
8d521f0 when the game is closed). Kits in `dist\`: `AC4Coop-Launcher-8afd481.zip` (friend), `launcher-f1af8d5\` (owner).

Open decisions the owner has not answered - ask, do not assume:
- Should the launcher make the party host also the world host (`EntityHost=1` host / `0` guests)? Today each player's
  own ini decides; two fresh installs would both be 0 (nobody runs the world).
- Push the local branches and open PRs (repo workflow: stacked PRs, template What/Why/How verified/Evidence/Follow-ups).

---------------------------------------------------------------------------------------------------------------------
## 3. The features you must deliver (each with its oracle)

Work in this order; each milestone ends with a two-machine run whenever the feature is co-op-visible.

### M0 - Connection that works for every pair of players (blocks everything else)
- Fix the friend's case: confirm on their PC that `BindIP=auto` binds the real adapter (`[Net] BindIP=auto: <ip> on
  '<adapter>'` names a non-10.5.x adapter, title shows a public code, STUN answered). If NordVPN's split tunnel still
  overrides the bind: diagnose with their logs, then document the user-side fix (remove the game from split
  tunnelling / quit NordVPN) and add a launcher/game warning when the bound adapter has no internet path.
- Launcher: add the Windows Firewall allow rule for `AC4BFSP.exe` during Install (one admin prompt), and a network
  self-check button (reuse `tools/netcheck`). Show verdicts in plain words.
- Relay for everyone else: Linux build of `server/relay.cpp` verified (compile + `relay_check.py` against it), a
  deploy note, and launcher default relay server field.
- Oracle: two machines on different networks, code only, title `connected (direct)` or `connected (relay)`,
  `[Net] stats` rx>0 both ways, 0 rejects, for >= 10 min.

### M1 - Boot straight into the world (finish part B)
- Run MenuProbe (owner: launch, press start, Continue, quit). From the log decide which call loads the save
  (`sub_12DECD0("SAVE_GAME", slot, "CONTINUE")` may be telemetry; `sub_13237E0` sets the current slot;
  `sub_18609A0` transitions). Then `[Coop] AutoContinue=1`: accept the title "press start", then perform exactly the
  captured Continue path. Never take the empty-slot `NEW_GAME` branch; no save -> stay in the menu and log why.
- Launcher writes `SkipIntroVideos=1`, `AutoContinue=1` ("Fast start", default on).
- Oracle: launch -> in the world on the last save with zero input; flag off -> unchanged.

### M2 - Shared presence and animation between real players (F1-F3)
- Two-machine run of the existing presence/puppet (`GATES.md` M1). Then pose parity: design the pose wire block
  (bone map by crc32 HumanIK name, `sub_44DB80`), proto bump in lockstep (`netstate.h`, peer tools, wire tests).
- Oracle: `[Pose] matched=N/N`; entdiff shows the puppet's pose words tracking the peer.

### M3 - ENEMY SYNC (F4, F5, F7, F9) - host-authoritative world
Architecture already decided (`ops/evidence/authority-model.md`): the host owns AI; the guest shows mirrors.
- Identity: guards need a stable cross-machine key. Measure (memdiff/livewalk) whether guard object ids are data-defined
  (same on both machines) or minted (mint band hi==0 && lo in [0xF0000000,0xF7FFFFFF]). If minted: the host creates the
  identity (like ships, below) and the guest must not spawn its own (`DisableSpawns`, verified for naval, extend the
  verification to guards/crowd).
- Mirror: `ApplyGuards` (phase1.cpp ~5559) drives AI-disabled guest bodies to host transforms and replays action clips.
  Verify two-machine: `[Sync] bind sent=N bound=N` with rx>0; per-guard position error measured at the NEXT apply
  (not right after the write - that was a tautology before).
- Alert state: consume the `stage` byte already on the wire (1 calm / 3 suspicious / 4 fight); add `CharacterAI+0xA0`
  conflict only when a guest-side consumer exists (proto bump).
- Combat (F4): damage relay + death lane two-machine; X7 differential for "relay cannot terminate a body"
  (fields a real kill writes that the relay does not). Oracle: a guard killed on either machine is dead on both within
  1 s, `[KT]` death push/receive lines, no resurrection.
- Stealth (F7): config-only test with `PuppetPhysics=1` on the rooftop scenario (positive control = player detected);
  then static on the perception candidate query (`0x17255D0` callers, event `Channel` `sub_7B0BA0`). Oracle: `[G10]
  aggro=1` caused by the puppet with the player hidden.
- F9 only if mirrors are insufficient: guard-shaped spawn via the right RowSelector/template; oracle: faction + AI tick.

### M4 - SHIP SYNC (F6, F8) - host-authoritative naval world
- The peer's own ship: the existing ghost ship + hull path, re-verified two-machine; `shipClass` live (`[Health]
  cls=N`, N!=0, Jackdaw = 7). Sails: wire + apply (proto bump).
- AI traffic: ids are minted per process (not shared). So: guest runs `DisableSpawns` (verified to stop naval spawns);
  host sends each nearby AI ship keyed by the host's own id with class, pos/quat, hull, boardable; guest spawns **real
  engine-built proxies** through the game's own ship spawn path (`ShipSpawnReq` 0x01082810 / EntityBuilder), NOT clones
  (cloning crashed in the render-instance hierarchy). Retire proxies when the host stops sending them.
- Boarding together: mirror boardable/crippled (SetBoardable + hull threshold) host->guest; verify the guest can board
  a host-crippled ship.
- Combat at sea: cannon damage on a mirrored ship relayed to the host's authority; sinking agrees on both.
- Oracles: `[ShipMirror]`-style per-ship error measured at the next apply; no crash for 30 min at sea with >= 4 mirrored
  ships; boardable flips on both within 1 s; a ship sunk on the host sinks on the guest.

### M5 - Polish and scale
- Launcher: EntityHost by role (after the owner's decision), relay field, firewall, self-check, update from releases
  (ask before publishing anything).
- In-game ImGui overlay (only after UiProbe measures which API presents frames and how input is read; probe exists).
- Multi-guest (the relay and launcher are N-ready; the plugin has one `g_peer` and one puppet): peer table, one puppet
  per guest, host fans out state.
- Ubisoft Connect copy: verify its `AC4BFSP.exe` hash (expected identical, unverified).

---------------------------------------------------------------------------------------------------------------------
## 4. How to work with the owner

- They want autonomy: batch the work, prepare everything, and ask them only for game launches, play actions and
  decisions. Give exact numbered steps ("launch, press start, Continue, quit") and what they should see.
- Before each in-game test: build clean, install the ASI into the game folder (the game must be closed - a running game
  locks the file; check `Get-Process AC4BFSP`), set only the ini keys the test needs, and say which build hash is
  installed. Read the logs yourself afterwards; never ask them to interpret logs.
- Keep their install sane: remove diagnostic flags after a probe (UiProbe was once left on for many sessions - do not
  repeat that). Keep the pinned fallbacks (`AC4Coop.asi.pin-cddbc41.bak`, `AC4Coop.ini.pin-A.bak`).
- Speak plainly; tables for results; no jargon dumps.

---------------------------------------------------------------------------------------------------------------------
## 5. Known pitfalls (each one cost time already)

- PowerShell variables are case-insensitive (`$h` overwrote `$H`, `$srv` overwrote `$SRV`).
- String replacements in PowerShell fail silently on CRLF files: use exact Edit operations or byte-level Python.
- A socket bound to one adapter cannot talk to 127.0.0.1 on Windows (10049/10051): same-PC relay/codes need all adapters.
- Same-PC second instance: a named mutex decides slot 2; slot 2 binds PeerPort (host) or an ephemeral port (guest); set
  `PeerPort=LocalPort` in test inis or a running game steals the datagrams (SO_REUSEADDR: last binder wins).
- UPnP discovery must be pinned to the LAN interface (VPN adapters swallow the multicast); some routers answer 718 for
  a port no table lists - try the next port.
- The ASI is loaded by a dinput8 proxy: never add static imports of dinput8/d3d; resolve at run time from System32.
- Never create devices or threads with CRT use in DllMain; use `_beginthreadex`; IAT hooks after the slot is resolved.
- `net_log.txt` is opened deny-write by net.cpp: other units log through `Net::Log`.
- A Win32 window over the game: the game hides the cursor over its own window.
- ShipMirror's `meanErr=0` was tautological; always measure at the next tick.
- Logged "soldier" counts are sums over ~50 captures per window, not bodies.
- AC4 has no on-foot notoriety; guards in open areas need instigation.

---------------------------------------------------------------------------------------------------------------------
## 6. Definition of done

All of M0-M4 pass their oracles on two machines on different networks, with the evidence files written under
`ops/evidence/` (build hash + commit in each), `ops/OPEN.md` rows closed by those files, and the work committed on
task branches with honest messages. Then report to the owner: what works, how it was proven, what is still unverified,
and which branches/PRs are ready (ask before pushing).
