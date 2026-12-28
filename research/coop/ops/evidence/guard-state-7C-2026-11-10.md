# Guard engagement state: behaviour component `+0x7C` — live differential, 2026-11-10

Status: **PARTIAL — 4->8 reproduced on 3 guards; 8->4 (and any search value) NOT yet observed.** Answers part of
X1 (FEATURE-PLAN-2026-11-10) and is the first live field for STATUS-TRUTH §2 row 7 ("no alert field", FRAGILE).

```
BINARY : AC4BFSP.exe pin exe bc11ad79…, mod pin cddbc41 (63C8AE7C…), host A, pid 21712, world 0x26375360
METHOD : entdiff.py snap (entity + 18 components + 1-level pointees) of one guard in labelled states;
         memdiff.py watch on the candidate address; guardwatch.py (re-walks World+0x80 entity list every tick,
         follows every kind-2 fighter body <=35 m by entity, logs changes of u16 +0x7C / u16 +0x7E of the
         component whose vtable is 0x026E34D8)
COVERED: 1 guard by snapshot diff (3 snaps: unaware, fight, fight); 1 guard by 420 s address watch (fight -> death);
         up to 18 guards over 167 s by guardwatch (one fight start). Single machine, solo, one world.
NAMES  : the component class for vtable 0x026E34D8 is not in class-info-map.tsv (printed as vt026E34D8; same vt
         as the mod's "bhv" / BhvGenericNPC in [Arch] lines). No conclusion rests on a name.
RAW    : ops/evidence/RUN-2026-11-10-X1/ (g2-s1..s3 snaps, g2-diff-*.txt, watch-7C.txt, watch2-7C.txt, guardwatch-1.txt)
```

## Observations

| # | observation | source |
|---|---|---|
| 1 | Snapshot diff unaware vs fight vs fight: in component `vt026E34D8` the only small-integer word that changed label-consistently is `+0x7C`: **4 -> 8 -> 8** | `g2-diff-1v2v3.txt` |
| 2 | Same guard, address watch over its fight: `+0x7C` u16 = **8 for 176 s**; `+0x7E` u16 pulses 1 for one sample 4 times; at ~181 s (counter-kill) the component is freed and the memory reused | `watch-7C.txt` |
| 3 | 5 other calm guards read **4** | point read before `watch2` |
| 4 | guardwatch: every in-range fighter body reads 4 for 60 s; at 60.22 s the **two guards you engaged switch 4->8 in the same tick** (1.9 m, 2.6 m); uninvolved guards stay 4 | `guardwatch-1.txt` |
| 5 | Newly streamed-in bodies show `0 -> 4` within a tick or two: 0 = behaviour not initialised yet | `guardwatch-1.txt` |
| 6 | `+0x7E` pulses (1 or 2, ~0.3 s) occur on calm guards at 20-33 m too: **not** a detection signal on this evidence | `guardwatch-1.txt` |
| 7 | Approaching a calm guard 12 m -> 5 m: `+0x7C` stays 4. **No third value seen for "noticed, not fighting"** | `guardwatch-1.txt` |

## Not established

- **8 -> 4.** No engaged guard was observed returning: one died (counter-kill), two left the 35 m tracking radius /
  the entity list while still 8. Whether the end of a conflict passes through a search value is unknown.
- What 4 and 8 *are* (behaviour context id? an engagement enum?). Writer not looked up yet (static: `xrefs` to
  writes of `[reg+7Ch]` inside the `vt026E34D8` class methods - RULES-RE 3 encoding families apply).
- Whether a puppet in view moves the same field (F7/X2).

## Update (same session): `+0x7C` LATCHES — it is not the alert state

guardwatch `--radius 120` (`guardwatch-2.txt`): engaged guard `426E65B0` 4->8 at 45.9 s; a second guard `28D99850`
4->**12** at 64.7 s (joined the conflict, not fighting the player directly). The user then fully escaped (HUD calm,
confirmed by the user) and both values **stayed 8 and 12** for minutes. Bodies 40-50 m away go 4->0 (behaviour
inactive at distance). So `+0x7C` is a sticky engagement marker (0 inactive, 4 never engaged, 8 engaged the player,
12 joined) — useful as "this guard has been in a fight", **not** as an alert mirror. Bitflags (12 = 4|8) vs enum*4 open.

## 8-snapshot protocol on one guard (`g3-s1..s8`, calm,calm,fight,fight,search,search,calm,calm)

