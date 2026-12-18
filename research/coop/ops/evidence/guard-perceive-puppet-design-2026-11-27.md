# Guards perceive the puppet as a second target — gate audit + design, 2026-11-27

RE + design only. No `src/` change. Builds on `guard-perception-of-puppet-2026-11-13.md` (S3, cited "S3 §n"), the
repo code at `ref/AC4Coop-sail/src/{guard_sight,guard_poi,react_probe}.cpp`, and the live runs in
`ref/AC4Coop-sail/docs/evidence/conflict-gate-2026-11-17.md` and `ops/evidence/two-instance-2026-11-27.md`.

```
BINARIES : AC4BFSP.exe  IDA session 4b0f0b4a (AC4BFSP.exe.i64, base 0x400000)
           AC4BFMP.exe  IDA session a779cbe8 (AC4BFMP.exe.i64, base 0x400000)
METHOD   : ida-pro-mcp (idalib): get_bytes, decompile, disasm, xref_query (paginated), find_bytes. Nothing patched,
           renamed or defined in either IDB.
SOURCE   : ref/AC4Coop-sail working tree as on disk 2026-11-27 (commit not recorded by this task).
```

## 0. Summary

* The "4 gates" are S3's G1–G4. **Three of them are already redirected** by existing hooks. The redirects work only
  partly: in live runs the puppet was chosen as the sight target 96/96 and 101/101 times, and one detection with target
  PUPPET escalated to `StartConflict(guard, PUPPET)` (conflict-gate §"notoriety rerun", arm 1 phase C).
* What remains is **not one more GetPlayer call**. Four design faults sit on top of the existing hooks (§2.2), plus a
  world-level hostility context that belongs to the host player (§2.3). The fix proposed below changes the *choice
  rule* at the existing sites. It does not add new patch sites, except as an option.

## 1. The four gates (AC4BFSP), re-verified today

All sites were read with `get_bytes` today. Each one is an `E8 rel32 → 0x70E810`, except the `E9` tail at `0x6F6026`.

`World::GetPlayer` `0x70E810` (bytes `8b 81 f8 07 00 00 8b 48 04 e9 22 7d 02 00`): `__thiscall`, `ecx = World*`, no stack
arguments; returns `Entity*` in `eax`. The full contract is in S3 §7.5. Code xrefs: **603** (`xref_query`, all 603 pages
read).

### G1 — CSLineOfSight player request: create `0x103D61D` and per-update retarget `0x103D7A1`

`sub_103D760` (periodic functor, S3 §1.1), decompile today:

```c
if ( sub_133FAA0(*(this + 30)) ) return (*(int (__thiscall **)(int *))(*this + 56))(this);  /*0x103d780*/
sub_10364D0(this);
if ( *(this + 62) ) {                                              // los+0xF8 player request
  v3 = sub_70E810(*(_DWORD **)(*(this + 30) + 92));                /*0x103d7a1*/  GetPlayer(guard->world)
  v4 = v3 ? *(int **)(v3 + 200) : &dword_4DD5F8C;                  // handle +0xC8
  v6 = _InterlockedExchange(v5, (__int32)v4);                      /*0x103d7d6*/  req+0 = target handle
  sub_1039070(*(this + 62), 0);                                    /*0x103d804*/  evaluate (async)
  if ( (*(_BYTE *)(*(this + 62) + 16) & 4) == 0 ) { ... *((_BYTE *)this + 296) = 0; ... }
}
for ( each req in los+0xFC ) sub_1039070(*v8, 0);                  /*0x103d877*/
```

* **Uses the player pointer for:** the target handle (`+0xC8`) written into `req+0`. All geometry is computed in
  `sub_1039070` from that handle: range, vertical limit, cone and occlusion ray (S3 §1.1, L6–L9).
* **State written:**
  * `req+0x10` flag bits (cone 1, visible 2, blocked 4, async 0x40, range 0x100);
  * on async completion `sub_10363F0`, `sub_1002100(req, visible)`;
  * `sub_10320C0(los, req)` when visible.

`sub_1002100` (today):

```c
v3 = *(this + 8);                                                  // req+0x10
if ( (v3 & 0x200) != 0 && a2 != ((v3 & 2) != 0) )
  sub_FA4470(this + 2, a2, 0);                                     /*0x1002124*/  UpdateLOSUIEvent(req+4 = OBSERVER)
```

`sub_FA4470`: event `+8` = `*a1` (the **observer** handle), `+12` = visible. It is posted by `sub_649FE0(sub_6E5470())`
and **carries no target**.

`sub_10320C0` (today): for kind 1 it calls `sub_102DD90(8, target, cone)` and, if `sub_133AE10`, also 95. For any other
kind it calls `sub_17114C0(guard,target)` and then 118 / 119. `sub_102DD90` writes `event+8 = target+0xC8` and
`event+0xC = guard+0xC8`, then `sub_64A020(event, guard)`.

**So the stimulus already carries the target identity; the HUD LOS event does not.**

The create site `0x103D61D` in `sub_103D5A0` writes the same `req+0` once, when the request is created (S3 §1.1, bytes
`e8 ee 11 6d ff`).

### G2 — AddRequest kind routing `0x103D250` (no GetPlayer call)

This gate is structural, not a call: a target with `(e+0x9C)&7 == 1` can only go into the single `+0xF8` slot, and G1
overwrites that slot on every update (S3 §1.1, disasm `0103D27C..0103D286`). It is **not re-read today.**

Consequence: **one player-kind target per guard sensor per tick.** The existing redirect works *inside* this
constraint: it chooses which body occupies the slot.

### G3 — CRLDetect start `0x131EFD5` in `sub_131EF30`

```c
_InterlockedExchange((volatile __int32 *)(this + 100), (__int32)v3);    // +0x64 = guard handle
v5 = sub_70E810(*(_DWORD **)((... *(this + 100) ...) + 0x5C));          /*0x131efd5*/
v25 = v5 ? *(int **)(v5 + 200) : &dword_4DD5F8C;
v6  = _InterlockedExchange((volatile __int32 *)(this + 116), (__int32)v25);  /*0x131f014*/  +0x74 = target
... *(_BYTE *)(this + 396) = 1; sub_777350((void *)(this + 304), sub_7B0BA0());   // Channel listener
```

`sub_1055CB0` (CRLDetectParams CreateReaction, today) had **already** set the target from the stimulus:

