# Guard perception and detection (topic a1), 2026-11-14

```
BINARY  : AC4BFSP.exe md5 2058342866688f780c8b34526a65bc35, image base 0x400000, x86
DB      : D:\ac4ida\a1\AC4BFSP.exe.i64 (own copy), idat 9.3 headless, DBFL_KILL (nothing saved)
RECEIPTS: D:\ac4ida\a1\jobs\p01..p41.{json,txt}  (ida_batch.py jobs)
          D:\ac4ida\a1\jobs\c01..c07.{py,txt}    (custom read-only IDAPython, runner D:\ac4ida\a1\tools\custom.py)
          D:\ac4ida\a1\tools\pe.py / rawpair.py / rawslot.py (raw reads of the exe, read-only)
LEADS   : .claude/worktrees/*/ops/evidence/guard-perception-of-puppet-2026-11-13.md (L1..L10, R1..R5 table).
          Every row below marked VERIFIED was re-read in THIS database in this session (job id given).
          Rows taken from that note without re-reading are marked "prior note, not re-read".
```

"VERIFIED" = decompile/disasm/bytes read in the job named. "UNVERIFIED" = reading of code or inference, not
confirmed. No live probe was run (read-only static job).

## 0. Findings in one screen

1. **Sight has one target, and it is `GetPlayer()`.** `CSLineOfSight` keeps one "player request" (`+0xF8`). Its
   target is rewritten to `World::GetPlayer()` on every update (`0x103D7A1`). Nothing in that path checks whether a
   fight is active (p01, p02). So an enlisted guard's sight keeps checking **the local player**, never its fight target.
2. **Stimulus delivery → reaction dispatch is now located.** This was R0, "not found" in the prior note. It is the
   per-NPC `ReactionHandler` (vt `0x026D6AA0`, size `0x168`). `sub_15B37E0` calls `params->vt[+0x20]` CanReact
   `(guard, stim)` and then `sub_1587230` → `params->vt[+0x24]` CreateReaction. A second channel is `sub_15B38A0`
   (p15, p16).
3. **The "no CanReact while a fight is active" gate.** `sub_15B6CD0` skips CanReact when bit 4 of the guard AI's
   active-state bitset is set. The bit index comes from state descriptor `0x27B5860` (`+0x42` = 4). The same
   descriptor's slot index (`+0x3E` = 4) is the logic slot that `sub_133FB40` tests for a **CLConflict** object
   (class id 2140079190 = crc32("CLConflict")). The reaction is deferred (stored at `+0xB4/+0xB8`), not evaluated
   (p16, p29, p30).
4. **How detection turns into a fight** (VERIFIED chain):
   - stimulus → `FightParams` (vt `0x026B1BF0`): CanReact `sub_1340BD0`, then CreateReaction `sub_1343D30`;
   - → `sub_1342F70(&guardH, &stim+8, …, startFight=1)`, which builds `CLConflict` (0x84) + `CLFight` (0x188)
     + a rule object;
   - → **`sub_1625330(fm, guard, target)`** (StartFight) → `sub_1622990` → `sub_161D810` → `sub_161BE20` →
     `sub_156D040`.
   - The target is the stimulus's `+8` handle.
   - CRLDetect outcomes post stimuli 12/13/14/15/17/18 to the guard itself, with `+8 = CRLDetect+0x74`. CRLDetect
     start overwrites that field with `GetPlayer()` (`0x131EFD5`) (p27, p28, p32, p33).
5. **Three hard-coded "the player" points in the detection/escalation chain (VERIFIED bytes, p41-style check):**
   - `0x103D61D` and `0x103D7A1`: the sight target;
   - `0x131EFD5`: the CRLDetect target. Every escalation stimulus that CRLDetect emits names the player;
   - `0x15B3662`: the ReactionHandler swaps in the player's handle when a stimulus source does not resolve.
