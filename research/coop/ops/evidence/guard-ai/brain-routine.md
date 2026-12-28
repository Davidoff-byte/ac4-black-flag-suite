# Guard routine (patrol / wait / post): definition, live progress, driver, levers - static, 2026-11-22

Binary: `AC4BFSP.exe`, md5 2058342866688f780c8b34526a65bc35, image base 0x400000, x86. Database `D:\ac4ida\a1\AC4BFSP.exe.i64`
(opened with DBFL_KILL, nothing saved). Jobs and raw outputs: `D:\ac4ida\a1\jobs\br\b01..b31.*` (`*.py` = custom IDAPython
via `D:\ac4ida\a1\tools\custom.py` + `br\lib.py`; `*.json` = `D:\ac4ida\ida_batch.py`). Reflection dumps: `br\cidump.txt`
(`ops/tools/cidump.py`), PS3 DWARF enums: `br\ps3enums.txt` (`ops/tools/dwarf_enum.py`).

Everything here is **static** (decompile / disasm / xrefs / bytes / reflection descriptors). Nothing was probed live.
"VERIFIED" = read in the idb or the exe at the cited VA; it never means "confirmed live". PS3 DWARF names are leads only;
where a PS3 name is used it is tagged "(PS3 name)" and the PC behaviour is cited separately.

## 0. Summary

- A walking guard's routine is a **`NavigatePatrolLogic` statechart machine** (vt `0x0272BE9C`, 0x180 bytes, chart builder
  `sub_1C55910`). Its data object is **`NavigatePatrolData`** (vt `0x026DA510`, 0x28) at machine+0x5C, which names a
  **`PatrolPath`** asset (class-info `0x02777490`, 0xA0) made of **`PatrolPoint`**s (class-info `0x027B0230`, 0x20).
- **Live progress = machine+0x60 (current point index, u32)**, plus the nav goal it built at machine+0x70 and a
  **per-path progress registry** inside the `PatrolPath` (+0x78 sorted map `{u64 PatrolID, u32 index, u32 speed}`, lock +0x80).
- **Advance is event-driven, not per-tick math**: the navigation system's `NavigationUpdateEvent` with status 2 ->
  "reached" -> AtPoint/Wait state -> wait timer (per-update poll) -> `sub_1C6F350` (index+1, loop handling, next goal) ->
  Moving state -> `sub_1C6F580` -> nav service SetGoal (CSrvNavigation vt slot 51 -> `sub_1785ED0`).
- **RNG is used**: the global LCG object `*(0x4DD992C)` (state at +4, `x = 1664525*x + 1013904223`, seeded from
  `QueryPerformanceCounter` in `sub_A36900`) is drawn by: random point speeds (`sub_79F550`, twice per advance when enabled),
  random speed enums 11/12/13 (`sub_15E3780`), and `GcLMTPatrol`'s walking/idle custom-action delays (`sub_F8DA90`).
  The same LCG is inlined in 491 defined functions (671 sites), so any draw anywhere shifts every later draw.
- **Outside control is possible at the index level**: writing machine+0x60 changes the next leg; re-entering the Moving
  state rebuilds the goal from machine+0x60 (`sub_1C6F580` recomputes it). The cleanest engine-native re-entry is the
  chart's own "navigation error" transition (event `*(0x4E251F0)` in Moving/state s5 or s8). Runtime behaviour UNVERIFIED.

## 1. Function table