```c
v7 = *(_DWORD *)(a3 + 8);                                   /*0x1055d00*/  stim+8 = stimulus target handle
v8 = _InterlockedExchange((volatile __int32 *)(v6 + 116), v7); /*0x1055d12*/  CRLDetect+0x74 = stim target
...
return (unsigned __int8)sub_128AFF0(a2, v6) != 0;           /*0x1055e20*/
```

* **The engine therefore throws away the stimulus's own target at start and replaces it with GetPlayer.** In SP the two
  are equal, so the overwrite is harmless there.
* **State written:** `+0x74`. The escalation sender `sub_133CBA0` copies `+0x74` into `event+8` (S3 §7.3). Live, it
  reached `StartConflict(guard, PUPPET)`.
* `+0x188` is the detection-speed product `sub_1314AE0`. Its factors are written by helpers that reach GetPlayer
  through G4.

### G4 — helpers used by CRLDetect's statechart (S3 §7.2)

| site | function | xrefs | decides | redirectable per guard |
|---|---|---|---|---|
| `0x6F6026` (`e9 e5 87 01 00`, tail of `sub_6F6010`) | `GetPlayer(e->world)` | 121 | distance / speed modifier (`0x1325400`, writes `CRLDetect+0x160`) | yes (arg `e` = guard) |
| `0x65A688` (`e8 83 41 0b 00`) | `sub_65A660(e, r)` "e within r of player" | 50 | `0x132ACD0` → `sub_1135B40(424)` | yes (`esi` = e) |
| `0x1B06D51` (`e8 ba 7a c0 fe`) | `sub_1B06D30(world)` | 19 | per-player flag table `sub_1B06C90(world)[ sub_5220D0(player)+0xFC ]`; `sub_1324D70` posts `dword_4DEEFC8` if byte `+8` | **no** (only the world is passed) |

`sub_1B06D30` (today):

```c
v2 = sub_1B06C90(a1); v4 = (void *)sub_70E810(a1);          /*0x1b06d51*/
if ( v4 && (v5 = sub_5220D0(v4)) ) return *(_DWORD *)(v2 + 4 * *(_DWORD *)(v5 + 252) + 4);
```

### Not-a-gate but on the path: CanReact `0x1076110` (S3 §8.1)

* R3 faction: `0x107623E`.
* R5 alert-state query: `0x1076260`. It is world-level (`AS = *(*(G+0x5C)+0x8E0)`); only its statechart sub-query
  depends on the target.

## 2. Existing hooks vs the gates

### 2.1 Map