6. **Perception data used by combat (item 4): none found, but not proven absent.** In defined functions, no reader of
   the sight request flags exists outside the sight cluster (c06). FightTask enter/update (`sub_14B6CC0` /
   `sub_14C3FC0`) calls no perception function (p36). `CSFightPerception`'s statechart is a two-state stub
   (`sub_175EC20`). `CSRVLastKnownPosition` exists (vt `0x0270B848`, size 0x68, ctor `0x199CFA0`), but no consumer
   was found. See §6 for METHOD/COVERED.

## 1. Function table

| VA | role | in → out | verified |
|---|---|---|---|
| `0x70E810` | `World::GetPlayer` = `sub_736540(*(*(world+0x7F8)+4))` | ecx=world → Entity* | p01 decompile |
| `0x6F6010` | `GetPlayer(e->world)` (`e+0x5C`) | e → player | p01 decompile; tail `E9→0x70E810` at `0x6F6026` bytes |
| `0x103EC30` | CSLineOfSight per-frame refresh (vt slot 8): owner = `sub_702660(+0x20)` → `+0x78`. Kind 2 + role 1/13 sets `+0x105`, then ensures the player request | this=LOS | p02 decompile |
| `0x103D5A0` | create the player request (0x14 bytes, flags `|=0x200`). `req+0` = GetPlayer handle (**call `0x103D61D`**), `req+4` = owner handle; `sub_10251F0(req, client, bool)`; optional immediate eval | (los, client, a3, a4) | p01 definefunc+decompile, bytes `e8 ee 11 6d ff` |
| `0x103D760` | periodic sight update (functor set by `0x103F900`, xref p23). Stops if `sub_133FAA0(owner)`; `req+0 = GetPlayer` (**call `0x103D7A1`**); `sub_1039070(req,0)`; then each `+0xFC` request | this=LOS | p01, bytes `e8 6a 10 6d ff` |
| `0x103D250` | AddRequest (interface slot `0x0268BFD0` thunk `0x103EBC0` = `this-0x12C`). Kind-1 targets go to the single `+0xF8` slot, others to the `+0xFC` array | (los, targetH, …) | p02/p21 thunk decompile. Kind branch: prior note, not re-read |
| `0x1039070` | evaluate one request. L1 resolve; L2-L5 `sub_101CAA0`; eye `sub_1895290`/`sub_188F030`; range `sub_100D2B0`; vertical `sub_18779F0()+0xC/+0x10`; cone `sub_188EDE0`; async ray `sub_100F570(world)->vt[+8]` (completion `0x10363F0`) or sync `sub_630600`; writes `req+0x10`; on sync visible → `sub_10320C0` | (los, req, async) | p02 decompile |
| `0x101CAA0` | target gate. Reject if: byte `*(*(T+0xE8)+0x28)`; mode `los+0xF4` vs `sub_5220D0(T)+0x24 → vt+0x48(29) → vt+0x10/+0x14`; `sub_133FAA0(T)`. For kind-1 T only: world alert state `*(world+0x8E0)` (`sub_1013CF0`, `sub_1013C60`), `+0x908` branch | (los, T) → bool | p02 decompile |
| `0x10363F0` | async ray completion: `sub_101CA60` finds the req, sets bits, `sub_1002100(visible)`; if visible → `sub_10320C0` | | p02 |
| `0x1002100` | set visible bit 1; for `0x200` requests on change → `sub_FA4470` (UpdateLOSUIEvent to the UI channel `sub_6E5470`, **UI only**) | | p02, p24 |
| `0x10320C0` | sight → stimulus. Kind-1 T: id **8** (+**95** if `sub_133AE10(T, FLT_MAX)`). Otherwise if `sub_17114C0(owner,T)`: **118** (+119) | | p02 |
| `0x102DD90` | build stimulus (`sub_FA3260`): `+0x10`=id, `+8`=T handle, `+0xC`=guard handle, flags. `sub_64A020(ev, guard)` | | p02 |
| `0x1340E60` | hearing broadcaster (listener `0x13442D0`, descriptor `0x0291EEB0`: handler, type `0x7D537629`). Radius `sub_10C56E0(id)`, vertical `sub_10C5780`. Receivers = `*(entry+0x70)` of list `mgr+464` (u16 count `+470`), skipping: the source; **kind-1 entities**; the `+8` entity; out-of-range; `sub_133FA50(e+0xC8)`. Then `sub_64A020` or the deferred `sub_64A050` | template → copies | p01 |
| `0x64A020` | post: `ev->vt[9](recv)` = `sub_64A080` → `sub_5220E0(recv)` (= `sub_5210A0(recv)+12`) → `sub_454460` queue | | p01, p03, p04 |
| `0x15B3470` | ReactionHandler: select the pending reaction (`+0xB4/+0xB8`, priority `vt+60 >= +0x68`, class tests `sub_13AEB50/BB0`). **`0x15B3662`: if stim `+8` does not resolve to an entity with a world, `stim+8 := GetPlayer(guard)+0xC8`** (when `sub_159FFF0(params)`) | this=RH ctx | p15 definefunc, c07 disasm, bytes `e8 a9 29 14 ff → 0x6F6010` |
| `0x15B6CD0` | **conflict gate**: `ai = *(*(rh+0x74)+0x1C)`. If bit `*(0x27B5860+0x42)`=4 is set in `*(ai+0x40)`: defer the reaction (`+0xB4/+0xB8`) and post `dword_4E061AC`. Else `sub_15B37E0` | | p16 decompile, p29 descriptor |
| `0x15B37E0` | **reaction dispatch (R0)**: `params=+0x88`, `stim=+0x80`, `guard=+0x70`. `params->vt[8](guard,stim)` CanReact && `sub_1587230` (= `params->vt[9](guard,stim)` CreateReaction); then `sub_15ADE70` or `vt[10](guard)`; post `dword_4E061A0` | | p15, p16 |
| `0x15BD6A0` → `0x15B38A0` | second channel: gate bit `*(0x27B59F0+0x42)`=0xE, else dispatch with `params +0x9C`, `stim +0x94` | | p15, p16 |
| `0x1076110` | CRLDetectParams CanReact (vt `0x02690888` slot 8). R1 `sub_14C3C90`; R2 range (skipped if `params+0x4C==1`); **R3 `sub_17114C0(guard,T)` at `0x107623E`**; R4 `AS=*(world+0x8E0)`; **R5 `sub_101CE90(AS,&stim+8)` at `0x1076260`** | | p01, bytes |
| `0x101CE90` | R5: `AS+0x20` byte; if AS-state bit `*(0x29F0608+0x42)`=5 is set → `sub_10160B0(&h,&out)` | (AS, &handle) | p01 |
| `0x1055CB0` | CRLDetectParams CreateReaction (slot 9). Alloc 0x190, ctor `0x13326A0`, **`+0x74 = stim+8`**, params `+0x4C→+0x5C`, `+0x50→+0x68`, `+0x54→+0x6C`, `+0x58→+0x7C`, floats → `+0x17C/+0x154/+0x158`; push `sub_128AFF0` | | p02 |
| `0x128AFF0` | push reaction: wraps it in CRLReaction (0x88, `sub_1376BC0`, vt `0x26B56E8`), `sub_A02340(off_2929174, r)`, `sub_4F5A80` | | p02, p03 |
| `0x131EF30` | CRLDetect start (vt `0x026B1D60` slot 8). `+0x64` = guard handle (from ctx `*(+0x20)+0x88`), **`+0x74 = GetPlayer(guard->world)` (call `0x131EFD5`)**; listener `+0x140` on `sub_7B0BA0` channel | | p01, bytes `e8 36 f8 3e ff` |
| `0x1344150` / `0x1344230` | CRLDetect states. Recompute `+0x188 = sub_1314AE0()`. Outcome `sub_133CBA0` with code 13/14/15 (by `+0x5C` = 0/1/2), or 18 (when `+0x158` ≈ 0) | | p28 |
| `0x1345E70` / `0x1345ED0` / `0x1345F00` | outcomes 13/14/15; 17; 12 or 17 (by `sub_18FE9F0`) | | p28 |
| `0x133CBA0` | emit stimulus (`sub_FA3260`), `+0x10`=code, **`+8 = CRLDetect+0x74`**, `+0xC = +0x64` (guard), `sub_64A020(ev, guard)` | | p02 |
| `0x1340BD0` | **FightParams CanReact** (vt `0x026B1BF0` slot 8). `sub_14C3C90`; byte `*(sub_5220D0(G)+0x24)+258`; T = stim+8; `sub_6FD360(T)`; **`!sub_1711500(G,T)`** (not same/allied faction); **`!sub_133FAA0(T)`**; AS != 0; `sub_101CE90(AS, G+0xC8)` | (G, stim) | p33 |
| `0x1343D30` | **FightParams CreateReaction** (slot 9). `sub_1342F70(&G.h, &stim+8, params, 1, 0)`, then `sub_197D230(G, conflict, stim)` | | p32 |
| `0x1342F70` | build fight reaction. Reject if G/T have no world or **`sub_133FAA0(T)`** (or `a4 && sub_1711500`). If a4: **`sub_1625330(fm,G,T,a5)`**, else join `sub_1620140`. Builds CLConflict `sub_13B7320` (0x84), CLFight `sub_176FE10` (0x188), `sub_1BD67A0` (0x88), `sub_195A3E0` (0x78), and a rule chosen by **`sub_171A040(G)` (ally of GetPlayer)** | | p27 |
| `0x1625330` | **StartFight(fm, attacker, target, a4)**. `sub_1622990` creates or joins groups (`sub_1561DC0`, `sub_161D810`). Kind-1 target with no fight data → `*(fm+0x10)=0`; `sub_15DB9F0(T,G)` | | p25 |
| `0x161D810` → `0x161BE20` → `0x156D040` | add-to-group (under the fm lock `+0x66C`); `sub_161BE20` posts to `this+158`, calls `sub_161BD30` | | p25 |
| `0x131FC90` | statechart action (StatechartState table `0x26B04FC`): `sub_1625330(fm(ctx+0x88), ctx+0x88, resolve(ctx+0x60), 1)` | | p27, p28 |
| `0x15B50C0` | ReactionHandler-band: join a faction fight. Walks `fm+780` (u16 `+786`) groups with `sub_19017C0` → `sub_1625330(fm, G, recordTarget(sub_154DA50(G)), 0)` | | p27 definefunc |
| `0x176C410` | assist: nearest valid NPC from `sub_17FF690` → `sub_1625330(fm, npc, victim, 0)` + `sub_156CB00` | | p27 |
| `0x133FAA0` | "dead/disabled": `ai=*(*(e+0xE8)+0x1C)`; `ai->vt[13]` = `sub_753330`: **`(*(ai+0x98) && **(ai+0x98)) || *(ai+0x8C)`** (CharacterAI vt `0x026D3CD8`) | e → bool | p34, p35 |
| `0x6FD360` | `ai` class check `sub_6FCB50`: class range of `ai->vt[5]()` (`0x15295E0` → `off_2994EE8`) vs `sub_752410` (`off_27A738C`). **Static per vtable** | | p34, p41 getter |
| `0x133FB40` | "in conflict": the logic object in slot `*(0x27B5860+0x3E)`=4 of `*(ai+0x30)` is CLConflict (or slots of `0x27B55D4`/`0x27B5690`, `sub_1324180`, `sub_100F650`) | ai → bool | p30 |
| `0x17114C0` / `0x1711500` / `0x171A040` | faction: T in G's enemy set (`+20`) / same or ally (`+12`) / **e ally of GetPlayer** (via `sub_6F6010`) | | p34 |
| `0x1898FD0` | generic "T in observer's FOV cone" (eye + `sub_188EDE0`). Callers include `sub_17A1D60`, which uses the **player** as observer (conflict/HUD band) | | p38-p40 |

