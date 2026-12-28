# RUN-TEST — ActionGuard (null-action-target guard) loopback run

Prepared 2026-10-23. One machine, one game launch, no peer needed beyond the loopback self-peer.
Goal: prove the built `action_guard` hook removes the A1/A2 action-lane crash **with the action lane
actually exercised**.

---

## 1. What was deployed

| item | path | size | sha256 |
|---|---|---|---|
| NEW asi (deployed) | `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4Coop.asi` | 236,032 B | `417D56D56FBB4F6BEB1A837EDC5061512125FFAB71AEC87023A6E795564DBBC0` |
| build of record (source) | `bf-coop\ref\AC4Coop\bin\AC4Coop.asi` | 236,032 B | `417D56D56FBB4F6BEB1A837EDC5061512125FFAB71AEC87023A6E795564DBBC0` |
| OLD asi (replaced) | same game path (now in backup) | 234,496 B | `5B87CCEE663D5750A55BC7D9D7DF56D8B834A662F5C02D99870D62436465BC9B` |
| OLD ini (replaced) | `<game>\AC4Coop.ini` (now in backup) | 7,111 B | `E27B95BF5F25B513D3612D3211410ACB6B3630A64775F68490DBEA77775B61ED` |
| NEW ini (deployed) | `<game>\AC4Coop.ini` | 7,315 B | `563C5EDFBBFE40B301BF196DE081941824C1302A50BA394811D07D001F641409` |
| NEW ini (archived) | `bf-coop\test-ini\actionguard-loopback.ini` | 7,315 B | `563C5EDFBBFE40B301BF196DE081941824C1302A50BA394811D07D001F641409` |

