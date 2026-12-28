# Guard AI: the FightManager layer (conflict and targeting), 2026-11-14

AC4BFSP.exe md5 2058342866688f780c8b34526a65bc35. Database: `D:\ac4ida\a2\AC4BFSP.exe.i64`, opened headless with DBFL_KILL.
Jobs and outputs are `D:\ac4ida\a2\j01..j17.json/.out` (`ida_batch.py`) and `q01..q04` (`D:\ac4ida\a2\myq.py`, a read-only
script for operand sweeps, vtable listings, dword scans and byte-regex scans).

Every row says how it was verified: **dec** = Hex-Rays decompile, **dis** = disassembly, **xr** = xrefs,
**scan** = sweep or scan. A decompile of a `__thiscall` often drops `ecx`. Where the receiver matters it was read from
the disassembly (`callsites` job), and the row says so.

Notation: `H(h)` = resolve handle `h` = `h[0] & (h[2]>>31)`. `AIC(e)` = `*(e+0xE8)` (AIComponent). `REC(e)` =
`*(AIC(e)+0x98)` = the entity's fighter record (`sub_15C5670`, dec). `C17(e)` = `(*(*(AIC(e)+0x24))+72)(…, 17)`,
a sub-object of `*(AIC(e)+0x24)` (`sub_6F5FF0` = `*(AIC(e)+0x24)`, dec). `C17` vt+1200 returns a small "fight state"
integer, vt+428 returns a handle, vt+424 sets a handle.
FM = `*(world+0x8DC)` (code reads `*(e+0x5C)+0x8DC`: entity+0x5C = world, dec of `sub_13F22E0` and `sub_153D710`).

---

## 1. Data structures (offsets as used in code)

### FightManager (vtable 0x026DB6E0, string "FightManagerUpdate" after it)
| off | meaning | receipt |
|---|---|---|
| +0x8 | world | `sub_15C7440`, `sub_1620750`: `sub_70E810(*(fm+8))` = GetPlayer (dec) |
| +0x10 | 1 or 2: target "near or far" mode (`sub_15DA270`, compares distance with tuning +520); set to 1 by RemoveFighter of the target | dec |
| +0x40 | embedded object; vt+48 is called every tick - fm's OWN sub-object, distinct from rec+0x40 (see evidence/unverified-sweep-2026-11-16.md) | dec `sub_1626AB0` |
| +0x16C/+0x170/+0x176 | request list: type 1 → `sub_1625330` (start a conflict), type 2 → `sub_1620140`, type 3/4 → `sub_1620220` (remove) | dec `sub_1626AB0` |
| **+0x304** | **target record (the one role-7 fight target)** | brief; dec |
| +0x308 | cached handle of "the target's own target" (C17(target) vt+428) | dec `sub_15DA7B0` |
| **+0x30C / +0x312** | array of Team* (groups) / u16 count | dec `sub_15DA3D0`, `sub_161BD30`, `sub_1625330`; dis 0x01626E50 |
| +0x318/+0x319 | timer flags driven by the target's nav-service state (`sub_15DB170`) | dec |
| +0x3AC/+0x3B0/+0x3B4 | engaged-attacker limits (tuning +1180/+1184/+1176) | dec `sub_15C7140` |
| +0x3A8/+0x3A9 | "target closing distance" flags (`sub_161DE40`, `sub_15FD3B0`) | dec |
| +0x3D4 | handle of the closing-in candidate entity (`sub_161DE40`, `sub_15FD3B0`, `sub_161F420`) | dec |
| +0x3D8 | handle reset by RemoveFighter for entity category (2, 0x30) | dec `sub_161F420` |
| +0x6B4, +0x6BC | **two arrays of 32-byte fight-position slots around the target** (index = direction 1..5, flag bytes +16/+17/+18 = valid) | dec `sub_15E4B50` (dis: ecx = fm+0x6B4 at 0x015E4E5E), `sub_15DA660`, `sub_15DA6F0` |
| +0x6D0 | slot round-robin index (2..5) | dec/dis `sub_15E4BD0` |
| +0x6D4..+0x6E0 | target facing direction (current and previous) | `sub_15E5B70`, `sub_15E4BD0` |
| +0x6E4 | toggle byte read by steering (`sub_1457940`/`sub_1617880`) | dec `sub_15D0C80` |
| +0x8C8 | a Team* (the "group of fm+0x8C8"); `sub_13F22E0` gives order 17 to its members | dec `sub_161BD30`, `sub_160FAD0`, `sub_16181B0` |
| +0x8CC.. | lists used by `sub_1620750` (enlist and remove from a registry) | dec |
| +0x9B8 | an entity that always gets order 2 in `sub_13F22E0` | dec |
| +0x9BC | "teams in conflict" flag (`sub_15DA3D0`) | dec |
| +0x9F0/+0x9F6 | list of entities whose distance to the player gates the music flag +0xA14 | dec `sub_1615D20`, `sub_15C7440` |