## 2. Data structures (offsets as read)

**Entity:** `+0x5C` world · `+0x9C` kind/role dword (kind `&7`, role `>>3&0x3F`) · `+0xC8` handle · `+0xE8` AI
component (`sub_6F5FD0`). Byte `+0x28` is the L2 reject. `+0x1C` is the AI object (`sub_6F5F70`). The fight data
`+0x98` is from the brief.

**World:** `+0x7F8` player table (`0x70E810`) · `+0x888` time pair · `+0x8DC` FightManager · `+0x8E0` alert
state AS · `+0x908` (L5).

**Statechart object** (CharacterAI and every reaction/logic). Init `sub_A016C0`, seen in `sub_13B7250` and
`sub_1770310`:
- `+0x0C` descriptor;
- `+0x30` logic-slot array (u16 count `+0x36`);
- `+0x40` → active-state bitset (dwords).

State descriptor: `+0x2C` hash, `+0x3E` u16 slot index, `+0x42` u16 bit index (p16/p29/p30). Gate descriptors:
- `0x27B5860`: slot 4, bit 4, the CLConflict slot;
- `0x27B59F0`: slot 5, bit 0xE;
- `0x29F0608`: AS bit 5;
- `0x27B5B94`→`0x27B5BE8`: bit 0x11 (`sub_15ADE70`).