### 1a. NavigatePatrolLogic machine (vt 0x0272BE9C, size 0x180)
| VA | role | inputs / outputs | how verified |
|---|---|---|---|
| `0x1C95CB0` | heap factory: alloc 0x180, vt 0x0272BE9C, `sub_1C892B0` | registered at `.data 0x2AB0544` (raw dword scan); no code xref | disasm b16, pe scan |
| `sub_1C893B0` / `0x1C95D30` | ctor / placement ctor (in class-info 0x2AB8830+0x30) | | decompile b05, disasm b16 |
| `sub_1C892B0` | init: def = `dword_4E3D048`, +0x5C=0, +0x60=0, +0x164=0, +0x168=0, goal +0x70 reset (`sub_511F00`), +0x160 &= ~3, +0x16C = 7 | | decompile b06 |
| vt slot 8 `sub_1C55F40` | **OnStart**: +0x164 = entity (`sub_702660(this)`), +0x168 = nav svc `*(sub_7026A0(*(this+0x20))+0x94)`, **nav SetOrder(Data+0xC)** via nav vt+64 (= `sub_1780610`), +0x16C = 7, flag bit1 = Data+0x25 bit1, if PatrolID (Data+0x18) == 0: PatrolID = entity ObjectID, flag bit0 = 1 | machine -> nav order | decompile b05; caller: HFSM Start `sub_A011D0` calls `(*a1)+32` before entering root (decompile b23) |
| vt slot 9 `sub_1C6EEC0` | if flag bit0 (auto PatrolID): remove registry entry `sub_5E8FC0(path, PatrolID)` | | decompile b05; which framework call reaches slot 9: UNVERIFIED |
| `sub_1C55910` | chart builder: 12 states, transitions, reactions (section 3) | | decompile + disasm b09/b12/b13 |
| `sub_1C6EF90` (thunk `0x1C7C7E0`, state s4 enter) | **Start/Resume**: +0x60 = 0; if AllowPointSpeedChange: speed = registry speed `sub_5E9130`; if StartFromNearest flag: +0x60 = `sub_5E9DD0(path, PatrolID, entityPos)` else +0x60 = `sub_5E90F0(path, PatrolID)`; build goal for point[+0x60]; post `*(0x4E1E6C4)` | registry -> +0x60, +0x70, +0x120 | decompile b06 |
| `sub_1C6F350` (thunk `0x1C893A0`, s7 and s11 enter) | **Advance**: old = +0x60; +0x60 = old+1; if Loop bit && old+1 == count: +0x60 = `sub_5DD9E0(path)` (LoopPoint index); if AllowPointSpeedChange: `sub_79F550(point[old])` called twice (test, value) -> `sub_188A590` (method SetSpeed); if +0x60 == count: +0x60 = count-1, post `6AC` + `51E4`, registry set `sub_5E9000(path, PatrolID, count-1)`; else build goal for point[+0x60], post `6BC` + `6C4` | +0x60, +0x70, +0x120 | decompile b06, disasm b16/b24 (0x01C6F39E-0x01C6F3F0) |
| `sub_1C6F580` (thunk `0x1C89370`, s5 enter) | **Move**: rebuild goal from point[+0x60] (type 2 keeps orientation), then nav vt+204 (slot 51, thunk to `sub_1785ED0` SetGoal) `(this+0x70, Data+4 speed, 0, 1, -1)`; result -> +0x16C | +0x60 -> nav goal | decompile b06 |
| `sub_1C89380` (s5 reaction on update event `*(0x2AC26E8)`) | per-update retry: if +0x16C != 0 -> `sub_1C6F580` again | | definefunc b15; binding: reaction object `0x2AAFFB4` (+0xC = 0x1C89380) bound to s5 in builder (disasm b12, dwords b14) |
| `sub_1C55DB0` (s5 slot 9) | +0x16C = 7 | | disasm b09 |
| `sub_1C7C7F0` (s7 and s9 slot 9) | **store progress**: `sub_5E9000(path, PatrolID, +0x60)` | +0x60 -> registry | decompile b09 |
| `sub_1C50290` (via `0x1C55F00`, s10 enter) | wait-state timer start (state+0x18 timer, duration 0, clock ptr = `*(entity+0x5C)+0x888`), orientation counter state+0x10 = 0 | | decompile b10 |
| `sub_1C7C820` (s10 reaction on update event) | **Wait tick**: nav vt+308 (slot 77, role UNVERIFIED); if timer expired: if counter >= point.PointOrientation count -> post `6B8` (payload machine+0x170); else turn to entry[counter] (nav vt+272 slot 68 returns bool) and on success timer = entry.WaitTime (cap 1e10 s), counter++ | point data -> timer | definefunc b15; binding: reaction `0x2AAFFC8` (+0xC = 0x2AAFFD4 -> 0x1C7C820) bound to s10 (disasm b12) |
| `sub_1C55CE0` (s3 reaction, `NavigationErrorEvent`) | if event+8 != 0 -> post `51F0` | | definefunc b15; event class via `sub_4EDBC0` -> class-info 0x0275B7E8 "NavigationErrorEvent" (pe read) |
| `sub_1C55D10` (s3 reaction, `NavigationUpdateEvent`) | event+8 == 2 -> post `6B0` (reached); == 1 -> post `51EC` | | definefunc b15; `sub_4EDB90` -> class-info 0x0275B788 "NavigationUpdateEvent" |
| `sub_1C55DF0` (s6 enter) | nav vt+0x44 (slot 17)(1), then post `*(0x4E3CEE4)` (chart-local event, s6 -> s5) | | disasm b09/b10; slot 17 role UNVERIFIED |
| `sub_1C55E80` (s8 enter) | nav vt+0xE0 (slot 56, speed setter)(Data+4, 0) | | disasm b10 |

Machine methods (statechart "method" handlers, `{fn, &eventId}` table at `0x2AAFF90..0x2AB0008`; caller pattern
`sub_A00CB0(machine, id, 0)` + loop, e.g. `sub_188A590` for SetSpeed). All definefunc b15:

