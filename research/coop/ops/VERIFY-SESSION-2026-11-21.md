# One verification session — seven open questions, ordered so nothing needs a second run

Every remaining item now needs the game rather than more decompilation, and the pattern that has been wasting
runs is **one run per question**. This is the batch: a fixed order where each step is cheap, and later steps
do not depend on earlier ones passing.

Build under test: `feat/integration-1121` @ **`a8a1165`**, ASI 838,656 B
sha256 `db928886219fcbcb2f7a28135c007e9825d93ff2dcb126ba8e1b085a17ec35f7`, `tree=clean`, gate `VERDICT: OK`.
Deployed to `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4Coop.asi`.

> If the in-game `[Build]` line does not say exactly `asi=db928886… commit=a8a1165 tree=clean`, **stop** —
> every other result is then about a different binary. Earlier builds have flipped branches mid-session.

## 0. Flags for this run

```ini
[Coop]
ShipMirror=1
CoordSync=1
CoordEnum=1          ; the 10 s vtable census — step 2 is impossible without it (it defaults to 0)
SailTestCycle=1
GuardActionLane=1
CombatTimingProbe=1
WalkNullGuard=1
ProxySkipWalk=0
AiOffProbe=1
BoardObjectiveSync=1
HelmSync=1
ShipTuning=1         ; probe only
ShipTuningProbe=1
ShipTuningApply=0    ; NOTHING is written; this answers the sharing question at zero risk
```

`AiOffProbe` fires **once per process**, so it must be on from launch. Everything else can be on together;
only `ProxySkipWalk` is deliberately off (it is the documented alternative to the guard and kills the view's
render), and `ShipTuningApply` is off because a probe is all this session needs.

All of the above are already set in the live `AC4Coop.ini` on the test install.

## 1. Order, and what each step settles

### Step 1 — provenance and the guard (30 s after load, no gameplay)

```powershell
$g = "D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag"
foreach ($p in <pids>) {
  Select-String "$g\phase1_log_$p.txt" -Pattern '\[Build\]' | Select -First 1
  Select-String "$g\AC4Coop_walk_guard_$p.log" -Pattern 'WalkGuard'
}
```

| pass | fail |
|---|---|
| `[Build] … commit=447adaa tree=clean` | any other commit/dirty |
| `[WalkGuard] installed 75A1F0=… 75A1B0=…` | `install FAILED` (the bytes printed name the bad site) |

`[WalkGuard] null L hit n=N` may be **zero** — the crash is intermittent (one run created five proxies with no
guard and survived). A hit is evidence the guard is doing work, not an alarm. Absence is not a fail.

### Step 2 — is `GcLBoardingBattle` reachable at all? (free, census is every 10 s)

```powershell
Select-String "$g\phase1_log_*.txt" -Pattern '\[CoordE\] vt=026AEFD8'
```

`n>0` ⇒ the boarding-objective lane is live. **Absent ⇒ it is inert** and gains a different enumeration; do not
spend a boarding on step 6 until this is answered.

### Step 2b — do two ships share one detection block? (probe only, writes nothing)

`ShipTuning=1 ShipTuningProbe=1 ShipTuningApply=0`. With **two ships of the same archetype** in view:

```powershell
Select-String "$g\phase1_log_*.txt" -Pattern '\[Tune\] ship='
```

```
[Tune] ship=%016llX cached=%p override=%p block=%p hsz=%d sharedDefault=%d
```

| pass | meaning |
|---|---|
| `cached` differs between two same-archetype ships, `sharedDefault=0` | the block is per-instance — per-ship tuning is implementable |
| `sharedDefault=1`, or two ships print the same `block`/`base` | shared object — per-ship tuning needs a clone, and `Apply` will (correctly) refuse |

`override=04DD5F8C` in the log is the exe-image default, not a bug: it means that ship resolves to the shared
block. This is the check `ship-tuning-2026-11-21.md` leaves `[UNPROVEN]`, and it costs a log line rather than an
assumption.

### Step 3 — the decisions lane gate: one `[AiOff]` pair

Walk near a guard NPC (no combat needed), then:

```powershell
Select-String "$g\phase1_log_*.txt" -Pattern '\[AiOff\]'
```

```
[AiOff] target=… bhv=… before cnt=… node=… n107=…
[AiOff] after  cnt=… node=… n107=… verdict=A|B|C
```