Builder of the AI statechart that holds `0x27B5860`/`0x27B59F0`: `sub_7D4300` (`dword_2AC3C0C`). The state names
are not resolved (hashes `0xD7B45D84`, `0xABE24C3A` match no crc32 of the DWARF/exe identifiers).

**CSLineOfSight (0x130):**
- `+0x20` owner handle, `+0x78` owner entity;
- `+0x5C` lock;
- `+0x7C` periodic functor;
- `+0xF4` L3 mode, `+0xF8` player request, `+0xFC`/u16 `+0x102` other requests;
- `+0x105` player-request enable, `+0x106` L5 flag;
- interface at `+0x12C` (vt `0x0268BFD0`).

**LOS request (0x14):** `+0` target handle, `+4` observer handle, `+8` client container (`sub_10251F0`), `+0x10`
u16 flags:
- `1` in cone, `2` visible, `4` blocked;
- `0x10`;
- `0x20` evaluated, `0x40` result in;
- `0x200` player request.
- The `0x100` "in range" bit is from the prior note, not re-read.

**Stimulus event (24 bytes, vt `0x026E47C4`, class id `0x40E3EABD`, ctor `0x16AAD10`, alloc `0xFA3260`):** `+8`
handle (sight: the seen target; CRLDetect: its `+0x74`) · `+0xC` handle (the observer/guard) · `+0x10` id · `+0x14`
u16 flags.

