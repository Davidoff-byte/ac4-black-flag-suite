# Release profile, "what ships", rollback and save safety (plan items X8 + X24)

Date: 2026-11-08. Repo: `bf-coop`. Source was **not** modified for this document; the live ini was read
only. The per-key evidence (section/key/default/`file:line`) lives in **`ops/INI-KEYS.md`** and the
shipping template in **`ops/release.ini`**.

| item | artifact | state |
|---|---|---|
| X14 | `ops/INI-KEYS.md` | 80 keys, 59 literal call sites + 1 helper; 1 stale key, 22 relying on defaults |
| X8 | `ops/release.ini` (+ §B below) | template, not applied to the live ini |
| X24 | §C below | procedure uses only files that already exist in this repo |

---

## A. The ini contract, in one paragraph

The plugin reads its whole configuration through `GetPrivateProfile*` against `Paths::Ini()` at startup
(`dllmain.cpp:244`, `net.cpp:494`, `phase1.cpp:9098-9186`, …) plus a few lazy one-shot reads
(`phase1.cpp:2286`, `phase1.cpp:2817`). There are **80 distinct keys** — 69 `[Coop]`, 3 `[Display]`,
8 `[Net]` — and they are the entire public surface of this mod. Any key not in `INI-KEYS.md` is not read.
Two consequences worth stating plainly:

1. **A key absent from the ini is not "unset", it is the code default**, and several code defaults are
   *not* the values any tested run used (`SceneAware`, `NetStrictPeer`, `IdResolver`, `GuestKillMirror`,
   `SyncRadiusM`, `SyncMaxEntities`). Shipping an ini that omits them is shipping a different build from
   the one that was tested. `ops/release.ini` writes them explicitly for this reason.
2. **The live ini is currently a lab config, not a release config**: `ShipTest=1`, `ShipDump=1`,
   `ShipDumpFloats=1`, `ShipGhost=1`, `BindDiag=1`, `HostileOnly=1`, `ShipHPSync=1`, and
   `GuardNullTarget=0` / `GuardStaleTarget=0`. Do not hand the live file to a tester.

The live ini also contains **encoding damage** in comments (lines 57–73 and 197–205 are mojibake from a
code-page-mismatched rewrite). Keys and values still parse; the comments are unrecoverable. Treat
`INI-KEYS.md` as the documentation of record and write the next ini as ASCII.

Protocol stamp to quote with every release: **`NET_PROTO_VER = 11`** (`ref/AC4Coop/src/netstate.h:141`; this read 10 at `:119` until the proto-11 bump),
"10: float shipHP (GcLShip+0xD0); 9: compact per-field entity wire"). A proto mismatch is dropped and
counted (`net.cpp:239,301,355`) — a peer on another proto looks like a dead link, not like an error, so
quote the number in the README and in the tester handoff.

---

## B. What ships (X8)

### B.1 Classification of all 80 keys

**Shipping-relevant — set explicitly, non-zero** (27):

| section | keys |
|---|---|
| `[Display]` | `Fullscreen=0`, `Borderless=0`, `ForceWindowedMs=0` |
| `[Coop]` | `InstallHooks`, `HookFrame`, `HookPad`, `HookWindowed`, `HookMultiInstance`, `LegacyPadIdHook`, `EntityHost` (per machine), `EntitySync`, `SyncEnemiesOnly`, `RelevanceRadiusM`, `ShipRelevanceRadiusM`, `SyncRadiusM`, `SyncMaxEntities`, `SceneAware`, `IdResolver`, `GuestKillMirror`, `NetStrictPeer`, `IntegratePuppet`, `RegisterPad1`, `HybridLoco`, `DisablePuppetAI`, `DriveActions`, `DriveLocomotion`, `SeekOnSwitch`, `MinBlendInMs`, `ShipSync` |
| `[Net]` | `Enabled`, `PeerIP`, `LocalPort`, `PeerPort`, `SnapshotHz`, `Interpolation`, `InterpDelayMs`, `InterpMaxExtrapMs` |

Shipping-relevant **but held at 0 on purpose**: `HookSgm` (unused), `ReloadBuilder` (no builder reload in
the tested path), `DriveContext` (crashes on target-needing contexts), `DisableSpawns`/`DisableCrowd`
(would empty the world).

