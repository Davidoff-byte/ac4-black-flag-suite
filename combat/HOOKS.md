# AC4Combat hooks (AC4BFSP.exe 1.08) and live test plan

Every site is byte-checked at runtime; a mismatch logs `HOOK FAIL` / `SLOT FAIL` / `PATCH FAIL` and leaves the game untouched.
Calling conventions were checked twice: the callee's `retn N` in IDA and the `ret N` of the compiled hook (`/FAs` listing).

| # | feature | site | expected bytes / value | kind | evidence | status |
|---|---|---|---|---|---|---|
| 2 | damage scale | vtable slot 0x26EE204 | `0x0173E7C0` | slot swap, thiscall 5 args, `retn 14h` | 0x173E190 calls `(*this)[0](ev,target,&killed,&newLife,flag)`; 0x173E7C0 reads ev+0x0C / 0x199A160, kills when dmg >= life | [V static] |
| 2 | damage scale (lookup) | 0x199A160 | `55 8B EC 83 EC 10` | inline, thiscall 6 args, `retn 18h` | only scaled while inside the compute hook | [V static] |
| 2 | ranged factor | ev+0x1C bit 0x20 | - | read | DamageEvent reflection: IsRanged bit index 5 at +0x1C | [V] |
| 2 | no regen | vtable slot 0x269BC38 | `0x0115ACC0` | slot swap, thiscall 1 arg, `retn 4` | CSrvPlayerHealth vt 0x269BBF8 +0x40; life s16 +0x5C, max s16 +0x5E | [V static] that SetLife exists; [U] that regen calls it |
| 3 | attack delay | 0x15D1080 | `55 8B EC 83 EC 08` | inline, thiscall 3 args, double, `retn 0Ch` | returns delay from FightManager +0x14/+0x18 (+0x1C/+0x20 in streak) | [V static] |
| 3 | decision delay | 0x15D1150 | `55 8B EC 83 EC 08` | inline, thiscall, double, `retn` | FightManager +0x24/+0x28 (+0x2C/+0x30) | [V static] |
| 3 | ring caps, NPC combos | FS +0x498/+0x49C/+0x4A0 (u32), +0x7E1 (u8) | game value logged | data write | FS = `*(*(0x4DE6D48)+0x834)`; readers 0x15C7140/0x15D0F20/0x15DA300 | [V] offsets; [U] when the copy refreshes (next fight) |
| 4 | no chain kills, double counters kept | 0x1529890 | `8A 81 30 02 00 00 C3` → `E9 <hkStreak> CC CC` (stub re-does `mov al,[ecx+230h]`) | inline jmp, kept installed; mode from ini | KillStreak::IsActive. Mode 2: real value only for streak start 0x13F2980 (ret 0x13F29A3), stop 0x13F2A20 (ret 0x13F2A43), exit check 0x1804CA0 via 0x13F2940 (outer ret 0x1804CBF) and the double-counter check 0x18057F0 via 0x13DBBF0 (outer rets 0x18058AF / 0x18059B7); everything else reads "not active". Mode 1 = all "not active" (old v1 behaviour). All 12 call sites are 5-byte `E8` (bytes read in IDA); compiled stub checked with dumpbin | [V static]; [U] that no other streak behaviour reads the state another way |
| 4 | double counters | FS +0x7D3 EnableDoubleComboKills, +0x7D6 NumKillStreaksForInitialDoubleCounter, +0x7D7 NumKillStreaksForDoubleCounter | vanilla by default | data write only when set | 0x18057F0: needs +0x7D3, streak active and `streakCount % (+0x7D6 or +0x7D7) == 0` (divisor, so 0 is never written) | [V static] |
| 5 | no slow-mo | 0x1260540 | `55 8B EC 56 8B 75 0C` | inline, cdecl | when accessor == 0x17FCCB0, entity := NULL (function's own null branch → empty handle) | [V static] for the two intensity senders; [U] no other slow-mo source |
| 5 | no kill cam | FS +0x7AB = 255, +0x7CA = 1 | - | data write | MinTargetsForKillCam (4 readers), DisableSpecialCameras (10 readers) | [V] offsets; [U] on-screen effect |
| 1 | parry gate | call at 0x1862601 | `E8 CA A4 F9 FF` (→ 0x17FCAD0) → `E8 <hkCounterInput>` | call retarget | 0x1862530 = player response to an incoming FightDamageEvent (edi = event = [ebx+8]); it picks move 8 = counter only if 0x17FCAD0 (counter-input timer running) and !event+0x147; else the game's own non-counter branch (20/16/15/18, the branch uncounterable attacks take). Hook = original result AND event+0x5C TimeOfImpact <= Window. 0x184C9D0 lets the player into this state only while the counter input runs | [V static] decision site and fields; **[U] runtime: is +0x5C still "seconds left" when the press is resolved** (the `parry:` log line answers it) |

| 1b | no normal block (parry only) | 0x184C9D0 | `55 8B EC 83 EC 0C` | inline, thiscall(fightState, FightDamageEvent*), `retn 4` | Defence-state entry: 2 = defend, 3 = not. Player (`(*(*(ent+0x108)+4)+0x9C)&7 == 1`, same test as 0x169F240) gets 2 while the counter input runs (D42020+0xB28 or 0x17FCAD0) and on two last-combo-hit paths (0x184CA67, 0x184CB04). The defence Do (0x1867360/0x18672D0 → 0x1862530) then counters or blocks (moves 20/16/15/18, ResponseType 23/17/16/18 → states 434/436). Hook: a 2 for the player stays 2 only if 0x1862530 would counter: input live, !fde+0x147, !0x1711500(attacker, human) (cdecl, args read at 0x186260A-0x1862612), timeToImpact <= Window (unless Parry off / LogOnly). Otherwise 3, and an early press is consumed (D42020+0xC28 = 0, the flag 0x17FCAD0 reads first) | [V static] decision + fields; [V live] the decision runs at the press (log 04:42-04:47: toi 0.05-0.55); **[U] that return 3 gives the plain take-hit path in every caller (16 callers)** |

| 6 | per-state speed: guard break (190-197, 535), counter kill **283**, counter breaks 285/286/297, learned finishers | 0x1D5E6E0 | `55 8B EC 0F B7 45 08` | inline, naked; thiscall(chart, u16 state), `retn 4` | State ENTER dispatcher (643 cases, jpt 0x1D604A8, index = state-1). The 435/528 ids in the first version were wrong (log: counter kill = 283). Full corrected map: section "Final (2026-12-14)" | [V static] dispatcher; [V live] 190/192/193, 283, 296->297 seen in krys's 12-14 log |
| 1c | parry anti-spam | inside the 0x184C9D0 hook | - | - | after a denied press (too early, or nothing counterable) further presses within `[Parry] MissLockout` s are consumed and the hit lands; successful parries never start it | [V static] (same flag as the press consume) |
| 7 | guards defend more | 0x17FD410 | `55 8B EC F3 0F 10 45 08` | inline, thiscall(fight, float s), `retn 4` | sets fight+0xDD0 "defenceless" + timer +0xDD8; while set 0x184C9D0's NPC branch refuses the defence state (0x184CC34 / 0x184CCBB); 0x18134A0 clears it on timeout. Duration x DefenselessScale for NPCs | [V static]; **[U] that this timer is the main reason guards don't block** (moves at 0x1806BE1/0x182F837/0x185C15A/0x18739A1 set the flag with no timer - not changed); counter chance not found |

## Live test (krys) — each step has a PASS/FAIL signal
Start: `D:\AC4-COMBAT\Launch AC4 Combat.bat`. Log: `D:\AC4-COMBAT\game\plugins\AC4Combat.log`. Edit
`plugins\AC4Combat.ini` while playing; the log prints `ini:` within 1 s.

0. **Load**: log has 10 `hook ok` (incl. `KillStreakIsActive`, `ParryCall`, `DefenceEval`, `StateEnter`, `NpcDefenceless`) + 2 `slot ok` lines and no `FAIL`. After loading a save: `FightSettings at ...` with the
   originals (write them down — they are the vanilla values). FAIL = any `FAIL` line or no `FightSettings` line.
1. **Control first**: set `[General] Enabled=0`, fight 2-3 guards. Count hits to kill a guard and hits you can take.
2. **Lethal**: `Enabled=1`. PASS = guards die in about 1/3 of the hits, you die in about 1/3; log `dmg target=npc ... x3.00`
   and `dmg target=PLAYER` lines. A guard that stays standing at 0 life = FAIL (report the log lines).
   Pistol shot at a guard: log `ranged=1`. If melee hits never print `dmg` lines, melee does not pass this seam (report).
3. **No regen**: take damage, walk away 20 s. PASS = health stays down and log shows `blocked (regen)`. If health refills
   with no `blocked` lines, regen bypasses SetLife (FAIL, report).
4. **Aggression**: fight a group of 4+. PASS = attacks come visibly more often; log `attack delay X (scale 0.40)`.
   Then set `MaxFightersPlayerInner` to the logged original + 2 and start a new fight: more guards swing together.
5. **Chain kills / double counters**: kill one guard, then tap attack toward the next. PASS = no instant streak kill.
   Double counters (two guards swinging at once, counter) still work after the usual number of kills; `stats:` shows
   `streakAllowed` > 0. Toggle `[ChainKills] Disable=0` → streaks come back; `[DoubleCounters] Enabled=0` → no doubles.
6. **Slow-mo**: counter-kill, and finish the last guard of a fight. PASS = no slow motion; log `slow-mo blocked`.
   Toggle `[SlowMo] Disable=0` → slow motion returns.
7. Note anything odd (camera stuck, guards frozen, crash). A crash: send `AC4Combat.log`.
8. **Parry window** (do this first with `[Parry] LogOnly=1`): counter a few attacks early (as soon as the guard winds up)
   and a few late (just before the blade lands). Each counter logs `parry: timeToImpact=X`. PASS of the [U] point =
   early presses show bigger X than late presses. If X is the same no matter when you press, the value is stale: send
   the log, the gate needs another time source. Then `LogOnly=0`: early press → the hit lands (no counter), late press
   → counter. Tune `Window` (0.30 s default). A double counter rides on a successful counter, so it gets the same window.

9. **No normal block** (`[Block] Disable=1`): stand in front of a guard and hold / press counter early (as soon as he
   winds up). PASS = no block or deflect pose, the hit lands (health drops), log `block denied: press=1 ... -> hit lands`.
   Press late (inside the window) → counter (and double counter when two swing), log `parry: ... COUNTER`.
   Don't press at all while a guard combo ends → you take the hit (log `block denied: press=0`, the old auto-block path).
   Brute / heavy attacks: inside the window they are now hits too (`uncounterable=1`), not blocks. Control: `Disable=0`
   → early presses block again. `stats:` shows `blockDenied` / `defAllowed`.
10. **Guard break 1.4x**: break a guard's defence, normally and right after a counter. PASS = log
   `guard break (player) state 191 rate 1.00 -> 1.40` (and `state N (player)` lines around it), visibly faster, the guard
   still open to the follow-up; afterwards you move at normal speed (`restore` in `stats:` goes up). If the after-counter
   break shows no `guard break` line, send the log: the `state N (player)` lines show which state it uses.
11. **Finishers 1.2x**: counter-kill a guard. PASS = `counter kill (player) state 435 rate 1.00 -> 1.20` and
   `counter-kill victim (npc) state 528 ...`, both bodies in sync. Then do a combo kill, a kill after a guard break, a
   double counter and a pistol counter: any that look unchanged, send the log (the state ids are in it).
12. **Parry spam**: mash counter while a guard winds up. PASS = `block denied ... (lockout started)` then
   `parry locked out` lines, and you get hit. One clean late press still counters.
13. **Guards defend more**: attack guards. PASS = they block your strings more often; log `npc defenceless X s -> Y s`.
   If there are no such lines, this lever isn't what you see (report).

## RE notes 2026-12-13 (parry + streak), static, D:\AC4-RE\ida-combat
- [V] 0x184AA80: copies FightDamageEvent into the player fight-state: +0x14B IsCounterPossible → +0x151, TimeOfImpact
  +0x5C / speed factor → +0xFC (seconds left; 0x1815910 subtracts dt each tick; 0x186EB10 times the reaction anim on it).
- [V] 0x1859830 = per-tick of the counter move (+0x104 == 8); fires counter slow-mo at anim ratio >= FS+0x5CC.
- [V] 0x17FCAD0 = counter input timer running (D42020(this)+0xC28 flag, deadline +0xC18 vs clock +0xC2C). Readers:
  0x1804CD0, 0x184C9D0 (enter-defence transition), 0x1862530 (decision). Arm site not found (searched `+0C10h/+0C18h/
  +0C20h/+0C28h` in 0x1700000-0x1E00000 and `+0C00h` in 0x1A00000-0x1B00000: only resets/readers) - [U], not needed.
- Dead ends: 0x1ADBFF0/0x141FCD0 (button 3 + FS+0x644, a paired-entity link, not the regular counter); 0x1AA5670
  (item use); 0x1967F10 / 0x1962B70 (naval, +0x14B is another struct); FS+0x64C TimeCounterInputIsValid still 0 readers.
- [V] KillStreak::IsActive callers enumerated: 0x15C6FF0 (4 callers: 0x13DBBF0, 0x13F2940, 0x13F2980, 0x13F2A20),
  0x15D1080 x3, 0x15D1150 x3. 0x13DBBF0 has 11 callers, 0x13F2940 26. AC4BFMP.exe not checked (no absence claim made).

## RE notes 2026-12-13 (block + guard break), static, D:\AC4-RE\ida-combat
- 0x184C9D0 a2 is the FightDamageEvent (+0x143 IsOpenDefenseAttack, +0x149 streak count, +0x10 attack type, +0x58 source handle).
- 0x1804CD0 (18 calls from 0x1D42330 transition table): counter input && event+0x34 == 3 → 2. Not changed. [U] whether it is a
  visible guard stance; with Block Disable it can no longer absorb a hit, because the hit goes through 0x184C9D0.
- D42020+0xB28 writers found (mov [reg+0B28h], 0x1700000-0x1E00000): 0x1704F2D (ctor, al=0), 0x17FCE9C (reset), 0x18399B9 (=0).
  No writer of 1 in that family. Other families (lea/indirect) not searched → [UNPROVEN] that B28 is never set.
- 0x1ADBFF0 (FS+0x644 hold timer) is the link/grab button handler (earlier note), not a hold-to-block.
- Bullets / ranged deflect: not covered by this hook (they do not go through 0x184C9D0 as far as read). [U]
- FightDamageEvent+0x120 ComboAnimationSpeed → fight+0x744 (0x1862A40) → 0x1811BE0 speed arg (0x1830CD0, 0x1830F40).
- 0x1814050 / 0x18140B0: victim's open window = own anim progress (0x667170) vs FS+0x5E8 OpenDefenseOpenWindowRatio (a ratio,
  so it does not depend on the attacker's playback rate). Guard's stunned reaction speed: not done (separate states, not found).
- Anim ids from the guard-break enters do not resolve in the AC4Tweaker dictionary (0x6BEC5524, 0xAABA0CA5: 0 hits).
- AC4BFMP.exe not checked; no absence claim made about it.

## RE notes 2026-12-13 (round 3)
- krys's D:\AC4-MAIN run 05:57-06:06: `gb=0` - the four 0x1C60xxx "open defence" enter callbacks never ran for guard
  breaks, so the earlier guard-break speed did nothing (the felt speed-up was not from this mod). Hooks removed.
- 0x1C60280/0x1C60330/0x1C604B0/0x1C60580 set IsOpenDefenseAttack on a controller's event; who uses them: [U].
- FS fields near the guard break: +0x5E8 OpenDefenseOpenWindowRatio, +0x5F8 CounterOpenWindowRatio (reader 0x1815850),
  +0x604 DoubleCounterOpenWindowRatio, +0x5F4 ComboKillOpenWindowRatio, +0x5F0 StunKillOpenWindowRatio - leads for the
  remaining finisher states.

## Round 4 (2026-12-13, from krys's AC4-MAIN log 06:16-06:21, build 4ef1825)
- Guard break 190/191/192/193 fired with the new rate (gb=23). Counter kills never went through 435 (fin=0): the
  logged player sequence is parry -> 268 -> 269 -> 280 (counter pose, 0x1859690) -> 282 -> 283 / 284 -> 285 -> 286 /
  296 -> 297, then 166.
- 283 enter 0x183F8B0 sends GADGET_USED "counterkill" (string 0x26FA458) -> COUNTER KILL [V static + log: kill at
  06:20:52.375 kind=5 after 283]. Now scaled by [Finishers] Speed; victim = handle fight+0x1B8 (same target as the
  telemetry call), scaled at once and on its own state enters for 3 s.
- 285 (0x182EE50: own speed via 0x1811BE0, partner via 0x1829FF0, partner handle fight+0x7DC) and 297 (0x185A430: damage
  event attack type 8 on the target fight+0x1B8; log 06:20:44.831 2 dmg, no kill) = the non-kill counter follow-ups.
  Which is the "guard break after a counter" is [U]; both use [GuardBreak] CounterBreakSpeed (0 = Speed), victim synced.
- Other finishers (combo kill, kill after guard break, double counter, pistol) did not occur in that log: not mapped.

## Round 5 (2026-12-13): guards block more - NPC side of 0x184C9D0 [V static]
- NPC branch of 0x184C9D0 has no probability: it is a chain of gates. One-on-one fighters (`v34`: FightDataItem
  (hash 0x9BEDC4DB, AC4Tweaker) +8 flag 0x10 = IsOneOnOneFighter via 0x133F030 / 0x13DC1D0 -> 0x10AE2F0, or FS+0x7AA
  AllNPCsOneOnOne) return DEFEND first when !FDE+0x143 and FDE+0x149 StreakAttackCount >= ComboLength-1
  (0x184CA3C..0x184CA67; ComboLength = thiscall 0x184B2C0(fight, FDE+0x10, 1), `retn 8`, FS bytes 0x7B7..0x7C9 /
  0x7FC). Ordinary guards need FDE+0x14A IsDeflectPossible (writers found: ctors/copies only, 0x17715A9, 0x17E4FD8,
  0x1828800, 0x18AF590/810, 0x1C213F0; byte/word `mov [reg+14Ah]` in 0x1700000-0x1E00000 - other encodings not
  searched) and are refused when idle (`this[118]==0` with a weapon attack), defenceless (+0xDD0), +0x855, or ForceHurtBlock.
- New: when vanilla says "no defence" for an NPC hit by the player, apply the duelist rule with [GuardDefense]
  BlockChance per hit (one roll per damage event) and BlockEarlier. Log `npc late-combo block: ...`, stats `npcBlock=x/y`.
- [U] that ordinary guards play the defend state cleanly from any state (the game only does this for duelists).
- NPC counter chance: not found. After DEFEND, 0x1862530 picks counter vs block from the fighter's intent
  (0x1D42020 +0xB28 / +0xC28); the NPC intent writer was not traced. UNPROVEN, not a negative.

## Round 6 (2026-12-13): normal guard break with the counter-break anim [experimental]
- Guard break enter handlers (jump table 0x1D604A8): 190 = 0x182D370 (lead-in via 0x1811BE0, speed FS+0xF0), 191 = chart
  only (0x1CBEFA0), 192 = 0x182D460 (close-in, 0x6625D0, align 2.0), 193 = 0x183B7A0 (GADGET_USED "Open Attack" string
  0x26FA3A8; strike from map 0x1828D80 with a random variation; guard told via 0x181E8D0 / 0x181E7B0 with the victim handle
  fight+0x1C8; strike played with 0x1811BE0 -> 0x6625D0; align 1.5). [V static]
- 0x1829FF0 is a position/rotation alignment toward the partner (distance arg, max range), not a partner anim.
- The guard's reaction is chosen through those notifier calls, not through the attacker's anim id: swapping the player's
  anim keeps the game's own guard-break gameplay but the paired reaction stays the normal one. [U] visual sync.
- Build: AnimPlay hook 0x6625D0 (`55 8B EC 8B 41 08`, `retn 14h`) - while the player enters 285/297 the played id is
  learned per move type (fight+0x1D8) into AC4Combat.learned.ini; while entering 193 the strike id is replaced.
  Log `counter-break anim learned ...`, `guard break anim swapped ...`, stats `animSwap`.

## Final (2026-12-14): corrections, new hooks, open points

**Correction to Round 6.** The guard-break numbers there were one off. From the jump table (0x1D604A8, index = state-1,
checked: the switch does `movzx eax,[ebp+8]; dec eax`): 189 = 0x182D370 (lead-in), 190 = chart -> 0x1869080
("open defense"), 191 = 0x182D460 (close-in), **192 = 0x183B7A0 = the strike** (GADGET_USED "Open Attack"), 193 = 0x1852C70.
Build a629e07 swapped the anim at 193, so it never fired (krys's log: `animSwap=0`). Now: 192.
Counter chain: 268 -> 280 counter pose, 283 = 0x183F8B0 "counterkill", 287 "counterkillfail", 293 "Counter Throw",
296 "Counter Disarm" -> 297 = 0x185A430, 300 "Counter Range" (pistol counter), 306 "grab". krys's counter + break
defence went 296 -> 297, and only 297 got learned; so `CounterAnimState` now defaults to 297 and falls back to whichever
state was learned for that move type.

**Victim sync fix.** The fight handle fields (+0x1B8 target, +0x1C8, +0x7DC) hold the target's *human* object
(`*(*(entity+0x108)+4)`, the object with the +0x9C type flags), not the entity. The old code read +0x108 from it, so the
victim was never found (`finVictim=0`). Now the human pointer is stored when the player enters a finisher / counter
follow-up (before the enter runs, since the game tells the victim inside it), and any NPC whose own human pointer
matches gets the same rate on its own state enters for 3 s (`victim (npc) state N rate ...`).

**Finishers for other kill types.** Statically, the kill moves are reached through transitions that read the window
ratios: StunKillOpenWindowRatio FS+0x5F0 (enter handlers 246 = 0x183DF00 and 250 = 0x18584B0, transition 0x18155F0),
ComboKillOpenWindowRatio FS+0x5F4 (transition 0x18149F0), DoubleComboKillOpenWindowRatio FS+0x444 (0x1814490).
Which *target* state each transition enters was not proven statically [U]. So the ASI learns them from play: when an
NPC dies from damage with event+0x20 == 5 (every counter-kill death in the logs; plain hits that kill log 1 [U] meaning
of the field) and the player's last entered state (within 2.5 s) is a fight move state 186..457 (not 268-281, not guard
break), that state is a candidate; on its 2nd sighting it is saved to `AC4Combat.learned.ini [KillStates]` and scaled
with `[Finishers] Speed` from then on (victim paired the same way). `[Finishers] ExtraStates` adds ids by hand.

**Ranged / event counters (no-block gap).** 0x1804CD0 thiscall(fight, event) `retn 4` returns 2 (go) when
event+0x34 == 3, !intent+0xB28 and the counter press is live (0x17FCAD0). Its 18 calls are all in the event handler
0x1D42330 (e.g. event 163/166/167 -> `sub_59C660(468)`). This path never reaches 0x184C9D0, so the parry window and
no-block rule did not cover it: a press up to 1.0 s old (0x17FCFB0 arms intent+0xC28 with deadline = press + 30000
ticks, timer layout from 0x408D70) was accepted. New hook: a "go" for the player stands only if the press is at most
`[Parry] RangedWindow` s old (default 0.35) and not inside the miss lockout; otherwise the press is consumed, the lockout
starts and 3 is returned (the same value the game returns without a press). [U] which threats send event+0x34 == 3
(shots are the lead; a live `ranged counter` log line will say).

**Guards counter more: UNPROVEN, not built.** METHOD: text search of `[reg+0C28h]` in 0x1700000-0x1E00000 (14 hits).
COVERED: `mov byte [reg+0C28h], imm/reg` and `cmp`. Only writer of 1 is 0x17FCFB0, reached only through vtable slot
0x26E80CC (0x1D3EFC0, an input handler); 0x1839990 / 0x184F0D0 / 0x1862530 / 0x1873600 / 0x1A92FD0 / 0x1ABFA30 /
0x1D3FE20 store a register (resets / copies). SKIPPED: `lea` + displacement-free stores, block copies. NAMES: none of the
hits are named. The NPC defence decision itself (0x184C9D0 NPC branch) has no random roll; `[GuardDefense]
LateComboBlock/BlockChance` is the lever that exists. A counter chance would need the NPC writer, which this search did
not find. AC4BFMP.exe not checked.
