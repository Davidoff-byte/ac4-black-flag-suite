# Shared external brain: guard identity, spawn, placement and randomness (2026-11-22)

```
BINARY : AC4BFSP.exe md5 2058342866688f780c8b34526a65bc35, 45,056,040 B, image base 0x400000, x86
IDB    : D:\ac4ida\a4\AC4BFSP.exe.i64 (131,686 functions), opened headless with DBFL_KILL (nothing saved)
RUNNER : D:\ac4ida\a4\jobs\run_py.py (exec runner), jobs p1..p15 (.py = query, .txt = output) in the same folder
BYTES  : constant / import / string scans read the installed exe read-only with py -3.14 + pefile
LIVE   : none. No game run, no code change. AC4BFMP.exe NOT opened: every negative below covers the SP exe only.
```

Tags: **VERIFIED** = read in this pass from a decompile / disasm / xref / byte scan (VA given).
**PRIOR-VERIFIED** = verified in an earlier note (cited), not re-read here. **LIVE-PRIOR** = measured in a
recorded run (cited). **UNVERIFIED** = a reading not backed by code. **UNPROVEN** = a negative or open point
that is missing METHOD / COVERED / NAMES, or whose coverage has a gap.

---

## 0. Answers in one screen

| # | question | answer | tag |
|---|---|---|---|
| 1 | Stable, level-data id on every placed guard? | **No.** The guard's handle id is runtime-minted (band `0xF0000000..0xF7FFFFFF`, rising with spawn order); its own `GetObjectID` reads 0. The only authored-looking key found is on the **spawner side**: `(InEntityID, SceneSpawnerID)` of the `SceneSpawner` whose `+0xCC` handle points at the guard. Whether those two ids are authored and equal on two machines is not measured. | VERIFIED (filter) + LIVE-PRIOR (band) + UNPROVEN (spawner key) |
| 2 | Spawn paths and triggers | All ambient/guard/crowd/naval requests pass `SpawningRequest::Spawn` `0x79B8D0` (11 callers) into a per-frame, budgeted `Ai::SpawningManager` (`sub_663590` job graph -> `sub_455240` / `sub_455310`). Bodies are built by `EntityBuilder::BuildEntityWithSelector` `0x5FAC00`. CrowdHerder's update `sub_19792A0` calls `World::GetPlayer` directly. A distance trigger was **not** located. | VERIFIED (machinery) / UNPROVEN (trigger, player-relative) |
| 3 | Placement source | Volume spawns pick a **random** point (rejection sampling, up to 100 tries) **and a random yaw** from the global RNG (`sub_6A9420`, `SpawnPositionVolumeParams` slot 22). Appearance row chosen by a seedable selector RNG. Initial routine source not located. | VERIFIED (volume, row) / UNPROVEN (routine) |
| 4 | RNG | One engine-wide LCG `x = x*1664525 + 1013904223`, state `*(*(0x4DD992C)+4)`, seeded **once from QueryPerformanceCounter** (`sub_A36900`). ~700 sites, **631+ of them inlined** (not through a helper). Second, seedable stream `dword_27AFCCC` for entity-builder row picks, seeded `selector+4 XOR ObjectID(builder)`. CRT `rand()` per-thread, never seeded on the game threads (starts at 1). | VERIFIED |
| 5 | Suppress + spawn a specific archetype at an exact spot with an exact id | Suppress: yes, the mod already gates `0x79B8D0` and CrowdHerder `0x1978B50`. Archetype: yes via a captured (builder, selector) pair + `0x5FAC00` (LIVE-PRIOR 20/20 builds). Exact position: needs a write **after** `AddEntity` (LIVE-PRIOR: pre-add write did not hold in 14/20). Exact id: **no** - ids are minted map keys and cannot be rewritten. | mixed, see section 6 |
| 6 | Despawn / keep alive | Removal goes through `sub_5A8AC0(world, e)`; the SpawningManager has a **deferred removal queue** of `{entity, frame countdown}` at `mgr+0x48` (`sub_44FA20`). What puts a guard in that queue (distance or otherwise) was not located; no keep-alive lever is proven. | VERIFIED (mechanism) / UNPROVEN (trigger, keep-alive) |

---

## 1. Identity

### 1.1 Identity table