**Guards — special case, not "debug"** (4): `GuardNullTarget=1`, `GuardStaleTarget=1`,
`FixNullReturn=1`, `NullReturnObserver=0`. Rationale is not mine to re-derive — it is
`ops/evidence/guard-and-exception-policy.md` §3: the first three are filters that cannot invent state, the
observer is a hot-path detour whose cost is unmeasured (U-9). **`GuardNullActionTarget` stays 0** — it is
the one guard that changes engine logic, and the policy requires a supervised run with `[AG] hits>0`, a
pose-delta A/B, and the `mov eax,1` vs `mov al,1` caller audit before it ships. `release.ini` says so in a
comment next to the key so nobody "helpfully" turns it on.

**Debug / probe — must be 0 in a release** (24): `ShipTest`, `ShipTestFracPct`, `ShipTestRadiusM`,
`ShipDump`, `ShipDumpFloats`, `ShipGhost`, `ShipGhostSelfTest`, `ShipPassenger`, `VPadEnable`, `VPadTest`,
`CombatObserve`, `TransformProbe`, `IdentityBand`, `WatchTarget`, `WatchDeadBit`, `CombatTest`,
`EntitySelfTest`, `EntitySelfTestMax`, `EntitySelfTestOffset`, `CrowdProbeIntegrate`, `CrowdProbeLiveKeys`,
`BindDiag`, `ForceUnknownBuild`, `GamerProbe`.

**Log-only — off in a release** (5): `KillTrace`, `KrLog`, `StageLog`, `ActionDeathLog`, `PuppetParkX`.
(`ShipTestFracPct`/`ShipTestRadiusM` are counted once, in the debug list above — they are only meaningful
with `ShipTest=1`.)

The buckets above overlap by design — an experimental key is also a debug key — so they do not sum to 80.
What does sum correctly is `ops/release.ini` itself: every key in `INI-KEYS.md` appears there exactly once.

`KillTrace` has code default **1** and no ini comment; it is classified as a log from `phase1.cpp:2817`
(`s_ktEnabled`) and the name only. **Not verified** that kill mirroring does not depend on it — if a
release shows kills not mirroring, this is the first key to flip back to 1. Same caveat applies to
`HostileOnly` (default 0, live 1): it is a *filter*, and turning it off widened the enemy set, so a release
should state which set it ships.

**Experimental — off by default, off in the release template** (9): `PuppetPhysics`, `DamageRelay`,
`ShipHPSync`, `DriveContext`, plus the four ghost/passenger keys above. Enable only with the matching test
written down first.

### B.2 What ships, and what must not

**In the release zip:**

| file | why |
|---|---|
| `AC4Coop.asi` (built from the release commit; record its SHA-256) | the plugin |
| `AC4Coop.ini` (rendered from `ops/release.ini`, `[Net]`/`[Coop]` edited for HOST or GUEST) | config; must match the asi's proto |
| `README.md` (tester-facing) — `dist/README-TESTER.md` / `.txt` are the existing base | install, proto stamp, host/guest table, rollback §C.3, save warning §C.4 |

**Must not ship:** `ops/` in any form (evidence, plans, `MODLOG.md`, journals — they describe hooks and
offsets), `ref/`, `RE-AC4/`, `audit/`, `dist/builds/` (all `ORCH-*`/`REL-*`/`pre-*` history — it is a
crash-path museum, and it is where the lab inis with `ShipTest=1` live), any `*.bak`,
`AC4Coop.ini.<timestamp>.bak`, `pre-deploy-*.ini`, `phase1_log_<pid>.txt` and any other `*_log_*.txt`,
`release.ini` itself (it is a template with `EntityHost=1` hard-coded — render, do not copy),
`AC4Coop.pending-*.asi`. Also do not ship `ForceUnknownBuild=1` in *any* ini: it defeats the byte-checks
the guards perform before patching.

**Release gate (cheap, and it is the only one that matters here):** the shipped ini must contain **every**
non-zero key from `release.ini`, and `Select-String -Path AC4Coop.ini -Pattern 'ShipTest=1|ShipDump=1|ShipDumpFloats=1|BindDiag=1|VPadEnable=1|CombatObserve=1'`
must return nothing. If it returns a line, the wrong ini went in the zip.

---

## C. Rollback and save safety (X24)

### C.1 What already exists (verified by listing `dist/builds`, this session)

* **29 `ORCH-<8 hex>.asi` builds**, 305,664–315,392 bytes, 2026-11-08 12:51 → 22:24. The newest by
  timestamp is `ORCH-90761354.asi` (315,392 B, 22:24:58); `ORCH-875BD110.asi` is the one before it
  (22:23:02). The hash is the build id — it should match what the plugin logs at load, so the first thing
  to do on a bad build is read the `[Build] asi=<hash>` line in the log and confirm it is the file you
  think is deployed.