### Fighter record (ctor `sub_1561050`, 0x3B0 bytes, allocated in `sub_156D040`)
| off | meaning | receipt |
|---|---|---|
| +0x10 | Team* (the record's group) | ctor `*(this+16)=a2` |
| +0x14 | entity handle | ctor |
| +0x18 | role (`sub_15FCC60`; 7 = player character) | ctor |
| +0x24 | 1 for role 7, 2 otherwise | ctor (dec) |
| **+0x2C** | **status**: 1 for role 7 at ctor, 0 otherwise. Set only through `sub_1529850` (ignores value 8), called only from `sub_1620350` SetFighterStatus | xr 0x1529850 (1 caller); scan q01 listed about 90 `mov [r+2Ch], x` writers in 0x1520000-0x1630000. Only two writers are **confirmed on a record**: the ctor (0x01561441, 0x01561776) and `sub_1529850`. Sweep completed 2026-11-17 over **both** encoding families (disp8 `0x40`-`0x7F` + disp32 `0x80`-`0xBF`, mov/and/or/inc/dec/add/sub, byte and dword) with every hit disassembled and kept only when the operand really is `[reg+2Ch]`: **105 hits in 0x1500000-0x1650000**. The four strongest candidates that also touch the record-unique `+0x4C` (`sub_1622340`, `sub_1621410`, `sub_1594720`, `sub_15949A0`) were read and all four are other classes. Remaining hits are unidentified bases, so "only writer" stays **UNPROVEN** but narrowed to: confirmed-on-record writers are ctor + `sub_1529850` only |
| **+0x40** | **this fighter's target record** (set by `sub_156CB00`; cleared by `sub_15DABC0` if the target's Team is not in fm+0x30C) | dec |
| +0x44 | **back-reference: the record that currently targets this record** - `sub_1614EE0` skips the re-evaluate when `*(a+0x44) == b` AND `*(b+0x40) == a` (mutual-target suppression). Both sides are records (proved by the second term, `+0x40` being a record). RESOLVED 2026-11-17 | dec `sub_1614EE0` @0x01614FF7-0x0161501C |
| +0x48 | "chosen attacker": a random entry of the +0x4C list (`sub_154D8C0`) | dec |
| +0x4C/+0x52 | list of attackers that reported status 1 (`sub_1557730`), count | dec |
| +0x54 | number of fighters whose +0x40 is this record | `sub_156CB00` ++/-- |
| +0x6C | distance band to own target, 0..3 (`sub_15298E0`, written by `sub_15FCE70`) | dec; dis 0x015FCF72 ecx=member rec |
| +0x91 | "engaged" byte; `sub_1561D40` toggles it and adjusts a `+0x98` count. **Receiver is the target record - RESOLVED from disasm 2026-11-17:** every site sets `ecx = *(fighter+0x40)` before the call (e.g. `mov ecx,[esi+40h]` @0x0156CBEE, `mov ecx,[edi+40h]` @0x015FD35D `mov ecx,edi`), and the caller applies the faction-7 test to that same register | dec + dis 9 sites |
| +0x98 | number of engaged attackers on this (target) record | dec `sub_1561D40`, `sub_153D710` |
| +0x9C | copied from FightData+0x4C when entity category (+0x9C & 7) == 2 | ctor |
| +0xC0.. | re-post timer for event 165 | `sub_1562AF0` |
| +0x180 | "re-evaluate / has no target" flag, **0/1 only** - set 1 by `sub_1529830` (17 callers, all pass 1), by the ctor for a new record, and by `sub_1614EE0`/`sub_160F8A0`; set 0 by `sub_156CB00` when a target is assigned (`[esi+180h] = (edi==0)` @0x0156CDA0) and by the ctor for faction 7. Both read sites are `cmp byte ptr [reg+180h], 0` (`0x15C57BE`, `0x1562EB2`). **All stores are guarded by `[rec+0x18] != 7`** | dec `sub_1529830`, `sub_156CB00`, `sub_1614EE0` |
| +0x230 | byte, role-7 HUD/marker state (`sub_15575A0`) | dec |
| +0x284 | squad/formation object; if non-zero, `sub_156CB00` does not issue order 2 | dec |
| **+0x370** | **attack token byte** (at most 2 holders per target; granted by `sub_161ED30`, cleared by `sub_15DA560` and `sub_156CB00`); read by `sub_15D0510` (only caller `sub_11DA9F0`) | dec; scan q01 (31 hits for +0x370 in 0x1300000-0x1700000) |
| +0x364/+0x3A0/+0x3A1 | flags read by `sub_13F22E0` (`sub_15D06F0`/`sub_15D02A0`/`sub_15D0300`) | dec |

