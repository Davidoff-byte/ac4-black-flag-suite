# Combat counter / block sync: R-104 + R-105 closed, co-op design (static, 2026-11-27)

AC4BFSP.exe, image base 0x400000, x86. IDA 9.3 headless through the `ida` MCP. **SP session `76541c37`** (a private
copy of `AC4BFSP.exe.i64`; nothing renamed or defined there). **MP session `a779cbe8`** (shared, read only).
**Static only.** No game run and no `src\` change. "VERIFIED" means read in the idb by decompile, disasm, xrefs or
bytes in this session, with the address given. Anything else is labelled **UNVERIFIED** or **LEAD**.
Inputs I re-read: `guard-ai/brain-command-surface.md`, `x360-mp-2014-pdb.md`,
`ref/AC4Coop-sail/docs/evidence/{player-damage-path,attack-forward}-2026-11-16.md`,
`ref/AC4Coop-sail/src/{player_damage_probe.cpp,phase1.cpp (AttackForward block 10560-10711),attack_forward.h,peer_clock.h}`,
and `COMBAT-RE.md:31`.

---

## 0. Corrections to earlier docs (read these first)

| earlier claim | correction | evidence |
|---|---|---|
| `player-damage-path` Q1 row 1: if a listener exists, the event "is queued on global `dword_2ABEAC4`" | **Events are delivered synchronously.** `sub_64D8C0`: `64d8e4 mov ecx, dword_2ABEAC4 / 64d8ea push edi (listener) / 64d8eb push esi (event) / 64d8ec call sub_423C10`. `sub_423C10`: `423c13 mov eax,[ebp+arg_0] / 423c16 mov ecx,[ebp+arg_4] / 423c19 push 1 / 423c1b push eax / 423c1c call sub_796470`. This overwrites ecx with the listener. `sub_796470(listener, event, 1)` walks the event's class chain and calls each handler inline: `(*(v32)+4)(v32, a2)` and the loop `(*(*v21)+4)(*v21, a2)`. | disasm 0x64D8C0, 0x423C10; decompile 0x796470 |
| `attack-forward` "Not done": the second event `sub_18DA720` posts "when fde+0x90 != 0" | That second event is the **defender's answer**, the `FightDamageResponseEvent`. Delivery is synchronous, so `fde+0x90` already holds the victim's response type when `sub_18DA720` tests it right after the post. | §1.5 |
| Dispatch premise: on the host, the counter decision "runs against an empty defender" (the puppet) | It does **not run at all**. The puppet's FDEs find no fight listener: `player_damage_probe.cpp:212-214` ("the puppet has no fight / health services ... probe runs 25140 / 19900: 0 fight-interactions, 0 DamageEvents for the puppet vs 1:1 for the player"). This is a code-comment record of live runs; I did not re-run it. With no handler, `fde+0x90` stays 0 (ctor default, §1.5), and **the host guard never receives a response.** | §2 |

---

## 1. R-104 / R-105: how a guard's attack on the player is countered, blocked or parried

### 1.1 Call chain (all VERIFIED)

```
guard attack poster  sub_16551A0 (4 callers: 0x10EC410, 0x10EC463 in sub_10EBD80; 0x168D0C5, 0x168D0FE in sub_168D060)
  fde = sub_10EFC30()                        // 0x170 B, ctor 0x18C9470 (vt 0x2700720), response sub-object at +0x70 (§1.5)
  sub_18BD690(fde, type, desc+0x3C, ...)     // type = 0 | 1 (desc+0x45) | 26 (desc+0x46); +0x58 = attacker handle
  copies desc -> fde: +0x60, +0x146/+0x147, +0x110, +0x142 (desc+0x47), +0x143 (desc+0x49), +0x144 (desc+0x4A),
                      +0x145 (desc+0x22), +0x149 (desc+0x23), +0x14A (computed, see below), ...
  fde+0x54 = (a7 == 0)                       // 0 = WARNING (attack anticipation), 1 = HIT
  sub_18DA720(fde, victim, desc+0x10 = attacker)
     sub_64D8C0(fde, victim)    -> synchronous (§0)
     if (fde+0x90 != 0) { e = sub_18480F0(); e[2] = fde+0x54; e[3] = fde+0x70; sub_64D8C0(e, attacker); }  // 0x18DA720
victim: CSHumanFightInteractions vt 0x26F8DF8 slot 18 = sub_186B370
     fde+0x54 == 0 -> sub_185DA80(fde)       (WARNING / defence)
     fde+0x54 == 1 -> sub_18644D0(this, fde) (HIT resolution; not re-read here, see player-damage-path Q1 row 3)
