# F7: the world FightManager has ONE target (static, 2026-11-13)

AC4BFSP.exe md5 2058342866688f780c8b34526a65bc35, IDA headless (scratch o50-o55). SP only; MP not opened.

| fact | address / receipt |
|---|---|
| `world+0x8DC` is the **FightManager**: vtable `0x026DB6E0`; the name string after the vtable reads `FightManagerUpdate`; slot 21 = `sub_1626AB0` (update; calls `sub_15DB170`) | o50 bytes |
| world = `*(*(0x02AC1630)+0x50)` | `sub_54D4D0` disasm |
| `fightMgr+0x304` = the **target fighter record**. Of 119 instructions in the whole image that write or take the address of `[reg+0x304]`, exactly one is in the FightManager band 0x15C0000-0x15F0000: `sub_15E5B70` (`0x015E5B90 mov [esi+304h], edi`). It also copies the target's position to `+0x6D4..` | dispsweep o50 (families: mov/arith/inc/xchg/setcc/movss/movd writes + lea; NOT covered: writes through a precomputed base, rep stos) |
| `sub_15E5B70` has one caller: `sub_1561050`, the fighter-record ctor (0x3B0 B, allocated in `sub_156D040`, "add entity to fight group", called from `sub_161BE20`) | xrefs o51-o53 |
| The record becomes the target only when its role `rec+0x18 == 7` | `sub_1561050` decompile, line `*(this+24) == 7` |
| Role = `sub_15FCC60(e)`: **7** when `sub_101A250(sub_5220D0(e))` (player character); else the entity's FightDataItem `+0x10`; else 1 | o54 |
| Per member, `sub_13F22E0` gives the order: 2 to the target itself (`sub_15E5020(member) == target entity`, or `sub_15D06F0`, or `fightMgr+0x9B8 == member`); otherwise 17 only if `fightMgr+0x8C8 != 0` and `sub_1529D00(member)`, else 2 | earlier decompile (o14 session) |

Consequences (static reading; the live state is not established):
- There is one target slot per world. When the puppet is enlisted as a role-7 fighter it takes the target slot
  from the player, and vice versa. This is consistent with run 7164 (puppet enlisted, then a crash in the
  puppet's nav service) and with run 20588 (the target slot resolving to the player while the fight code ran),
  but not proven by them.
- Whether guards ever receive order 17 against the puppet depends on `fightMgr+0x8C8` and `sub_1529D00(guard)`,
  neither of which has been read.

Live check (read-only, no build): `ops/tools/fightmgr.py <pid> <phase1_log>` samples world → FightManager → target
record → target entity, role, `+0x8C8` and `+0x9B8` every 0.25 s and tags the target PLAYER / PUPPET.

## Live result, owner session 3 (2026-11-13 18:03, build f352057 asi fbd05f19, pid 22628), `fightmgr.py` read-only

- **Before the shot:** FightManager `30A63430`, no target (`+0x304 = 0`).
- **After the puppet gunshot (mode 2, 55 receivers):**
  - within 9 s, `+0x304` = a role-7 record whose entity is the **puppet**;
  - the target is then cleared and re-created **every 1-2 s**, 8 cycles from 18:04:03 to 18:04:16, each with a new
    record;
  - user: guards stand on alert.
- **Real fight by the player:** at 18:06:14 the target was the **player** (role 7) and held for **24 s**.
- **`+0x8C8` stayed 0 in both cases.** So it is NOT the engage gate. The static reading "order 17 needs `+0x8C8`"
  was wrong as a necessary condition and is withdrawn.
- **Discriminator:** how long the target lasts (puppet 1-2 s, player 24 s). The remover is one of `sub_161F420`'s
  callers:
  - `sub_16200F0` (20 callers);
  - `sub_1620220` (10 callers);
  - the update's `sub_1620750` (`sub_15D0870`: per-world registry `sub_194AFB0` / `sub_194B010`);
  - an unnamed site at `0x0161F86B`.
  
  Which one fires is runtime-only.
- **Crash at 18:07:10:** `0x006855D1`, the known blend-type fault. `BlendTypeSafe` was 0 in the restored host
  profile: a staging error, not new behaviour. It is now set to 1 in the ini.
- **O10 third attempt INCONCLUSIVE:** the baseline was already 100 % hostile from the puppet's shot.