| method event (dword) | handler | effect |
|---|---|---|
| `0x4E1E6C8` | `sub_1C6EF00` | SetSpeed(s): if Data+4 != s: `sub_15E3780(s)` (writes Data+4), post `6C0`, if state s8 active: nav slot 56, registry speed `sub_5E9190` |
| `0x4E1E6CC` | `sub_1C501B0` | Data+0x20 = TargetReachDistance |
| `0x4E1E6D0` | `sub_1C501D0` | Data+0x24 = SkipPrecisePointDistance |
| `0x4E1E6D4` | `sub_1C501F0` | out = Data+4 (speed) |
| `0x4E1E6D8` | `sub_1C50210` | out = machine+0x60 (index) |
| `0x4E1E6DC` | `sub_1C50230` | SetNavigationContext: nav slot 16 `sub_1780610(ctx,0,0,&out)`, Data+0xC = result |
| `0x4E1E6E0` | `sub_1C6F1A0` | out = current `PatrolPoint*` = points[+0x60] |
| `0x4E1E6E4` | `sub_1C50270` | out = `*(this+0xC)+0x60` (index, state-level binding) |

### 1b. Path / point / registry
| VA | role | how verified |
|---|---|---|
| `sub_7A17D0` | PatrolPoint world position = LocalPosition (+0) * Owner(+0xC) GlobalMatrix (Owner+0x10..+0x4F); no owner -> local | decompile b05 |
| `sub_79F550` | PatrolPoint::GetSpeed: bits at +0x1C: bit1 random? min=(v>>6)&0xF, max=(v>>10)&0xF -> `min + (lcg>>8) % (max+1-min)` (LCG draw); else fixed (v>>2)&0xF | decompile b07 |
| `sub_5D8C50` | nearest point index to a position (squared distance, linear scan) | decompile b08 |
| `sub_5DD9E0` | index of LoopPoint (+0x58) in points, 0 if absent | decompile b07 |
| `sub_5D8D00(path, from, to)` | last non-zero point speed scanning down from `from` (calls `sub_79F550` up to twice per point) | decompile b08 |
| `sub_5E90F0(path, idLo, idHi)` | registry get index (0 if not found, -1 if path has 0 points), clamped to count-1 | decompile b07 |
| `sub_5E9000(path, idLo, idHi, idx)` | registry set index (lock +0x80) | decompile b07 |
| `sub_5E9DD0(path, idLo, idHi, pos*)` | start-from-nearest: idx = max(stored or 0, nearest+1), clamp count-1, store; speed = `sub_5D8D00(idx, stored)` -> `sub_5E9190` | decompile b07 |
| `sub_5E9130` / `sub_5E9190` / `sub_5E8FC0` / `sub_5E9060` | registry get speed / set speed / remove / locked lookup | decompile b07/b08 |
| `sub_5E4A60` / `sub_5E49C0` | sorted-map find / insert-or-update, 16-byte entries `{u32 idLo, u32 idHi, u32 idx, u32 speed}` | decompile b08 |

### 1c. Who builds a guard's routine (GcLMTPatrol) and data
| VA | role | how verified |
|---|---|---|
| `sub_F9A700` (GcLMTPatrol, this) | if path (+0xD0) has > 1 point: new `NavigatePatrolData`: path = +0xD0, **PatrolID = ObjectID of `*(this+0x20)+0x70` (the trap's entity, not the guard)**, StartFromNearest bit = arg, TargetReachDistance = 2.0, context = (`*(this+0x5C)+0x8C` ? 6 : 0), speed = `sub_15E3780(this+0x84 DefaultSpeed)`. Else (<= 1 point): `NavigateGoToData` (vt 0x026DA4C8, 0x80) at position from `sub_F94F70` = **stationary guard**. Optional walking custom action (`sub_15D8F10`, vt 0x026D9A3C): pack from +0x94 array, delay = +0xD8, index = +0xB8. Wraps the data in a new **CLNavigate** (`sub_1B52540`, vt 0x0271F7A0, 0x9C; data slot array +0x64 at index data->vt[8]() = 2 for patrol; +0x88 = 2 patrol / 0 stationary) and hands it to the guard: `sub_73C330` (posts `dword_2AC0BD4` to the entity's AI) or `sub_780410` (AI method `dword_2AC3580`) | decompile b16/b17/b18 |
| GcLMTPatrol vt slot 8 `sub_F8DA90` | +0xD8 = rand in [+0x9C WalkingDelay, +0xA0 WalkingDelayMax]; +0xDC = rand in [+0xAC IdleDelay, +0xB0 IdleDelayMax] (two LCG draws) | decompile b19 + reflection offsets |
| `sub_F9BBF0` (GcLMTPatrol) | first time: `sub_5E9DD0(path, trapEntityID, guardPos)`; then posts `6B0` and `51E4` to the guard's AI (`sub_5071A0`) | decompile b16 |
| `sub_15D9230` | NavigatePatrolData ctor: +4 speed 4, +0xC ctx 0, +0x10 null handle, +0x18 PatrolID 0, +0x20 = 0.25f, +0x24 = 0x0500 (Skip=0; flags = Loop + AllowSpeedChange) | decompile b16 (14 callers, b16 xrefs) |
| `sub_15CDB80` | NavigatePatrolData deserialize order: +0xC, +0x10, +0x18 (u64), +0x20, +0x24, then +0x25 bit0, bit1, bit2 | decompile b18 |
| `sub_15E3780` | NavigateLogicData SetSpeed: 11 -> rand 2..7, 12 -> rand 3..5, 13 -> rand 6..8 (LCG), else +4 = value | decompile b17; PS3 enum NavigationSpeed 11 Random, 12 RandomLowProfile, 13 RandomHighProfile (PS3 name) |
| `sub_15F5B20` | NavigateClipPatrolSpec -> NavigatePatrolData (ctx 6 or 16, reach dist, Loop, StartFromNearest, speed) | decompile b16 |