| what | where | width / range | authored? | same on two machines? | tag / receipt |
|---|---|---|---|---|---|
| guard `ManagedObject::GetObjectID` | `0x9F0B50` -> `0xA200D0(mgr=0x4DD9824, obj, mint=0, path=1)` | u64 | n/a | reads **0** for a soldier | LIVE-PRIOR `s3-guard-identity-2026-11-16.md` ("own GetObjectID is 0", run 20956); code PRIOR-VERIFIED `object-id-writability-2026-11-21.md` §1 |
| guard HandleContainer id | `hc+0x0C` (lo) / `hc+0x10` (hi), `hc = *(entity+0xC8)` | lo in `0xF0000000..0xF7FFFFFF`, hi 0 | **no** - minted by `sub_A1C9A0` (`lock xadd [0x4DD982C],1`) when the creator passes id 0 | **no** (per-process counter, rises with spawn order) | LIVE-PRIOR 51/51 guards in the band (`ref/AC4Coop-sail/src/phase1.cpp:7191-7194`); mint PRIOR-VERIFIED `entity-id.md` §1.1, `guard-spawner-id-2026-11-13.md` N3 |
| runtime band filter | `sub_A0BBF0`: reverse-map insert skipped when `(lo>=0xF0000000)+hi==1 && lo+0x10000000<=0x7FFFFFF` | defines the band | — | — | PRIOR-VERIFIED `entity-id.md` §2.2 |
| authored ids exist in gameplay code | `sub_104EEB0`: `GetObjectByID(0xA4655D10, hi=11)` | hi != 0 | yes | expected yes (data) | PRIOR-VERIFIED `object-id-writability-2026-11-21.md` §3.6 |
| EntityBuilder (archetype) id | `ResolveObjectID(builder)` | e.g. `00000006'12CECF74` | hi=6, outside the minted band | not measured | LIVE-PRIOR `guard-spawn-route-2026-11-12.md` §8 (17 builder ids logged) |
| spawner key | `SceneSpawner S = SceneSpawningComponent C + 0x10`; `S+0xCC` = HandleContainer of the spawned entity; key = `(GetObjectID(*(C+8)), GetObjectID(S))`, formatter `"SceneSpawnerID_0x%llX_InEntityID_0x%08llX"` (`sub_16001B0`) | u64 pair | **unknown** | **unknown** | PRIOR-VERIFIED `guard-spawner-id-2026-11-13.md` §1-§3; live probe: `SceneSpawningComponent` (vt `0x026900B8`) count = **0 in `m_Entities`** on both copies (`s3-guard-identity-2026-11-16.md` probe 1), so the enumeration source is still open |

### 1.2 Which guards are runtime-created, and their identity

| source | how created | identity it gets | tag |
|---|---|---|---|
| ambient NPCs (and, by the shared entry, guards) | `SpawningRequest::Spawn` `0x79B8D0` -> manager `vt[3]()->vt[+0x88](req)`; body by `0x5FAC00` | minted handle id | `0x79B8D0` body VERIFIED (p14); "ambient NPCs are built by 0x5FAC00" LIVE-PRIOR (`guard-spawn-route` §8: npcBuilds ~= newNpc); guards specifically: **UNVERIFIED** (that run saw soldier=0) |
| crowd (herd) | `CrowdHerder` update `sub_19792A0` -> `sub_1978B50` (UpdateSpawningNeeds) -> `req = dword_2AC1E88->vt[+0x84](*(herder+0xA8), item)` -> `0x79B8D0(req)` at `0x1978C95` | minted | VERIFIED (p14) |
| volume spawns | `SpawnPositionVolumeParams` slot 22 `sub_6ABE50` -> `sub_6A9420` | minted | VERIFIED slot (data ref `0x1E5F4E0` = `0x1E5F488 + 22*4`) |
| scene spawners | `SceneSpawningComponent` slot 36 `0x10462B0` -> `sub_15D3DF0` wires the listener into the `SpawningActionPack` | spawned entity minted; spawner keeps `S+0xCC` | PRIOR-VERIFIED `guard-spawner-id` §2-§3 |
| ship crews | `ActionNavalCrew` (`0x1C4D7B0` picks with the global RNG), `GcLNavalCrew` (`0x11E4300`), `NavalCrewPropData` slot 17 -> `sub_16D3930` -> `0x5A8A80` (add) | minted (ship ids measured minted: `ship-identity-2026-11-12.md`) | VERIFIED callers (p9, p12); crew identity UNVERIFIED |
| reinforcements / hunters | `ModifyNotorietyWantedHunterSpawningRateAction` exists as a string (`0x2698C50`, 0 xrefs = hashed name) | — | UNPROVEN (consumer not located) |
| boarding battle | `GcLBoardingBattle` slot 15 -> `sub_12D2490` -> `World::AddEntity`; slot 17 -> `sub_12D24E0` -> `World::RemoveEntity` | minted | VERIFIED callers (p9) |