**ReactionHandler (vt `0x026D6AA0`, 0x168; offsets of the object that `this+0xC` points to in its handlers):**
- `+0x20` AI object (`sub_15BD6A0`);
- `+0x70` guard entity, `+0x74` AI component (`→+0x1C` AI);
- `+0x7C` reaction prototype;
- `+0x80` stimulus, `+0x84` current params, `+0x88` candidate params;
- `+0x94`/`+0x9C` second channel stimulus/params;
- `+0xB4`/`+0xB8` deferred reaction/params.

**CRLDetect (0x190):**
- `+0x20` ctx (ctx `+0x88` = guard entity), `+0x5C` outcome mode;
- `+0x64` guard handle, `+0x68`/`+0x6C` params handles, `+0x70`, **`+0x74` target**;
- `+0x154/+0x158/+0x17C` params floats, `+0x188` detection-speed product.

**Fight objects:**
- CLConflict: vt `0x026BA440`, 0x84. Ctor null-initialises the handle slots at `+0x68/+0x78/+0x7C`; that they are handle slots is VERIFIED by the null store, WHICH handle each holds is UNVERIFIED (METHOD: ctor read; COVERED: 3 slots; NAMES: none available).
- CLFight: vt `0x026F0A60`, 0x188; null handle `+0x70`.
- FightTask: vt `0x026CB008`, 0x2F0; ctor refs `0x14AF480`, `0x14B6BE0`.
- CSFightPerception: vt `0x026F0AB0`, 0xA0; ctor `0x1774020`, init `0x1770310`, two-state statechart `sub_175EC20`.
- CSRVLastKnownPosition: vt `0x0270B848`, 0x68; ctor `0x199CFA0`, `+0x5C = 0.5f`.