**Backup (verified hash-identical to the pre-change files):**
`bf-coop\backups\20261023-101436-pre-actionguard\` → `AC4Coop.asi` (234,496 B, `5B87CCEE…65BC9B`),
`AC4Coop.ini` (7,111 B, `E27B95BF…5B61ED`).

Preflight on the deployed binary (ASCII scan): `[AG] guard installed` ✔, `[AG] install FAILED` ✔,
`[AG] null target` ✔, `GuardNullActionTarget` ✔, `[Net] action ->` ✔, `[Net] cap action` ✔,
`AC4Coop_action_guard.log` ✔. (No `sub_679220` literal — symbols are stripped, expected.)

---

## 2. Why this config (the A1/A2 finding)

The 2026-10-18 record (`MODLOG.md` § *2026-10-18 (20:00-21:00) — FocusFlags disproved…*) gives the
run table verbatim:

```
| A1 | parked 2 m | on  | yes | crash 0x681AED |
| A2 | parked 2 m | on  | yes | crash 0x6797DC |
| B  | none (Enabled=0) | — | yes (repeated) | survived |
| A3 | parked 2 m | off (DriveActions=0 + HybridLoco=0) | yes | survived 420 s, 24,685 log lines, 0 action lines |
```

The loopback/"action lane on" recipe that the modlog records for these runs is (MODLOG:2223 /
MODLOG:2280): `LocalPort=47801 PeerPort=47801`, `[Coop] DriveActions=1 DisablePuppetAI=1
HybridLoco=1 DisableSpawns=1`.

**Resolution of the gating nuance.** `phase1.cpp:1196-1199`:

```cpp
bool hybrid     = (g_hybridLoco != 0);
bool peerGround = (s.contextId == CTX_GROUND);
bool aiOff   = hybrid ? !peerGround : (g_disablePuppetAI != 0);
bool actNow  = hybrid ? !peerGround : (g_driveActions   != 0);   // run our action replication?
```

A3 is the only row that names `HybridLoco`, and it had to set **both** `DriveActions=0` *and*
`HybridLoco=0` to get the lane off — so A1/A2 ran `DriveActions=1` with **`HybridLoco` still at the
shipped/deployed default of `1`** (deployed ini line 70 was `HybridLoco=1`). Consequence: in A1/A2
the action lane only fired while `peerGround` was false, i.e. the crashing playback came from a
**non-ground** context (jump/combat/kill-move context reported by the self-peer), not from flat-ground
guard combat. That is also why A3 logged `0 action lines`.

Therefore this test sets **`HybridLoco=0` + `DriveActions=1`**: `actNow` then reduces to
`g_driveActions != 0`, which is true in **every** context, ground included — the lane is guaranteed to
be exercised while the guard fight happens on the ground.

---

## 3. Exact ini diff (`<game>\AC4Coop.ini`, old → new)

| key | old | new |
|---|---|---|
| `[Net] PeerIP` | `26.x.x.x` | `127.0.0.1` |
| `[Coop] HybridLoco` | `1` | `0` |
| `[Coop] DisableSpawns` | `0` | `1` |
| `[Coop] GuardNullActionTarget` | *(absent)* | `1` (+2 comment lines above it) |

Everything else is byte-identical (7,111 → 7,315 B; 119 → 122 lines; +3 lines are the two ActionGuard
comments and the new key). Unchanged and relevant: `[Net] Enabled=1`, `LocalPort=47801`,
`PeerPort=47801`, `Interpolation=1`, `InterpDelayMs=150`, `[Coop] DriveActions=1`,
`DisablePuppetAI=1`, `DriveContext=0`, `DriveContextMask=0x440`, `IntegratePuppet=1`,
`RegisterPad1=0`, `ReloadBuilder=0`, `EntitySync=1`, `EntityHost=1`, `EntitySelfTest=0`,
`ShipPassenger=1`, `RelevanceRadiusM=250`, `SceneAware=0`, `CrowdProbeIntegrate=0`, `[Display]`
as before.

Notes:
- `PuppetParkX` is **not** in the ini and was left absent (default 0) — the loopback puppet spawns at
  the player's own position, which already satisfies "within ~2 m". Add `PuppetParkX=2` only if you
  need the body visibly offset; the value is read as metres.
- `Enabled=1` and `IntegratePuppet=1` were already correct, so the puppet can exist. Nothing else
  needed fixing.
- `DisableSpawns=1` is required by the test recipe, but it declines **new** ambient spawns — start the
  fight on guards that already exist in the district. `EntitySync=1 EntityHost=1` are left exactly as
  they were in the A1/A2 baseline (they were on then too, and guard combat worked).

---

## 4. Procedure (one launch, do not repeat)

1. Clear old logs first (optional but recommended), in the game folder:
   `del phase1_log_*.txt AC4Coop_action_guard.log`
2. Launch Black Flag **once** (Steam or `AC4BFSP.exe`). Do not launch a second instance.
3. Load a **free-roam** save (Havana is fine; the prologue breaks the player-node finder).
4. Wait for the puppet to appear (`[Net] Enabled=1` auto-spawns it). If it does not appear within
   ~30 s, press **F6** to spawn it locally. Confirm one puppet body near you.
5. Confirm the guard hook installed: `AC4Coop_action_guard.log` must contain
   `[AG] guard installed @ 0x00679220 …`. If it says `[AG] install FAILED` or the file is missing,
   **stop — the run is void**.
6. Stay on the ground and start a fight with a patrol/guard group. Keep the puppet within ~2 m of you
   (it spawns on top of you; if it drifts, walk back to it).
7. Fight continuously for **at least 7 minutes (420 s)**, staying in guard combat. Mix in melee,
   counters, and let guards attack. Do not sit in menus; do not alt-tab (the game pauses on focus loss).
8. After 7+ minutes: if the game is still alive, the survival criterion is met. Exit normally or
   alt-tab out and collect the logs.

If the game dies: note the time, then grab the WER dump name from `%LOCALAPPDATA%\CrashDumps`
(`AC4BFSP.exe.<pid>.dmp`) — its timestamp identifies the run.

---

## 5. Logs — exact paths and lines

| log | path | contents |
|---|---|---|
| phase 1 | `<game>\phase1_log_<pid>.txt` (module-relative, `phase1.cpp:165-168`) | `[Net] action ->`, `[Net] cap action`, `[Net] cap SWITCH`, `[Net]` state |
| action guard | `<game>\AC4Coop_action_guard.log` (CWD-relative `.\\`, `action_guard.cpp:196`) | `[AG] …` |
| phase 0 | `<game>\phase0_log.txt` | attach, hotkeys, `[AG] disabled by …` |

Lines that matter:

- `[AG] guard installed @ 0x00679220 (steal=7, resume=0x00679227)` — hook live (PASS precondition).
- `[AG] null target node=… outer=… a114=00000000 a118=… fc=…` — the guard fired on a genuinely
  target-less node. **Must be > 0 for a PASS** (throttled).
- `[AG] hits=N (throttled)` — periodic count.
- `[AG] install FAILED @ 0x00679220` — FAIL.
- `[Net] action -> <alias> ch=… ly=… ratio=… blendIn=… (puppet, cur was …)` — the action lane
  actually replayed a peer action. **Must be > 0 for a PASS.**
- `[Net] cap action=… ch=… ly=… blend(n=…)={…}` / `[Net] cap SWITCH …` — captured peer action.

Counting (PowerShell, from the game folder):

```powershell
$g = "D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag"
$l = Get-ChildItem $g -Filter 'phase1_log_*.txt' | Sort-Object LastWriteTime | Select-Object -Last 1
"action lines : " + (Select-String -LiteralPath $l.FullName -Pattern '\[Net\] action ->' -AllMatches).Count
"ag null      : " + (Select-String -LiteralPath "$g\AC4Coop_action_guard.log" -Pattern '\[AG\] null target' -AllMatches).Count
"ag installed : " + (Select-String -LiteralPath "$g\AC4Coop_action_guard.log" -Pattern '\[AG\] guard installed' -AllMatches).Count
"ag failed    : " + (Select-String -LiteralPath "$g\AC4Coop_action_guard.log" -Pattern 'install FAILED' -AllMatches).Count
```

---

## 6. Verdict

**PASS** = all three:
1. the process survives **≥ 420 s** in a guard fight, **and**
2. `[AG] null target` count **> 0** (the guard was actually needed), **and**
3. `[Net] action ->` count **> 0** (the action lane was actually exercised — cf. A3's `0 action lines`).

**FAIL** =
- any crash (record `%LOCALAPPDATA%\CrashDumps\AC4BFSP.exe.<pid>.dmp`; expect a fault address of
  `0x681AED` / `0x6797DC` again if the fix is wrong, or a *new* address such as `0x681B2B`,
  `0x681B4F`, `0x681B61`, `0x67986E`, `0x6797E4`, `0x679826` — those are the latent siblings), **or**
- `[AG] install FAILED` / no `[AG] guard installed` line, **or**
- `[Net] action ->` count == 0 → **inconclusive, not a pass** (the lane never ran; likely the puppet
  or the peer packet path failed — check `[Net]`/"puppet" lines and the UDP port).

Port gotcha: if the log shows a bind failure (10048), a dead process still owns 47801 — pick a fresh
pair, e.g. `LocalPort=47901 PeerPort=47901`, and re-check that the puppet appears.

---

## 7. How to revert

**Full revert (binary + config):**

```powershell
$g  = "D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag"
$bk = "C:\Users\Administrator\Documents\Default Project\projects\assassins-creed\bf-coop\backups\20261023-101436-pre-actionguard"
Copy-Item -LiteralPath "$bk\AC4Coop.asi" -Destination "$g\AC4Coop.asi" -Force
Copy-Item -LiteralPath "$bk\AC4Coop.ini" -Destination "$g\AC4Coop.ini" -Force
Get-FileHash -LiteralPath "$g\AC4Coop.asi" -Algorithm SHA256   # expect 5B87CCEE…65BC9B (234,496 B)
Get-FileHash -LiteralPath "$g\AC4Coop.ini" -Algorithm SHA256   # expect E27B95BF…5B61ED (7,111 B)
```

**A/B without reverting the binary:** set `[Coop] GuardNullActionTarget=0` in `<game>\AC4Coop.ini`
(the hook is never installed; the code is completely unpatched). The mod logs
`[AG] disabled by [Coop] GuardNullActionTarget=0` to the debugger only — the `[AG]` log file stays
empty, which is the expected signature of the disabled state.