---

## 2. Spawn paths and triggers

### 2.1 The shared spawn machinery (VERIFIED in this pass unless marked)

| VA | role | evidence |
|---|---|---|
| `0x79B8D0` `SpawningRequest::Spawn` | `if (!this->vt[0]()) return 0;` sets `+0x24=1,+0x2C=0,+0x28=0,+0x20=1`, `sub_48A390(this)`, then `this->vt[3]()->vt[+0x88](this)` | p14 decompile; 11 callers: `0x569599, 0x56F933, 0x7A521E, 0x12AD50D, 0x130050D, 0x1684624, 0x168A187, 0x168A903, 0x168A9F3, 0x1954658, 0x1978C95` |
| `sub_663590` | builds the AI job graph each frame: jobs named `Ai::SpawningManagerUpdate` / `SpawningManagerUpdate1` (callback `sub_455240`, at `+0x350`) and `SpawningManagerUpdate2` (callback `sub_455310`, at `+0x420`), also `Ai::AIUpdate`, `Ai::NavigationPathingUpdate`, `Ai::CoordinatorUpdate` (`UpdateCoordinatorMultiThreaded`) | p6 decompile; string xrefs p5 (`0x6639A1`, `0x6639B9`, `0x663AB7`, `0x663ACF`); only ref data `0x1E5C950` |
| `sub_455240` (update 1) | `set = *(world+0x924)`; client vector `this+8` (u16 count `this+0xE`); calls `sub_44CF70(0,set)` (round-robin, budget `set+0x18`, client `vt[+0x6C]`) then up to `set+0x1C` clients `vt[+0x70]`; frame phase `sub_45C1C0() % 3` (= `*(dword_4DD5F70+0x2C)`) | p7, p8 |
| `sub_455310` (update 2) | same with `vt[+0x74]` / `vt[+0x78]`, then `sub_44FA20(budget left)`, then flushes the pending list `this+0x24` (u16 count `+0x2A`) through `sub_5A8A60(job,..)` | p7 |
| `sub_44FA20` | **deferred removal queue**: array of `{entity, countdown}` at `this+0x48`, u16 count `this+0x4E`; each call decrements every countdown; at 0 and while budget remains, `sub_5A8AC0(this[1]=world, entity)` | p8 decompile |
| `sub_44D1A0` | removes every queued entity unconditionally (same list) - called from `sub_44F9D0` | p10 |
| `sub_5A8AC0(world,e)` / `0x70E880` | World remove core / `World::RemoveEntity` wrapper; 27 / 42 callers listed in `p9.txt` | p9 |
| `0x5FAC00` `BuildEntityWithSelector` | the body builder (EntityBuilder vt slot 17, only ref `0x1E577D4`) | PRIOR-VERIFIED `guard-spawn-route` §1 |

`world+0x924` is read here as a settings object holding two per-frame budgets (`+0x18`, `+0x1C`): `sub_1978790`
(CrowdHerder) also clamps its spawn count to `*(*(world+0x924)+0x18)`. The earlier label "`world+0x924` is
`Ai::SpawningManager`" (`spawner-classes.md` item 1) is therefore **UNVERIFIED**: in `sub_455240` the manager is
`this`, and `world+0x924` is only the budget source.

### 2.2 Spawn path table