## 3. Guard-side control flow

```
SIGHT (every LOS update, no fight gate)            HEARING
0x103EC30 -> 0x103D5A0 (req.target=GetPlayer)       emitter template -> 0x13442D0 -> 0x1340E60
0x103D760 -> req.target=GetPlayer (0x103D7A1)        (radius/vertical per id; receivers exclude kind 1)
   -> 0x1039070: L1..L9 -> flags -> 0x10320C0                         |
        kind1 T: stim 8 (+95)  else enemy: 118 (+119)                 |
        -> 0x102DD90 -> 0x64A020(ev, guard)  <------------------------+
                         |
                 guard event queue (0x5220E0)  -- intake into RH+0x80/+0x88: NOT TRACED
                         |
ReactionHandler: 0x15B3470 (select; player fallback 0x15B3662)
   -> 0x15B6CD0: AI bit 4 (conflict slot 0x27B5860) set?  yes -> defer (+0xB4/+0xB8)
                                                          no  -> 0x15B37E0: params.vt[8] CanReact / vt[9] Create
      CRLDetectParams: 0x1076110 / 0x1055CB0 -> CRLDetect (0x131EF30: +0x74 := GetPlayer)
           -> states 0x1344150/0x1344230 -> 0x133CBA0: stim 12/13/14/15/17/18 {+8 = +0x74} -> guard (loop)
      FightParams:     0x1340BD0 / 0x1343D30 -> 0x1342F70 -> 0x1625330 StartFight(fm, guard, stim+8)
                                                      + CLConflict/CLFight package pushed (0x197D230)
```

Which stimulus id selects which params (CRLDetectParams for 8, FightParams for 13/14/15, …) is reaction-pack
**data**. UNPROVEN.

## 4. Where a puppet target can differ from the player target

| # | VA | condition read | tag |
|---|---|---|---|
| D1 | `0x103D61D`, `0x103D7A1` | sight target = `GetPlayer(owner->world)`. A puppet is never the player-slot target | VERIFIED (bytes + decompile) |
| D2 | `0x103D250` | kind-1 targets can only use the single `+0xF8` slot, which D1 overwrites | prior note, not re-read |
| D3 | `0x101CAA0` | byte `*(*(T+0xE8)+0x28)`; L3 property via `sub_5220D0(T)+0x24`; `sub_133FAA0(T)`; kind-1-only AS checks | VERIFIED |
| D4 | `0x753330` (via `0x133FAA0`) | `*(ai+0x8C)` or `**(ai+0x98)` of T's CharacterAI. If set, T is rejected by D3, FightParams CanReact and `0x1342F70` | VERIFIED code. Puppet values UNVERIFIED |
| D5 | `0x10320C0` | kind-1 T → stim 8/95 with no faction test; otherwise faction `sub_17114C0` → 118/119 | VERIFIED |
| D6 | `0x1340E60` | kind-1 entities are never broadcast receivers (the puppet as listener, not as source) | VERIFIED |
| D7 | `0x107623E` / `0x1076260` | R3 faction `(G,T)`; R5 `sub_10160B0` with T's handle | VERIFIED bytes |
| D8 | `0x131EFD5` | CRLDetect target := GetPlayer. It overwrites `stim+8` from `0x1055CB0`, so every escalation stimulus carries the **player** | VERIFIED |
| D9 | `0x15B3662` | ReactionHandler: an unresolvable stimulus source is replaced by the player (for params of class `sub_19FB0C0`, unresolved) | VERIFIED code |
| D10 | `0x1340BD0` | FightParams CanReact: `sub_6FD360(T)` (static per AI vtable: same for player and puppet), `!sub_1711500(G,T)`, `!sub_133FAA0(T)` | VERIFIED |
| D11 | `0x1342F70` | rejects T with no world or `sub_133FAA0(T)`; rule class by `sub_171A040(G)` (GetPlayer-relative) | VERIFIED |
| D12 | `0x1625330` | `(T+0x9C)&7==1` and T has no fight data → `*(fm+0x10)=0`; `sub_15DB9F0(T,G)` if T's fight data `+0x64` is 0 | VERIFIED code, meaning UNVERIFIED |
| D13 | `0x65A688`, `0x6F6026`, `0x1B06D51` | CRLDetect helpers (distance to player, player speed, per-player flag) | bytes VERIFIED; owner attribution from prior note |
| D14 | `0x15B6CD0` | conflict-slot bit: per guard, not per target, but decides whether **any** new reaction (including one to the puppet) is evaluated | VERIFIED |