| gate / check | hook (ini key) | file | what it does | covered? |
|---|---|---|---|---|
| G1 create `0x103D61D` | `StubCreate` (`GuardSeesPuppet`) | guard_sight.cpp:200 | first choice per guard: the nearer of {player, puppet} | **yes** |
| G1 retarget `0x103D7A1` | `StubRetarget` (`GuardSeesPuppet`) | guard_sight.cpp:215 | nearer body; switches only when the other is 3 m nearer and the choice is ≥ 2 s old; table of 256 guards | **yes** (rule is distance-only, see F1) |
| G2 single slot | — | — | slot contents are replaced by the stub (the puppet's handle goes into `req+0`), so the kind-1 routing never runs for the puppet | n/a by construction; **one body per guard** (F2) |
| G3 `0x131EFD5` | `StubDetect` (`GuardSeesPuppet`) + `DetectKeepTarget` | guard_sight.cpp:140-196, 230 | mode 2: if DKT and `+0x74` (stimulus target) is the puppet, return the puppet; **otherwise return the sight table's choice** | **partly** (F3) |
| G4 `0x6F6010` | `PoiDetour` (`GuardPlayerOfInterest`) | guard_poi.cpp:103-143 | returns the puppet when `GuardSight::TracksPuppet(e)` (sight table, < 3 s), or with `GuardPoiFightTarget` when the fight target is the puppet | **yes, keyed on the sight table** (F4) |
| G4 `0x65A688` | `NearStub` (`GuardPlayerOfInterest`) | guard_poi.cpp:146 | same rule | yes (F4) |
| G4 `0x1B06D51` | — | — | — | **no** (not redirectable per guard) |
| R5 `0x1076260` | `R5Stub` (`AlertQueryAsPlayer`, installed only with `ReactProbe=1`) | react_probe.cpp:106-148, 155 | when `stim+8` is the puppet, asks R5 about the player's handle | yes, **but only if `ReactProbe=1`** (install gate at react_probe.cpp:155) |
| conflict end `0x17C013B`, drop action `0x29ED63C`, FM update `0x26DB734` | `ConflictKeepPuppet`, `FightKeepOnConflictEnd`, `FightOrderPuppet` | guard_poi.cpp | post-detection fight upkeep | downstream of perception; outside this design |

Live meaning of the reported counters (source lines above):

* `[Sight] puppetPicks=196` = Choose returned the puppet 196 times across all three modes in the report window
  (guard_sight.cpp:195, cleared per report).
* `[Poi] lentPuppet=600` = `PoiFor` returned the puppet 600 times (guard_poi.cpp:120).

**Neither counter shows that a guard saw or detected the puppet.** That signal is `req` bit 2 (SightProbe `VIS=`) plus
`detect=` and the target of `+0x74`.

### 2.2 What is still wrong (design faults in the existing hooks; source-verified, live effect UNVERIFIED unless cited)

* **F1 – choice by distance, not by visibility.**
  * The table picks the nearer body (guard_sight.cpp:180-191).
  * The owner-driven pass shows the failure: 54/54 retargets went to the puppet with `cone=0 VIS=0 range=0`
    (conflict-gate, owner-driven pass).
  * A guard locked on a nearer but unseen puppet is **blind to the host player** during that time. Hysteresis is
    2 s / 3 m.
  * A guard that faces a seen player 4 m away while the puppet stands 1 m behind its back switches to the puppet and
    loses the player.
* **F2 – one body per sensor tick (G2).** This is inherent to SP's single `+0xF8` slot. F1's rule decides which body
  wins.
* **F3 – G3 can retarget a detection away from the body that triggered it.**
  * With `DetectKeepTarget=0` the start returns the sight-table choice.
  * With `DetectKeepTarget=1` the stimulus target is kept **only when it is the puppet** (guard_sight.cpp:153-161). A
    reaction created for the PLAYER, on a guard whose table says puppet, is rewritten to the puppet.
  * The engine's own data says the correct value is `stim+8`, which is already stored in `+0x74` by `0x1055D12`.
* **F4 – the helpers follow the sight table, not the detection target.**
  * A CRLDetect whose `+0x74` is the player still gets puppet distance and speed from `sub_6F6010` while the table says
    puppet, and the reverse also happens.
  * The rooftop / vanish / speed modifiers then mix two bodies (S3 §3.2 risk 2, still open).

### 2.3 Not a GetPlayer gate, but blocks "detect a calm puppet" (UNVERIFIED as the cause)

* The puppet carries the host player's faction `FFADF4C0` (conflict-gate A1/A5).
* L5 / R4 / R5 read world alert state `World+0x8E0` and are world-level: **the host's notoriety and restricted-zone
  context decides whether any player-kind body is hostile on sight.**
* Measured: calm guards plus a non-hostile puppet gave VIS=36 and no detection (guest-provoke rerun). A non-hostile
  player also gave no detection (failed control, first A/B).
* So "guard detects the puppet" can only be as aggressive as the host player's context. Guest-side notoriety is not
  replicated. **This design does not change that**; it is a separate feature (§7, U6).

## 3. Minimal safe hook (design)

### 3.1 Rule: one per-guard *perceived target* record, written at G1 and G3, read at G4

```
PT[guard] = { body: PLAYER|PUPPET, src: SIGHT|DETECT, sinceMs, lastVisMs[2] }
```

1. **G1 `0x103D7A1` (decides the sight target), visibility-sticky instead of nearest.**
   * At stub entry, `esi = los` and `req = [los+0F8h]`. `req+0x10` still holds the result for the *previous* target
     (S3 §8.3).
   * If the previous target was visible (bit 2), refresh its `lastVisMs` and **keep it**.
   * Switch to the other body only if (a) the current one has not been visible for ≥ `T_lose` (1.5 s), and (b) the
     other is within the guard's sight range, from `sub_18779F0(G)+0x1C` (S3 L6; read-only float).
   * While the current one is not visible, alternate probes between the two bodies at ≥ `T_probe` (0.5 s) per body.
     With that cap, `UpdateLOSUIEvent` flaps at most every 0.5 s, and only when the visible bit actually changes
     (`sub_1002100`: posts only on change).
   * If both are visible, keep the current target. This is what stops a guard that sees the player being stolen by a
     nearer puppet behind it (F1).
2. **G1 create `0x103D61D`:** keep the existing rule (nearer body, decided once).
3. **G3 `0x131EFD5` (detection start): return the body that `+0x74` already holds**, when it resolves to player or
   puppet. Set `PT[guard] = {that body, DETECT}`. In every other case return the real GetPlayer (SP behaviour).
   * This is the engine's own CreateReaction value (`0x1055D12`). It needs no table guess and fixes F3. It replaces
     `DetectKeepTarget`.
4. **G4 `0x6F6010` / `0x65A688`:** lend the puppet iff `PT[guard].body == PUPPET` with `src == DETECT` and the record
   is < 3 s old, or the existing `GuardPoiFightTarget` condition holds. This keys the detection modifiers on the
   detection target (fixes F4). It no longer keys them on whatever the sensor is probing.
   * Sight-only puppet choices no longer lend: the sensor's probing must not move the player-distance modifiers.
5. **G4 `0x1B06D51`: leave it.** It is a world-level per-player flag and stays the host player's (risk R-c).

### 3.2 Per-site mechanics

All three G1/G3 sites keep the existing `E8 rel32` call-site replacement (guard_sight.cpp `PatchCall`, with every byte
verified before any patch). G4 keeps the existing detour and call redirect (guard_poi.cpp). The only change is the C
decision function.

| site | patch | conv. at site | regs/stack | observer | thread |
|---|---|---|---|---|---|
| `0x103D61D` | call-site (callee untouched) | thiscall `ecx=World*`; stub must `ret` (no imm); `[esp+4]` = caller's pushed `ebx`, do not touch | stub preserves `ebx esi edi ebp`; may clobber `eax ecx edx` flags (S3 §7.5; existing StubCreate complies) | `[edi+78h]` | not identified (U1) |
| `0x103D7A1` | call-site | same | same; `esi = los` | `[esi+78h]` | periodic functor rescheduled by `sub_A1DB60` (decompile `0x103d782`); thread not identified (U1) |
| `0x131EFD5` | call-site | same; `edx` = guard Entity* (must be saved before calling the real GetPlayer, as StubDetect does) | `esi = CRLDetect`; read `[esi+74h]` handle → `(h[2]>>31)&h[0]` | `edx` | CRLDetect start, after `sub_128AFF0` pushed the reaction (S3 §8); thread U1 |
| `0x6F6010` | 6-byte prologue detour `55 8B EC 8B 45 08` → trampoline | cdecl 1 arg, `retn`; 121 callers | PoiDetour saves `ecx edx` | arg | many callers, many threads possible (U1) |
| `0x65A688` | call-site | thiscall `ecx=world` | NearStub saves `ecx edx`; `esi` = e | `esi` | U1 |

* **Re-entrancy.**
  * The decision function calls only `GetTickCount64`, an SRW lock (no engine lock) and field reads under `__try`.
  * It must **not** call any engine function: rule "never call a lock-taking engine function under `__try`".
  * The current `SightProbe` calls `0x133A4C0` / `0x17114C0` under `__try` (guard_sight.cpp:127-131). Their lock
    behaviour is not read (U2). Keep them out of the new path.
  * `GetPrivateProfileIntA` every 2 s from engine threads is file I/O inside a hook (existing pattern). Prefer reading
    the flag on the main thread into an atomic.
* **Re-entrancy of GetPlayer itself:** the stubs call the real `0x70E810`. It has no lock: three loads plus a `jmp` to
  `0x736540` (three loads, `retn`).

### 3.3 Downstream code that assumes "target == local player" and must not see the puppet (or accept that it does)

| consumer | evidence | effect when target = puppet | handling |
|---|---|---|---|
| `UpdateLOSUIEvent` (vt `0x026887B8`) from `sub_1002100` | event has the observer only, no target (`sub_FA4470` above) | host HUD/LOS consumer is told "guard X sees" when X sees the **puppet** | UNVERIFIED what the consumer draws (U3). Option: in the G1 stub, if the target chosen is the puppet, clear `0x200` on `req+0x10` while it is the puppet (the bit is set in `0x103D612`; only `sub_1002100` tests it among the code read). That changes engine state: test-only behind a sub-flag. |
| CRLDetect audio "Detection Loop Start[ Rooftop]" (`0x133CAC0` via `sub_14A3260`) | S3 §1.3 | host hears detection sounds for the guest's detection | accept (cosmetic) or later gate |
| detection meter `CRLDetect+0x188` (`sub_1314AE0`) | S3 §1.3 | factors come from G4 helpers: with F4 fixed they follow `+0x74`; the `0x1B06D51` flag stays the player's | accept |
| world alert / notoriety `World+0x8E0`, `+0x908` | S3 L5, R4, R5 | puppet detection raises **the host's** world alert state | inherent in a shared world; replicate (§4) |
| `0x1055E70` (unclassified reaction filter: `sub_54D4D0()` → `GetPlayer` at `0x1055EA0`, compares to `a2[2]`) | decompile today | unknown | U4 |

## 4. Authority and replication

* **Host only.**
  * The host simulates guards (`EntityHost=1`, the `Phase1_IsEntityHost()` gate in every existing hook).
  * Live: host `puppetPicks=196`, guest `0` (two-instance-2026-11-27).
  * On the guest, `GetPlayer` is already the guest's real player. Guest guards must not run any of this.
* **To replicate host → guest** (design; no message exists yet; U5): per guard, on change,
  `{guardNetId, stage(SIGHT_VISIBLE|DETECT_START|ESCALATE code 13/14/15/18|CONFLICT), targetIsPuppet}`.
  * On the guest, `targetIsPuppet=1` means "the guest's local player"; `0` means "the remote (host) body".
  * Without this the guest sees guards turn and attack with no lead-up on their side. That divergence was already
    measured (conflict-gate owner pass: "guard conflict state diverged between the two games").
* **Guest → host:** nothing new for perception. Notoriety parity is out of scope (§2.3).

## 5. AC4BFMP

| item | result |
|---|---|
| SP GetPlayer body `8B 81 F8 07 00 00 8B 48 04` | **0 hits** in MP (`find_bytes`). |
| generic `8B 81 ?? ?? 00 00 8B 48 04 E9` | 2 hits:<br>• `0x77E8E7` (`mov eax,[ecx+104h]` / `mov ecx,[eax+4]` / `jmp sub_B127C3`; 35 xrefs);<br>• `0xB04456` (`mov eax,[ecx+5C0h]` / `mov ecx,[eax+4]` / `jmp loc_BA6806`, index lookup via `dword_1B0CA84`; 229 xrefs).<br>Neither is proven to be a GetPlayer. |
| MP `CSLineOfSight` | class record `0x17FAA84`: id `0x5B7B0E0A`, size `0xD8`, factory thunk `0x563A1C` → ctor `0x55B8F3` (decompile: `*this = &off_13A25C0`; init `sub_55B865`).<br>The 17 vtable slots of `0x13A25C0` were decompiled. They are dtor, null, reflection getters, statechart tag tests (`0x550B80`, `0x550B47`) and an owner cache (`0x54BF02`).<br>**None writes a player slot or calls either candidate.** |
| MP `CRLDetect` | class record `0x185B76C`: id `0xE35CC3DC`, size `0x140`. Vtable not traced. |
| verdict | **UNPROVEN.**<br>METHOD: byte scans plus decompile of the CSLineOfSight ctor and vtable.<br>COVERED: AC4BFMP CSLineOfSight vtable slots 0–16 only.<br>NAMES: `0x55B8F3`, `0x13A25C0`, `0x77E8E7`, `0xB04456`.<br>SKIPPED: the MP CSLineOfSight update reached through the statechart, `CSPlayerLineOfSight` (`0xE576690B`, record `0x17FAAD4`, no factory pointer at `+0x24`), and the MP CRLDetect start.<br>**No G1–G4 address in MP was found, and none is proven absent.** S3 §4 stands: MP has a separate per-player sight class with no SP counterpart, so nothing is portable. |

## 6. Implementation plan (not built)

* **Flag:** `[Coop] GuardPerceivePuppet` (default 0, read live).
  * It requires `GuardSeesPuppet` present, which installs the patches.
  * When it is 1, `Choose()` uses the §3.1 rule; when it is 0, the current rule is unchanged.
  * `GuardPlayerOfInterest` keeps its install key. With `GuardPerceivePuppet=1`, `PoiFor` reads `PT` (DETECT source)
    instead of `TracksPuppet`.
  * Add `{ "Coop", "GuardPerceivePuppet", 0 }` to the ini defaults table at phase1.cpp:15923.
* **Code:** guard_sight.cpp only, plus a 3-line change in guard_poi.cpp `PoiFor`. No new patch site. Stubs, contracts
  and byte checks are unchanged. Run `py tools\spine_gate.py` (no new engine call; reads only).
* **Log lines** (every 5 s report, plus rate-limited event lines; counters reset per report):
  * `[Perceive] on=%d g1 calls=%ld pickPup=%ld pickPl=%ld keepVis=%ld probeSwitch=%ld | g3 calls=%ld tgt pup=%ld pl=%ld other=%ld | g4 lend=%ld`
  * event, ≤ 20 per run: `[Perceive] gate=3 guard=%p target=puppet|player src=stim74`
  * event: `[Perceive] gate=1 guard=%p vis=pup|pl after=%lums`, logged the first time a body becomes visible (bit 2)
    after a switch.
  * existing `[G10]` / conflict lines then show `StartConflict(guard, PUPPET)`.
* **Oracle** (pre-registered; host log; two-instance rig, same save):
  1. **Negative control**, `GuardPerceivePuppet=0` *and* `GuardSeesPuppet` absent: `[Perceive]` is absent,
     `[Sight] puppetPicks=0`, and no detect start with target PUPPET.
  2. **Arm A**, flag=1, host player made hostile first (provoke, then retreat 40 m without dying; check `life`), guest
     walks in front of a guard. PASS =
     * `gate=1 vis=pup` for that guard,
     * then `gate=3 target=puppet`,
     * then escalation or conflict on PUPPET, within 40 s,
     * no `gate=3 target=puppet` where `+0x74` held the player.
  3. **Arm B (F1 regression)**, flag=1, host player in front of a guard and puppet behind it within 3 m. PASS = that
     guard's G1 stays on PLAYER (`keepVis` grows, `pickPup` does not, for that guard) and its detection targets PLAYER.
     The same layout with the flag at 0 (old rule) is the comparison arm: the old rule is expected to switch to the
     puppet (that expectation is UNVERIFIED).
  4. **INVALID** if the control detection on the host player in the same spot does not fire.
* n ≥ 3 per arm. Record the asi sha256 and commit.

## 7. UNVERIFIED / open

* **U1** Thread of `sub_103D760`, the CRLDetect start and the G4 callers. The SRW-locked table assumes several threads;
  none was identified.
* **U2** Whether `0x133A4C0` / `0x17114C0` (called by SightProbe under `__try`) take locks.
* **U3** What the `UpdateLOSUIEvent` consumer shows on the host HUD. The consumer was not read.
* **U4** About 36 other GetPlayer calls in `0x1000000–0x1090000` (sensor/reaction band) are **not classified**.
  * Read today, owner unresolved:
    * `0x100EA39` (`sub_100EA20`, handler code 30);
    * `0x101CCC2` (`sub_101CCA0`: stimulus type 9 target != player → `sub_1014FD0` + statechart message `dword_4DE43FC`;
      only data xref `0x102E347`);
    * `0x102D838` (`sub_102D820`: acts only if event `+8` source == player; data xref `0x1031F38`);
    * `0x102EA1B` (posts event 439 to the player);
    * `0x1045A43` / `0x1045AC5` / `0x1067AF8` (player stat lookups 47/48/49/65);
    * `0x1055EA0` (reaction filter);
    * `0x1062B07` / `0x1062BBF` (distance from the owner to the player vs `dword_4E3C820+0x7C`);
    * `0x106678B`.
  * Any of these can be an extra player-only gate on the perception path. The full list of band addresses is in §1's
    method (xref_query of `0x70E810`).
  * **Negative "no further gate in the perception path": UNPROVEN.**
    METHOD: paginated `xref_query` of `0x70E810` (603 code xrefs), with decompile of 22 functions in the band.
    COVERED: AC4BFSP, the 22 named functions. NAMES: as listed. SKIPPED: the remaining band sites and all indirect
    paths.
* **U5** No host→guest guard-perception message exists. Its wire format is a proposal.
* **U6** Hostility context is world-level and belongs to the host player (§2.3). How the guest's notoriety would map is
  not designed.
* **U7** G2 routing (`0x103D250`) was not re-read today; it is cited from S3.
* **U8** `0x200` request-bit suppression (§3.3) is an engine-state write; its side effects are unread.
* **U9** The live meaning of `+0x74`-kept detections for the player while the sight table holds the puppet (F3): the
  failure mode follows from the source, but no run has isolated it.

## Addendum 2026-11-27 — remaining GetPlayer sites, locks, threads

Static only, AC4BFSP IDB session `4b0f0b4a` (MP `a779cbe8` for §A5). No live run. Earlier sections are unchanged;
this addendum closes U2, narrows U1/U4, and does not change the §3 design.

### A1. Enumeration (closes the method gap in U4)

* `xref_query(0x70E810, direction=to, count=200)` paged at offsets 0/200/400/600, giving 200/200/200/3 =
  **603 xrefs, all `code`**, `next_offset=null`. Cross-check: `xrefs_to(0x70E810, limit=1000)` reports
  `xref_count=603` (< 1000). **Tool defect:** that same call returns only 10 entries with `more:false`. Use
  `xref_query` paging; never trust the `xrefs_to` list.
* Band `0x01000000–0x01090000`: **36 sites in 35 functions** (`sub_107ECF0` has two). Three had no function in the
  IDB (`Not a function`). I found the prologue/padding by scanning back and ran `define_func` on
  `0x1001FE0` (end `0x10020C2`), `0x1044230` (end `0x1044299`) and `0x10442A0` (end `0x1044309`). The two
  `0x10442xx` functions still do not decompile, so I classified them from `disasm`. I also defined `0x102E210`, the
  ConflictLoopManager ctor; it decompiles only partly and I read it from `disasm`.
* Data pointers to GetPlayer: `find_bytes "10 E8 70 00"` gives **0 hits**. The positive control for this technique
  is that the same LE-literal method found the descriptor `0x29ED63C` for `0x17895F0`.
* Inlined GetPlayer bodies: the SP GetPlayer bytes are `8B 81 F8 07 00 00 8B 48 04 E9` (`0x70E810`). The family
  `8B /r disp32 0x7F8` (all 56 non-SIB ModRM bytes `0x80–0xBF`, expanded as literals) has 132 hits in the image and
  **0 in the band**. The control `0x70E810` is among the hits. There is also one inlined copy outside the band, at
  `0x725C02`. SKIPPED: SIB ModRM forms (`rm=100`) and loads of `+0x7F8` through other opcodes.

### A2. Every band site

Owner classes come from `logs/ai/vt_class_map.txt`, matched to the exact vtable or to the nearest entry with a small
offset. Where the nearest entry is more than 0x100 away, the class is marked *unresolved*. "Statechart cond" means a
cdecl→thiscall thunk (`push ebp / mov ecx,[ebp+8] / pop ebp / jmp`) whose only reference is a statechart transition
descriptor in `.data`. I found the descriptors with LE-literal `find_bytes`. The builders are `sub_104A1D0`,
`sub_104B440`, `sub_104F450` and `sub_1048250`, all called from the static-init list at `0x1B6Dxxx–0x1B6Exxx`. None
of them contains strings, so the owner class of these statecharts is unresolved.

| # | site | function | class | evidence (quoted / paraphrased from decompile or disasm) |
|---|---|---|---|---|
| 1 | `0x1002087` | `sub_1001FE0` (thunk `0x100D160`, descriptor `0x289FDBC`, transition on event `dword_4E1CC40` = the death event, character-health-setter.md) | NOTORIETY-WORLD | `edi = sub_702660(owner)` (the dying NPC); `sub_1B38BF0(&found,-1,0x22,…)`; `cmp found, GetPlayer(found+0x5C)` / `push edi; push found; call sub_17114C0` / `push 0; push 6Fh; call sub_1135B40`. In words: "killed by the player, and hostile to the player → global post 0x6F". Kills by the puppet never post. The meaning of query `0x22` and of post `0x6F` is UNVERIFIED. |
| 2 | `0x100EA39` | `sub_100EA20` (msg 30 handler; ← `sub_101F520` ← `sub_101F640`; owner unresolved) | PLAYER-ONLY-LOGIC | `if (player+0xC8 handle != a2+12 && player->(+0xE8)->(+0x94)->vt[+296]()) sub_14DEEF0(a3)` |
| 3 | `0x101CCC2` | `sub_101CCA0` = **ConflictLoopManager** (vt `0x268C878`, exact) event-type-9 delegate, registered at `0x102E347` | NOTORIETY-WORLD | `if (!world \|\| entity(a2+12) != GetPlayer) { sub_1014FD0(entity); post dword_4DE43FC }`. The player is skipped; **the puppet is handled as an NPC**. Effect UNVERIFIED. |
| 4 | `0x1020303` | `sub_1020290` | OTHER (FX) | `sub_692C70(world+0x60 CS, &out, e, player, 0…)`. `sub_692C70` is the FX system (profiler tag `"::Graphic::FX"`, own CS `this+0x24`). |
| 5 | `0x102692C` | `sub_10268D0` (5 callers: `0x1032FA0/0x1032FD0/0x102E850/0x10368A0`; owner unresolved) | PLAYER-ONLY-LOGIC | pushes `player+0xC8` into a temp list object (vt `0x26D64B8`), then `vt+88` or `vt+92` on it |
| 6 | `0x1027C83` | `sub_1027C50` | OTHER | `sub_787700(&r, World[24], player, 0, 0)` (FX-region code `0x69xxxx`; purpose UNVERIFIED) |
| 7 | `0x102D838` | `sub_102D820` (delegate registered at `0x1031F38`, ctor vt `0x268C710`, class unresolved) | PLAYER-ONLY-LOGIC | acts only `if (entity(a2+8) == GetPlayer)`, then `++this+0x50` under id-list conditions (a counter) |
| 8 | `0x102EA1B` | `sub_102E9B0` (← `sub_10333A0`) | PLAYER-ONLY-LOGIC | `v7 = sub_FA3300(); v7[4] = 439; sub_64A020(v7, player)`: posts event 439 to the player |
| 9 | `0x1030FCF` | `sub_1030E70` = **MenuManager** (vt `0x268D2E8`, slot `+0x5C`) | HUD-UI | `if (sub_70E810(world)) { … sub_70E970(world) … }` |
| 10 | `0x103346E` | `sub_10333A0` (called from no-func code `0x1819F99`, manager tick) | DISTANCE-LOD | for each listed entity: `|pos(owner via +0x90) − pos(player)|² < a1+56` → `sub_FBF290(0x0263397A, …)`. Consequence unread. |
| 11 | `0x103D61D` | `sub_103D5A0` | PERCEPTION-GATE (G1 create, §1) | already classified |
| 12 | `0x103D7A1` | `sub_103D760` | PERCEPTION-GATE (G1 retarget, §1) | already classified |
| 13 | `0x104424D` | `sub_1044230` (statechart cond, descriptor `0x28AAF20`, builder `sub_104A1D0`) | OTHER (NPC relation cond) | `esi = sub_702660(owner)`; `p = GetPlayer(esi+0x5C)`; `c = sub_5220D0(p)+0x24 → vt[+0x48](0x11)`; `if (c->vt[+0xA68]() != esi) post dword_4DE50EC` |
| 14 | `0x10442BD` | `sub_10442A0` (statechart cond, descriptor `0x28AAF34`, builder `sub_104A1D0`) | OTHER (NPC relation cond) | same as #13, but `== esi` → post `dword_4DE50F0` |
| 15 | `0x1045A43` | `sub_1045A10` = **ActionNavalAmmo** (← `sub_14A9E80`, vt `0x26C9EA0` +0x58) | PLAYER-ONLY-LOGIC | `sub_6F5F70(player)` → stat ids 47/48/49/65 via `sub_19DB360` |
| 16 | `0x1045AC5` | `sub_1045A90` (ActionNavalAmmo and 2 others) | PLAYER-ONLY-LOGIC | same, `sub_19DB490/19DB5C0` |
| 17 | `0x104DE30` | `sub_104DDE0` (statechart cond, descriptor `0x28AC408`, builder `sub_104B440`) | DISTANCE-LOD (player-in-sphere) | `if (sub_65E2D0(player, center, r)) post dword_4DE52E4`; `sub_65E2D0` = `sub_65A6D0(e, c, r*r)` |
| 18 | `0x104DEE0` | `sub_104DE90` (descriptor `0x28AC41C`) | DISTANCE-LOD (player-out-of-sphere) | negation of #17 → `dword_4DE52E8` |
| 19 | `0x1055EA0` | `sub_1055E70` = **AssassinationCondition** handler (vt `0x26908D8`, exact; bound in `sub_106BFD0`) | PLAYER-ONLY-LOGIC (mission condition) | `(role(target)==15 && this+44==12) \|\| (target==GetPlayer && sub_1A64310(a2[4])==this+44)` → `this+16 = 1`. Puppet kills never satisfy it. |
| 20 | `0x105A1F6` | `sub_105A170` (statechart cond, descriptor `0x28AF468`, builder `sub_104F450`) | OTHER (group "someone fights the player") | for each listed entity e: `sub_16C4400(&st)==4 && sub_19B0260(&t), t == GetPlayer(e+0x5C)` → `this+0x204 = 2; post dword_4DE59B8` |
| 21 | `0x105B661` | `sub_105B5D0` (bound in `sub_10A20E0`, the naval hint table `"PLAYER_CARGO"`) | HUD-UI | `CARGOANIMAL/CARGOCLOTH/CARGOMETAL…` text substitution from player stats |
| 22 | `0x1062B07` | `sub_1062AD0` (statechart cond, descriptor `0x28AAEB8`, builder `sub_104A1D0`) | DISTANCE-LOD (per-NPC player range) | `e = sub_702660(owner)`; `if (|e − GetPlayer(e+0x5C)| > *(dword_4E3C820)+0x7C) post dword_4DE50E0` |
| 23 | `0x1062BBF` | `sub_1062B80` (descriptor `0x28AAF0C`) | DISTANCE-LOD (per-NPC player range) | same with `+0x7C < d`, `d > +0x80` → `dword_4DE50E4` |
| 24 | `0x10658D3` | `sub_10658A0` (← `sub_1094B10` ← tick `0x1819FA4`) | DISTANCE-LOD | farthest list entity from the player → `sub_8774D0` |
| 25 | `0x106678B` | `sub_1066740` = **NavalManager** delegate (bound in `sub_10A0DC0`) | PLAYER-ONLY-LOGIC | `sub_6F5FF0(player)->vt[+72](49)` → `sub_11E0770` |
| 26 | `0x1067AF8` | `sub_1067A70` (← `sub_1070B40` ← `sub_13907E0` ← `sub_169E9A0`, vt `0x26E4BB0` **UIWheelItemNaval** +0x44) | HUD-UI | stat ids 47/48/49/65 → `*a2`, `*a3` |
| 27 | `0x107BB1C` | `sub_107BAF0` (← `sub_1094B10`) | DISTANCE-LOD | same pattern as #24 |
| 28 | `0x107D065` | `sub_107D050` (← `sub_10A09A0`, vt `0x2692740` **NavalManager** +0x54) | PLAYER-ONLY-LOGIC | `sub_6F5FF0(player)`, `sub_16EBC00(…,391,…)`, `sub_1067700(player, …)` |
| 29 | `0x107D426` | `sub_107D320` = NavalManager delegate (`sub_10A0DC0`) | PLAYER-ONLY-LOGIC | `sub_16EBC00(…,391,0,0,0); sub_1067700(player, …)` |
| 30 | `0x107ED00` | `sub_107ECF0` (← `sub_109B120` ← `sub_109EC10` ← NavalManager `sub_10A09A0`) | PLAYER-ONLY-LOGIC | player AI state tests `vt[+72](49)`, `sub_169F240(..)+319` |
| 31 | `0x107ED64` | `sub_107ECF0` | PLAYER-ONLY-LOGIC | `sub_6FC9A0(GetPlayer(world))` (send to the player) |
| 32 | `0x1085546` | `sub_10854E0` (statechart action, descriptor `0x28A96A0`, builder `sub_1048250`) | DISTANCE-LOD (per-NPC player range) | `if (|owner − GetPlayer(world)| < *(sub_193D8F0(world)+2648))` then aim/angle evaluation against the target handle `owner+0x60`, then `sub_F888E0(1,…)` / `sub_173DEC0(373,…)`. Purpose (fire/attack) UNVERIFIED. |
| 33 | `0x1088D5D` | `sub_1088D40` (← `sub_108F0D0`, vtable region `0x268F194`, class unresolved) | PLAYER-ONLY-LOGIC | `v5 = sub_1082140()` (event object, global list under CS `0x2AC1FCC`); `sub_64A020(v5, player)` |
| 34 | `0x1088DE5` | `sub_1088DC0` | PLAYER-ONLY-LOGIC | same, `+12 = 1` |
| 35 | `0x1088EA5` | `sub_1088E80` | PLAYER-ONLY-LOGIC | same, `+12 = 0` |
| 36 | `0x108FA7D` | `sub_108F980` (← `sub_108FB40`, `sub_108FD50`) | PLAYER-ONLY-LOGIC | first item for which `sub_11B59E0(item, …, player, pos)` is true: player within `item+8` range and player `+0xE8→+0x94 vt[+92]() <= item+12` |

**Counts (36):** PERCEPTION-GATE 2 (both G1, already known) · HUD-UI 3 · AUDIO 0 · NOTORIETY-WORLD 2 ·
DISTANCE-LOD 8 · PLAYER-ONLY-LOGIC 16 · OTHER 5.

**New PERCEPTION-GATE sites: none.** No band site writes a guard's sight/detection target: no write to
`CSLineOfSight+0xF8/+0x78` or `CRLDetect+0x74`, and no choice of a stimulus target. Co-op-relevant player-only
decisions that are *not* perception gates:
* the NPC statechart built by `sub_104A1D0`, with conditions #13/#14 ("the player's target is me") and #22/#23
  (player range). Each takes `sub_702660(owner)` as the NPC, so a per-NPC call-site redirect of the existing
  `E8 rel32` kind is mechanically possible. Which NPC type owns this statechart is unresolved;
* #20, the group "member in state 4 targets the player". A return redirect alone does not work here, because the
  member's target is read after the GetPlayer call. It would need a patch at the compare (`0x105A241`);
* #32, the per-NPC range gate before an action;
* #1, the kill credit post; #3, the ConflictLoopManager treating the puppet as an NPC; #19, assassination objectives.

I recommend no redirect for any of these until the owning class is resolved and a live control exists.

**Negative "no further perception gate among band GetPlayer calls": NEGATIVE (method-solid within scope).**
METHOD: paged `xref_query` (603/603), plus a literal data-pointer scan, plus a scan for the inlined
`mov r32,[r32+7F8h]` family, plus a decompile/disasm of every band function.
COVERED: AC4BFSP, all 36 band call sites.
NAMES: rows 1–36.
SKIPPED: indirect paths that reach a player without `0x70E810` (for example `World+0x7F8` read through SIB forms or
other opcodes, or player handles cached in objects), the band outside `0x1000000–0x1090000`, and AC4BFMP.

### A3. Locks (closes U2)

The scan read the bodies of each function and its direct callees, 2 levels deep. It looked for `lock` prefixes,
`xchg`, and imports `*CriticalSection` / `*SRWLock*` / `WaitFor*` / `*Mutex*`. Indirect calls were not followed.

| function (called by the mod) | under `__try`? | verdict | evidence |
|---|---|---|---|
| `0x133A4C0` entity→faction (SightProbe, guard_sight.cpp:127-128) | yes | **CONDITIONAL lock**: global HandleContainer CS `[0x4DD5FA0+0x7C]` (Win32 `CRITICAL_SECTION`) | fast path `sub_6F5F70` + `sub_F916A0` → `mov eax,[edi+0A4h]`: no lock. Slow path `sub_11DDD60(&h)`, then `0x133A51A lock xadd [ecx],edx` (handle refcount −1); on zero with `test [eax+8],0FFFFFFh` clear → `0x133A530 call sub_A094D0` (ecx=`byte_4DD5FA0`). `sub_A094D0`: `lea esi,[edi+7Ch] / call sub_D587F0` … `call sub_AC6580`. `sub_D587F0`: `mov eax,[ecx] / push eax / call ds:EnterCriticalSection`. `sub_AC6580` → `LeaveCriticalSection`. Inside the CS, `sub_A08710` runs `lock cmpxchg` retry loops on the entry flags (CAS, not a spin lock). `sub_11DDD60`'s own callees below level 2 were not scanned. |
| `0x17114C0` "B is enemy of A" (guard_sight.cpp:130-131) | yes | **LOCKS (same CS) whenever both factions resolve** | `sub_19017C0`: `push eax(faction); push 0; push 0; mov ecx, offset byte_4DD5FA0; call sub_A0BDE0`. `sub_A0BDE0`'s no-lock fast path needs `arg_8 == 0`, and `sub_19017C0` returns early when that arg is 0, so `0xA0BE15 call sub_D587F0` (EnterCriticalSection `[0x4DD5FA0+0x7C]`) always runs. The release goes `0x19017FA lock xadd` → `sub_A094D0` (same CS, conditional). It also contains the two `0x133A4C0` calls above. |
| `0x70E810` GetPlayer (G1/G3/G4 stubs, react_probe `PlayerHandle`) | stubs: no; PlayerHandle: yes | **no lock** | `mov eax,[ecx+7F8h] / mov ecx,[eax+4] / jmp sub_736540`; `sub_736540` is 4 instructions with no calls |
| `0x13905A0` GetHuman (FightStateProbe, guard_poi.cpp:352) | yes | none in 2 levels; **UNVERIFIED** (indirect `call eax` in `0x13905A0`, `call edx` in `sub_6FCC10` not followed) | |
| `0x161F420` RemoveFighter (DespawnLeaveFight, guard_poi.cpp:517) | yes | **LOCKS directly** | `0x161F42A lea edi,[esi+66Ch] / mov ecx,edi / call sub_D587F0` (EnterCriticalSection on FightManager `+0x66C`). Its callees also take the global CS `[0x4DD5FA0+0x7C]` (`sub_A094D0`, `sub_155BDA0`, `sub_454460`, …), so the CS is nested. |
| `0x1608F70` (KeepPuppetStub, guard_poi.cpp:404) | **no** (called before `__try`) | conditional global CS via `sub_681570 → sub_A094D0` (level 2→3) | |
| `0x101CE90` R5 (R5Stub, react_probe.cpp:141) | no | none in 2 levels (only `lock xadd` refcounts in `sub_A00CB0`, `sub_A01070`); indirect `call [ebp-10h]` in `sub_10160B0` not followed → UNVERIFIED | |

What this means:
1. Both SightProbe getters can enter a process-wide Win32 critical section, and `0x17114C0` always does when both
   factions resolve.
2. That critical section is re-entrant on the same thread, and `Choose` releases its SRW lock before `SightProbe`
   (guard_sight.cpp:175-177). So the code read shows no SRW→CS nesting from SightProbe.
3. The real hazard is the `__except (EXCEPTION_EXECUTE_HANDLER)` around these calls. If a fault happens between
   `EnterCriticalSection` and `LeaveCriticalSection`, inside `sub_A0BDE0`/`sub_A08710` or `sub_161F420`, the handler
   swallows it and the CS stays owned by that thread. After that, every other thread that touches the handle table or
   the FightManager blocks. The trigger is UNVERIFIED; the mechanism follows from the code.
4. Options:
   * call `0x17114C0` and `0x133A4C0` without `__try`, only after reading the inputs inside `__try`;
   * or replace them with the lock-free reads already documented (faction-hostility.md §2a fast path), and accept
     their gaps.

The G4 path `PoiFor` calls only mod functions under `__try` (`GuardSight::TracksPuppet`, `FightTargetIs`, `Phase1_*`).
I did not read `FightTargetIs` for engine calls: UNVERIFIED. `World::GetCurrentWorld` in `PlayerHandle` is a mod-SDK
call; I did not resolve its address here (World getter `sub_54D4D0` per ac4tweaker-bundle): UNVERIFIED.

### A4. Threads (U1, narrowed, still UNVERIFIED)

* **G1 `sub_103D760`.** Its only xref is data `0x103F9A5` in `sub_103F900` (CSLineOfSight init), which writes
  `*(this+0x7C) = sub_103D760`, `*(this+0x84) = sub_11A3180`, `*(this+0xC0) = this+0x7C`. So it is a member-function
  delegate. The invoker `sub_11A3180` is `return (*a1)(a2)` and has 159 xrefs (generic). The init chain is
  `sub_103F900 ← ctor sub_103FA00 ← sub_17BC700 (0x17BC756)` plus two no-function sites `0x1040A18/0x1040A27`. The
  code that fires the delegate at `this+0xC0` was not found statically. **Thread UNVERIFIED.**
* **G3 `sub_131EF30`.** Its only xref is data `0x26B1D80`, which is slot 8 of the CRLDetect vtable `0x26B1D60`. That
  vtable is referenced only by the ctor `0x13326A0` and the dtor `0x13149B0`. No dispatcher of slot `+0x20` was found
  (a virtual call). **Thread UNVERIFIED.**
* The cheapest proof is runtime-only: log `GetCurrentThreadId()` in `StubRetarget` and `StubDetect` next to the main
  thread id, behind a probe flag. Control: the main-thread id is captured in the per-frame hook.

### A5. AC4BFMP

* There are no new PERCEPTION-GATE sites, so nothing new needs mapping.
* Bounded MP anchor for G3 (new, partial):
  * The string `"CRLDetect"` is at `0x13BEEA4`. The LE literal `A4 EE 3B 01` has one hit, `0x185B76C`, in a class
    record with id `0xE35CC3DC`. That id equals the SP CRLDetect id in `vt_class_map.txt`. The record's
    construct-in-place thunk is `0x724EBE`; it jumps to `sub_720B8D`, which sets `*this = off_13C0BD0`.
  * Slot 8 of `0x13C0BD0` is `sub_712DBC`. It takes the target entity from the handle at `this+0x5C` and calls
    `sub_B04456(target+0x6C)`. It does not overwrite a target field with a player getter in its direct body.
  * The SP GetPlayer bytes `8B 81 F8 07 00 00 8B 48 04` have **0 hits in MP**, against 2 in SP, so MP's player getter
    is not byte-identical. Whether one of `sub_712DBC`'s 13 callees returns the local player is UNVERIFIED.
  * The MP record also has `"CRLDetectNPC"` (`0x13BEE94`, record `0x185B7CC`, construct thunk `0x724EED` →
    `sub_720D16`). SP has no CRLDetectNPC string hit in the same search.
  * Reading the record layout (name `+0x10`, id `+0x18`, construct `+0x34`) as identical to SP is an inference from
    the two MP records agreeing: UNVERIFIED.
* **Negative "MP has no GetPlayer-overwrite in its CRLDetect start": UNPROVEN.**
  METHOD: string → LE-literal record → construct thunk → vtable slot 8 decompile, plus a byte scan for the SP getter.
  COVERED: MP `sub_712DBC` direct body.
  NAMES: `0x13BEEA4`, `0x185B76C`, `0x724EBE`, `0x720B8D`, `0x13C0BD0`, `0x712DBC`.
  SKIPPED: the callees of `sub_712DBC`, MP CSLineOfSight, and MP equivalents of rows 13/14/20/22/23/32.

### A6. UNVERIFIED list (addendum)

* Meaning of query `0x22` and post `0x6F` (#1); the effect of the puppet being handled as an NPC by
  ConflictLoopManager (#3).
* Owner class of the `sub_104A1D0` / `sub_104B440` / `sub_104F450` / `sub_1048250` statecharts (#13/14/17/18/20/22/23/32).
* What `sub_FBF290` does (#10), what `sub_787700` does (#6), and the purpose of the action in #32.
* `sub_11DDD60` callees below level 2 (lock depth for `0x133A4C0`); indirect calls in `0x13905A0` and `0x101CE90`;
  engine calls inside `FightTargetIs`; the address of `World::GetCurrentWorld`.
* Threads of G1 and G3 (§A4).
* MP CRLDetect vtable identification (§A5).