```

### 1.2 Warning phase: `sub_185DA80` (VERIFIED, decompile)
1. Writes the victim's handle (`entity+0xC8`, refcounted) into **`fde+0xA4`** (`_InterlockedExchange(a2+164, v4)` at
   0x185DACA). This is the "who defended" handle inside the response.
2. Looks up `ai = *(*(this+0x74)+0x24)`, then `c78 = ai->vt[18](78)`, then
   `if (c78->vt[11](fde)) return c78->vt[12](fde);` (0x185DB9C..0x185DBC0).
3. Otherwise, if `fde+0x20 ∉ {5,6,7,8}` and `!fde+0x144`: `c78->vt[5](fde)`, then `c78->vt[6](fde)` (0x185DBC5..0x185DBFF).
4. If `fde+0x143 || fde+0x144`, it posts a further event built by `sub_18482D0` to the victim (0x185DC0A..0x185DCA6). Its
   meaning is **UNVERIFIED**.

**Interface 78 is the HumanGround sub-object at +0x1C.** In HumanGround `QueryInterface` (`sub_1CB8EB0`, context vt
0x026E8AE8 slot 8): `case 78: case 96: result = this + 28;`. In ctor `sub_16D8690`: `*(this + 7) = off_26E7D40`. The vtable
0x26E7D40 (29 slots, read with `get_bytes`) has:

| slot | VA | body |
|---|---|---|
| 5 (vt+20) Can | `sub_1D275D0` | `return sub_1CF5840(fde) == 2` |
| 6 (vt+24) Do | `sub_1D7A3C0` | `return sub_1D66930(fde)` |
| **11 (vt+44) Can** | `sub_1D5E480` | `return sub_1D5CF90(fde) == 2` |
| **12 (vt+48) Do** | `sub_1D7A600` | `return sub_1D66BA0(fde)` |

These are Ground-statechart event dispatchers (the same shape as the IHG "G" slots). They switch on the active path
(`*(helper+0x118)` u16 words: +4 = level 2, +6 = level 3, +8 = level 4, +0xA = level 5), run the guard predicate of
the matching transition, and fire that transition through `sub_15DFE50(helper+0x100, &node)`. Its callback is
`helper+0x120`. The interface name for 78 is **UNVERIFIED** (MP has IHumanDamage as a base of IHumanGround; the PC id
has no symbol).

### 1.3 The defence decision: `sub_184C9D0(fde)` (VERIFIED, decompile; `ecx` = the victim's combat object, 0xEF0)
In fight path 163 → 166 → 167 (node **467**) and in most attack sub-states (nodes 486/488/497/505/517/528/537/548/555/
567/578/579/581/583/606/618/623/624/628/638/641/670/674/718/724/748/760), slot 11's predicate is `sub_18584A0` =
`sub_184C9D0`. Plain path 163 uses `sub_184FCA0` (node 434), which calls `sub_184C9D0` only for victims with
`(entity+0x9C & 7) == 2` and `fde+0x143` set. Return 2 = take the transition, 3 = refuse, 1 = not handled.

The **player** branch is `sub_169F240(*this) != 0`, defined as `(victim+0x9C & 7) == 1 ? sub_5220D0(victim) : 0`
(decompile 0x169F240):
```c
v32 = intent[0xB28] || sub_17FCAD0(this);         // 0x184C9D0 head; intent = sub_1D42020(combat) (0xC60 block)
...
if (v32 && (!sub_17FCA40(fde) || combat[0x1D8] || isPlayer || (!isPlayer && *(this[2]+232)==1))) return 2;
if (!sub_54D4D0() || !byte_2AC07E0 || HandleContainer_GetObjectID(sub_54D4D0()) != 1384605544) return 3;  // global override, UNVERIFIED meaning
```
`sub_17FCA40(fde)` = `fde+0x20 == 1 && fde+0x10 != 0`. Before the player branch there are early refusals:
`sub_19891D0(victim)`, `fde+0x143` set, `fde+0x08 == 26`, `fde+0x142` set, `combat+0x855` set, plus the non-player
NPC tests (`fde+0x14A`, `sub_15C6440`, `combat+0xDD0`).

### 1.4 THE COUNTER WINDOW = the defender's input buffer (VERIFIED)
`sub_17FCAD0` (decompile):
```c
if (!intent[0xC28]) return 0;                          // armed
now = *(u64*)&intent[0xC20] ? that : **(u64**)&intent[0xC2C];   // clock pointer
return now < *(u64*)&intent[0xC18];                    // deadline
```
- **Armer:** `sub_17FCFB0`, whose only writer of `byte [reg+0C28h] = 1` is at 0x17FD00E. Its disasm:
  `17fcfbe mov eax,[esi+0C2Ch] / 17fcfc4 mov ecx,[eax] / 17fcfc6 mov [esi+0C10h],ecx / 17fcfcf mov ecx,7530h / ... /
  17fd003 call __ftol2 / 17fd008 add eax,[esi+0C10h] / 17fd00e mov byte ptr [esi+0C28h],1 / 17fd01b mov [esi+0C18h],eax`.
  So **deadline = now + 30000 ticks**, with no `fmul`.
- **Units:** the engine timer `sub_408D70(timer, float seconds)` computes `now + (30000 - 0) * seconds`
  (`408d83 mov ecx,7530h ... 408db4 fmul [ebp+arg_0]`). So 30000 ticks = 1.0 s, and **the counter buffer is 1.0 s**.
  That the clock really advances 30000 per second is **UNVERIFIED live**.
- **Clock:** `intent+0xC2C` = `&(*(entity+0x5C))+0x888` (u64), set in `sub_1835DB0` at 0x1835F2F (`v22[779] = v4`,
  `v4 = *(v3+92)+2184`).
- **Who arms it:** IHG slot **195** (`sub_1D3EFC0`, the only data xref is 0x26E80CC = 0x26E7DC0 + 195*4) calls
  `sub_17FCFB0(combat)`. The player input function **`sub_1ADBFF0`** (one caller, `sub_1AF6710`; it reads the
  "BhvAssassin" class) does:
  `if ((v43 || v40) && !ig->vt[133](ig) && sub_141FCD0(...)) { ...; ig->vt[195](ig); return 1; }` (call at 0x1ADC3DB).
  Here `v43 = sub_A38DF0(3,0,0)` and `v40 = sub_A37C20(3, holdThreshold, 0)`, so input action **3** pressed, or held past
  `*(*(dword_4DE6D48+2100)+1604)` s. Which pad button action 3 is: **UNVERIFIED**. Holding it re-arms the buffer every
  frame (the same branch).
- **Reset:** `sub_1862530` after every resolution (0x1862840-0x1862856: +0xC10/+0xC18 = now, +0xC20 = 0, `+0xC28 = 0`)
  and `sub_17FCB30` (clears the request record). The ctor `sub_1D3FE20` zeroes it at 0x1D3FF3E.
- Negative for "other writers of +0xC28 = 1". **METHOD:** `find_bytes` `C6 8r 28 0C 00 00 01` (r ≠ 4) gave 1 hit
  (0x17FD00E). Positive control: `C6 80 28 0C 00 00 00` gave 0xFC9608, and `88 8r 28 0C 00 00` gave 10 hits including
  0x1862856 and 0x1D3FF3E, which are known writers. **COVERED:** imm8 `mov byte [reg+disp32]`, `mov byte [reg+disp32], r8`.
  **NOT COVERED:** SIB forms, `lea` + displacement-free stores, memcpy, undefined bands. **NAMES:** none. Verdict: the
  single armer is **UNPROVEN-complete**. Only one is needed for this design.
- Callers of IHG slot 195: 1 found (0x1ADC3DB). The 56 `mov r,[r+30Ch]` hits were not classified, so "only caller"
  is **UNPROVEN**.

**So "the counter window" on the attacker side is not a stored value.** The attacker posts WARNING FDEs every frame of
its anticipation; that span comes from animation data, which I did not locate. The defender counters iff a warning
arrives while its own 1.0 s input buffer is live and its Ground path routes slot 11 to `sub_184C9D0`. Nothing about
the window is stored on the attacker.

### 1.5 What is written on success (VERIFIED)
Do (slot 12, `sub_1D66BA0`), node 467, sets callback `sub_1CD30C0` → `sub_186A140` → `sub_1867360(..., fde, 1)` →
**`sub_1862530`** (2 callers: 0x186730E `sub_18672D0`, 0x18673B1 `sub_1867360`):

| condition (player victim) | defender combat+0x104 | `fde+0x90` (Response type) | next defender state |
|---|---|---|---|
| buffer live, `!intent[0xB28]`, `!sub_1711500(att,victim)`, `!fde+0x147` → **v44** | 8 | set by `sub_1861EC0`: **21** (front), **20** (`sub_182B590`), **22** (angle > 2.1816616 rad = 125°, constant at 0x26FA894) | `sub_1CC55E0` → **435** (anim data copied) on success, else 15 / no write |
| else, `sub_13DC140(victim,1)` | 16 | 17 | 434 / 436 (`sub_1CC55A0` / `sub_1CC5670`) |
| else, `!sub_13DC140(attacker,1)` | 15 | 16 | " |
| else (last-combo-hit / `sub_13DC1D0`) | 18 | 18 | " |
| `combat+0x1D8 && !fde+0x10 && sub_1991E40` | 20 | 23 | " |

`sub_1861EC0` (counter-kill selection) on success writes **`fde+0x54 = 1`**, `+0x90 = 20|21|22`, `+0x98 = combat+0x1D8`,
`+0xB0 = combat+0x168` (variant, chosen with **`sub_412340` RNG**), `+0xBB = combat+0x180`, `+0x9C = sub_1836EE0(combat)`
(only if +0x180), and `+0xB4/+0xB8` from `sub_13B2B00`. It also binds the partner with `sub_184D5A0(attacker handle)`.
`sub_1862530` then calls `sub_184AA80(fde, 1.0 | 1.3 | 1.5)`.

**`fde+0x70` is a `FightDamageResponse`** (ctor `sub_18BDC40`: `*this = &off_27005D0`; `COMBAT-RE.md:31` maps vt
0x027005D0 to FightDamageResponse and 0x026FF89C to FightDamageResponseEvent). Its defaults: R+0x20 = 0,
R+0x34 = null handle, R+0x38 = 4, R+0x3C = 2, R+0x40 = 10, R+0x44 via `sub_19C5650`, R+0x50 via `sub_16C5170`.
Absolute offsets: **type = fde+0x90 = R+0x20**, defender handle = fde+0xA4 = R+0x34.

### 1.6 Attacker reaction (VERIFIED)
`sub_18DA720` posts `FightDamageResponseEvent` (alloc `sub_18480F0`, 16 B, ctor `sub_18A6280` vt 0x26FF89C, class
0x2A207D4) with `[2] = fde+0x54`, `[3] = &fde+0x70`, to the attacker. The attacker's handler is
CSHumanFightInteractions slot 19, **`sub_1809C10`** (data xref 0x26F8E44). It calls the attacker's IHG with R:
- slots 182/183/184 (`sub_1D4F600/6A0/740`): combat+0x9C/+0xA0/+0xA4 = R+0x28/+0x2C/+0x30;
- slot 185 (`sub_1D4F7E0`): combat+0xE3 = R+0x44, +0xE7 = R+0x48;
- phase 1 and type ∈ {4,5..8,10..17,19..25}: slot **207 Can `sub_1D28210`** (`sub_1CF5C00(evt)==2`), then **208 Do
  `sub_1D7A990`**; type ∈ {3,9}: slots 209/210; phase 0 and type 18: 207/208; phase 0 and R+0x4A set: slot 147
  (R+0x10).

The Can paths in `sub_1CF5C00` are:
- path 173 → 180: node 511, `sub_1868ED0`, always 2;
- 173 → 186: node 530, `sub_1943810`, always 2;
- 173 otherwise: node 493, `sub_17FE500`, only type 24;
- 217 → 218/219/221: nodes 568-582, per type.

All of them except 219's per-type nodes call `sub_1CD2CF0` → `sub_1851B90` → **`sub_184DA90`** (stores the defender
handle as partner via `sub_1835C60`, and copies R+0x3C/+0x40/+0x44/+0x48/+0x4B) and then go to state **528**. That
function maps type to attacker combat+0x90:

`20→15, 21→16, 22→14, 16→9, 17→10, 18→11, 19→13, 23→17, 5→2, 6/8/11/13/15→3, 7→5, 12→6, 14→8`.

**So R-104 is closed:** defence is resolved on the **victim** by its Ground chart (slot 11/12 of interface 78) from its
**own input buffer** (intent +0xC18/+0xC28, 1.0 s). The outcome is the `FightDamageResponse` in the FDE
(+0x90 type, +0x98..+0xBB). The attacker reacts by receiving that response synchronously (`sub_18DA720` →
`sub_1809C10` → IHG 182-185 and 207/208 → state 528).

**R-105** ("does the Ground layer roll its own block/parry when hit"): the block/parry outcome is decided in the same
victim-side resolver. It is not random for the player. The block codes 16/17/18/23 come from state tests
(`sub_13DC140`, `sub_13DC1D0`, `sub_1991E40`), not RNG. RNG (`sub_412340`) appears only in the counter-kill *variant*
choice. NPC victims go through the non-player branches (`fde+0x14A` "can defend", computed by the attacker's poster from
`sub_1991E40(victim,0)`, `!sub_19891D0`, `!sub_15DBC80`). Hit-phase `sub_18644D0` block/parry internals were **not
re-read**, so R-105 is closed for the warning phase only. Hit-phase R-105 stays **UNVERIFIED**.

---

## 2. Why counters fail in co-op today

| machine | what happens | evidence |
|---|---|---|
| **Host**, host guard attacks the puppet | The FDE reaches the puppet with **no fight listener**, so no `sub_185DA80`/`sub_184C9D0` runs, `fde+0x90` stays 0, and `sub_18DA720` sends **no response** to the guard. The guard always "lands" and keeps its combo. (Forwarding the guest's counter button to the puppet's IHG slot 195 cannot help: there is no defender handler on the puppet to read the buffer.) | §0 row 3; 0x18DA720 |
| **Guest**, AttackForward = 0 (default) | The mirror guard does not run an engine attack, so no warning FDE reaches Edward. The guest's counter press arms a 1.0 s buffer that nothing consumes. | `attack_forward.h`; §1.4 |
| **Guest**, AttackForward = 1 | Warnings and hits are re-posted from the mirror to Edward, and **native counters work** (attack-forward runs: 8 strikes / 3 kills counter-only vs 0 / 0 no-input). `AttackForward_Post` calls `sub_64D8C0` directly (player_damage_probe.cpp:448), **not** `sub_18DA720`, so the response is never sent to the mirror. That is correct, because the mirror is not authoritative. **But nothing sends it to the host either.** | phase1.cpp:10666/10703 |
| **Guest**, after a counter | `AttackForwardOwnerTick` keeps re-posting the live warning for 250 ms, and the host's later HIT still arrives, so the guest can be hit after countering (**UNVERIFIED live**). | phase1.cpp:10700-10705 |
| Damage | PDR (`PlayerDamage_PostDamageEvent`) posts a DamageEvent: health and death only, **no hurt reaction, ignores counter/block**. AF's HIT re-post goes through `sub_18644D0`, which includes hurt/block (live: "fight-interactions player" per hit). | phase1.cpp:10546; attack-forward §live |

---

## 3. Co-op design: defender-resolved counters

**Principle:** the defender's engine already decides the outcome (§1). The guest runs the native decision on its own
player, from forwarded warnings (AF). It reads the response the engine wrote into the FDE and ships it to the host. The
host replays the engine's own response delivery (`FightDamageResponseEvent`) onto its guard.

### (a) Guest: "an attack against me is in its counter window"
- The mirror cannot carry the window. The attacker stores none (§1.4), and the mirror's chart does not attack. **The
  window must come from the host on the wire.** It does already: the AF WARNING stream (`IC_ATK_A/B/C`, phase 0). Each
  re-post is a native warning, and the guest's engine decides against its own buffer.
- **Detection point: no hook is needed.** Dispatch is synchronous (§0), so right after `AttackForward_Post(pl, att, a)`
  returns, `f+0x90` (Response type), `f+0x54` and R+0x24..+0x4C hold Edward's decision. `AttackForward_Post` must
  return `f` (or the fields) to the caller. Today it returns bool and drops `f`.
- On `type ∈ {20,21,22}` (counter-kill) or `{16,17,18,23}` (block family): emit `CounterResult`. Mark the AF slot
  `s_afAct[k].live = false`, and set a per-guard **counter veto** (S3) so later HIT forwards for that guard are
  dropped.

### (b) Host: apply "attack countered" to the guard and the puppet
- Build exactly what `sub_18DA720` does at 0x18DA72F-0x18DA745:
  1. `f = sub_10EFC30()` (a genuine FDE gives a ctor'd `FightDamageResponse` at f+0x70).
  2. Fill R from the wire (R+0x20 type, +0x24, +0x28, +0x2C, +0x30, +0x38, +0x3C, +0x40, +0x44, +0x48, +0x49..+0x4B,
     +0x4C), and set `f+0x54` = phase from the wire.
  3. Set R+0x34 (= f+0xA4) = **puppet's handle** `puppet+0xC8`, with the same refcount dance as 0x185DAB0..0x185DB06.
  4. `e = sub_18480F0(); e[2] = f+0x54; e[3] = f+0x70; sub_64D8C0(e, guard)`, on the game thread.
- The engine then runs `sub_1809C10` → IHG 182-185 → 207 Can / 208 Do → state 528 with attacker combat+0x90 per the
  map in §1.6, and the partner = the puppet.
- **Gate (read before posting):** guard Ground path +8 == 173 with +0xA ∈ {180,186}, or 173 with type 24, or +8 == 217.
  Otherwise 207's Can returns ≠ 2 and nothing happens. Then use the **fallback**: counter-kill types → the existing kill
  path (OwnerDamage, which already delivers the counter's damage); block types → log only.
- The puppet's own counter animation comes from the guest's body snapshot (its body is driven by the guest). The host
  does nothing to the puppet except supply the handle. Visual alignment of the synced pair is **UNVERIFIED**.

### (c) Guest: apply "attack landed" with the hurt reaction
- Use the **AF HIT re-post** (native `sub_18644D0`: block/parry/damage/hurt, and it honours the guest's buffer), not
  PDR. PDR stays only for type 35 (contact poster `sub_1D1A4A0`) and unresolved mirrors (phase1.cpp:10652-10655).
  Remove the double path: PDR is already suppressed when `g_atkFwd && type != 35` (player_damage_probe.cpp:217).
- The 11/44 "hits that built no damage with no input" (R-1044) is **not** explained here. A lead to test: the HIT
  re-post lands while Edward is in a state whose slot-6/hit predicate refuses (**UNVERIFIED**).

---

## 4. I-302 — attack command and replay at a stamped tick

VERIFIED this session:
- `sub_14B71A0` has 1 caller, 0x14C4174 in `sub_14C3FC0` (FightTask update).
- `sub_14BE080` has 1 caller, 0x14BE436 in `sub_14BE2A0` (only data xref 0x26CAFFC). It sets `v11 = 4|5` and
  `v12 = 2..5`, draws the LCG `1664525*s+1013904223` at `dword_4DD992C+4` (0x14BE170), and calls `a2->vt[640]`
  (0x14BE1A5) = IHG 160.
- IHG vt 0x26E7DC0: **slot 155 = 0x1D50310**, **slot 160 = 0x1D505E0** (bytes at 0x26E802C / 0x26E8040).

**What an "attack command" is** (brain-command-surface §1, re-cited): IHG 155 `(target, 0, 34)` or 160
`(target, n, 1, 0)` writes the fight intent record (intent +0xB30 target, +0xB70 combo n, +0xB7C kind, +0xB88 0.65 s
timer). Ground state 168 consumes it on its own tick → 173/188. No animation id and no start time are carried.

**Replay at a stamped tick:**
1. Host hooks the `vt[640]` call at 0x14BE1A5 and the 155 call in `sub_14BDFE0` (FightTask path). The other 155/160
   callers (`sub_15DBF70`, `sub_156C5B0`, `sub_1555370`, `sub_17686D0`) are not covered and need the same hook or an
   IHG-slot hook. It captures `(guardId, slot, target→peerRole, n, kind)` and stamps
   `execUs = PeerClock::HostUs() + D` (D = one-way p95 + 1 frame, ~100 ms), sends it, and **defers its own call** to
   `execUs`.
2. Guest maps target puppet → local player (and host player → the guest's puppet) and calls the mirror's
   `ig->vt[155|160]` at `HostUs() >= execUs`.
3. Result: the mirror runs a *native* attack locally, so the warnings and hit are posted by the guest's own engine at
   guest-local time. That makes AF's latency-shifted window unnecessary, and the counter becomes fully local
   ("defender-resolved" with zero added latency). **Then AF must be disabled for that guard** (double warnings/hits).
   Brain veto (`Brain::VetoLocalFde`, player_damage_probe.cpp:128) must allow mirror → player FDEs.
- Blockers (cited): slot 160 null-deref on copies (`[scope+0xC]`, 0x1D5063E, R-1027). Copies reached 173 only 2/6 and
  8/8 (AUDIT §3.2). Identical hit timing on two machines is **UNVERIFIED**.

---

## 5. MP binary (AC4BFMP.exe, session a779cbe8)

- **Literal search of the SP resolver:** `C7 87 90 00 00 00 {17,11,10} 00 00 00`, `C7 86 04 01 00 00 08 00 00 00`, and
  the float 0x400BA058 found SP 2/1/4/1/1 hits and **MP 0** each. Positive control `B9 30 75 00 00` (30000) gave SP 359,
  MP **1**. So MP's code generation and layout differ (its FDE is 0xE0 bytes per the X360 PDB). **METHOD** literal
  bytes; **COVERED** these 5 patterns; **NAMES** none. Verdict: **UNPROVEN**, not negative.
- Positive MP leads (VERIFIED in MP):
  - `sub_AEECE7` logs `"counterkill"`/`"counterkillfail"` (0xAEED5B) and sets `+0xBEC = 8` first. That is the same value 8
    as SP defender combat+0x104 for counter-kill (§1.5), and it starts a 0.3 s timer. Shape match only.
  - `sub_903E55` registers `Action_CounterDodge` (12), `Action_Deflect` (10), `Action_GetHit` (9),
    `Action_InterruptAttack` (14), `Action_AttackCombos` (25): the DecisionTree actions (cf. SP §1.3 of the brain doc).
  - `sub_4CE584` registers the NetPlayer RMC **`M2R_DefensiveLock`** (0x4CEDB3; X360 signature `(ulong,float)`) and
    `M2S_HeyWhatAboutThisConflict` (0x4CED61).
  - Strings `FightDamageResponse` / `FightDamageResponseEvent` exist in both binaries.
  - **Lead:** MP replicates the defender's defensive state (a timed lock) master → replica and arbitrates conflicts
    through the server. Same direction as this design: the defender's state is authoritative.

---

## 6. Implementation plan (all flags default 0; game thread unless noted)

Wire: intent lane, 32-byte payloads like `IC_ATK_*`. Channel numbers = next free `IC_*` in `net.h`, **TBD** (not read).

```
CounterResultA (32 B)  u32 seq(AF seq of the warning resolved) | u64 hostUsDecided | u8 phase(f+0x54) | u8 type(R+0x20)
                       | u8 b49 | u8 b4A | u8 b4B | u8 b48(R+0x48) | u16 rsv | u32 r24 | u32 r28 | u32 r2C