## 5. Item 4: perception while already enlisted

- **Sight keeps running and keeps targeting the player.** `0x103D760` has no fight test. Stimulus 8/95 with
  `+8 = player` keeps reaching an enlisted guard whenever the player is visible to it.
- **The ReactionHandler defers those stimuli** while bit 4 is set, so in a fight they are not dispatched (VERIFIED code).
  This matches the live fact that CanReact is not reached during a fight.
- **No per-guard "target visible" or last-known-position consumer was found on the combat side:**
  - c06: every `mov r,[r+0F8h]` followed by a `[r+10h]` access, over all defined functions → only the LOS cluster
    (`0x101C860`, `0x103D5A0`, `0x103D760`) and unrelated `0xA25xxx` / `0x1A33570`;
  - p36: `sub_14B6CC0` and `sub_14C3FC0` contain no direct call to `0x70E810`/`0x6F6010`/`0x65A660`/`0x1039070`/
    `0x101CA60`/`0x101CAA0`/`0x630600`/`0x100F570`/`0x188EDE0`;
  - `CSFightPerception` has a two-state stub statechart.
- **Status: UNPROVEN, not NEGATIVE.** COVERED: defined functions only, direct calls only. SKIPPED: undefined bands
  (`0x105xxxx–0x134xxxx`, `0x17xxxxx`, `0x19xxxxx`), virtual calls, and CSRVLastKnownPosition's users (it has no typed
  getter: its class id `0xBD12FE8B` appears only in `.data` `0x2A42E2C/0x2A42E68/0x2A4931C`).

## 6. Negatives (METHOD / COVERED / NAMES)

- **R0 is not dispatched from outside ReactionHandler**: UNPROVEN.
  - METHOD: c01 (IDA functions 0x1000000–0x1800000), c02 (all functions, both calls with ≥2 pushes), raw scan
    `rawpair.py`/`rawslot.py` (`8B /r disp8 20|24` + `FF D?` within 11/40 bytes, `FF 5? 20|24`) over `.text`
    0x1000000–0x1800000.
  - FOUND: `0x15B37E0`, `0x15B38A0` (and `0x1587230` for +0x24).
  - SKIPPED: disp32 encodings, calls through registers loaded more than 40 bytes earlier.
- **No LOS-flag consumer outside the LOS cluster**: UNPROVEN (see §5; family = `mov r,[r+0F8h]` then `[r+10h]`
  within 8 instructions; `lea`/other bases not covered).
- **State names behind the hashes**: not resolved. METHOD: crc32 over all DWARF identifiers and their `_`-suffixes,
  plus all exe strings (`tools/crcfind.py`). COVERED: AC4BFSP. NAMES: `D7B45D84`, `ABE24C3A`, `BADE7DA1`, `511648A9`.
- **AC4BFMP.exe was not opened** (rule 4). Every claim here covers AC4BFSP only.

## 7. Top 3 candidates for the divergence, and the cheapest live read

All reads are ReadProcessMemory only. `G` = an enlisted guard, `P` = puppet, `L` = local player,
`ai(e) = [[e+0xE8]+0x1C]`. Compare each read in the two cases from the brief: (a) the same guard vs `L`, (b) vs `P`.