Label-consistent words: 4,270 (calm/fight/search only) -> **460** once the calm-again pair was added. State-shaped:

| address | how it was reached | calm | fight | search | calm2 | ownership |
|---|---|---|---|---|---|---|
| `3E5D04E8` | `SoundBank(c12)+0x120 -> +0x68` | 0 | 1 | 2 | 0 | **UNKNOWN** - SoundBankEntityComponent is 0x28 B (desc+0x18), so +0x120 was a neighbour block |
| `3F9C36F0` | `Ragdoll(c16, 0x200 B)+0x2B0` and 6 other paths | 0 | 14 | 14 | 0 (live reset at watch +30 s) | **UNKNOWN** - past the end of RagdollComponent |
| `28D90764` | behaviour `vt026E34D8` +0x104 (size unknown) | 0 | 1 | 1 | 0 (cleared before the line above) | plausible, but other guards hold float-like values there |
| `3092A4B0` | `Biped(c15)+0x2C4 -> +0x90` | 3 | 13 | 3 | 3 | fight-only; Biped is 0x5F0 so +0x2C4 is in-object |

**Method defect found and fixed:** `entdiff.py` read every component as 0x400 bytes. Real sizes (class descriptor
`+0x18`, read live): SoundBankEntityComponent 0x28, Visual 0x24, Ragdoll 0x200, Action 0x290, Skeleton 0x340,
Biped 0x5F0, EagleVision 0x118, Sound 0x140. The tool now uses descriptor sizes and flags unknown classes `?size`.
**Every candidate reached through an over-read is UNPROVEN until re-found with the fixed tool.** The 0/1/2/0 enum is
real memory behaving like an alert enum; whose memory it is, is the open question.

## Re-run with the fixed tool (`RUN-2026-11-10-X1b/`, calm,calm,fight,fight; guard died before search)

In-object reads only (descriptor sizes), 451 label-consistent words. Result:

**`CharacterAI + 0xA0` (u32) — 0 calm, 14 fight, 14 search, 0 after the conflict.**

- Ownership chain, all in-object: behaviour component (`vt 0x026E34D8`) `+0x1C` == `+0x9C` == `+0xAC` -> sub-object
  with vtable `0x026D3CD8` = **`CharacterAI`** (class map; desc `0x0299C260`, size **0xC8** read live at desc+0x18,
  so `+0xA0` is inside it). `0x026D3CD8` is the vtable CLAIMS C8 records as shared by every human NPC.
- The three pointers are equal on **9/9** live guard bodies; `CharacterAI+0xA0` is **0 on 9/9** calm guards.
- Run 1 (over-read path, same address `3F9C36F0`): 0 / 14 / 14 / 0 with the reset seen live ~30 s after search ended.
  Run 2 (in-object path): 0 -> 14 on entering the fight. Two independent runs agree.
- Meaning UNPROVEN: 14 = 0b1110 could be flags or a level. It separates "in conflict" (fight or search) from calm,
  which is what an alert mirror needs; it does **not** separate fight from search (14 in both).

Dropped: `bhv+0x104` (0/1/1/0 on the test guard) holds unrelated float-like values on 8/9 other calm guards — not a flag.
Still unowned: the 0/1/2/0 enum at `3E5D04E8` (only ever reached through an over-read).

## Static pass on `CharacterAI` (IDA, AC4BFSP md5 2058342866688f78…, DB discarded)

- vtable `0x026D3CD8`: **17 slots** (slot 17 = 0, end). Vtable referenced by exactly 2 functions: `sub_154D210`
  (destructor - restores the vtable, releases `+0xC4`, `+0xB0`, `+0xA8`) and `sub_1556590` (constructor side).
- **slot 2 `0x15311F0` = deserialize**: reads two dwords from the stream cursor `*(a2+20)` into `+0x9C` and **`+0xA0`**,
  then `+0xA4` via `sub_9FDBB0`. So `+0xA0` is a **serialized property** of CharacterAI (its value at load).
- **slot 3 `0x1531270` = clone**: `sub_A38120(class off_2994EE8)` then copies `+0x9C`, **`+0xA0`**, `+0xA4`, `+0xB8`, `+0xBC`.
- slot 16 `0x155FA00` (0x789 B, the only large method) contains **no** `+0xA0` access (pattern sweep).
- Consequence: the runtime 0 -> 14 -> 0 writer is **not a CharacterAI virtual method**. It is non-virtual code that
  holds a CharacterAI pointer (e.g. via behaviour `+0x1C`). COVERED: all 17 slots, decompiled text matched for
  `+ 160)`, `+ 0xA0)`, `[160]` and dword-index `+ 40) =/|=/&=`. NOT COVERED: non-virtual callers; byte/word-width
  writes (`+ 160` as `_BYTE`/`_WORD` would still match `+ 160)`); writes through a register already offset by +0xA0
  (RULES-RE 3: `lea r,[r+0A0h]` family) - UNPROVEN that no such writer exists inside the vtable.