| path | trigger (what the code shows) | tied to the local player? | tag |
|---|---|---|---|
| SpawningManager clients | per-frame job, round-robin over a client vector with budgets from `world+0x924`, phase `% 3` of a frame counter | not shown: no `GetPlayer` in the direct-call closure (depth 3) of `0x455240` (10 fns), `0x455310` (25), `0x44CF70` (10); client methods are virtual (`vt[+0x6C..+0x78]`) and their implementations were **not located** | UNPROVEN |
| CrowdHerder | `sub_19792A0` -> `sub_1978B50` -> `0x79B8D0`; `sub_19792A0` calls `World::GetPlayer` `0x70E810` at depth 1 inside a `mode == 2` branch | the herder reads the local player; what for is not decoded | VERIFIED call / UNVERIFIED purpose |
| SceneSpawner | listener on the `SpawningActionPack` (`S+8` wired at `sub_15D3DF0`); caller of the listener slots unknown | not shown (closure of `0x10462B0` 32 fns and `0x15D3DF0` 38 fns: no `GetPlayer`) | PRIOR-VERIFIED wiring / UNPROVEN trigger |
| volume spawn | `sub_6ABE50` calls `sub_6A9420` when `a1[9].i32[3]==0` | no `GetPlayer` in closure (37/38 fns) | VERIFIED code / UNPROVEN trigger |
| mission / boarding / naval crew | statechart actions and `GcL*` logic (callers of `0x5A8A80`, `0x70E860` in `p9.txt`) | mission-driven (by caller class) | UNVERIFIED per path |

**Negative, formed:** "the spawn decision does not read the local player's position"
METHOD: direct-call closure, depth 3, from each spawn root, checked for `0x70E810` (World::GetPlayer),
`0x6F6010` (GetPlayer(e)), `0x54D4D0` (GetCurrentWorld) (job p15). COVERED: the 10 roots listed in p15.
NOT COVERED: virtual calls (all client methods, all listener dispatch), position reads through the camera or
a cached player pointer, AC4BFMP.exe. NAMES: none used. VERDICT: **UNPROVEN** - and the positive control fired
(CrowdHerder hit at depth 1), so the method can see a direct call; it cannot see the virtual ones that matter.

---

## 3. Placement

| what | source | tag / receipt |
|---|---|---|
| volume spawn position | `sub_6A9420`: up to 100 tries (`while (v4 < 0x64)`), per try two RandFloat draws from the **global** RNG inside the volume's XY extent, rejection loop `while (r*r > dist2)`, accepted when `sub_698730(&pos,1)` is true; writes `sub_6A8E90(&pos)` | VERIFIED p4/p5 (`d_6A9420.c` lines 255-261, 303-309, 360-366) |
| volume spawn yaw | `sub_412380(-pi, pi)` (global RNG) -> `cos/sin` -> `sub_69A720(&rot)` | VERIFIED (`d_6A9420.c` line 380) |
| appearance / component row | `sub_7A8860` (row picker, called from EntityBuilder `vt+0x38` `sub_5FD560` at `0x5FD608` with `ecx = builder`): weighted pick using `sub_7A04D0` (float) or `sub_7A0460(0,n)` (int) | VERIFIED p2/p4/p5 |
| placed (non-volume) position | level data via the scene spawner record (`SpawningSpecification` at `S+0x68`) | PRIOR-VERIFIED layout only; position field not decoded - UNPROVEN |
| initial routine | not located (CrowdLife station choice `sub_1B44EA0` draws from the global RNG: `% (v7+1)` and `% count`) | VERIFIED RNG use; "this is the initial routine" UNVERIFIED |
| a raw matrix write before `AddEntity` | did not hold in 14/20 cycles (up to 50 m off) | LIVE-PRIOR `guard-spawn-route` §8 |

---

## 4. Randomness

### 4.1 RNG function table

