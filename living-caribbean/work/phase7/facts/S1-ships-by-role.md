# S1. Ships by role at sea (nation first, then merchant / fight / derelict / removal)

AC4BFSP.exe sha256 `bc11ad79...`, base 0x400000. Tags: **LIVE** = seen in a run (evidence named), **STATIC** = code read only,
**UNKNOWN** = not established. No game was started for this card. None of the new recipes below has been run.
All calls: game main thread (our Human-update tick). "thiscall(ecx=x; a, b)" = callee pops. gcl = GcLShip, ent = ship entity.

## 0. Verdict

| Want | Works on paper | Best route | Proven |
|---|---|---|---|
| Spain / Britain ship near player | yes | tag swap on a hunter wave (have it), **new: bind by hunter record, then check the faction handle** | tag, class, bind LIVE; record + faction check STATIC |
| Pirate ship | partly | navy hull; optional faction handle swap. Pirate brig tag BE1F36A1 only as a try | brig bound LIVE; pirate look never seen; faction swap STATIC |
| 1 neutral that sails, no attack | yes | wave ship + target-filter refusal + stand-down order + navigation | filter refusal LIVE in the co-op mod (on a different ship setup); rest STATIC |
| 2 two sides that fight | yes, if the two factions are enemies | one British + one Spanish wave ship + engine's own "force naval fight" sequence | STATIC; hostility of the two sides UNKNOWN |
| 3 lone still ship | yes | role 1 without navigation, sail step 0, hull lowered | hull setter LIVE; rest STATIC |
| 4 removal | yes for our wave ships | `0x0079B920(req, 4)` from the hunter record | STATIC (it is the engine's own path for these ships) |

Hard limits shared by all wave ships (STATIC unless noted): wanted level >= 1 at the call; at most 4 active hunters
(u16 M+0x106); naval budget check 0x01944CD0; build ring 650 to 750 m from the player (floats 0x025EE3E0, 0x026924C4; LIVE
bind distances 695 to 774 m); one ship per wave at level 1, so ships arrive one gap apart
(LIVE: first bind 19.4 s, then 34.6 / 49.7 / 65.1 s at a 15 s gap). No wave while the player's state gate at 0x013CE1AB refuses.

## 1. Chosen nation, reliable (priority)

### 1.1 What we have
Detour 0x012FBD20 (thiscall(ecx=params; srcArray), ret 4), acting only for return address 0x013CE410; `Fleet_TakeSwap` gives a one-tag array.

| Class | British tag | Spanish tag |
|---|---|---|
| gunboat 1 | DC76279E | 5FC3EDD5 |
| schooner 2 | B25B2DEE | 31EEE7A5 |
| brig 3 | 27A5D3B8 | A41019F3 |
| frigate 4 | CFEA2658 | 4C5FEC13 |
| man o' war | BA664064 | 39D38A2F |

LIVE: all ten launch as placed ships (`ac4map\docs\evidence\life-and-ships-in-game-2026-12-16.md`). As waves: British frigate + 3 brigs
4 of 4 bound (`work\phase7\krys-session\oracle-journal.jsonl` 13:50 to 13:51), Spanish gunboat 1 of 1 (`krys-session2`, 15:48).
**Gap in our code:** the bind tests only class, order and < 2500 m (`native_fleet.cpp` 522 to 544). In those same runs 12 foreign ships of class
1 to 4 came into view, so a foreign ship of the right class can be bound, and the nation is never read.

### 1.2 Fix A: bind from the hunter record, not from "new ship of that class" (STATIC)
`M = Hunt_FreshM()` (`N=[0x04DECBE0]`, `M=[N+0x0C]`, checks `[M+0x10C]==N`).

| Where | What |
|---|---|
| M+0x100 | data: array of **pointers** to records |
| M+0x106 | u16 count |
| rec+0x00 | request |
| rec+0x04 | entity |
| rec+0x08 | wanted level at build |
| rec+0x14 | byte, 1 = already stood down |
| gcl+0x3A1 | byte, 1 = built as a hunter |

Written only when the ship is really built, by 0x013CCA00 (slot 4 of owner vtable 0x026BBE08, ecx = M+0x5C, args (request, ent), ret 8).
Removed by 0x013BAFF0 (owner slots 5 to 8). So: each tick compare the records with the last list; a new record after our n-th swap is our n-th ship.
Never keep a rec or request pointer between ticks: look it up again by entity.

### 1.3 Fix B: read the nation of the built ship (STATIC)
```
comp = 0x005200C0(ecx=ent; [0x028BD6EC])        // thiscall, ret 4; the call passes the VALUE returned by 0x010A9E80
h    = *(uint32*)(comp+0x80)                    // handle cell {obj, strong@+4, valid@+8}
fac  = (int(h[2])>>31) & h[0]                   // Faction*, name char* at fac+8, allies fac+0x0C, enemies fac+0x14
```
`[0x04DE6D48]+0x398` and `+0x39C` hold two faction handles; 0x014EF290 compares exactly this ship handle with them and counts sunk ships
per class 1,2,3,4,6 under two different sets of statistics (682..686, 687..691). So these are the two ship nations the game counts.
Which one is Spain is UNKNOWN from code: read the name at fac+8 once, or take it from the first ship built from a Spanish tag.
A ship is accepted when class **and** faction match; otherwise log `nation_mismatch` and do not bind.

### 1.4 Pirate
- Only one pirate hull tag has been tried in a wave: BE1F36A1, bound LIVE as class 3 in N19-F4; its look is unproven (`HANDOFF-2026-12-22.md`).
- Faction-less tags NAV_BRG_Rank02 / NAV_SCH_Rank02 are repainted British or Spanish by cell rules; do not use them.
- "Pirate" by behaviour: keep the navy hull and swap the faction handle the way ActionFactionSet does (0x01CA9C40):
  `0x01B03C50(ecx=comp; &handleCell)` (thiscall, ret 4, counts references itself). It changes who shoots whom, not the paint.
  Source handle: copied from another live ship's comp+0x80. A handle for a pirate ship faction: UNKNOWN. METHOD: search of the decompiled text
  for `dword_4DE6D48 + 920/924/928/932`. COVERED: AC4BFSP only. NAMES: those four offsets. Not a proof of absence.

## 2. The hostility levers

| Lever | Address | Effect | Proof |
|---|---|---|---|
| AI target filter | 0x01232260 thiscall(ecx=gcl self; mgr, candidate ent, char* out, settings, playerShip), ret 0x14, prologue `53 8B DC 83 EC 08 83 E4 F0` | return 0 = this candidate is never taken and a held one is dropped | **LIVE** as a detour: AI hits on one refused ship 13.94/min -> 0.00/min (`D:\AC4-SDK\docs\v2\evidence\features-2026-12-01.md`, S-ghostneutral run 6) |
| target picker | 0x012323D0, sole caller of the filter; loops the manager list +0x3E8, stride 0xD0, u16 count +0x3EE | writes gcl+0x544 (current), +0x8D8, +0x8DC | STATIC, offsets LIVE (same file) |
| set target | 0x012212D0 thiscall(ecx=gcl; handleCell**, char notify), ret 8 | gcl+0x8DC = target, timer +0x930 | STATIC |
| faction test | 0x011BBEF0 cdecl(candidate, self) | self's faction is in candidate's enemy list | STATIC |

Two facts that decide the design (STATIC, in 0x01232260):
1. The player's ship **skips the enemy test**. A ship of a neutral faction can still target the player; only "same or allied" or our refusal stops it.
   So a faction swap alone does not make a merchant.
2. Any other ship is a target only if the factions are enemies. Ships of enemy factions in range pick each other without help.

Detour rule: table ent -> policy. PEACEFUL self: return 0 always. FIGHTER self with playerShip as candidate: return 0. Everything else: original.
Compare pointers only, take no lock. Clear an entry when the ship leaves the naval list (addresses are reused).
Not covered by the filter: a target set directly. 0x012295A0 (ship hit by a non-ally) calls 0x012212D0; the picker then re-checks it through the filter.

## 3. Role 1: neutral merchant / convoy

The game's own "hunters leave the player alone" path is 0x013CE970 -> 0x013CCD90. Recipe, once per ship, on the tick after the record appears:
```
rec = record of ent; gcl = 0x00FB3220(ent, 0)                         // cdecl
0. policy[ent] = PEACEFUL                                             // before anything else
1. ev = 0x010828B0()                                                  // NavalOrderEvent
   0x011B0280(ecx=ev; ent+0xC8)                                       // ev+0x30 = this ship
   *(int*)(ev+0x34) = 24;  *(int*)(ev+0x90) = 4                       // 3 = chase, 4 = stop chase
   0x00649FE0(ecx=ev; 0x0128C950())                                   // post
2. 0x00FABF90(ent+0xC8, 0)                                            // cdecl, same call the engine makes here (map icon)
3. 0x013CCD90(ecx=M; rec)                                             // thiscall ret 4: navigation mode 8, sets rec+0x14 = 1
4. 0x01220B40(ecx=gcl; 2)                                             // sail step 0..3
```
- Step 3 refuses a crippled ship (vt+0x198), one with gcl+0x5CE set, or one already stood down. It ends with sail step 0 when hull > 70 %,
  which is why step 4 follows. Whether mode 8 then keeps a useful course is UNKNOWN; the mode names were not decoded.
- 0x013CCD90 does nothing for a record with rec+0x14 = 1. After a boarding 0x013CE970 can post order 24 with 3 (chase again) to the hunters.
  Our PEACEFUL entry still makes the filter refuse then.
- Convoy = 2 to 4 waves with the same policy; the ships do not keep formation by themselves (UNKNOWN if they do).
- Cost: it needs wanted >= 1 for the call and uses the 4 hunter slots. Lower wanted by 1 (0x013989B0 cdecl(1, player)) after the bind: that path
  changes the level only (0x01271AF0 -> 0x013CA0A0). The setter 0x013CA0D0(level 0, 1, x, flag 1) **does** unspawn every hunter; do not use it.
- Do not clear gcl+0x3A1: 0x01207010 reads it for the map marker only, no targeting reader was seen in the functions read.

**Fallback:** adopt a ship that is already there. Ambient class 1 to 2 ships sail near the player in every logged session
(`fleet_other_ship`, 313 to 1212 m). Choose one with the wanted nation (1.3), set PEACEFUL, give it a name tag. No spawn, no wanted level. Safest version.

**Test R1:** call one British schooner, apply 1 to 4, stay 300 to 700 m away for 180 s without firing. PASS: record bound <= 40 s; faction = British;
gcl+0x544 never holds the player's handle after step 0; player hull unchanged; ship moves >= 200 m; no crash. Control: same call without
steps 0 to 4 must show the player's handle at +0x544.

## 4. Role 2: two sides that fight

Order: queue British A, then Spanish B (two waves, >= 15 s apart). For each: policy = FIGHTER (refuses only the player), then order 24 / 4
(role 1 steps 1 and 2; **not** step 3). When both are bound, the sequence of ActionForceNavalFight (0x011DBFF0), once per direction, self S and target T:
```
ai = 0x006F5F70(S)                                                    // cdecl; skip if 0
p  = 16-aligned buffer 0xD0; 0x01A297D0(ecx=p)                        // ShipNavigationAIParams
*(int*)(p+0x24) = 5;  0x012C68C0(ecx=p; T+0xC8)                       // mode 5, target handle at p+0xBC
m = 0x00A085B0(0x1D0, 0x10, [0x04DD5EE0]); m = 0x004061F0(0x1D0, 0x10, m)   // cdecl both
nav = 0x01218DA0(ecx=m); 0x0120F110(ecx=nav; p)                       // copies p to nav+0xF0
0x01237DE0(nav, S, 0x0100F8E0(ecx=ai) & 0xFF)                         // cdecl
nav->vt[13]()                                                         // +0x34
0x012212D0(ecx=0x00FB3220(S,0); T+0xC8, 1)                            // set target
0x01A1BB60(ecx=p)                                                     // release p
```
- The engine action skips step "nav" when a state bit of the AI is set and its own force byte (+0x24) is 0. Copy that test or accept the difference.
- The target survives only while the filter accepts it. **Precondition: 0x011BBEF0(T, S) != 0 and 0x011BBEF0(S, T) != 0.** Log both before the test.
  British against Spanish: UNKNOWN (the lists are data). If 0: a detour that returns 1 for the pair (and sets *out = 1, inside a range we choose)
  gets past the filter; whether the gun code re-tests hostility is UNKNOWN.
- Picker off: player farther than settings+0x30 (if byte +0x34) or [gcl+0x578]+0x780. Stay inside about 1000 m; the exact number is data, not read.

**Fallback:** put the FIGHTER policy on two hostile ships already in range; the picker needs no push. Or stage it: hull steps with 0x01225A10 (LIVE setter), no gunfire.

**Test R2:** A + B bound, sequence applied, player 500 to 900 m away, no fire, 180 s. PASS: gcl(A)+0x544 = B and gcl(B)+0x544 = A for >= 30 s;
both hulls fall by > 5 % with attacker handle gcl+0x5D0 = the other ship; player hull unchanged. Fail early if either 0x011BBEF0 is 0.

## 5. Role 3: lone still ship (derelict)

```
policy = PEACEFUL; role 1 steps 1, 2, 3          // step 3 already ends with sail step 0 when hull > 70 %
0x01220B40(ecx=gcl; 0)                           // force it anyway; repeat each second if gcl+0xCC != 0
0x01225A10(ecx=gcl; max * 0.75)                  // thiscall, float; max = gcl+0xB4, hull = gcl+0xD0
```
- Stay above the disable threshold: at hull <= max x a data factor the setter sends the cripple event [0x04DEAD5C] when the attacker is the
  player's side, and at 0 the sink event [0x04DEADE0] (LIVE for both blows, `work\phase7\N20-living-sea-v7.md`). First hit from us: do it before any shot.
- Crippled variant: a truly disabled ship can be boarded, but 0x01205280 sinks it once the player is > 1000 m away. Good for "come at once", bad for "found later".
- Does it drift, and does the crew stay visible? UNKNOWN. Removing the crew was not looked for.
- Models Abandoned_Brig / Abandoned_Frigate: LIVE only as **placed** ships (data packs, own maps). In a wave: UNKNOWN; tags missing from the
  world's list launch nothing (LIVE, Map Studio).

**Fallback:** an existing ambient ship with PEACEFUL + sail step 0, or a placed wreck in the data pack at a fixed spot.

**Test R3:** one Spanish brig as above, player circles at 200 m for 120 s. PASS: moves < 30 m in the last 60 s; gcl+0x544 null; player hull unchanged;
hull stays at 75 % +- 1; then sail 1200 m off and back: still there or cleanly gone, no crash.

## 6. Role 4: remove a ship we caused

| Ship | Call | Source |
|---|---|---|
| our wave ship | find rec by entity, `0x0079B920(ecx=rec->req; 4)` thiscall ret 4 | same call for every record in 0x013CA0D0 (wanted set to 0) and for a sunk hunter in 0x013CCEE0 |
| any other spawned ship | `mgr=[[ent+0xE8]+0x60]`; `req=0x0048C770(ecx=mgr; ent)`; if `0x0133FAA0(ent)==0` then `0x0079BA20(ecx=req)` | ActionUnspawn 0x013E33D0; not for ambient ships unless needed |

Order: 1) refuse if it is being boarded, crippled next to the player, or the player's current ship; 2) clear our name tag, policy and slot;
3) look the record up again; 4) call once; 5) touch nothing of ent afterwards. The owner callback 0x013BAFF0 frees the record.
Do it out of view (> 1000 m or behind) so it does not vanish on screen. Never write M+0x100 / M+0x106 ourselves.
**Fallback:** sink it: hull 0 twice (LIVE), or leave it; the unload distance for wave ships is UNKNOWN (ambient ships: 973 to 997 m, LIVE,
`D:\AC4-SDK\docs\v2\re\ship-population.md`).

