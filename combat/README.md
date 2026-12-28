# AC4Combat - every setting, its default and how to test it

ASI: `plugins\AC4Combat.asi`, settings `plugins\AC4Combat.ini` (template: `src/AC4Combat.ini`), log
`plugins\AC4Combat.log`, learned data `plugins\AC4Combat.learned.ini`. Saving the ini applies it within ~1 s.
RE notes and hook sites: `HOOKS.md`. In AC4-MAIN the same keys are on the combat panel (F3, `[Combat] PanelKey`).

| section | key | default | what it does | test (PASS signal) |
|---|---|---|---|---|
| General | Enabled | 1 | master switch | 0 -> vanilla fight, no `dmg` scaling |
| General | LogDamage | 1 | `dmg ...` lines | lines appear on hits |
| General | LogLines | 400 | log budget, refilled on ini save | - |
| General | LogStates | 1 | `state N (player)` lines | lines appear while fighting |
| Lethal | Enabled | 1 | damage scaling | - |
| Lethal | PlayerDamageMult | 3.0 | damage the player takes | you die in ~1/3 of the hits |
| Lethal | NPCDamageMult | 3.0 | damage NPCs take | guards die in ~1/3 of the hits |
| Lethal | RangedDamageMult | 2.0 | extra on ranged hits | `ranged=1 ... x6.00` |
| Lethal | NoPlayerRegen | 1 | no partial health refill | `blocked (regen)`, health stays down |
| Aggression | Enabled | 1 | - | - |
| Aggression | AttackDelayScale | 0.4 | wait before next NPC attack x | `attack delay ... (scale 0.40)` |
| Aggression | DecisionDelayScale | 0.5 | wait before next NPC decision x | - |
| Aggression | TotalMaxFighters / MaxFightersPlayerInner / MaxFightersNPCInner | 0 | ring caps, 0 = game value | more guards swing together |
| Aggression | NPCCombos | -1 | -1 keep, 0 off, 1 on | - |
| Parry | Enabled | 1 | counter only near the hit | early press -> hit lands |
| Parry | Window | 0.30 | seconds before impact accepted | `parry: ... COUNTER` only for late presses |
| Parry | LogOnly | 0 | log `parry:` lines only | - |
| Parry | MissLockout | 0.5 | after a missed press, presses ignored for N s | `parry locked out` while mashing |
| Parry | RangedWindow | 0.35 | **new**: event counters (shots) need a press at most N s old | `ranged counter denied ...` for an early press, `... allowed` for a late one |
| Block | Disable | 1 | no normal block, parry only | `block denied`, the hit lands |
| GuardBreak | Enabled | 1 | - | - |
| GuardBreak | Speed | 1.15 | guard break rate (190-197, 535) | `guard break (player) state 19x rate 1.00 -> 1.15` |
| GuardBreak | CounterBreakSpeed | 0 (= Speed) | counter follow-ups 285/286/297 | `counter break (player) state 297 ...` |
| GuardBreak | UseCounterAnim | 1 | normal break strike (192) plays the learned counter-break anim | `guard break anim swapped: move type T id A -> B` |
| GuardBreak | CounterAnimState | 297 | which learned anim (297 or 285; falls back to the other) | as above |
| Finishers | Enabled | 1 | - | - |
| Finishers | Speed | 1.15 | counter kill 283 + learned kill states | `finisher (player) state N rate 1.00 -> 1.15` |
| Finishers | SyncVictim | 1 | the finished guard plays at the same rate | `victim (npc) state N rate ...` right after |
| Finishers | ExtraStates | (empty) | **new**: more finisher state ids, comma separated | listed ids log `finisher (player)` |
| GuardDefense | Enabled | 1 | - | - |
| GuardDefense | DefenselessScale | 0.5 | guards' can't-defend time x | `npc defenceless X s -> Y s` |
| GuardDefense | LateComboBlock | 1 | any guard blocks your combo's late hits | `npc late-combo block: ...` |
| GuardDefense | BlockChance | 0.75 | chance per combo once the rule applies | `stats: npcBlock=x/y` |
| GuardDefense | BlockEarlier | 0 | start N hits earlier | - |
| ChainKills | Disable | 1 | no kill-streak chain kills | no instant next kill |
| DoubleCounters | Enabled / InitialEvery / Every | 1 / 0 / 0 | keep doubles; 0 = game values | double counters still happen |
| SlowMo | Disable / DisableKillCam | 1 / 1 | no slow-mo, no kill cam | `slow-mo blocked` |

Learned (`AC4Combat.learned.ini`, written by the ASI): `[CounterAnim] s297_tT / s285_tT` = anim id per move type,
`[KillCandidates] sN` = kill sightings, `[KillStates] sN=1` = finisher states in use. Delete a line to forget it.

## Test round for this build (do these in one session, then send `AC4Combat.log` + `AC4Combat.learned.ini`)
1. Load: `hook ok` for DefenceEval, StateEnter, AnimPlay, **EventCounter**, NpcDefenceless; `finisher states: 283 + N`. No `FAIL`.
2. Guard break (normal, no counter first): `guard break anim swapped` (needs a learned id for that weapon: do counter +
   break defence once with it first). Look: does the strike look like the counter version, does the guard react in sync?
3. Counter kill: `finisher (player) state 283` **and** `victim (npc) state N` lines; both bodies at the same speed.
4. Other kills, each 2-3 times: combo kill, kill right after a guard break, double counter, pistol counter, counter throw.
   PASS = `finisher candidate` then `finisher state learned: N`, and from then on `finisher (player) state N`.
   A kill type that never logs a candidate: send the log (its `state N (player)` lines name the state).
5. Shots: let a gunner aim at you; press counter early (as he raises the gun) once, late (just before the shot) once.
   PASS = early -> `ranged counter denied` and you are shot; late -> `ranged counter: ... allowed`. No such lines at all =
   shots don't go through this path (send the log).
6. `stats:` line: `finVictim`, `animSwap`, `killLearned`, `ranged=ok/denied` are no longer 0 after the above.