| RNG | VA(s) | state | seed source | callers / users | tag |
|---|---|---|---|---|---|
| **G: engine global LCG** `x=1664525x+1013904223`, output `x>>8` | helpers `sub_412340` RandInt[a,b) (96 xrefs), `sub_412380` RandFloat[a,b) (159 xrefs); **inlined** at the rest | `*(*(0x4DD992C) + 4)` (object of 8 bytes, allocated in `sub_A36900`) | `sub_A36900` (only caller `sub_A0B430` at `0xA0B569`): `G+4 = sub_8266C0()` (QPC in ms), then **overwritten** with `sub_826630()` = raw `QueryPerformanceCounter` low dword; if 0, QPC ms again | 729 constant sites; by state operand: 631 `[*0x4DD992C+4]` via eax, 43 via ecx, 8 via edx (all through `0x4DD992C`), 31 `[eax+4]` with the load outside the window, 3 on `dword_27AFCCC`, 13 others (per-object). 596 distinct using functions (p3) | VERIFIED p1/p2/p4 |
| writers of `0x4DD992C` | `0xA36938` `mov dword_4DD992C, esi`, `0xA36940` `mov dword_4DD992C, 0` | — | — | 718 xrefs total: 716 reads, 2 writes | VERIFIED p2 |
| **S: selector stream** (same LCG constants) | `sub_7A0460` (int), `sub_7A04D0` (float), `sub_7A7790` | `dword_27AFCCC` | `sub_5FD560` `0x5FD5B7`: `= *(sel+4)` when the selector's builder handle is this builder and `sel+4 != 0`; `sub_7A8860` `0x7A88C2`: `= *(sel+4) ^ ResolveObjectID(builder)`; `0x7A88CE`: if that is 0, `= sub_8266C0()` (QPC ms) | only used when `*(this+4) != 0`; otherwise `sub_7A0460`/`sub_7A04D0` fall back to **G** | VERIFIED p2/p4/p5 |
| per-object LCGs (same constants) | `sub_1C154D0` (`this+0xF4`, seed `a2 ^ this[0xF8]`, fallback QPC ms; caller `sub_FE0AB0`); `sub_BBB460` (`this+4`); `sub_1E089F0` (`a1+4`); `sub_BB1A60` (`this+0x28`, allocator eviction) | in the object | per object | listed | VERIFIED p2 (seeders of the last three not traced) |
| naval tie-break (glibc LCG `1103515245x+12345`) | `sub_10A8BC0` | `this+0x154` | not traced | callers `sub_10A8EA0, sub_10A9020, sub_10C43E0, sub_10E10B0, sub_10ECF10` | VERIFIED code / seed UNPROVEN |
| glibc LCG, time-seeded | `sub_E8E7D0` (next, caller `sub_EA60F0`), `sub_E8E7F0` (seed = 3 LCG steps of `_time64(NULL)`; callers `sub_E8B530`, `sub_E8B680`) | `dword_4DDD778` | wall clock | library region `0xE8xxxx-0xEAxxxx`, identity UNVERIFIED | VERIFIED |
| CRT `rand()` (MSVC LCG `214013x+2531011`) | `_rand` `0xF20309`, `_srand` `0xF202F7` | **per thread**: `__getptd()+0x14` | `__initptd` `0xF28219` sets `+0x14 = 1`; `_srand` has **one** caller: `sub_D08970` (`srand(_time64(NULL))`, a worker thread that loops on `WaitForSingleObject`) | 75 `_rand` call sites; game-side ones are `std::random_shuffle` instances `0x106B540, 0x11C9BE0, 0x14C3760, 0x1904030, 0x84B120` (up-callers: NavalWind slot 40, ActivityHideSpot slot 15, `sub_14D61F0`, ...) | VERIFIED p2/p4/p5/p6 |
| inline MSVC LCG | 41 sites `0xD355C0..0xD45BD0` (e.g. `sub_D355C0`, state `this+0x9C`, output used in `pow(10, x*0.05)` = a dB value) | per object | not traced | middleware region; identity UNVERIFIED | VERIFIED code |
| MT-style table | `sub_DCD510` (624 words, init multiplier 69069, `this+0x9C8 = 0x9908B0DF`) | per object | `[0]=1` | 1 caller, middleware region | VERIFIED code |
| not present | `0x6C078965`, `0x9D2C5680`, `0x5851F42D`, `0x4C957F2D`, `0x2545F491`, `0xDEECE66D`, `0x075BCD15`, `0x7F4A7C15`, `0xBF58476D` | — | — | 0 hits each in the whole file | VERIFIED byte scan (METHOD: every LE occurrence of the dword in the 45 MB file; COVERED: all sections; NAMES: none). Shift-only xorshift generators have no constant and are **not covered** - UNPROVEN |
| render-only | `g_EntityRandomSeed`, `m_RandomSeed` strings (shader constant tables, `.rdata 0x1E84348...`, `0x254579A...`) | GPU | — | — | VERIFIED context bytes; not gameplay |

Non-LCG write sweep for `G+4` (job p4): METHOD = for each of the 716 reads of `0x4DD992C` that is a `mov reg,[0x4DD992C]`,
the next 10 instructions searched for `mov [reg+4], X`; hits not preceded (within 3) by the `add 3C6EF35Fh` were
printed and inspected. COVERED: direct-pointer stores near the load. NOT COVERED: stores through a pointer kept
across calls, `memcpy`/`rep movs`, other encodings. The only seed write found is `0xA36958` in `sub_A36900`;
every other hit is an LCG update with interleaved instructions. "Seeded once" is therefore VERIFIED for the
covered family and **UNPROVEN** as an exhaustive claim.