### 1d. Other patrol-named code (checked, not on the walking-guard path)
| VA | what it is | verified |
|---|---|---|
| `SetEntityOnPatrolPathOperator` vt 0x026F04A0, slot 16 `sub_1770E70` | mission (Domino) operator: projects entity(data+0x54) onto path(data+0x60) (`sub_176A500`, radius data+0x5C), walks back data+0x58 m (`sub_176A6E0`), **teleports entity(data+0x50) there with `sub_431490` (Entity SetPosition: writes entity+0x40, refreshes transform)**; ForceCameraCut (+0x78) sets `*(dword_2ABEBE8+0x14)=1`. Does **not** touch any patrol index | decompile b02/b03, disasm b28 (ecx = [ebp-10h] = data+0x50 entity) |
| `PatrolTrackerFinalDestinationCondition` slot 14 `sub_1644020` | finds GCL service crc `0xB9DD0DCD` ("GcLSrvPatrolTracker", name string 0x026AFB50, descriptor 0x02924E9C, size 0xF0, ctor `sub_133D9B0`, vt 0x026B286C) by recursive child search `sub_1643180`, reads +0xEC bit0 | decompile b01/b02 |
| `NavigationResumePatrolEvent` vt 0x026F0048, size 8, no fields | only reflection placement ctor `sub_1760DD0`; no direct call found (E8 scan of .text, b30); handler not traced | b29/b30 |

## 2. Data structures

**PatrolPath** (class-info 0x02777490, vt 0x01E55F50, 0xA0) - reflection + decompile:
| off | field | source |
|---|---|---|
| +0x10 | GlobalMatrix (Mat44) | cidump; used by `sub_7A17D0` |
| +0x50 | PatrolPoints: ptr `PatrolPoint**` | cidump; `*(path+0x50)+4*i` everywhere |
| +0x56 | u16 point count | `sub_176A500`, `sub_1C6F350` |
| +0x58 | LoopPoint (`PatrolPoint*`) | cidump; `sub_5DD9E0` |
| +0x78 | progress map (ptr +0x78, u16 count +0x7E), entries 16 B `{idLo, idHi, index, speed}` | `sub_5E9190` passes this+120; `sub_5E4A60` |
| +0x80 | CRITICAL_SECTION guarding the map | `sub_5E9000` (`this + 32` dwords) |

**PatrolPoint** (class-info 0x027B0230, 0x20): +0x00 LocalPosition (Vec3); +0x0C Owner (PatrolPath*); +0x10 GameplayData ptr;
+0x14 PointOrientation array ptr, +0x1A u16 count, entries 0xC = **{Vec2 Orientation +0, float WaitTime +8}** (cidump
`PointOrientation` 0x027B0070; read by `sub_1C7C820`); +0x1C bitfield: bit0 IsPrecisePoint (reach 0.25 m), bit1
UseRandomNavigationSpeedInRange, bits2-5 fixed speed, bits6-9 random min, bits10-13 random max (`sub_79F550`).

**NavigatePatrolData** (vt 0x026DA510, 0x28): +0x04 NavigationSpeed (u32; base NavigateLogicData), +0x08 child data ptr
(e.g. walking custom action), +0x0C NavigationContext (nav order id), +0x10 PatrolPath handle object (resolve:
`h[0] & (h[2]>>31)`), +0x18 PatrolID (u64 ObjectID), +0x20 TargetReachDistance (float), +0x24 SkipPrecisePointDistance (u8),
+0x25 bits: 0 LoopPatrolPathFlag, 1 StartPatrolFromNearestPoint, 2 AllowPatrolPointSpeedChange. (Reflection + ctor + serializer.)

