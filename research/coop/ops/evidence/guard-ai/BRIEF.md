# Guard AI full RE - shared brief (2026-11-14)

Goal: a complete, verified map of how AC4 guards perceive, target and fight, so we can explain one measured fact:

> In AC4BFSP.exe (md5 2058342866688f780c8b34526a65bc35, image base 0x400000, x86), a co-op "puppet" is a second
> Human entity driven by network replay. Guards enlisted in the FightManager's fight group of the puppet, whose own
> fight target is the puppet and whose behaviour order is 2, **never move or attack**. The SAME guard, in the same
> session, moves toward and fights the local player when the player is the target. Find where the code paths diverge.

## Rules (non-negotiable)
- Every UNVERIFIED row in this folder is classified in **unverified-disposition-2026-11-17.md** (RESOLVED-STATIC / LIVE-PENDING / CODE-UNVERIFIED). Check it before re-reading a row; a puppet value row is a probe task, not a static one.
- IDA is the oracle. Every claim cites a VA and how it was verified (decompile / disasm / xrefs / bytes). Unverified
  items are labelled **UNVERIFIED**. No guessing.
- `ref/ida/AC4BFSP-export/*.tsv` and any older evidence are leads only. An empty search proves nothing until you
  show the query can return a hit.
- "Not a function" = no boundary in the idb: scan back for a prologue (`55 8B EC` / `53 8B DC`) and use the
  `definefunc` job. Large undefined bands exist (0x105xxxx-0x134xxxx, 0x12xxxxx, 0x17xxxxx, 0x19xxxxx).
- Every negative states METHOD / COVERED / NAMES, else it is UNPROVEN.
- Read-only: never touch the running game, the game folder, or `ref/ida/` (the owner's database).

## Tooling
- Your own database copy: `D:\ac4ida\<you>\AC4BFSP.exe.i64` (a1..a4; use only yours; IDA locks it while open).
- Headless batch (one process at a time on your copy):
  `"C:\Program Files\IDA Professional 9.3\idat.exe" -A "-SD:/ac4ida/ida_batch.py <jobs.json> <out.txt>" -L<log.txt> D:/ac4ida/<you>/AC4BFSP.exe.i64`
  Write jobs/outputs under `D:\ac4ida\<you>\`. Job keys (JSON): `decompile` [ea...], `disasm` [ea...] (whole function),
  `xrefs` [ea...], `bytes` [[ea,n]...], `definefunc` [[ea, maxback]...] (prologue scan + add_func + decompile),
  `callsites` [[ea,nback]...], `vtscan` [[vt, pattern, maxslots]...], `dispsweep` (see the script header).
  Python: `py -3.14`. Full-image byte scans can read the exe directly:
  `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe` (read-only).
- Indirect calls hide callers: for a vtable method, find the vtable slot address and scan for the dword.

## Verified facts so far (receipts: ref/AC4Coop-lobby/docs/evidence/fight-target-drop-2026-11-14.md, ops/evidence/F7-*)
- world = `*(*(0x02AC1630)+0x50)`; FightManager = world+0x8DC, vtable 0x026DB6E0, update `sub_1626AB0` (only ref: slot 0x026DB734).
- FightManager target record = fm+0x304, set only by `sub_15E5B70` from fighter ctor `sub_1561050` when record role
  (+0x18) == 7 (player character, `sub_15FCC60`). Record: +0x10 group, +0x14 entity handle (entity = h[0] & (h[2]>>31)),
  +0x18 role, +0x2C status. Group: arr *(g+0x10), u16 n g+0x16 of subgroups; subgroup arr *(s+8), u16 n s+0xE of records.
  RemoveFighter `sub_161F420`(fm, rec). Fighter target: fd = *(*(e+0xE8)+0x98) (the entity's record), target rec = *(fd+0x40)
  (`sub_15DABC0`). fm list +0x30C/+0x312.
- Conflict statechart (`sub_1786BE0` builder): transition descriptor 0x029ED630 (state v97 --E50 `dword_4E18E50`--> v95,
  action `sub_17895F0` = drop fm target via 0x0161F860). E50 posters: `sub_17BFF50` (per tick: no fighter targets the
  player + nothing near the player; also a timer branch -> `sub_17A9FE0`), `sub_17AF5F0`, `sub_17BFD10`.
- Behaviour order: AIComponent+0x94 = navigation service (CSrvNavigation, vtable 0x026F4B70); vt slot 16 =
  `sub_1780610(order,...)`, order mapped by `sub_649410` (identity for normal soldiers), current order at
  *(*(svc+0x84)+0x20). `sub_13F22E0(entity)` gives order 2 (or 17 when fm+0x8C8 && `sub_1529D00`) to members whose
  target == fm target; called from `sub_14B6CC0` (enter of the class with vtable 0x026CB008, whose slot 25 is
  `sub_14C3FC0`), `sub_161BD30`, `sub_156CB00`, `sub_FE1950`, `sub_1B036B0`, `sub_1BE16C0`. Order 7 issued by
  `sub_1920680` (statechart action; also posts `dword_4E23154`) and `sub_19438E0`.
- Perception: sight sensor CSLineOfSight player-request create 0x0103D61D, retarget 0x0103D7A1, CRLDetect start
  0x0131EF30 (target written at +0x74, GetPlayer call 0x0131EFD5), CanReact `sub_1076110`, R5 `sub_101CE90`.
  Stimulus broadcaster `sub_1340E60` (listener `sub_13442D0`), radius table *(*(0x4DE6D4C)+500)[id] (+40 radius,
  +52/+56 vertical), event post `sub_64A020(event, receiver)`, stimulus event vtable 0x026E47C4 (+8 src handle,
  +0xC handle, +0x10 id). GetPlayer: `sub_70E810` (thiscall world), `sub_6F6010(e)`.
- Human context statechart: context vtable 0x026E8AE8 (644 states), update `sub_1D80950` -> dispatch `sub_1D65BB0`,
  active-state stack u16 *(ctx+0x118) count ctx+0x11E, enter `sub_1D63440`. Human = `sub_13905A0`(entity).
- Live (same guard, same session): vs PLAYER target: order 2, nav ctx state pointer (ctx+0x14) advances, guard moves.
  vs PUPPET target: order 2 (or 7), nav service memory static, guard never moves. The nav service receives no move
  request in the puppet case. Sight sees the puppet (in-cone + visible flags set; hostile factions), but CanReact and the
  CRLDetect start are never reached while a fight is already active (also not for the player then).
- The puppet: Human entity, same vtable as the player (0x01E4CE90); its AI object (*(AIComp+0x1C), vt 0x026D3CD8) runs
  no behaviour (nav ctx state -2); it is driven by our replay (position/animation writes), not by its own AI/controller.

## Deliverable
Write `ops/evidence/guard-ai/<your-topic>.md`: a table of functions (VA, role, inputs/outputs, how verified), the data
structures with offsets, the control flow for the guard side, and a section **"Where a puppet target can differ from
the player target"** listing concrete code points (VA + condition) that read target-specific data, each tagged
VERIFIED or UNVERIFIED. End with the top 3 candidates for the divergence and the cheapest way to confirm each live
(a read-only memory value to compare, with its exact address chain).