### 4.2 Spawn / placement / AI code that draws from G (VERIFIED by decompile, p4/p5/p12)

| VA | owner (vtable ref, lead) | what the draw decides |
|---|---|---|
| `sub_6A9420` | SpawnPositionVolumeParams (slot 22 via `sub_6ABE50`) | spawn point inside the volume + yaw |
| `sub_7A0460` / `sub_7A04D0` | EntityBuilder row picker | appearance row when the selector seed is 0 |
| `sub_1B44EA0` | CrowdLifeConfigurationMultipleStation (lead) | which station / unit |
| `sub_15E3780` | CLInvestigate / CLSearch / CLSearchHideSpot (lead, 77 xrefs) | `(r % 6) + 2` and similar counts per case |
| `sub_15E4750` | FireLineNPCsVsNPCs / VsPlayer (lead) | a float between two tuning values |
| `sub_15E9760`, `sub_1675AD0` | ThrowGrenadeFightAction (lead) | throw timing |
| `sub_1367310`, `sub_15E8900` | RangeWeaponFightAction (lead) | ranged delay |
| `sub_15E5AE0` | ActionFightRematchingDelay (lead) | rematch delay |
| `sub_15E9A20` | CounterThrowFightAction (lead) | counter choice |
| `sub_143C2F0` | RageInvestigateParams (lead) | `sub_412340(0,n)` pick of a target entry |
| `sub_19D80E0` | NPCNavigation (lead) | navigation init value |
| `sub_1BC2880` | CustomNavigationTask (lead) | wait `0.5..2.0` or `0.1..0.5` s |
| `sub_F8DA90` | GcLMTPatrol (lead) | two patrol timers |
| `sub_11E4300`, `sub_1C4D7B0` | GcLNavalCrew, ActionNavalCrew (lead) | crew pick `% count` |
| `sub_55EBC0`, `sub_48A5D0` | BulkCustomAI, BulkAICircling (lead) | pick / angle |
| `sub_14D61F0` | (caller `sub_FF1800`) | count `a + r % (b-a)` + split |

"Lead" = owner from the nearest class-map vtable at or below the referencing slot (`cim.tsv`), not a resolved
class-info. Full list: `D:\ac4ida\a4\jobs\p3.txt` (596 functions).

### 4.3 Can both games share one seed or one stream? (what the code shows)

- **G: one write, but not a shared stream.** The state is a plain dword at `*(0x4DD992C)+4`, writable by the mod.
  But (a) 631+ draw sites are inlined (`imul 19660Dh` on the dword), so a hook on `sub_412340`/`sub_412380` misses
  most draws; (b) 596 functions draw from it, including UI, FX, naval, animals, wind and all AI choices above, so
  every local-only event advances it; (c) the update is a non-atomic read-modify-write (no `lock`, `sub_412340`) and
  the AI runs inside a job graph that includes multithreaded jobs (`UpdateCoordinatorMultiThreaded`, `sub_663590`).
  Which thread each draw runs on was not established (UNVERIFIED). Same seed => same stream only until the first
  call that differs between the two games. VERIFIED facts (a)-(b); consequence: a shared G stream is not a usable lever.
- **S: yes for appearance.** When `selector+4 != 0`, every builder phase reseeds `dword_27AFCCC` to
  `sel+4 ^ ObjectID(builder)` before picking rows, so the variant depends only on (selector seed, builder id).
  Builder ids are outside the minted band (LIVE-PRIOR `00000006'12CECF74`). A mod that sets `sel+4` on its duplicated
  selector before `0x5FAC00` should get the same variant on both machines - **UNVERIFIED live**. Who writes `sel+4`
  in normal play was not found: the selector embedded at `+0x24` of the row-table class is read by the generic RTTI
  reader (`sub_9FBBE0(off_27AF834, this+0x24, ...)` in `sub_7A1E70`, clone `sub_A275A0(off_27AF834, ...)` in
  `sub_7A9590`), so whether `+4` is authored data cannot be read from these bodies; `RowSelector::Duplicate`
  `0x7A3BD0` copies `+4` (PRIOR-VERIFIED) - UNPROVEN. LIVE-PRIOR: one builder produced 18 and 19
  components across 20 clones of the same selector, i.e. that selector's seed path did not pin the variant.