**NavigatePatrolLogic machine** (0x180). HFSM header as in statechart.md (+0x0C def, +0x20 owner, +0x30 bound objects, +0x40
active-state bitset), plus:
| off | meaning | writers / readers |
|---|---|---|
| +0x5C | `NavigatePatrolData*` | reflection "Data" (descriptor 0x2AB0548, offset 0x5C); read everywhere |
| **+0x60** | **current point index** | writers: `sub_1C6EF90`, `sub_1C6F350`, `sub_1C892B0`; readers: `sub_1C6F580`, `sub_1C7C7F0`, `sub_1C7C820`, methods 6D8/6E0/6E4 |
| +0x70 | nav goal descriptor: +0 type (1 = position, 2 = position + orientation), +0x10 position (OWORD), +0x20 reach distance | `sub_507580` / `sub_5075D0` decompile b07 |
| +0x120 | goal orientation (OWORD) from `sub_7A1630` when the point has PointOrientation entries | `sub_1C6EF90`, `sub_1C6F350` |
| +0x160 | flags: bit0 PatrolID auto-assigned, bit1 start-from-nearest pending | `sub_1C55F40`, `sub_1C6EF90` |
| +0x164 | guard entity | `sub_1C55F40` |
| +0x168 | CSrvNavigation (AIComponent+0x94) | `sub_1C55F40` |
| +0x16C | last SetGoal result (0 ok; 7 = none/invalid) | `sub_1C6F580`, `sub_1C55DB0` |
| +0x170 | payload passed with event 6B8 | `sub_1C7C820` |

Wait state instance (s10, 0x38 bytes, factory `0x1C62690`): +0x0C machine, +0x10 orientation counter, +0x18 timer
(`sub_408D70`/`sub_408E00`: +0x18 start, +0x20 end qword, +0x30 armed, +0x34 clock ptr). Timer unit: end = start +
30000 * seconds (`sub_408D70`). Clock = `*(entity+0x5C)+0x888` (u64).

**GcLMTPatrol** (vt 0x02684210, 0xE0, reflection): +0x60 SpawnSpecificationList, +0x68 RegularPatrolPathSelector, +0x84
DefaultSpeed, +0x88/+0x90 WaitingCustomActionPacks / delay, +0x94/+0x9C/+0xA0 WalkingCustomActionPacks / delay / max,
+0xA4/+0xAC/+0xB0 IdleCustomActionPacks / delay / max, +0xB4 WalkingCustomActionOption (PS3 enum: 0 Random, 1 Conversation,
2 ConversationRandom), +0xB8 WalkingCustomActionIndex, +0xBC..+0xC8 SearchSupporter / FormalAnimSet / To/FromFormal packs,
+0xCC ReleaseOnFlee; runtime: +0xD0 resolved PatrolPath handle, +0xD4 byte (1 = stationary branch), +0xD8 / +0xDC rolled
walking / idle delays.

**Posts (stationary guards)**: GcLMTPatrol with <= 1 point -> NavigateGoToData (above). `GcLMTGuardPost` (vt 0x026D6D98,
0x154) and `CLGuardPost` (vt 0x027281A8, 0x130) carry ring distances (+0xFC..+0x114), lock durations and
Inner/Outer/Menacing custom action packs (reflection, `br\cidump.txt`). Their runtime logic was **not traced** (UNVERIFIED).
Crowd-life patrols use `CrowdLifeConfigurationPatrolPath` (0x028B4CA8; PatrolPointReachDistance +0x38, etc.): not traced.

## 3. Control flow (NavigatePatrolLogic chart, builder `sub_1C55910`)

States (def VA, parent, instance vtable via def+0x4C factory, enter = slot 8, exit = slot 9):
```
s0 0x2AB0448 root
├─ s1 0x2AB0010 Inactive
└─ s2 0x2AB03F0 Active
   ├─ s3 0x2AB0070 NavMonitor   reactions: NavigationErrorEvent -> 0x1C55CE0 (51F0); NavigationUpdateEvent -> 0x1C55D10 (6B0 / 51EC)
   └─ s4 0x2AB0368 Patrolling   enter 0x1C7C7E0 -> sub_1C6EF90 (Start/Resume)
      ├─ s5 0x2AB00D0 Moving    enter 0x1C89370 -> sub_1C6F580 (SetGoal); exit 0x1C55DB0; on update: 0x1C89380 (retry if +0x16C != 0)
      ├─ s6 0x2AB0130 Reissue   enter 0x1C55DF0 (nav slot 17(1), post CEE4)
      ├─ s7 0x2AB0188 Advance   enter 0x1C893A0 -> sub_1C6F350; exit 0x1C7C7F0 (store index)
      ├─ s8 0x2AB01E0 Speed     enter 0x1C55E80 (nav slot 56(speed))
      └─ s9 0x2AB02F8 AtPoint   exit 0x1C7C7F0 (store index)
         ├─ s10 0x2AB0240 Wait  enter 0x1C55F00 -> sub_1C50290 (timer); on update: 0x1C7C820 (turn + WaitTime per PointOrientation)
         └─ s11 0x2AB0290 Next  enter 0x1C893A0 -> sub_1C6F350
Transitions: s1 -6A8-> s2 | s2 -6AC-> s1 | s5 -6B0-> s9 | s5 -51F0-> s6 | s5 -51EC-> s8 | s6 -CEE4-> s5 | s6 -6B4-> s7
             s7 -6BC-> s5 | s8 -6B0-> s9 | s8 -51F0-> s6 | s9 -6BC-> s5 | s10 -6B8-> s11
```
Event dwords (u16 runtime ids from `sub_9F17B0`, filled in `sub_187A0D0`): 6A8 `0x4E1E6A8`, 6AC `0x4E1E6AC`, 6B0
`0x4E1E6B0`, 6B4 `0x4E1E6B4`, 6B8 `0x4E1E6B8`, 6BC `0x4E1E6BC`, 6C0 `0x4E1E6C0`, 6C4 `0x4E1E6C4`; shared engine events 51E4
`0x4E251E4`, 51EC `0x4E251EC`, 51F0 `0x4E251F0`; chart-local CEE4 `0x4E3CEE4`; update event `0x2AC26E8`.
Their crc32 source names are unresolved (section 6).