### Team (group; vtable 0x026D3E74 followed by the string "Team::Update"; ctor `sub_1561DC0`, 0x148 bytes, created in `sub_1622990`)
| off | meaning | receipt |
|---|---|---|
| +0x8/+0xE | records[] / u16 count | `sub_1562AF0`, `sub_153D990`, `sub_161BD30` |
| +0x10/+0x16 | Team*[] of the teams linked in this conflict (includes the teams enumerated as "the fight") / u16 count | `sub_15F0390`, `sub_15DADA0` |
| +0x18 | side/faction object; `sub_19017C0(a, b+0x14)` = hostile test | `sub_15DA3D0`, `sub_1625330` |
| +0xC8, +0xF0 | flags (`sub_15DAA00` clears +0xF0 on the target's team and on every linked team) | dec |

`sub_15F0390(team, out)` = every record handle of every team in `team+0x10` (dec). That is the "fight of the target"
list used by most update helpers.

---

## 2. FightManager update `sub_1626AB0` (vtable slot 21, 0x026DB734)

Every call in source order. **TGT** means the call is skipped when fm+0x304 == 0. The `if (!*(fm+0x304)) goto LABEL_45`
right after `sub_15DBD60` covers everything from `sub_15E8560` to `sub_160F8A0`, and the `sub_161DE40` block. dec.

| VA | role (verified by dec) | reads target data? | per-member work? |
|---|---|---|---|
| `sub_15FD990` (only when *(0x2ABE588+0x1B8)) | for each fighter of the fight: C17(e) → `sub_13DB5B0` (vt+556/vt+560) | no (members) | yes: pokes each member's C17 |
| `sub_15C67B0` | timer fm+0x3E4..0x3E6 | no | no |
| `sub_161F960` | timer; when it fires, if the target team has 1 linked team and `sub_1610090` → `sub_161E280` | target team | no |
| loop fm+0x170 | request queue: type 1 `sub_1625330(attacker, victim)`, type 2 `sub_1620140`, type 3/4 `sub_1620220` (remove) | – | creates conflicts |
| `sub_15DA7B0(fm, fm+0x9B8==0)` (dis: thiscall) | **C17(target) vt+428 → "whom the target is fighting"**; if changed vs fm+0x308: `sub_156CB00(targetRec, REC(that), …)`, i.e. writes targetRec+0x40. If C17(target) vt+1200 == 29 and fm+0x970 == that entity → C17(that) vt+1252(tuning+560) | **YES: target's C17** | sets the target record's own target |
| `sub_15DBD60` | drops the handle fm+0x944 when that entity's record has neither +0x91 nor +0x360 == 2 | no | no |
| `sub_15E8560` (TGT; when dword_4E07B1C) | randomises 4 timers once | no | no |
| `sub_1610DA0` (TGT; fm+0x3C0) | `sub_153D5D0` for each entry of targetRec+0x4C | target rec | attackers |
| `sub_15DA270` (TGT) | distance of the target's nav agent (`sub_6F5F70` = AIC+0x1C, `sub_18B9F60`) vs tuning +520 → fm+0x10 1/2, `sub_15C5280` | **YES: target AIC+0x1C** | no |
| `sub_1610900` (TGT; timer fm+0x9B0) | for each team: `sub_160B030`, clears +0x284 slot owners, posts event `sub_155BE40` to each member | no | yes: event to members |
| `sub_15DB170` (TGT) | **target AIC+0x94 (nav service) vt+92 == 8** → timers fm+0x318/0x319 | **YES: target's nav service** | no (effect of fm+0x318 not traced, UNVERIFIED) |
| `sub_15FCE70` (TGT; timer fm+0x600) | for fighters whose +0x40 == target: rec+0x6C = distance band (thresholds tuning +536/+540) | target position | yes: rec+0x6C |
| `sub_1622B40` (TGT) | crowd timers; `sub_161D870`/`sub_15DB260`/`sub_1621D50`/`sub_15C5FB0`/`sub_161DA50` on the fight list (bodies not read) | no direct | UNVERIFIED |
| `sub_15E4BD0` (TGT; dis 0x01626CC0, ecx = fm) | **builds the fight-position slots**: target world position + facing; for directions 2..5 × rings 2..3, calls `sub_15E4B50(fm+0x6B4, …)` → `sub_15E4950`: `sub_45DD20(target+0x5C)`, `sub_47A980(pos with z+0.5)` (nav-world point query), `sub_47EA80` (cast from the target's own query result) → slot flags +16/+17/+18 | **YES: target position and the nav query at the target** | slots consumed by member steering (section 3) |
| `sub_16153B0` (TGT) | `sub_15DA6F0(fm+0x6B4)` = number of valid slots; if < 6 (or `sub_15DB750`) → timers that set dword_4E07B1C+347 → `sub_16117F0` | slot count | indirect |
| `sub_160F5F0` (TGT) | timer → `sub_1607FF0`: sets rec+0x180=1 for every fighter targeting the target | no | yes (+0x180) |
| `sub_160FD90` (TGT) | timer → `sub_1607EF0` = post event `sub_16021A0` to `sub_1607CD0(0)` | no | one entity |
| `sub_15D0C80` (TGT) | toggles fm+0x6E4 | no | no |
| **`sub_161ED30`** (TGT) | **attack tokens.** It needs `C17(target)` and `sub_13E23E0(target) ‖ sub_13E2230(target)`, i.e. target C17 vt+1200 ∈ {5,6,7,8,24,36,42-47,54,82,83} (`sub_13DB790`) or ∈ {9,10,11,33,69,70,72,74}. **Otherwise: if any fighter holds +0x370, clear all of them (`sub_15DA560`) and stop.** If the gate holds and ≥ 2 fighters target the target (`sub_15FCD10`): splits the fighters by `sub_13E2540` (their own C17 state, `sub_13DB900`), counts current token holders (`sub_15EFF90`); when < 2: sorts (`sub_161A9E0`, key fm+0x3E2) and sets rec+0x370 = 1 on fighters until there are 2 holders | **YES: target's C17 state** | **yes: rec+0x370** |
| `sub_160F8A0` (TGT; `sub_56B270(10)` and dword_4E1CC54+0x2F8) | nearest fighter to the target (dz < 10) keeps; the others get `sub_1529830(1)` if `sub_15F0070` | target position | yes (+0x180) |
| `sub_15F0390` + `sub_161DE40` (TGT block) | fm+0x3D4 entity (closing-in candidate): within 12 m of the target → `sub_15FD3B0`; then while fighters > fm+0x3B4: `sub_1608BF0(e)` posts event `sub_1602420` to fighters not engaged (+0x91==0, AIC+0x31==0, no flag 8 at e+0x50) | target position | **yes: event to excess fighters** |
| `sub_153D710(REC(target))` → `sub_1607C40` (TGT block) | when targetRec+0x98 (engaged count) ≥ limit fm+0x3AC (**target entity +0x9C & 7 == 1**) or fm+0x3B0 (otherwise): for fighters with status +0x2C == 2, +0x40 == target and +0x91 → `sub_15FD330` (disengage) | **YES: target +0x9C category** | yes |
| else-branch `sub_15DD5A0`/`sub_15C53C0` (no target) | reset fm+0x374.. | – | – |
| `sub_1621DC0` | timer: `sub_15FD190(target)` (members with +0x91 → `sub_1529960`), then `sub_1620310` (fm+0x378 mode 1..4 → `sub_161F880`/`sub_15E53E0`/`sub_1615820`/`sub_15E5450`) + `sub_15DB3D0` (per fighter targeting the target: mode 4 → `sub_1546460`, mode 2 → `sub_15464D0`; not engaged → +0x20 = +0x1C) | target rec | **yes: per-member mode** |
| loop `sub_1562AF0(team, fm, world)` for each Team in fm+0x30C (dis 0x01626E50-0x01626E5E) | **per record**, if `sub_153D840` (alive, not category 1, …) and timer +0xC0 and `sub_153D4F0` (**member's own** C17 state ∈ {2,3,17,18}): target handle = fm target if `sub_15DADA0(fm, member)` (member's team is in the target team's +0x10), else rec+0x34/+0x38 → +0x14, else `sub_15E5940` (nearest fighter targeting the member), **else GetPlayer `sub_6F6010(member)`** → **post event id 165 (`sub_FA3260`, +0x10 = 0xA5, +0xC = member, +8 = target) to the member**. Then per record: role 7 with +0x230 → `sub_15575A0(0)`; +0xF1 timer → +0x20; +0x98 && !+0x94 → `sub_15FD190`; +0x2F0 timer → +0x2F8. Team flags +0xC8 → `sub_1562640`, +0xF0 → `sub_15628A0`; team timer +0x110 → `sub_1608DE0`/vt+32 → `sub_16106D0` | fallback reads the player | **yes: event 165 = the FM's "fight T" push** |
| `sub_15DA3D0` | fm+0x9BC = any two teams in fm+0x30C hostile (`sub_19017C0`), not counting the target's team | target team | no |
| `sub_1614EE0` | if fm+0x9BC: fighters of other teams that attack a team ≠ theirs → `sub_1529830(1)` | target rec | yes (+0x180) |
| `sub_16186F0` | per-entry delayed events (`sub_16017C0`/`sub_16174E0`) | no | UNVERIFIED |
| `sub_1620750` | **GetPlayer**; registry lists fm+0x8D4/0x8DC/0x8E4: removes listed entities (`sub_161F420`) and posts event 169 (target = player handle); spawn-budget timer `sub_18BA200`; `sub_15ED7A0` list | **player only** | yes, for the listed entities |
| `sub_160A280(fm+0x22C)` / `sub_1621000(fm+0x22C)` / `sub_160A370` | aim-point list → `sub_15F2430` (event 0x1D68E9FA); `sub_160A370`: if `sub_13FC460(target)` → `sub_1607CD0(1)` reaction | `sub_13FC460(target)` | UNVERIFIED |
| `sub_1615D20(fm, GetPlayer)` → `sub_15C7440` | music flag fm+0xA14 from player distance (posts 68/69 on the player) | **player only** | no |

FM vtable 0x026DB6E0 (q01 vtnames): slot 0 `sub_16266C0` (dtor → `sub_1624280`), slot 2 `sub_15CFFD0`, slot 3 `sub_15D0060`,
slot 7 `sub_15C5350`, slot 14 `sub_1624C50` (0x6C5 bytes), slot 15 `sub_1624C30`, slot 17 `sub_1625320`, slot 21 update.
Slots 14/15/17 call `sub_1622450` (xr), which calls GetPlayer (dec, line 190). Their full bodies were **not read**.

---

## 3. Fighters: creation, roles, target assignment, orders, removal

- **Creation:** `sub_161BE20(fm, team, e)` → `sub_156D040(team, e)` (skipped if REC(e)+0x10 == team) → ctor `sub_1561050`
  (writes `REC(e)` = this at `sub_5220D0(e)+0x98`, role, and for role 7 calls `sub_15E5B70(fm, rec)` = **fm+0x304 = rec, unconditionally**,
  then `sub_15DA7B0`, +0x2C = 1, +0x24 = 1). After that: event `sub_1602240` type 0, a special case for category (2, 0x68),
  then `sub_161BD30(fm)`. dec.
- **Role** `sub_15FCC60(e)`: 7 if `sub_101A250(AIC(e))`, else `*(sub_133EFB0(e)+0x10)` (FightData), else 1. dec.
- **Conflict start** `sub_1625330(fm, a, b)` (16 callers, xr; called from the request queue and many AI sites): skipped if a
  already has a record. It ensures both entities have a Team (`sub_1622990` creates a Team per side and marks them hostile
  with `sub_16D9D80`), links teams (`sub_15C5700`), and if a or b is the fm target, `sub_1607F20` = post event
  `sub_155BDA0` type 1 to every fighter. dec.
- **SetTarget** `sub_156CB00(rec, targetRec, flag)` (23 callers, xr). When the target changes:
  - un-registers the record from the old target (+0x54--, `sub_1561D40(…,0)`, `sub_154D900`);
  - writes +0x40;
  - `sub_159BF30(target handle, world)`;
  - **for role ≠ 7: `C17(member)` vt+424(target handle, 1, 0)**, i.e. it pushes the target into the member's own combat object;
  - `sub_15318D0(team)`, AIC vt+72(0);
  - **if +0x2C == 1: `sub_1557730`; then posts event dword_4DF9230 to the member; then, if +0x2C == 1 and +0x284 == 0,
    `sub_13F22E0(member)` = behaviour order 2 (or 17)** (dis 0x0156CD7C).

  dec.
- **Order 2 / 17** `sub_13F22E0(e)`: nav service = AIC+0x94. Order 2 if `sub_15E5020(fm,e)` (the member's target entity) ==
  fm target, or rec+0x364, or fm+0x9B8 == e. Otherwise order 17 if e is in Team fm+0x8C8 and not rec+0x3A0/+0x3A1, else
  order 2. Its FM callers are only `sub_156CB00` (needs +0x2C == 1) and `sub_161BD30` (needs +0x2C == 1, and only when the value
  computed into fm+0x8C8 changes) (xr 6 callers; dis). **So the FM itself never issues order 2 to a fighter whose
  +0x2C ≠ 1.**
- **Status** `sub_1620350(fm, e, s)` (7 callers, dis callsites):
  - status 1 from `sub_1397450` (statechart action of the guard's own AI, wrapped by `sub_13A1430`, data ref 0x026B8E8C;
    it then posts dword_4DECFE4 to its own context) and from `sub_1625590` (FM "start the fight between a and b": remove,
    re-add, status 1, cross SetTarget);
  - status 2 from `sub_1396F60` (data ref 0x026B8EE4);
  - status 9 from `sub_173E190` and `sub_18644D0`;
  - status 10 from `sub_1B080A0`;
  - status 8 (no-op re-post) from `sub_1620630`.

  Per status:
  - 1 → added to the target's attacker list (+0x4C);
  - 2 → `sub_15FD330`, or (if not `sub_15C65A0` and not fm+0x3CD) event `sub_1602380` type 4 + remove;
  - 5 → global event 104;
  - 6 → event type 3 + remove;
  - 7 → `sub_1546600`;
  - 9 → event type 1 to the member and to every fighter of its team's linked teams.

  It always posts `sub_16022E0`(status) to the queue at fm+0x278. dec.
- **Member target read** `sub_15DABC0(fm, rec)`: H(*(rec+0x40)+0x14). If the target's Team is not in fm+0x30C, or the handle is
  dead: +0x40 = 0, `sub_156CB00(rec,0,1)`, +0x180 = 1. dec.
- **Removal** `sub_161F420(fm, rec)`:
  - if rec == fm+0x304: fm+0x10 = 1, `sub_15575A0(0)`, post `sub_155BDA0` type 2 to every fighter of the fight, **fm+0x304 = 0**;
  - otherwise: global event 104 for the entity;
  - then the category (2,0x30) case, the fm+0x3D4 closing-in fix-up, the fm+0x8CC list, `sub_1602240` type 1, `sub_15731C0`, and
    `sub_153D920` or `sub_1621670` (empty team), then `sub_161BD30`.

  dec. Wrappers: `sub_16200F0` (20 callers, xr), `sub_1620220` (needs `sub_1343210(e)` false), `sub_1620750`,
  `sub_1625590`, and the drop stub 0x0161F860 (brief).
- **Steering consumers of the FM data** (member side, outside the FM band). `sub_1457940` (vtable 0x026C2040) and `sub_1617880`
  (vtable 0x026D8160; **undefined in the idb**, defined in j11 by prologue scan from 0x016179B3) compute a per-member
  movement vector from:
  - fm+0x304 (they return 0 if it is null);
  - the member's slot (dir, ring) via `sub_15DB8C0`/`sub_1608E40` over fm+0x6B4, with `sub_15DA660` validity, and
    `sub_15DB8C0` only when the member's nav service vt+236 == 4;
  - the **fm target's position** as the slot centre (`sub_15DA610`);
  - the member's own target position (`sub_15E5020`);
  - **C17(fm target) vt+428 == this member** ("the target fights me" → ring 2);
  - and they return a zero vector when `sub_52C2E0(*(AIC(memberTarget)+0x24), 1) == 13` or when the member's C17 state == 39.

  dec (j10, j11).

---

## 4. The single target slot and multiple targets
- One FM per world, one target slot fm+0x304. The only writer is `sub_15E5B70` (brief dispsweep). It is called from the ctor for every new
  role-7 record **without checking for an existing target**. A second role-7 fighter therefore takes the slot. The old
  target's record stays in its Team, and fighters whose +0x40 points at it keep that target. dec `sub_1561050`, `sub_15E5B70`.
- Record-level targets (+0x40) are arbitrary (NPC vs NPC conflicts through `sub_1625330`). But the FM's target machinery
  works for **the fm+0x304 target only**:
  - the update skips most helpers when fm+0x304 == 0 (`goto LABEL_45`);
  - slots, tokens, distance bands and the engaged limit are all computed around fm+0x304;
  - the steering functions use the fm target as the slot centre even for a member whose own +0x40 is another record (`sub_1457940`, v29 vs v85).
- Multiple simultaneous player-type targets: **not supported** in this layer (METHOD: write sweep of +0x304 from the brief plus
  dec of every update helper; COVERED: `sub_1626AB0` and the 40 helpers listed above; NAMES: none).

## 5. World conflict statechart (`sub_1786BE0`) as it touches the FM
- Owner = statechart context (`sub_A014A0(ctx, event, 0)` posts). ctx+0x70 = world, ctx+0x40 = active-state bitset,
  ctx+0x250/0x256 = entity list, ctx+0x29C = "already notified" list. dec `sub_17BFF50`, `sub_17A9FE0`.
- `sub_17BFF50` (ref from `sub_17C2AE0`, xr) is **player-only**: it reads GetPlayer(ctx+0x70). It posts DF0/DEC/4418 from
  distance to the player, and E50+E20 (drop target) when `sub_16090C0(player)` && !`sub_1608F70(fm, player)` && !`sub_17A9C30` &&
  no listed entity within tuning+684. It also posts E50+E20 from `sub_17A9FE0` (event dword_4DF922C to every listed entity whose FM target is the
  player and that is not yet notified).
- FM touch points in band 0x1780000-0x17D0000 (q02 operand sweep for +0x8DC, 18 hits in defined functions):
  - `sub_17895F0`: drop the target;
  - `sub_1789570`: fm+0x220/0x224 = 0, posts 43FC;
  - `sub_17AF3E0`: reads fm+0x3CD;
  - `sub_17B90E0`: fm+0x3CD → ctx+0x3C0/0x3C1;
  - `sub_17A9F00`: counts fighters with `sub_15C6330(e,10)`;
  - `sub_17B0430`: "ConflictLoop_TauntChase" voice for fighters of the player's fight;
  - `sub_17C6CE0`/`sub_17C6E40`: test fm+0x304 with status 1 via `sub_17C1A30` (else post DD4);
  - `sub_17B9810`: event `sub_16022E0` type 3;
  - `sub_17821E0`, `sub_17BE5C0`, `sub_17C1920`, `sub_17CAF40`, `sub_17CB090`, `sub_1796270`: read FM or fighter data for
    one entity.

  Undefined code in this band was **not** swept (UNPROVEN beyond the defined functions).

---

## Where a puppet target can differ from the player target

Each item gives the code point, the condition, and whether it is VERIFIED. VERIFIED means the read and condition are verified;
the puppet's actual value is unknown unless stated.

1. **`sub_161ED30` 0x0161ED30: attack tokens.** Gate: C17(target) non-null and its vt+1200 state in the two sets
   (`sub_13E23E0`/`sub_13E2230`). If the gate fails, every +0x370 token is cleared. *Code VERIFIED; puppet value UNVERIFIED.*
   The puppet's AI runs no behaviour (brief), so its C17 state likely does not track a fight stance. **Unverified hypothesis.**
2. **`sub_15DA7B0` 0x015DA7B0: the target's own target.** It writes targetRec+0x40 from C17(target) vt+428. That value is later read by
   steering (`sub_1457940`/`sub_1617880`: "the target fights me" → ring 2). It feeds `sub_1625330`/`sub_156CB00` on the
   target record. *VERIFIED read; the puppet's vt+428 value UNVERIFIED.*
3. **`sub_153D710` 0x0153D710 → `sub_1607C40`: engaged limit.** It picks fm+0x3AC when **target entity +0x9C & 7 == 1**, else fm+0x3B0.
   If exceeded, it disengages status-2 attackers (`sub_15FD330`). *VERIFIED.* The category bits are also checked in `sub_153D840`
   (members must not be category 1), `sub_1625330`, `sub_161BE20` and `sub_161F420`. The puppet's +0x9C is UNVERIFIED.
4. **`sub_15DB170` 0x015DB170: target nav service.** Reads target AIC+0x94 vt+92 == 8. The puppet's nav service is idle (brief).
   It only drives fm+0x318/0x319; the consumers of those were not traced. *Read VERIFIED, effect UNVERIFIED.*
5. **`sub_15DA270` 0x015DA270: target nav agent.** Reads target AIC+0x1C via `sub_18B9F60` → fm+0x10 near/far mode and
   `sub_15C5280` tuning row. *VERIFIED read; puppet value UNVERIFIED.*
6. **`sub_15E4BD0` 0x015E4BD0 → `sub_15E4950`: fight-position slots.** Built from the target's world position by nav-world point
   queries at (pos, z+0.5) and casts from the target's own query result. If the target's query returns 0 (target not on the
   nav world), every slot is invalid. Steering then gets no slot. *VERIFIED code; whether the replayed puppet position resolves is
   UNVERIFIED* (in `host-p13-1.tap` the puppet stood 9 m up; in `hold-guards-58.tap` it is at z = 3.2).
7. **Steering `sub_1457940` / `sub_1617880` (0x01617880, undefined in the idb).** They return a zero vector when
   `sub_52C2E0(*(AIC(memberTarget)+0x24), 1) == 13` (`sub_52C2E0` = `*(obj+0x1C+0x30*1)` vt+36 → +4, default 2). That reads the
   **target's** AIC+0x24 object. *VERIFIED code; puppet value UNVERIFIED.*
8. **Event 165 (`sub_1562AF0`, writer 0x01562D4A).** The FM's per-member "fight T" push. It is gated on the **member's** own
   C17 state ∈ {2,3,17,18} (`sub_153D4F0`), not on the target. Its handler on the guard side is `sub_13A18A0` (the only
   `cmp [r+10h],0A5h` in .text, scan q04). It has an **explicit player-identity branch** (dis 0x013A1930 `sub_4D3200(rec+0x14, GetPlayer)`):
   on that state's exit (`sub_13A19B0`/`sub_13BF1B0`), if the guard's current event is 165 and its target is **not** the player but is linked to the
   fm target's team (`sub_15DADA0`), the guard keeps its fighter record. If the target **is** the player, or there is no event 165, the guard is
   removed (`sub_16200F0`). *VERIFIED code; the live effect on the puppet fight is UNVERIFIED.*
9. **Order 2 from the FM needs status +0x2C == 1** (`sub_156CB00` at 0x0156CD7C, `sub_161BD30` at 0x0161BDEE). +0x2C becomes 1 for
   a guard only through `sub_1620350(…,1)`, from the guard's own statechart action `sub_1397450` or from `sub_1625590`.
   *VERIFIED.* This matches the measured "stuck at order 7". It does not by itself say why the guard's AI never runs `sub_1397450` for the puppet.
10. **Player-only parts of this layer:**
    - conflict statechart `sub_17BFF50`, `sub_17A9FE0`;
    - `sub_1620750` (event 169 with the player handle);
    - `sub_1615D20`/`sub_15C7440` (music);
    - the GetPlayer fallback in `sub_1562AF0`;
    - FM vtable slots 14/15/17 via `sub_1622450` (bodies not read, UNVERIFIED).

    The other FM-band GetPlayer callers that were grepped (`sub_15DF330`, `sub_15D5EA0`, `sub_1613220`, `sub_15F6EF0`, `sub_15F69D0`,
    `sub_15F77E0`, `sub_15DF210`) are all called only from `sub_1622D70` and format `%d` strings (purpose UNVERIFIED, not per-member AI).
    METHOD: xrefs to `sub_70E810`/`sub_6F6010` filtered to 0x1540000-0x162FFFF. COVERED: 46 + 18 call sites. Analysed: the ones named here.
    NAMES: not exhaustive.

## Top 3 candidates and the cheapest read-only live check

Chains: world = `*(*(0x02AC1630)+0x50)`; fm = `*(world+0x8DC)`; for entity e: AIC = `*(e+0xE8)`, REC = `*(AIC+0x98)`.

1. **Guard status +0x2C never becomes 1 in the puppet fight. Without it the FM never issues order 2 (and never posts dword_4DF9230 with order).**
   Read dword `REC(guard)+0x2C` and `REC(guard)+0x284` for each guard in the puppet's team list, and the same for a player fight.
   Expected if this is the cause: player fight = 1, puppet fight = 0 (UNVERIFIED). If puppet = 1 too, the cause is elsewhere.
2. **The puppet's C17 object.** It gates attack tokens (`sub_161ED30`), the target's own target (`sub_15DA7B0`) and the "target fights me"
   steering ring. Read dword `*(AIC(puppet)+0x24)` (non-zero?) vs `*(AIC(player)+0x24)`. Then read byte `REC(guard)+0x370` over time:
   player fight should show 1-2 holders; puppet fight would show 0 if the gate fails (UNVERIFIED).
3. **Fight-position slots around the target (`sub_15E4BD0`) and the target category bits.** Read the flag bytes at
   `*(fm+0x6B4) + 32*i + {16,17,18}` and `*(fm+0x6BC) + 32*i + {16,17,18}` for i = 1..4 while the target is the puppet vs the player
   (all-zero means no valid slot), and dword `puppet+0x9C & 7` vs `player+0x9C & 7` (this selects the engaged limit in `sub_153D710`).

## Live check of the top-3 candidates (owner session, run 26404, build d3c1095, 2026-11-14 21:45, read-only `cand.py`)
Puppet 42E7D580 is the fm target (role 7, record 3291DDB0), held 2 m from a guard; player 32F60650 is not in the fight.
- **Candidate 1: CONFIRMED for the puppet side.** Both enlisted guards (42F561C0, 2EAF2ED0) have status +0x2C = **2**,
  +0x284 = 0, band +0x6C = 1. So the FM's order-2 paths (which need status 1) never fire.
  - Status 2 comes from the guard AI's state class with vtable ~0x026B8EC4 (slot 10 `sub_1396F60`).
  - Status 1 comes from the class with vtable ~0x026B8E64 (slot 10 `sub_13A1430` → `sub_1397450`).
  - Player-fight control value not yet read.
- **Candidate 2: partly.** The puppet has the combat object (`*(AIC+0x24)` = 328E4980; the player's is 42DFC740).
  Attack tokens +0x370 = 0 on both guards. Whether that object reports a fight state was not read.
- **Candidate 3: ruled out.** Category bits `+0x9C & 7` = 1 for both bodies. Slot flags at fm+0x6B4 / fm+0x6BC + 32·i + 16..18
  are (1,1,1) for i = 1..4.