**Test R4:** bind one ship, remove it at > 900 m. PASS: record gone and M+0x106 down by 1 within 5 s; entity out of the naval list; a new wave
binds again; 5 repeats, no crash.

## 7. Build order
1. 1.2 + 1.3 (reads only, no new hook): log record, faction pointer, name, and 0x011BBEF0 for each pair of ships in view. This also answers the
   Spain/Britain names and whether the two sides are enemies.
2. Detour 0x01232260 with the policy table (default empty = original behaviour).
3. R1, R4, R3, then R2.

## 8. Not used, not settled
- Direct request with our own owner: worked LIVE in the co-op mod (T8 9 ships, T15 4 of 4; `D:\AC4-SDK\docs\evidence\spawn-lib-2026-11-28.md`), needs a private
  owner and destructor hooks and had crashes A to J. It would remove the wanted-level need. Keep for later.
- Crowd herder batch 0x01978B50 / picker 0x01978790: takes its templates from game lists; calling it with our choice UNKNOWN.
- NavalConvoyManager (vt 0x0268CDD8), GclNavalWorldScenario (vt 0x026D4070): only constructor/destructor read. Whether they can be started with chosen ships: UNKNOWN.
- Navigation modes seen: 3 default, 5 fight a target, 8 stand-down, 9 special. Others and exact motion: UNKNOWN.
- AC4BFMP.exe was not checked for any statement here.