- **CRT rand:** per thread, starts at 1 on every thread except the one that calls `srand(time)`. Two processes get the
  same sequence per thread only if they make the same calls in the same order - same limitation as G.

---

## 5. Despawn / streaming out

| mechanism | VA | what it does | tag |
|---|---|---|---|
| deferred removal queue | `sub_44FA20` (SpawningManager, update 2) | `{entity, countdown}` pairs at `mgr+0x48` (u16 `+0x4E`); countdown-- per update; at 0, `sub_5A8AC0(world, e)` within the remaining per-frame budget | VERIFIED p8 |
| queue flush | `sub_44D1A0` <- `sub_44F9D0` | removes every queued entity | VERIFIED p10 |
| spawned-actor teardown | `EntitySpawnedActor` vt `0x01E52DF8` slot 17 `sub_5980E0` -> `sub_51D180`: pins `hc+8`, `sub_5A8AC0(*(e+0x5C), e)`, `sub_517490(e)`, unpins, frees the container at refcount 0 | `e+0x5C` is the entity's world (argument to the remove core) | VERIFIED p10 |
| world transfer | `sub_51D1E0`: if `*(e+0x5C) != newWorld` remove from old, `World::AddEntity` | — | VERIFIED p10 |
| scene spawner unspawn | listener slots reset `S+0xCC` to the null handle `0x4DD5F8C` | — | PRIOR-VERIFIED `guard-spawner-id` §3 |
| distance-based despawn | not located | — | UNPROVEN (METHOD: callers of `0x5A8AC0`/`0x70E880` enumerated, p9; COVERED: direct callers only, 27 + 42; the enqueue path into `mgr+0x48` not found; NAMES: none) |

Keep-alive: no lever is proven. Holding a hard ref (`hc+8`) is the engine's own pattern around removal
(`sub_51D180`), so it keeps the container valid for the mod, but the same function still removes the entity from the
world first. Whether a pinned entity survives `sub_517490` is UNVERIFIED.

---

## 6. Q5 - outside code spawns a specific guard

| need | status | receipt |
|---|---|---|
| stop the engine's own spawn | the mod declines `0x79B8D0` while the player is in world and no-ops `0x1978B50` (`[Coop] DisableSpawns`, `phase1.cpp:141-152, 15975-16010`). This pass confirmed `0x79B8D0` is the shared request entry (11 callers, incl. CrowdHerder `0x1978C95`) and returns 0 = declined. Whether every guard path passes it: UNPROVEN (scene spawners and mission `AddEntity` callers in p9 may not) | VERIFIED entry / UNPROVEN coverage |
| a specific archetype | captured `(EntityBuilder, RowSelector)` pair -> Begin/Duplicate/End -> `0x5FAC00` -> `World::AddEntity` `0x70E860`: 20/20 built, skeleton + BhvGenericNPC + CSrvNPCHealth | LIVE-PRIOR (`guard-spawn-route` §8); generic NPC, **not a soldier** |
| the same appearance on both machines | set `sel+4` on the duplicate (section 4.3) | UNVERIFIED |
| exact position | write after `AddEntity` (pre-add write failed 14/20) | LIVE-PRIOR negative; post-add write UNVERIFIED |
| exact id | not possible: ids are minted map keys (5 copies, no rekey path, `sub_A1F2F0` refuses both directions); keep a mod-side `hostId -> local entity` map | PRIOR-VERIFIED `object-id-writability-2026-11-21.md` §4-§6 |

---

## 7. Levers for an external brain

Ranked by how much of the goal they buy and how well they are backed.

1. **Own the identity in the mod, not the engine.** Name every guard by the host's (minted) id and keep
   `hostId -> local body` on the guest (what `g_mirror[]` / `s_guestObj` already do). Engine ids cannot be made equal
   (section 6). VERIFIED basis.
2. **Host-authoritative spawn: suppress + build.** Guest declines `0x79B8D0` (existing flag) and builds each host
   guard from a captured (builder, selector) pair at the host's position, placed after `AddEntity`. Needs: a soldier
   capture (open), a post-add placement test (open), selector capture without a local build (open, `guard-spawn-route`
   U3).
3. **Pin appearance with the selector seed.** Write the same non-zero value into `sel+4` of the duplicated selector on
   both machines before `0x5FAC00`; the row picker then reseeds `dword_27AFCCC = seed ^ builderId` every phase and
   never touches G. Static basis VERIFIED (`0x5FD5B7`, `0x7A88C2`); live UNVERIFIED. Probe: log the component-vtable list
   of 20 builds with a fixed seed; PASS = 20/20 identical, control = seed 0 shows variation (the 18/19 run).