CounterResultB (32 B)  u32 seq | u32 r30 | u32 r38 | u32 r3C | u32 r40(variant) | u32 r44 | u32 r4C | u32 rsv
wireId = guard canonical id (FiCanonicalId), joined by seq as AF does.
```
AF warning payload gains `u64 hostUs` (PeerClock::HostUs at capture; I-301). R+0x50 (`sub_181B850`, type 5 with
R+0x4C == 1) is not carried, so type 5 is unsupported in v1.

| slice | flag | change | oracle (PASS / FAIL as log lines) | negative control |
|---|---|---|---|---|
| **S0** probe | `[Coop] CounterProbe` | guest: after each `AttackForward_Post`, log R; host: log guard path (+8/+0xA) at each warning/hit to the puppet | counter-only run: `[CTR] guest resp guard=%llX seq=%u ph=%u type=%u var=%u` with type ∈ {20,21,22} ≥ 1 per observed counter-kill | no-input run: 0 lines with type ∈ {20,21,22} |
| **S1** wire | `[Coop] CounterSync` | send A/B on type ≠ 0; host logs rx + `ageUs = HostUs() - hostUsDecided` + guard path | `[CTR] host rx guard=… type=… age=%lld path=%u/%u`; rx == guest tx count; age p95 ≤ one-way p95 + 33 ms | flag off on guest: 0 rx |
| **S2** host apply | `[Coop] CounterSync=2` | §3(b) build + post FightDamageResponseEvent, gated | `[CTR] host apply guard=… type=… path %u/%u -> %u ok=1` with path +8 == 528 within 1 player frame for gated posts | post the same event with **type 0** (phase 1): path unchanged, `ok=0`, and `sub_1809C10` routes nothing (0 is not in its list) |
| **S3** guest veto | with S1 | after a type ≠ 0 response for guard G: stop AF re-posts for G; drop AF HIT for G for `VetoMs` (default 1500) | `[AF] owner HIT vetoed guard=… (countered seq=%u)`; life unchanged across the veto | without counter input: 0 vetoes |
| **S4** attack replay (I-302) | `[Coop] AttackReplay` | §4 steps 1-3; AF off for replayed guards | both logs `[ATK] start guard=… execUs=…` and the guest mirror path +8 == 173 within 33 ms of execUs, for ≥ 99 % | AI-off control mirror (no 155 call): 0 transitions to 173 |
| **S5** gate (2 machines) | all above | | owner's subjective: counter-only fight kills guards on both screens. Strong oracle: host `apply ok=1` count == guest counter-kill count; host guard death count == guest counter-kill count | counter-only vs no-input runs (as attack-forward runs) |

Threads: the AF host capture is "any thread" (H1 inside `sub_64D8C0`, phase1.cpp:10583). Every apply (S2) and every
`AttackForward_Post` runs on the player frame (game thread), as today.

---

## 7. UNVERIFIED list
1. Clock rate: 30000 ticks/s for `entity+0x5C → +0x888` (derived from `sub_408D70`'s seconds × 30000, not measured live).
2. Input action 3 = the counter/defend button; the hold threshold source `*(*(dword_4DE6D48+2100)+1604)`.
3. `intent+0xB28` meaning (it suppresses the counter-kill branch and enables `v32` in `sub_184C9D0`); its writers are not
   enumerated.
4. The global override in `sub_184C9D0` tail (`byte_2AC07E0`, object id 1384605544).
5. `sub_1809C10` is a handler of FightDamageResponseEvent (shape: reads `[3]+0x20` = the type, layout = FDE+0x70).
   Handler-table binding not read.
6. Ownership/lifetime of `sub_18480F0` events and of a host-built FDE used as response storage (engine pool
   `dword_2AC1FBC`).
7. State numbers 435/436/434/528 are Ground chart node/state ids from the callbacks (`**(...+2672) = N`). Their animation
   meaning is not read.
8. The puppet has no fight listener: from the source comment of live runs 25140/19900, not re-run.
9. Hit-phase block/parry inside `sub_18644D0` (R-105 for phase 1).
10. Whether the guard reaches state 528 in time on the host given latency 2 × one-way (S1 measures it).
11. Synced counter-kill visual alignment between the host guard (528, partner = puppet) and the puppet's snapshot-driven
    animation.
12. Interface-78 name. The X360 IHumanGround slot names do not map to PC slot numbers (182-185/195/207-210 are PC slots
    read by behaviour only).
13. MP `M2R_DefensiveLock` semantics (X360 PDB signature only); MP `+0xBEC = 8` ↔ SP combat+0x104 = 8 (shape match).

## 8. Implementation addendum (feat/counter-sync, worktree AC4Coop-wt\counters, 2026-11-27)
Static checks made for the build (IDA SP session 76541c37). VERIFIED = read this session:
- sub_18480F0: cdecl, no args, plain `retn` (0x1848187), size 0x98; takes EnterCriticalSection(unk_2AC1FCC) via sub_D587F0
  and leaves via sub_AC6580; 16-byte block, ctor sub_18A6280 (vt 0x026FF89C, [2] = [3] = 0); pushed into pool dword_2AC1FBC.
  sub_10EFC30 has the same shape and lock. sub_64D8C0 takes EnterCriticalSection(dword_2AC1FA0) around sub_423C10. All three
  are called by the plugin only outside any __try (OnFrame, after the OnFrameInner __try). Unit 018480F0 + probe receipt.
- sub_16551A0 passes the same a1+0x10 as sub_18BD690's attacker argument and sub_18DA720's response listener: the response
  goes to the attacker entity (AttackForward already passes an Entity* there).
- Response ctor sub_18BDC40: R+0x34 = &dword_4DD5F8C (null handle), R+0x44 = 0x01030201 (sub_19C5650, plain value) + byte
  R+0x48; R+0x50 = sub_16C5170 object (not carried; type 5 refused).
- sub_1809C10 reads evt[2] and R+0x20/+0x28/+0x2C/+0x30/+0x44/+0x48/+0x4A, R+0x10 (slot 147 only); it queries interface 17
  (vt+72) on the attacker. sub_184DA90 reads R+0x34 (partner handle), +0x3C/+0x40/+0x44/+0x48/+0x49/+0x4B/+0x4C, R+0x50 (type 5).
- Handle dance 0x185DAA6..0x185DB06: +1 ref at h+4, xchg into fde+0xA4, -1 on the old; the free (sub_A094D0) only when the count
  hits 0 and (h+8 & 0xFFFFFF) == 0. The plugin never calls sub_A094D0 (counts instead).
New UNVERIFIED items:
14. sub_184DA90 -> sub_13F2A60 / sub_1835C60 -> sub_1828140 / sub_146AF50 with the PUPPET as partner (no fight services):
    not read past their heads; a fault there runs outside any __try (crash risk only with CounterHostApply=1).
15. The 2 s staleness window on the host (AF publish ring) vs real round trip.
16. S4 (AttackReplay) not built.

## Addendum — S2 crash audit and S4 design (2026-11-27, partial)
Static only, SP session `76541c37` (nothing renamed/defined). VERIFIED = decompile/disasm/xrefs/bytes this session.
Hashes resolved with `known.py` (AC4Tweaker dictionary): 0x35955C41 = **DetectionComponent**, 0xB4347336 = **PhysicComponent**;
0x9BEDFADB (= -1678916389, `sub_133BBF0`) **unresolved** (0 dictionary hits).

### Q1 — what `sub_184DA90` and its callees read from the partner (the puppet)
`sub_184DA90` (ecx = attacker combat, `184daa3 mov esi, ecx`):
- `184da9c mov eax,[edi+0Ch] / 184da9f mov eax,[eax+34h] / ... / 184dab1 lock xadd [eax], ecx` (eax = h+4): the R+0x34 handle is
  dereferenced **without a null check**. The ctor default is the null handle `&dword_4DD5F8C`, which is safe. The mod writes
  `puppet+0xC8`, so that handle object must be live.
- `184dab5 lea ecx,[esi+1B4h] / 184dabb call sub_1835C60`: the partner slot is attacker combat+0x1B4.
- `sub_13F2A60((h[2]>>31) & h[0])` is called on the partner entity, or on 0 (0x184DAF4).
- The type switch writes combat+0x90 (`this+36`). Types **16..23 only write the field**. `sub_146AF50` runs only for types
  5, 6, 7, 8, 11, 12, 13, 14, 15 (0x184DBCB, 0x184DC29, 0x184DC4A, 0x184DD99), each time behind `if (partner entity)`.
  `sub_169F240(*this)` reads the attacker, not the puppet.

| function | what it reads from the partner | null handling (quoted) | verdict |
|---|---|---|---|
| `sub_184DA90` | handle at R+0x34 (h+4 refcount, h[0], h[2]) | no check on h; the entity is checked before `sub_146AF50` (`if (v9) return sub_146AF50(...)`) | **SAFE if the posted handle is valid**. CRASH-RISK at 0x184DAB1 if the mod posts a dangling or null pointer instead of a handle object. |
| `sub_1835C60` (ecx = combat+0x1B4) | takes a +1 ref on a2, xchg into slot+4, releases the old handle | `if ((((int)v4[2] >> 31) & *v4) != 0) sub_1828140(...)` (0x1835CAE) | **SAFE**. It calls `sub_A094D0` (free) only when the count hits 0 and `(h+8 & 0xFFFFFF) == 0`. |
| `sub_1828140` | partner `+0xF0` (byte), the component array `+0x60` with u16 count `+0x66`; it looks up the **DetectionComponent** class (`sub_4EE260` -> `off_275AC9C` = class info 0x275C828, CRC at +0x10) through `sub_520020` -> `sub_519E40` (binary search, vt+20 on each component) | `if (v7 == 0xFF) return 0;` (0x18281B3) | **SAFE**. A missing component gives 0. The return value is **discarded** in `sub_1835C60`, which only primes the cache (slot bytes 0/1). |
| `sub_13F2A60(partner)` | global `*(dword_4DE6D48+2100)+2026` early-out; `if (!a1) return 1`; `(a1+0x9C)&7`: ==1 -> `sub_12DD730(*(a1+0x5C))` -> `sub_12D5800` -> `sub_17EB250` (`if (!v1) return 0`, `sub_12D5A70` **not read**), fallback `sub_12C20A0` (checks the list); ==2 -> `sub_133EFB0` (`if (a1)`) -> `sub_6F5F70` (`if (a1 && *(a1+232))`) -> component CRC 0x9BEDFADB, then `if (v11) if (*(v11+60)==8)` | all of the reads above are checked | **SAFE** to the depth read. `sub_12D5A70` and `sub_17E6BB0` are **UNVERIFIED**. The result is stored into attacker combat+0xB0. |
| `sub_146AF50(a1 = *(*(att)+0x108)+4, partner)` | the partner's **PhysicComponent** (`sub_52B180` -> `sub_7AA8E0` -> class info 0x27B4E40 -> `sub_528140`, which returns 0 if absent) | `146af56 test ecx,ecx / jz`, `146af66 test eax,eax / jz`, `146af6d test edx,edx / jz`, `146af75 cmp dword ptr [esi+5Ch],0 / jz`. `146af72 mov esi,[eax+8]` (component owner) is unchecked. `sub_52B180(a1)` (attacker side) is **unchecked** and passed into `sub_457DA0`, which calls `vt[54]` on it. | **SAFE with respect to the puppet**: a missing PhysicComponent skips the call. It is **not reached for types 16..23**. The attacker-side unchecked lookup is the SP-normal path. |

**Mitigations (mod side, before posting):**
(1) Post only types {16..23}. Type 5 is already refused. That keeps `sub_146AF50` out of the path entirely.
(2) Validate the handle: `h = *(puppet+0xC8)`, `h != 0`, `h != &dword_4DD5F8C`, `h[0] == puppet`, and `h[2] < 0` (the sign bit the engine tests).
(3) Optional diagnostic: log whether the puppet has a DetectionComponent, using the same lookup as `sub_520020(puppet, *(0x275AC9C))`.
These reads are pure, but the vt+20 calls must run inside `__try`.

**UNFINISHED: downstream use of the cached partner component.** The second caller of `sub_1828140` is `sub_1835D00`
(xref 0x1835D2C), the cache reader. If the puppet lacks a DetectionComponent, it returns 0 to whatever state 528 and the
counter-kill pair code run next. Those consumers were **not enumerated**.
Next step: `xrefs_to 0x1835D00`, then for each caller check for a null test on the return value.
Callbacks not read: `sub_1CC4C00` (after `sub_184DA90` in `sub_1851B90`) and the state-528 update.

### Q2 — S4 AttackReplay: **UNFINISHED** (not started this pass)
Next steps, in order:
(a) Run `xrefs_to` on IHG vt slots 0x26E802C and 0x26E8040 (data), then a literal `find_bytes` for `FF 90 6C 02 00 00` and
`FF 90 80 02 00 00` (call [eax+26Ch] / [eax+280h]) plus the edx/ecx/esi register forms. Page every result. Positive control:
0x14BE1A5 must appear.
(b) Disasm 0x1D505E0..0x1D50650 for R-1027 (`[scope+0xC]` at 0x1D5063E) and its guard condition.
(c) Read `guard_brain.cpp` `VetoLocalFde` and the AttackForward per-guard gate.
(d) Message: reuse the intent lane `IC_ATK_*` as 32 B `{u64 guard, u64 execUs, u8 slot, u8 kind, u16 n, u32 targetRole, u32 seq, u32 rsv}`. This is a proposal, **not verified against net.h**.
(e) Slices (each flag default 0): S4a capture-and-log only; S4b guest executes at execUs (host not deferred); S4c host deferral; S4d AF off per replayed guard.