1. **The guard is in the FightManager group but never got the conflict package (CLConflict/CLFight), so it never
   enters FightTask.**
   - Why: the package is only built by `0x1342F70`. That path rejects a target when `sub_133FAA0(target)` is true, and
     the escalation stimuli name the player (D8/D9). StartFight callers that skip the package (`0x15B50C0`,
     `0x176C410`, or the mod's path) give membership without it. UNVERIFIED.
   - Read: `bits = [[ai(G)+0x40]]`; `inConflict = bits & 0x10`; `slot4 = [[ai(G)+0x30]+0x10]`; `[slot4] == 0x026BA440`
     (CLConflict vtable).
   - Expected if true: (a) `bit` set with a CLConflict in slot 4; (b) `bit` clear, or slot 4 not CLConflict.
2. **The puppet reads as "dead/disabled" (D4), so every target-validity check rejects it** (D3 sight gate, FightParams
   CanReact, `0x1342F70`) even though the FightManager holds it as the target. UNVERIFIED.
   - Read: byte `[ai(P)+0x8C]`; `p = [ai(P)+0x98]`; byte `[p]` if `p != 0`. Compare with the same reads on `L`.
   - Any non-zero value on `P` that is zero on `L` confirms it.
3. **The conflict exists but targets the player (D8/D9).** Detection escalation and the source fallback carry `L`'s
   handle, so the conflict logic pursues `L` while the FightManager record says `P`. UNVERIFIED; the handle offsets in
   CLConflict/CLFight are not RE'd.
   - Read 1, the handle offsets the CLConflict ctor sets (meaning UNVERIFIED): with `c = slot4` from candidate 1,
     `h = [c+0x68]`, `[c+0x78]`, `[c+0x7C]`, each resolved as `e = [h] & ([h+8]>>31)`. Compare each `e` with `P` and `L`.
   - Read 2, cheaper and already meaningful: the guard's sight request. `los` = `G`'s component whose class id is
     `0x5B7B0E0A`; `req = [los+0xF8]`; `T = resolve([req])`; flags `= word [req+0x10]`. `T == L` in both cases is
     expected (D1, VERIFIED statically). The flags show whether stimulus 8 about `L` is being generated during the
     puppet fight.
   - Gap: the component array used to find `los` was read by `sub_1370EC0` on its `this+0xC` owner (`+0x68`, u16
     count `+0x6E`). That this owner is the entity is UNVERIFIED.

## Live check of the candidates (owner session, run 26404, build d3c1095, 2026-11-14 ~21:50, read-only)
Puppet 42E7D580 is the fm target, held 2 m from guard 42F561C0. Guards 42F561C0 and 2EAF2ED0 are enlisted at status 2.
- **Candidate 2 (the puppet reads as "disabled"): ruled out.** Puppet `ai+0x8C` = 0 and `*(ai+0x98)` = null. The
  player's `**(ai+0x98)` = 0. So `sub_753330(puppet)` = false.
- **Candidate 1: supported.** For both guards, `[[ai+0x40]] = 0x07F7B030` has bit 4 set ("in conflict"), but logic slot 4
  `[[ai+0x30]+0x10]` holds vtable **0x026A29E0 = CLReaction** (class-info-map: class id 2518851086, size 0x88), not
  CLConflict (0x026BA440).
  - So the guards are gated as "in conflict" by the gunshot reaction itself; `sub_15B6CD0` defers every later
    reaction.
  - No CLConflict/CLFight package is ever built for them (`sub_1342F70` is not reached).
  - The CLConflict handle reads (+0x68/+0x78/+0x7C) are meaningless on a CLReaction and are not used.
- **Positive control (owner ran into the same guards):** those guards also held the gunshot CLReaction, yet they
  escalated into a real fight with the player (order 2, moving). So escalation out of CLReaction exists, and the puppet
  fails a condition in it. UNVERIFIED which one: candidates are the deferred-stimulus handling (`dword_4E061AC`) by the
  active CLReaction, and its escalation rule.
- 34 live FightParams instances (vt 0x026B1BF0) exist (reaction-pack data); which one a guard uses is UNPROVEN.