4. **Do not try to share G.** One seed write is possible (`*(*(0x4DD992C)+4)`), but 631+ inline draws, ~600 users and
   multithreaded AI jobs mean the streams diverge at the first local difference. Instead, have the brain **decide the
   outputs** the engine would randomise (spawn point, yaw, station pick, investigate counts, fight delays) and send them.
   The draw sites in 4.2 are where those outputs are produced; each is a candidate hook or post-write.
5. **Volume spawn placement is random and local.** `sub_6A9420` writes position + yaw; to match, overwrite the result
   after it returns (it sets `a1[9].i32[3]` so `sub_6ABE50` does not redraw), or post-write after `AddEntity`. VERIFIED
   code; hook UNVERIFIED.
6. **Despawn control point.** The SpawningManager's removal queue (`mgr+0x48`, `sub_44FA20`) and `sub_5A8AC0` are the
   choke points for engine-side removal; a detour on `sub_5A8AC0` that skips entities the other player is near would be
   the first thing to test. UNVERIFIED (side effects of skipping unknown).
7. **Spawner key as a cross-machine name for placed guards.** `(InEntityID, SceneSpawnerID)` via `S+0xCC`; blocked on
   finding where `SceneSpawningComponent`s live (not in `m_Entities`). UNPROVEN.

---

## 8. Open items (what this pass did not settle)

1. Implementations of the SpawningManager client methods (`vt[+0x6C/+0x70/+0x74/+0x78]`) - the place where a
   distance/visibility trigger would be. Not located.
2. What enqueues an entity into the removal queue `mgr+0x48`, and with what countdown.
3. Writers of `RowSelector+4` in normal play; whether guard selectors carry a non-zero seed.
4. Which threads run the G draws in 4.2 (job graph workers vs main).
5. `world+0x924`: settings object vs the manager (conflicts with `spawner-classes.md` item 1).
6. Ship-crew and reinforcement spawn triggers.
7. AC4BFMP.exe not examined: MP replicates NPC spawn data (`NetCharacter +0x190 SpawnData`, `x360-mp-2014-pdb.md`
   Part 2) and is the best prior art for a host-authoritative spawn; every negative here covers SP only.

## 9. Reproduction

```
cd D:/ac4ida/a4/jobs && sh run.sh pN      # idat -A -S"run_py.py pN.py pN.txt" -LpN.log D:/ac4ida/a4/AC4BFSP.exe.i64
p1  RNG constant sites (rngsites.json from the byte scan) + time-import xrefs
p2  xrefs 0x4DD992C, _rand/_srand, 0x27AFCCC; decompile 0x412340 0x412380 0x7A0460 0x7A8860 0xE8E7D0 0xE8E7F0
    0x10A8BC0 0xDCD510 0xD355C0 0xBB1A60 0x1C154D0 0x1E089F0 0xBBB460 0x11BDED0
p3  596 G-using functions -> callers depth 3 -> vtable owner (cim.tsv)
p4  sub_A36900, sub_8266C0, sub_826630, non-LCG G+4 store sweep, 0x5FD560 0x7A04D0 0x7A7790 0x6A9420 0xD08970, shuffles
p5  SpawningManager strings, _rand/_srand disasm, 0x5FD5D0..0x5FD612 (ecx at the 0x7A8860 call), shuffle callers, d_6A9420.c
p6  sub_663590 (d_663590.c), 0x6ABE50, 0xFBDAA0, __initptd
p7  0x455240 0x455310            p8  0x45C1C0 0x44CF70 0x44FA20
p9  callers of 0x5A8AC0 0x70E880 0x5A8A60 0x5A8A80 0x70E860 with owner classes
p10 0x44D0F0 0x44D1A0 0x51D180 0x51D1E0 0x422FF0 0x423010, EntitySpawnedActor vtable
p11 0x448000-0x456000 dump (d_spawnmgr.c)  p12 AI/crowd/patrol RNG snippets  p13 0x7A1E70 0x7A9590
p14 0x79B8D0 + callers, 0x1978B50 (d_1978B50.c)   p15 GetPlayer in direct-call closures of spawn roots
byte scans: py -3.14 (pefile) over the installed exe: RNG constants, imports, keyword strings
```