| verdict | meaning | next |
|---|---|---|
| **A** | disabling the decision sub-object leaves `cnt>0` and 107 present | the decisions lane can run on a behaviour-disabled copy — build it |
| **B** | `cnt` collapses to 0 | copies need the `sub_52C260` rebind first |
| **C** | unchanged | stale-owner risk (evidence list #4); try the paired rebind |

This single line is worth more than any other item in the run — it decides whether enemy ships can be given
mirrored decisions at all.

### Step 4 — helm presence (needs a ship you can helm)

Take the helm, wait 2 s, release it, wait 2 s. Read **both** logs:

```powershell
Select-String "$g\phase1_log_*.txt" -Pattern '\[CoordS\] helm'
```

| pass | fail |
|---|---|
| `via=lever` on the *other* machine within ~0.5 s of each change | nothing on the other side |
| `helm stats ok>=2 noop=* stale=0 refused=0 bad=0` | `refused>0` while on your own ship, or `bad>0` |

`via=noop` on the *sending* side is correct and expected (it is the echo the tx cache suppresses).
**Not in this run:** steering — rudder/throttle sync waits on the control-block decode.

### Step 5 — sail/hull regression (already proven; keep it honest)

```powershell
Select-String "$g\phase1_log_*.txt" -Pattern '\[CoordS\] rx vt=' | Measure-Object
Select-String "$g\phase1_log_*.txt" -Pattern 'hull' | Select -Last 8
```

Pass = the hull chain descends and does **not** snap back (`stale=0 unres` may be non-zero and is expected).
If this regresses, the new schema rows broke the old one — that is the failure mode to watch.

### Step 6 — boarding objectives (needs a real boarding)

Board a ship, kill the captain. Then:

```powershell
Select-String "$g\phase1_log_*.txt" -Pattern '\[CoordS\] obj'
```

| pass | fail |
|---|---|
| `applied` matches the host's value and `after2s` equals `applied` for the captain slot | `after2s` returns to `before` ⇒ **`revert`**, raw write does not hold |
| `stats … bad=0` | `bad>0` |

`revert` is a **result**, not a bug to retry: it would mean applying through `sub_14AA010`/`sub_14AA0B0` with
their preconditions instead of writing the field.

### Step 7 — the soak that has never happened

With `ShipMirror=1`, sail around AI ships for **10 minutes** (previous guests died in 2–4 min). Check at the end:

```powershell
Get-Process AC4BFSP -ErrorAction SilentlyContinue | Measure-Object
Get-ChildItem "$env:LOCALAPPDATA\CrashDumps\AC4BFSP*" | Where LastWriteTime -gt (Get-Date).AddMinutes(-12)
Select-String "$g\phase1_log_*.txt" -Pattern 'EXCEPTION' | Measure-Object
Select-String "$g\phase1_log_*.txt" -Pattern '\[ShipMirror\] stat' | Select -Last 1
```

| pass | fail |
|---|---|
| both pids alive, no dump, `EXCEPTION` count 0, `live>0`, `meanErr<0.5` | any dump — cite `0x0035a1f8` vs other offset |

If a dump appears **despite** `[WalkGuard] installed`, that is the second bug (the garbage-lock crash,
`0x194d2` at `X+0x104`), and the guard was never meant to cover it.

## 2. Result table to fill in

| # | item | flag | result | evidence line |
|---|---|---|---|---|
| 1 | provenance + guard installed | `WalkNullGuard` | | |
| 2 | `GcLBoardingBattle` reachable | — | | `[CoordE] vt=026AEFD8` |
| 2b | detection block per-instance or shared | `ShipTuning*` | | `[Tune] ship=… sharedDefault=` |
| 3 | AI-off verdict | `AiOffProbe` | | `[AiOff] after … verdict=` |
| 4 | helm presence both ways | `HelmSync` | | `[CoordS] helm` |
| 5 | sail/hull no regression | `CoordSync` | | hull chain |
| 6 | boarding objective sticks | `BoardObjectiveSync` | | `after2s` |
| 7 | 10-minute soak | `ShipMirror` | | no dump |

## 3. What cannot be settled by this run

- **Two-machine behaviour.** Everything here is same-machine two-copy. Cross-machine timing, and whether
  registry ids for the boarding parent match across processes (`objective-identity.md:435-437`), stay
  `[UNPROVEN]` until a second PC is used.
- **Forts.** No `GcLNavalFort` instance has ever been observed; the lane stays blocked on finding one.
- **Steering** — closed as a **non-goal**, not pending: case `0xD` of the ship handler is not rudder/throttle
  (`+0x504` is a length, 11 of the 16 bytes have no reader, and the intersection of `+0x50x` readers with
  `+0xCC` is empty across a 168-hit sweep). The helm lane stays presence-only; the ship transform is what
  replicates.
- **Visual correctness** of mirrored sails and of proxies at heading — only state has been verified; nobody has
  looked at the screen and confirmed the model faces the right way.

## 4. Results, 2026-11-22 (Claude, unattended two-copy runs at sea; owner absent)
| # | item | result | evidence |
|---|---|---|---|
| 1 | provenance + guard installed | PASS | `commit=a8a1165 tree=clean`; `[WalkGuard] installed` on both copies |
| 2 | `GcLBoardingBattle` reachable | PASS | `[CoordE] vt=026AEFD8 n=1` on both copies |
| 2b | detection block shared? | INCONCLUSIVE | no `[Tune] ship=` line at the rig's spot |
| 3 | AI-off verdict | NOT RUN | `[AiOff] skip reason=helper-unreadable` (no guard at sea) |
| 4 | helm presence | NOT RUN | needs a person |
| 5 | sail/hull regression | INCONCLUSIVE | no `[Sail] testcycle` line: `GetLocalShip()` returned no ship (player on deck, not sailing) |
| 6 | boarding objective | NOT RUN | needs a boarding |
| 7 | 10-minute soak | FAIL on `a8a1165`, then PASS x2 on `a3a0a12d` with `ShipMirrorInstantiate=1` | `ref/AC4Coop-sail/docs/evidence/walk-guard-ext-2026-11-22.md` |

Deployed now: `feat/integration-1121` @ `8ba74a6`, asi `d2a3b0cd…` (instantiate route on by default).