## IDA sweep: the writer of `CharacterAI+0xA0` — FOUND (static), 2026-11-10

```
METHOD : ida_batch dispsweep disp=0xA0 over ALL functions (131,645 functions, 7,878,925 instructions, 109 s):
         2,568 hits = 1,150 writes + 1,418 lea. Families: mov/or/and/xor/add/sub/adc/sbb/inc/dec/not/neg/xchg/
         cmpxchg/xadd/setcc/movss/movd [r+0A0h] and lea r,[r+0A0h]. NOT covered: arithmetic-derived bases, rep stos/movs,
         code outside function boundaries. Then grepdecomp of the 8 register-writers in the AI band 0x1520000-0x1570000.
COVERED: AC4BFSP only (md5 2058342866688f78…). AC4BFMP not searched.
```

- **No instruction anywhere writes the immediate 14 to `[r+0A0h]`.** The value is data.
- **`sub_154D2E0` = push(v)** on a CharacterAI: old `+0xA0` saved into the array at `+0xA8` (u16 count `+0xAE`), then
  `+0xA0 = v`. **`sub_154D370` = pop(v)**: if top == v, top = previous entry, count-1; otherwise remove v mid-stack.
  The CharacterAI destructor (`sub_154D210`) frees exactly that array (`+0xA8`, flags `+0xAC`). => `+0xA0` is the **top
  of a per-AI stack**; 0 = empty.
- **Push site `sub_15A1FA0(params)`**: pushes `*(params+40)`; sets bit **0x10** on the caller's byte `+0xA8` if
  `sub_13AEBB0(params)` (= "params IS-A class at `*(0x2A42098)` = 0x02A48FA8") else bit **0x20**.
  `0x02A48FA8` is **`PushExclusiveReactionParams`** (class map, vtable `0x0270B0F8`).
- **Pop site `sub_15A2010(params)`**: same test, pops `*(params+40)` (unless `params+65`), clears the matching bit.
- Push is reached from activity **enter** functions `sub_15ADE70` / `sub_15ADFC0` (they also bind `this+132 = this+136`,
  create the activity object, `sub_A014A0(this, dword_4E061B0)` event); pop from **exit** `sub_15A7BC0` / `sub_15A7C40`.

**Meaning:** `CharacterAI+0xA0` = the **reaction value currently pushed** by the NPC's reaction activity (14 for the
conflict reaction observed live), with exclusive (0x10) vs non-exclusive (0x20) reactions told apart by the params class.
Fight vs search is therefore **not** in this stack top: both run under the same pushed reaction. The discriminator
should be the active activity object at `activityOwner+132` (its class / its params) — readable live.

## Next

1. Live: read the activity owner's `+132` object (vtable -> class) for one guard in calm/fight/search - names the
   reaction activity (fight vs search) directly. Needs the path guard -> activity owner (static: callers of
   `sub_15B37E0` / `sub_15B6CD0`).
2. Find the writer (DONE above via sweep; watchpoint no longer needed for this field): either (a) an IDA sweep for `[reg+0A0h]` stores in functions that also read `[reg+1Ch]` of a
   `vt 0x026E34D8` object, or (b) a **data watchpoint** (debug register on the live address `CharacterAI+0xA0`) that
   reports the writing EIP on the next fight - one fight, exact answer, but attaches a debugger to the game.
2. Search-vs-fight discriminator: snapshot `CharacterAI` (0xC8) itself in calm/fight/search/calm - the enum may live in it.
2. Static: writers of `CharacterAI+0xA0` (vtable `0x026D3CD8` methods) and the constant 14.
3. Repeat the 8-snapshot protocol with the fixed `entdiff.py` (in-object only, `--deep 1` from in-object pointers only).
2. For `3E5D04E8` / `3F9C36F0`: find the owning allocation (heap block header / the object whose vtable precedes them)
   and whether every guard has one, or it is one shared (world/music) object.
3. Static: who writes `vt026E34D8 +0x7C` and with which constants.