Verification of the wiring: state defs and parents from the builder disasm (b12/b13); factories from def+0x4C dwords
(b13: 0x2AB03B4, 0x2AB011C, 0x2AB017C, 0x2AB01D4, 0x2AB022C, 0x2AB0344, 0x2AB028C, 0x2AB02DC) to factories
0x1C62510..0x1C626F0 (disasm b11), each installing the vtables 0x272AAA4..0x272ABD8 whose slots 8/9 are listed above
(dwords b08). Slot 8 = enter: the state-entry walker `sub_A01750` calls `(*v7)+32` (decompile grep b22); slot 9 = exit is
**UNVERIFIED** (consistent use only: reset +0x16C, store index). s3 and s4 being active together (parallel regions) and
s5 / s10 being the initial children of s4 / s9 are **UNVERIFIED** framework details; the chart only works if they hold.

Per leg, the guard's loop is therefore:
1. Moving (s5): SetGoal(point[+0x60]) on the nav service; navigation moves the body (CSrvNavigation, combat-nav.md).
2. Navigation posts `NavigationUpdateEvent` status 2 -> s3 posts 6B0 -> AtPoint/Wait (s9/s10). **The poster of that event
   was not traced** (the event is pool-allocated in `sub_6612F0`): UNVERIFIED which nav code sets status 2.
3. Wait (s10) on every update event: for each PointOrientation entry turn to it, then wait WaitTime; then 6B8.
4. Next (s11): `sub_1C6F350` advances +0x60 and posts 6BC -> s9 exits (stores index) -> s5 Moving.
5. End of a non-loop path: 6AC -> Inactive and 51E4 ("finished") is posted.

Upstream (VERIFIED for GcLMTPatrol): `sub_F9A700` -> NavigatePatrolData -> CLNavigate -> guard AI (`sub_73C330` /
`sub_780410`). **The hop CLNavigate -> creation of the NavigatePatrolLogic machine and setting its +0x5C was not traced**
(the logic is created through the class registry; factory pointer only in `.data 0x2AB0544`): UNVERIFIED.

## 4. Answers

**Q1 - what defines the routine, where does the guard hold it.**
- VERIFIED: path = `PatrolPath` (points, loop point, matrix); per point: position, precise flag, fixed or random speed,
  a list of {look direction, WaitTime} (this is the "wait / look around at a point" behaviour), GameplayData ptr.
  Per guard patrol parameters = `NavigatePatrolData` (speed, nav context, PatrolID, reach distance, loop / nearest-start /
  speed-change flags). Group-level settings (idle / walking / waiting custom action packs and their delay ranges, default
  speed, formal anim set) = `GcLMTPatrol`. Stationary guard = GcLMTPatrol with <= 1 point -> `NavigateGoToData` (go to a
  position + orientation and stay).
- VERIFIED: the live object chain is machine+0x5C -> Data, Data+0x10 -> PatrolPath; machine+0x164 = entity, +0x168 = nav svc.
- UNVERIFIED: the pointer path **from the guard entity to its NavigatePatrolLogic machine** (entity -> AI -> CLNavigate ->
  logic) was not traced. How custom action packs (leaning, sitting, idles) are chosen and played was not traced beyond the
  delay roll (`sub_F8DA90`) and the hand-off of one walking pack (`sub_15D8F10` data).

**Q2 - live progress storage.** VERIFIED (static): index = machine+0x60; current goal = machine+0x70 (+0x10 position, +0x20
reach), orientation machine+0x120; last SetGoal result +0x16C; wait progress = wait-state instance +0x10 (orientation
counter) and +0x18 timer; persistent per-PatrolID index and speed = PatrolPath+0x78 map (lock +0x80), written on leaving
the Advance and AtPoint states and at path end. There is no "distance along path" or direction field: direction is always
forward (index+1), with an optional jump to LoopPoint (VERIFIED in `sub_1C6F350`; PS3 enum `PatrolOptions` lists
bidirectional modes but no bidirectional code was found in this machine - the machine only increments).