* **5 `REL-*.asi`** (303–304 KB, 2026-10-30/31) — the older, pre-guard releases.
* **Ini history**: `AC4Coop.ini.20261108-160813.bak` (17,221 B), `pre-deploy-20261108-AC4Coop.ini`,
  `pre-deploy-20261108b-AC4Coop.ini` (both 17,221 B). Also `pre-ORCH-20261108-222dff56.asi`.
* Deploy target: the game folder `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\`,
  where `AC4Coop.asi` and `AC4Coop.ini` sit next to `AC4BFSP.exe`.

**Note:** `dist/builds` holds history, but it is **not a complete safety net** — it is a flat dump with no
manifest. Before deploying, always leave a copy of *both* the currently deployed asi and the currently
deployed ini, named with a timestamp, because a `.bak` of the ini only helps if you also know which asi it
was paired with.

### C.2 Revert procedure (asi + ini together)

Reverting only one of the two is the failure mode to avoid: the guards changed between builds, so an old
asi with a new ini silently runs different guard flags than either was tested with.

1. Close the game (both instances). An asi cannot be replaced under a live process.
2. Back up what is deployed right now, so the "bad" build is still inspectable:
   `Copy-Item <game>\AC4Coop.asi <repo>\dist\builds\pre-rollback-<yyyyMMdd-HHmmss>.asi`
   `Copy-Item <game>\AC4Coop.ini <repo>\dist\builds\pre-rollback-<yyyyMMdd-HHmmss>.ini`
3. Copy the last known-good pair in:
   `Copy-Item dist\builds\ORCH-90761354.asi "<game>\AC4Coop.asi"`
   `Copy-Item dist\builds\AC4Coop.ini.20261108-160813.bak "<game>\AC4Coop.ini"`
   (substitute the pair that matched the last good run; `REL-*.asi` if you are going back past the guard
   work, in which case also re-check which guard keys that build even reads.)
4. Confirm the proto stamp matches the peer's: this build is **proto 11** (it read proto 10 before the proto-11 bump; a 10/9 peer is now refused with a logged `expected=11`); if the peer is on anything else
   the link is dropped as `DEC_PROTO`, not "fixed".
5. Restart both machines **and** confirm the log's first lines name the build you just copied
   (`[Build] asi=<hash>`). If the hash is not the file you copied, something else is loading that ASI.
6. Re-run the smallest gate in `GATES.md` / `TEST-CHECKLIST-2PC.md` before calling it rolled back.

Rolling back the **ini alone** is legitimate for a config A/B (it needs no restart of the peer), but say so
explicitly: "ini-only revert to `<file>`" — do not let it be mistaken for a code rollback.

### C.3 Save safety — read before running anything with `ShipTest=1`

**The ship-test harness can sink quest ships.** `ShipTest` (`phase1.cpp:2286`) plus
`ShipTestFracPct=45` / `ShipTestRadiusM=250` damages ships in a radius around the player. A damaged quest
ship can be sunk by the game, and then the objective it belongs to is not completable. Nothing in this mod
rolls a ship back — there is no undo. The only procedure that works is: **back up the save folder first.**

The repo does record the save root, twice, and the two disagree — use the first, and check the second if it
is empty:

* `ops/TWO-MACHINE-RUNBOOK.md:78` — `$save = "$env:LOCALAPPDATA\Ubisoft Game Launcher\savegames"`
  (the runbook's path, i.e. the current Ubisoft Connect / Ubisoft Game Launcher location).
* `ops/GRAPHICS-MODLOG.md:98` — the explicit older path
  `C:\Program Files (x86)\Ubisoft\Ubisoft Game Launcher\savegames\<account-guid>\437\*`
  (game id **437**). That note also says `um scan`'s Documents suggestion is wrong, and that folder
  **66088** belongs to a different SKU and does not appear in the current install.

Procedure:

```powershell
# 1. Close the game first - the save files are written on save/exit.
# 2. Copy the whole savegames tree, not just folder 437; the account GUID is per-machine.
$save = "$env:LOCALAPPDATA\Ubisoft Game Launcher\savegames"
if (-not (Test-Path $save)) { $save = "C:\Program Files (x86)\Ubisoft\Ubisoft Game Launcher\savegames" }
um backup create "$save" --name ac4-saves-pre-shiptest     # or: Copy-Item -Recurse
# 3. Only now set ShipTest=1 (and set it straight back to 0 afterwards).
```

Restore = close the game, copy the backup back over the folder, launch, load the save, confirm the quest
ship is still afloat. Do this on the **host** machine: the guest never owns the world state.

Two related cautions from the same surface, both real and both cheap to avoid:

* `CombatTest` (`phase1.cpp:8236`) kills one guard by writing the dead encoding. The ini comment says it
  explicitly: *"Do NOT press this on a guard a mission script owns; killing one can break that objective."*
* `IntegratePuppet`/`RegisterPad1` spawn a second player entity. If the process dies with a puppet in the
  world, the ghost it leaves behind is engine state pointing at freed memory — the despawn path is one of
  the top-5 exception sites in the guard policy (`phase1.cpp:1676`). Prefer quitting from a clean state
  (no puppet integrated) when you are done testing.

Every `ShipTest=1` session is a save-risk session. Log the save backup path in the run notes next to the
build hash — the rollback in C.2 restores *code*, never *progress*.

---

## D. CONFIG finding of `FINAL-VERIFICATION.md` — resolved 2026-11-08: `ops/release.ini` is the only ini

**Record (one line):** `ref/AC4Coop/AC4Coop.ini` is a lab ini inside the `ref/AC4Coop` submodule and is
**not** a shipping profile — `ops/release.ini` is the only one; do not copy it, do not "fix" it, and do not
diff it in a CONFIG check.

Why that shape, and not a synced copy of the shipping profile: `ref/AC4Coop` is a gitlink in this repo
(mode 160000) and `AC4Coop.ini` is tracked **inside** that submodule, so any edit — including a generated
copy carrying a "regenerate from `ops/release.ini`" header — is a change in a second repository that
nothing in this tree regenerates, verifies or commits. A copy drifts silently the moment either side is
edited; a single authoritative file cannot. So the parent repo owns no ini copy, and `ops/README.md`
points every reader at `ops/release.ini`.

Measured 2026-11-08 by parsing both files, every section (not by grep):

| | `ref/AC4Coop/AC4Coop.ini` | `ops/release.ini` |
|---|---|---|
| keys | **33** — 3 `[Display]`, 24 `[Coop]`, 6 `[Net]` | **85** — 3 `[Display]`, 74 `[Coop]`, 8 `[Net]` |
| of which code-read | 33 | 84 (74 `[Coop]` = 73 code keys + inert `GamerProbe`) |
| `[Net]` keys | 6: `Enabled`, `PeerIP`, `LocalPort`, `PeerPort`, `Interpolation`, `InterpDelayMs` | 8: adds `SnapshotHz`, `InterpMaxExtrapMs` |
| missing vs release | **52** — 50 `[Coop]`, 2 `[Net]` | — |
| extra vs release | none | — |
| value drift | `NullReturnObserver=1`, `DisableSpawns=1`, `ForceWindowedMs=5000`, `PeerPort=47802` | `0`, `0`, `0`, `47801` |

Debug-leak grep over the source-tree ini — `ShipTest|ShipDump|ShipDumpFloats|Probe|Diag|GhostProxy|`
`DamageRelay|HostileOnly|VPadEnable|NullReturnObserver|GuardNullActionTarget` set to **1**: **1 hit,
`NullReturnObserver=1`**. The other ten are absent from that file and therefore at their code default,
which is 0 for all of them. `GhostMarkerSuppress` is also absent there, but its code default is 1, so the
marker fix is active — not a regression. The live game ini at `D:\SteamLibrary\...` was not read or
touched by this fix.

Correction for the next verification: `FINAL-VERIFICATION.md` §6 compared "the `[Net]` keys `Enabled /
ShipGhost / ShipHPSync / DamageRelay / GhostProxy / GhostMarkerSuppress / HostileOnly / ShipTest`". Only
`Enabled` is a `[Net]` key; the other seven are `[Coop]` keys (`INI-KEYS.md` §1). The check mixed
sections, which is what produced the "missing 7 of the 8 `[Net]` keys" framing — the real `[Net]` gap is
**2** keys (`SnapshotHz`, `InterpMaxExtrapMs`), and the removal of `GhostMarkerSuppress` is a code default
of 1, not a lost setting. Re-issue the check as section-qualified key names against `ops/release.ini` and
the staged kit.