**Q3 - what advances it.** VERIFIED: events, not a per-tick integrator: nav "reached" (6B0) -> wait (polled on update event
`0x2AC26E8` by `sub_1C7C820`, game clock) -> 6B8 -> `sub_1C6F350`. RNG: VERIFIED `sub_79F550` (per-point random speed, two
draws per advance when bit2 of Data+0x25 and bit1 of point+0x1C are set), `sub_15E3780` (speed enums 11-13, on every
SetSpeed incl. GcLMTPatrol start), `sub_5D8D00` -> `sub_79F550` on start-from-nearest, `sub_F8DA90` (GcLMTPatrol delays).
RNG object `*(0x4DD992C)`+4, LCG constants 1664525 / 1013904223, seed `QueryPerformanceCounter` (`sub_A36900`,
`sub_826630`, `sub_8266C0`). Time: wait uses the game clock `*(entity+0x5C)+0x888`.

**Q4 - how outside code sets / resumes it.**
- VERIFIED: GcLMTPatrol builds and hands over the data (`sub_F9A700`, `__userpurge`; args: ecx = GcLMTPatrol, stack: guard
  handle ptr, a6 = attach mode, a7 = start-from-nearest). Resume = re-entering s4: `sub_1C6EF90` reads the registry
  (`sub_5E90F0`) or nearest (`sub_5E9DD0`), so a re-created / re-activated patrol continues from the stored index.
- VERIFIED: machine methods (table in 1a) can set speed, nav context, reach distance and read index / point; invocation
  pattern `sub_A00CB0(machine, *(u16*)eventDword, 0)` then iterate handlers (as `sub_188A590` does).
- VERIFIED: `sub_1780610` (nav slot 16) is called by OnStart and method 6DC to set the nav order = Data+0xC; it does not
  touch the patrol index.
- VERIFIED: `SetEntityOnPatrolPathOperator` only teleports an entity relative to a path (no index).
- NEGATIVE (AC4BFSP.exe only): `ActionSetPatrolRoute`, `ActionSetPatrolRouteData`, `ActionPausePatrol` do not exist in this
  binary. METHOD: class-info scan (`cidump.py --scan`, 5,149 class-infos; same scan finds PatrolPath / PatrolPoint /
  NavigatePatrolLogic), raw byte search for the name strings, raw dword scan for crc32(name). COVERED: whole AC4BFSP.exe image.
  NAMES: the three names above. AC4BFMP.exe not checked.
- UNVERIFIED: who posts `NavigationResumePatrolEvent` and who handles it (reflection-created only).

**Q5 - would the engine keep an externally written index / position?**
- VERIFIED (static reading): the index is only recomputed on Start (s4 enter: registry or nearest) and on Advance (+1 /
  loop). Nothing in the machine reads the guard position to re-derive the index mid-patrol (Advance and Move read only point
  data; the only entity read is the distance predicate `sub_133AE10` that switches reach distance to 0.25).
- So a write to +0x60 while Moving does **not** change the current target (the goal at +0x70 was already sent); it
  changes the next leg (Advance uses +0x60+1) and the value stored to the registry on the next state exit. Re-entering
  Moving (s5) rebuilds the goal from point[+0x60] (`sub_1C6F580`).
- A position write (teleport, `sub_431490`) leaves index and goal untouched; the nav service keeps walking to the
  current goal from the new position.
- A registry write alone (`sub_5E9000`) only matters at the next Start, and with StartFromNearest the start index is
  max(stored, nearest+1).
- UNVERIFIED (runtime): all of the above has not been probed; the nav service may repath or reject goals (SetGoal returns 7
  on an invalid goal).

**Q6 - deterministic given the same start?**
- VERIFIED: the **index sequence** is a pure function of (index, count, Loop bit, LoopPoint): no RNG and no time in
  `sub_1C6F350`'s index math.
- VERIFIED: **speeds and delays may be random** (sources in Q3) from a QPC-seeded global LCG shared with ~491 functions, so two
  games will draw different values unless the LCG state is identical at every draw.
- VERIFIED: **arrival depends on the navigation system** (event-driven), and wait expiry is polled on update events against
  a game clock. Whether two games reach a point / expire a wait on the same tick is not shown by this code: UNVERIFIED.
  Hypothesis (unverified): frame-time differences alone can make two copies drift in timing even with no RNG.

## 5. Levers for an external brain

Read (per guard, all static offsets above):
- machine+0x60 index, +0x70 goal (type, pos, reach), +0x120 orientation, +0x16C SetGoal result, +0x40 active-state
  bitset (which of s5 Moving / s10 Wait / s1 Inactive; the bit numbers are def+0x42 of each state def, not yet read:
  UNVERIFIED values), wait instance timer.
- Data (+0x5C): +0x04 speed, +0x0C nav context, +0x10 path, +0x18 PatrolID, +0x25 flags.
- Path registry PatrolPath+0x78 (take the +0x80 lock as `sub_5E9000` does).
- Finding the machine: entity -> machine is UNVERIFIED. **Proposal (unverified, cheap live test)**: scan heap for objects whose
  dword 0 == 0x0272BE9C and +0x164 == the guard entity; PASS = exactly one hit per patrolling guard and +0x60 changes when
  the guard passes a point.

Write / call (each UNVERIFIED at runtime):
1. **Pick the next point**: write machine+0x60 = k (k-1 if you want the engine's own Advance to pick k), and keep the registry in
   step with `sub_5E9000(path, idLo, idHi, k)` (thiscall, ecx = PatrolPath, 3 stack args).
2. **Re-target now**: while the machine is in s5 or s8, post event id `*(u16*)0x4E251F0` with
   `sub_A014A0(machine, id, 0)` -> s6 -> (nav slot 17(1), post CEE4) -> s5 enter -> `sub_1C6F580` sends SetGoal for point[+0x60].
   Risk: nav slot 17's meaning is unknown.
3. **Kill randomness at the source** (design proposal): give each patrol an explicit speed (`Data+4` not 11-13) and clear
   AllowPatrolPointSpeedChange (Data+0x25 bit2) before Start; then the routine draws no LCG values in this machine. GcLMTPatrol
   delay rolls (`sub_F8DA90`) would still draw. Overwriting the global LCG state from the host would also shift ~491 other
   systems: high risk.
4. **Brain owns movement** (alternative): deactivate the patrol (post 6AC: s2 -> s1) and drive the nav service directly
   (SetGoal slot 51 -> `sub_1785ED0(desc, speed, stop, a5, order)`, desc layout as machine+0x70), or teleport with
   `sub_431490(entity, pos*)`.
5. Speed / context: machine methods 6C8 (SetSpeed) and 6DC (SetNavigationContext) via the `sub_A00CB0` pattern, or nav slots
   56 / 16 directly.

Risks:
- **Shared progress**: GcLMTPatrol keys the registry with the trap's entity ObjectID, so all guards of one trap read and write
  the same index entry (`sub_F9A700`, `sub_F9BBF0`).
- Event ids are runtime u16 values: read the dwords (0x4E1E6A8.., 0x4E251F0, 0x2AC26E8) in the running game; do not hardcode.
- Events are accepted only in states that have a transition for them (table in section 3); posting in the wrong state does nothing.
- Thread safety of posting from a non-game thread: UNVERIFIED; call from a game-thread hook.
- A goal whose point position is the zero vector is silently skipped by Advance (`cmpeqps` test at 0x01C6F465): the guard stops.

## 6. Negatives and unresolved items (METHOD / COVERED / NAMES)

- **Event names unresolved.** METHOD: `known.py` hash lookup (820k dictionary) for all 17 crc ids from `sub_187A0D0` and
  `sub_1C55910`; crc32 brute force over every identifier, `_` split and suffix in `logs/dwarf/*.txt`, with prefixes
  "", Method, Event, IGcLSrvPatrolTracker, INavigatePatrolLogic. COVERED: those word sets. NAMES: 0x26B3D0D8 0x150748C0
  0x1309ACE7 0x54270B0B 0xC21B1D99 0x7B32CB5E 0xD8A9FEEA 0x9FA1E3D9 0x379C6FC5 0x70C84AC8 0xA25BB0FE 0xB29349B7 0xFE6B7554
  0x14B3BE2A 0x56469508 0x24BB3AB5 0x8082A7F3. Result: UNPROVEN (names unknown; roles above come from code).
- **Writers of machine+0x60.** METHOD: `dispsweep` disp 0x60 (families: mov/arith/inc/dec/xchg/setcc writes and lea, see
  ida_batch.py header) over all 131,691 functions, filtered to band 0x1C50000-0x1C70000 (b31). COVERED: defined functions in the
  band; 22 hits, the NavigatePatrolLogic ones are `sub_1C6EF90` and `sub_1C6F350`; others in the band belong to objects whose
  type was not checked. SKIPPED: writes through a computed base, block copies, undefined code, other bands. So "only Start and
  Advance write it" is UNPROVEN globally (VERIFIED inside this machine's own functions).
- **RNG census** (b18): imm 0x19660D in defined functions only; 671 sites / 491 functions. Undefined bands are not covered.
- `GcLSrvPatrolTracker` (crc 0xB9DD0DCD): service lookup and +0xEC flag VERIFIED; its role for foot guards UNVERIFIED (DWARF
  method signature with `IGcLSrvPatrolTracker::VehicleType` suggests vehicles; lead only).
- `sub_1C87C20` (other patrol-point chooser with modes 1/2/3: first / (i+1)%n / nearest / direction-filtered; callers
  `sub_1C947F0`, `sub_1CA2BA0`, `sub_1CA2F70`) belongs to another class in the same band: not identified.
