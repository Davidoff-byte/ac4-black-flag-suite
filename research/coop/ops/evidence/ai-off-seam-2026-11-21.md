# "AI off, state machine on" — where the tick comes from, what `SetEnabled` gates, and the finer seam

> **Correction lead (2026-11-22):** `guard-ai/brain-decision-sources.md` reads `*(e+0xE8)+0x24` as the actor that
> hosts the Ground statechart (execution) and CharacterAI `+0x1C` as the decision layer. If that is the same object as
> the `+0x24` below, disabling it switches execution off. UNVERIFIED that they are the same object; see
> `guard-ai/brain-design-2026-11-22.md` section 1.


Date 2026-11-21. **Static only.** IDA Pro 9.3 / idalib on `AC4BFSP.exe.i64` (imagebase `0x400000`,
session `b4b087d7`, opened from `D:\AC4-RE\ida\AC4BFSP.exe.i64` — the `ref/ida` path resolves there).
No build, no game run, `ref/AC4Coop*` untouched.

Follows from `ops/evidence/do-enter-fight-2026-11-21.md`: `DoEnterFight` (slot 76, `0x1D79A50`) returns 0
because `sub_15DFE50(helper+0x100, 107)` at `0x1D65D72` fails, i.e. the id list at `helper+0xE0` does not
contain 107. The question this pass answers: is that list produced by a tick we can keep running while the
AI decisions are off?

Rules: 1 (IDA is the oracle — every claim is an address read this pass unless tagged), 2 (function
boundaries checked, all bodies below decompile and disassemble), 3/6 (every negative carries METHOD /
COVERED / NAMES), 9 (static first), 10 (no hashes are involved: `known.py 0x6B / 0x2A5 / 677` → *no
class, no dictionary entry, no index row*; 107 / 677 / 378 are data-configured graph ids, not `crc32`
names).

---

## 0. Summary of what changed versus the premise

The premise in the dispatch — *"the vector at `helper+0xE0` is produced by the copy's own behaviour
component, which the mod disables"* — **does not survive contact with the constructor.** The `0xA80` block
that owns the vector is a **plain, vtable-less scratch block** (`0x1D22EC0` writes no vtable and zeroes all
`0xA80` bytes), and the ids it holds are **nodes of the human movement/context graph**, configured in data
(107 is written by a transition handler that also sets machine state `677`), **not** anything the
`BhvGenericNPC` / `CharacterBehavior` AI component emits. So `SetEnabled(false)` on the behaviour component
is **not proven to be what empties that list** — the two candidate gates are on a *different* object
(`CharacterBehavior`'s `+0x24` decision sub-object) and on the *physics* flag `m_DriveEntity`.

Consequence for the job: the answer is **(C)** — real finer gates exist, the one that keeps `helper+0xE0`
populated is not identified statically, and the single runtime read that discriminates (A) from (B) is
named in §7.

---

## 1. The vector at `helper+0xE0`: layout, initial state, and who clears it

`sub_1D22EC0` (`0x1D22EC0`, `0xA80`-block ctor, 0x10D bytes of decompiled body) — full-fidelity quotes:

```
1D22EC4  *this = 0
1D22EC6..1D22FA7  *(this+3) … *(this+55) = 0          ; zeroes 0x0C .. 0xDF
1D22FAD  v2 = this + 56                               ; esi+0xE0  — inline buffer of vector A
1D22FB8  v2[8]  = v2                                  ; [0xE0+0x20] = 0xE0   (A.data = inline)
1D22FBB  v2[9]  = 32776                               ; [0xE0+0x24] = 0x00008008
1D22FC4  result[70] = result + 66                     ; [0xE0+0x38] = 0x108  (B.data = inline)
1D22FC7  result[71] = 32776                           ; [0xE0+0x3C] = 0x00008008
```

Reading that with the small-vector ABI the rest of the binary uses (`0x8008` = `0x8000` "inline storage"
flag | capacity 8, low word first):

| object | inline buffer | data ptr | flags/cap | **count** |
|---|---|---|---|---|
| vector **A** (u32 ids) | `0xE0 .. 0xFC` | `0x100` | `0x104` = `0x8008` | **`0x106` = 0** |
| vector **B** (u16 ids) | `0x108 .. 0x116` | `0x118` | `0x11C` = `0x8008` | **`0x11E` = 0** |

So **both vectors start empty, not pre-filled**, and the ctor writes no id at all. This is the
mechanism behind the `0x1D65D72` failure: `sub_15DFE50` (`0x15DFE50`) does `mov eax,[ecx] / lea
ebx,[eax+edi*4] / cmp eax,ebx / jz → return 0` — with count 0 it returns 0 without touching memory.
It also corrects one line of the previous pass: `0x1D4D…`-style "count = 8" is the *capacity|inline*
word, the count word is 0.

The same `sub_59AA90(helper+0xE0)` call appears at **two** consumer sites, and it *clears* the vector:

```
0x1D65E21  (inside sub_1D65D40, slot-76 dispatch, LABEL_12)
0x1D782F4  (inside sub_1D77D20, the sibling context dispatcher)
0x59AA93   cmp word ptr [this+26h], 0      ; this+0x26 == helper+0x106
0x59AA9C   mov word ptr [this+26h], 0      ; reset count, keep inline ptr
```

A vector that is emptied by its own consumer must be refilled between calls. Both halves are read the
same way by every context dispatcher — `sub_1D6F7F0` reads `*(u16*)(*(this+0x118)+4)` and `+6`
(path[2], path[3]), `sub_1D3C020` the same, `sub_1D77D20` reads `v5[2]..v5[6]` — and the `0x1D25800` /
`0x1D25870` family are pure *"does the B-vector contain node N"* predicates:

```
0x1D25840  movzx ecx, word ptr [v5+11Eh]      ; count of vector B
0x1D2584D  mov edi, [v5+118h]                 ; data of vector B
0x1D2584D  cmp word ptr [edi], 561            ; scan for node 561  (siblings: 597, 591, 596, 592)
```

---

## 2. Where id **107** comes from: a data-configured node of the movement machine

`sub_1CC9770` (`0x1CC9770`, 0x5D bytes) — quoted in full:

```
1CC9770  sub_1CC9770(this, a2, a3, a4)
1CC977B  **(_DWORD**)(*(_DWORD*)this + 2672) = 677      ; machine state word  ← *(m+0xA70) = 677
1CC9789  *(_DWORD*)(*(_DWORD*)(*(_DWORD*)this+2672) + 1168) = nullsub_26   ; state callback
1CC979A  *(_WORD*)(*(_DWORD*)this + 4) = 107            ; **node id 107 on the machine**
1CC97A6..1CC97BC  (m+0xA80+16)[0] = a3 ; [1] = a4       ; two transition parameters
1CC97C3  *a2 = 677
```

* `2672` = `0xA70` (state word, a pointer that is dereferenced → `*(m+0xA70)` is the u32 state id);
  `1168` = `0x490` (the per-state callback). This is the *same* state word that
  `sub_1D41080` writes `-11` then `352` into for the Ground enter-fight callback — so this is the
  human's action/context state machine, one object, and 107 is the **node** while 677 is the **state**.
* It is reached from exactly one place: `sub_191B3C0` (`0x191B3C0`) at `0x191B570`, **`case 6`** of a
  switch on a transition record tag (`*v8`, values 0..9, each case calling a per-type handler
  `sub_1CC9420 … sub_1CC9860`). `0x191B3D0  *a1 = -1000` is the "no transition" sentinel. So the node
  and state ids are **configured data records**, dispatched per transition.
* Sibling proof of the same shape: `sub_1CC3FA0` (`0x1CC3FA0`, 0x3C bytes) sets state **378** and
  `nullsub_26` and nothing else — the `gid == 378` population of `do-enter-fight-2026-11-21.md` §4 is
  another one of these transition handlers.

**What this rules out:** the ids in `helper+0xE0` are not animation clips, not AI reactions, not
perception results. They are the node stack of the movement/context machine, and the machine's node ids
are resource data. A copy can only be in node 107 if that machine *ran the transition* that enters it.

### 2.1 The behaviour component's tick — NOT located (negative with method)

| | |
|---|---|
| **claim** | no per-frame `Update`/`OnUpdate` slot was identified on the behaviour/AI component |
| **METHOD** | full slot dump of `0x1E4FAB0` (64 slots) and `0x1E46778` (24 slots) via `get_bytes`; `xrefs_to` on `0x714080` (enabled notify) and `0x54DFA0` (state change); bodies read: `0x1D22EC0`, `sub_54DFA0` (quoted from `ai-alert-state.md` §3), `0x5500F0` (same) |
| **COVERED** | slots of the two vtables, both lifecycle/state-change entries, the ctor/dtor |
| **NAMES** | `logs/ai/vt_class_map.txt: 01E46778 id=F193915C name=CharacterBehavior`; `SHIP-RE.md` labels the base `0x1E4FAB0` "ship-ctrl" with base-ctor `0x55DC60` |
| **verdict** | **`[UNPROVEN]`** — I did not decompile all 64 slot bodies, so I cannot state either "it ticks" or "it does not tick". `ai-alert-state.md` §6 reached the same non-result independently. Do not build on "the component has no tick". |

---

## 3. `SetEnabled` — the exact path, and what it gates

`Component::SetEnabled` as the handover calls it is the two-function pair:

```
0x714080  sub_714080(this, bool a2)
  71408D  result = 0x04000000 & *(u32*)(this+4)          ; the current bit
  71409C  if ( (result == 0x04000000) != a2 ) {          ; **only if the state differs**
  7140A1    sub_7130C0(this, a2)                         ; set/clear the bit
  7140B1    return (*(this->vtbl + 168))(this, a2)       ; **virtual notify, slot 42 (0xA8)**
          }
```

```
0x7130C0  sub_7130C0(this, char a2)          ; pure bit-banger, no notify
  7130E0  lock cmpxchg [ecx+4], esi          ; esi = old | 0x04000000   (a2 != 0)
  713100  lock cmpxchg [ecx+4], esi          ; esi = old & 0xFBFFFFFF   (a2 == 0)
```

Facts, all verified this pass:

1. **The flag is `m_ObjectFlags` bit 26 (`0x04000000`) of the object header at `+4`** — the same word in
   *every* engine object, not a behaviour-specific field. `ops/evidence/IDB-2026-10-29/names.md:111`
   records exactly this for `CharacterController`, and the reconstructed header
   `ref/wt-shipmirror/src/Scimitar/Components/PhysicComponent.h:42-45` implements
   `GetEnabled() == (m_ObjectFlags & 0x4000000) != 0`.
2. **`SetEnabled` also dispatches `vtbl+0xA8`** (`0x7140B1`). Whatever the object wants to do about being
   enabled happens there. Disabling is therefore not a silent field write.
3. **`IsEnabled` is a virtual slot, not a shared helper.** Three examples, each a 0x30-byte body that is a
   data-referenced vtable entry:
   `0x7175B0` at data `0x1E66DCC` (`7175B6 test dword ptr [.. +4], 4000000h`),
   `0x73D810` at `0x1E6851C` (`73D816` same),
   `0x79F010` at `0x1E6DA50` (`79F025` same).
   So the *reader* of the flag is each class's own slot — there is no single engine chokepoint to quote.
   Static coverage on the bit's *readers*: **185** sites of the immediate forms
   `F7 /0..7 reg+4, 4000000h` (44 + 28 + 7 + 6 + 77 + 23 by ModRM), i.e. the "is this object enabled"
   test is everywhere. That is why "SetEnabled gates X" cannot be answered for the engine in general —
   only for a given call site.
4. **A "self-disable on mode change" precedent exists and is tiny:**
   ```
   0x12479D0  sub_12479D0(this, a2)
     12479EC  if ( a2 != *(this+12) && (a2 == 1 || a2 == 2 || a2 == 3) )
     12479F0    sub_7140C0(this, 0)          ; == SetEnabled(false), the thin alias at 0x7140C0
     12479F5  *(this+12) = a2
   ```
   i.e. an object that drops its own enabled bit when it enters mode 1/2/3 and keeps a mode field at
   `+0x0C`. `0x7140C0` has exactly one caller in the binary — this one.

**Answer to "what does `SetEnabled(false)` stop":** it clears one bit in the object's own header and
fires the object's `vtbl+0xA8` reaction. For a component, the per-tick work is stopped only where that
component (or its manager) tests the bit. **`[UNPROVEN]` for the behaviour component specifically** — the
test that matters would be inside its tick, and the tick is not located (§2.1). What is *not* gated by it:
`CharacterController`'s motion application, which has its own separate `m_DriveEntity` bool (next
section) — a different field in a different class.

---

## 4. Is there a finer gate than the whole component? — yes, two; neither proven sufficient

### 4a. `CharacterBehavior`'s `+0x24` decision sub-object (its own enable, `vtbl+36`)

`0x54DFA0` is **slot 21** of the AI/behaviour component vtable (`0x1E4FAB0 + 0x54`; verified by the data
xref at `0x1E4FB04`). Body (quoted from `ai-alert-state.md` §3 — **not re-decompiled this pass**):

```c
// 0x54DFA0  sub_54DFA0(this, a2, a3)   slot +0x54 — state change
if ( *(this + 9) ) {                                   // +0x24 present
  v5 = *(this + 2);                                    // +0x08 owning entity
  if ( !a2 || a2 == 2 )
    (*(vtbl+36))(+0x24, 1);                            // enable the decision object
  else
    (*(vtbl+36))(+0x24, 0);                            // disable it
  sub_52C260(+0x24, v5);                               // re-bind its owner
  (*(vtbl+40))(+0x24);                                 // follow-up
}
if ( *(this + 7) )                                     // +0x1C present
  return (*(vtbl+56))(*(this+7), a2, a3);              // forward the state change
```

and a second, conditional gate on the same sub-object:

```c
// 0x5500F0  sub_5500F0(this)      (byte-arithmetic `this`)
if ( *(this + 36) )                 // +0x24 exists
  if ( *(this + 52) == 1 )          // +0x34 phase field == 1
    return (*(+0x24->vtbl + 68))(+0x24);
```

**This is the Unity-shaped seam being asked for:** `+0x24` is a separately allocated polymorphic object
with its own enable (`vtbl+36`), enabled/disabled *independently of the component's own
`m_ObjectFlags` bit*, and `+0x1C` is forwarded the state change but never disabled. Clearing only
`+0x24`'s enable is exactly "decisions off, everything else on" **if** `helper+0xE0` is produced
downstream of `+0x1C`/the movement machine rather than of `+0x24`.

`[UNPROVEN]` that `+0x24` is the *decision* layer rather than the *behaviour/animation* layer: name
unknown, no `+0x1C`/`+0x24` client code read beyond the two bodies above; the class ids bound on
`CharacterBehavior` are `+0xF0/+0xF4/+0xF8` (one of them `crc32("SoundSet")`), which are sound/anim
properties, not AI — see `ai-alert-state.md` §3.

### 4b. `PhysicComponent::m_DriveEntity` (a *second*, independent motion gate)

`CharacterController`'s base `PhysicComponent` carries `bool m_DriveEntity` beside `m_ObjectFlags`
(reconstructed header `PhysicComponent.h:23-24`, and `names.md:111` lists `m_DriveEntity` as a separate
`CharacterController` field). The mod already writes it directly, and the project has verified behaviour
for it: **`m_DriveEntity = false` stops root motion being applied and leaves the body standing**
(`DECOMP-AUDIT.md:103`, `MODLOG.md:3073-3074`). So `m_DriveEntity` is *not* the enabled bit and is not
implied by `SetEnabled(false)`; they are two independent handles on two different layers
(*apply motion* vs *is this object enabled at all*).

`[UNPROVEN]`: whether the movement/context machine that writes node 107 **runs** when `m_DriveEntity` is
false. The machine's output is used for animation/state, and animation still has to run on a keyframed
body, so it plausibly does — but nothing read this pass proves it. **This is the #1 suspect for the empty
list and it is a one-word runtime read (§7).**

### 4c. Ruled out as a gate for this list

* `scope+0x3A8` bit 2 — set and cleared by `0x1D79A50` itself (`0x1D79AC8` / `0x1D79BC0`).
* `[helper+0xC]` null — lazily created (`0x1D79ABC → sub_1D49ED0`), never a gate.
* `sub_56B270(10)` (`dword_2ABE4D4`) — only selects the optional `sub_1CF34A0(this-0x10)` pre-step.

---

## 5. Minimal recipe for "FSM ticks, decisions off"

This is a **candidate ladder**, ordered by cost, with the branch that decides it. It is not proven;
step 4 is the fallback the previous pass already specified.

1. **Leave the enabled bit alone.** Do not call `SetEnabled(false)` on the copy's behaviour/AI component;
   `*(u32*)(bhv+4) & 0x04000000` must stay set (that is the whole of `GetEnabled`, §3.1).
2. **Leave `m_DriveEntity` alone (true).** It is the only field known to affect whether the body is
   *simulated*, and the movement machine is the prime suspect for producing the node list. If the copy
   snaps/flies with it true, that is a *position-authority* problem to solve with the transform write, not
   with this flag — the flag is currently doing two jobs.
3. **Disable only the decision sub-object**, exactly the way the engine does it in `0x54DFA0`:
   `(*(void (__thiscall**)(int,int))(*(u32*)(bhv+0x24)+36))(*(u32*)(bhv+0x24), 0);`
   then `sub_52C260(bhv+0x24, entity)` and `(*(...+40))(bhv+0x24)` if the engine pairs them (it does in
   `0x54DFA0`). Null-check `bhv+0x24` first.
4. **Read `cnt = *(u16*)(helper+0x106)` and whether 107 is among the dwords at `helper+0xE0`.**
   * `cnt > 0` and 107 present → **(A)**: `DoEnterFight` works unchanged, nothing else to do.
   * `cnt > 0` and 107 absent → the machine **is** ticking but selects another node (§7 `nodeId`); the
     fix is to make the copy enter node 107, not to enable more AI. `[UNPROVEN]` how; the transition
     handlers are data records (§2).
   * `cnt == 0` → the producer is downstream of what was switched off → **(B)**: there is no finer gate
     that keeps this list alive. Enabling the behaviour is the cost.

**If it is (B), say so plainly: the copy would run its own node selection and its own AI — it would pick
alert/fight nodes and fight the mirror for the entity.** The supported route is then the one in
`do-enter-fight-2026-11-21.md` §6: bypass the existence gate and drive the state push directly
(`sub_59AA90(helper+0xE0)`, `*(u32*)(helper+0x120) = sub_1D41080`, `sub_1D632E0(3235)`,
`sub_1D41080(helper,&handle)`, `sub_1D659D0(3235)`), with the two null-guards it lists.

---

## 6. Risk list — what else the tick drives, and whether a gate exists

| # | driven by the same machine | visible failure on a copy with no AI | existing gate |
|---|---|---|---|
| 1 | root motion / pose | body stands, or slides | **verified**: `m_DriveEntity=false` (`DECOMP-AUDIT.md:103`, `MODLOG.md:3073`). Re-enabling it re-creates the old "controller fights the drive" freeze unless the transform write wins (`authority-model.md` C5) |
| 2 | animation state (`+0xA70` state id, `+0x490` callback) | the machine pushes its own state onto a body whose clip the mod sets via `SetTargetAction` → anim fight | none found |
| 3 | `SetEnabled`'s `vtbl+0xA8` notification (`0x7140B1`) | enable/disable re-registers the object elsewhere; unknown side effects | none; `[UNPROVEN]` what slot 42 does |
| 4 | `+0x24` owner rebind `sub_52C260(+0x24, entity)` + `vtbl+40` | disabling `+0x24` *outside* `0x54DFA0` skips the rebind/follow-up → stale owner | only by replicating the `0x54DFA0` sequence |
| 5 | context scope creation `[helper+0xC]` (`0x1D49ED0`) | none — lazy, idempotent | n/a |
| 6 | slot 160 `PerformCombo` (`0x1D505E0`) | dereferences `[scope+0xC]` with **no null check** (`0x1D5063E mov esi,[ecx+0Ch]; 0x1D50641 cmp [esi+74h],0`) → the live `[FI] EXCEPTION` | none; null-guard the scope's entity pointer before any combo/action slot |
| 7 | locomotion / navigation | machine-driven moves vs the mirrored transform | the mod's transform authority; no gate on the machine |
| 8 | reaction selection | owned by the AI decision layer → off by construction if (A) holds | `+0x24` enable |

---

## 7. Runtime fields to log (the one probe that decides A vs B)

```
helper     = *(u32*)(hg + 0x90)                 // unchanged from the previous pass
cnt        = *(u16*)(helper + 0x106)            // **the decisive word** — 0 ⇒ producer not running
ids[i]     = *(u32*)(helper + 0xE0 + 4*i), i < cnt   // look for 107 (0x6B)
path[2]    = *(u16*)(*(u32*)(helper+0x118) + 4) // NEW, log beside gid: (3,4)=Ground, (377,378)=parked
path[3]    = *(u16*)(*(u32*)(helper+0x118) + 6) // what the plugin already logs as gid
enabledBit = *(u32*)(bhv + 4) & 0x04000000      // 0 ⇒ the component is disabled (SetEnabled state)
has24      = *(u32*)(bhv + 0x24)                // decision sub-object present?
driveEnt   = *(u8* )(cc  + <m_DriveEntity off>) // the mod already owns this offset
```

Discriminator, written down before the run:

* `cnt > 0` **and** 107 ∈ ids → **(A)**: finer gate works; `DoEnterFight` needs no bypass.
* `cnt > 0` and 107 ∉ ids, stable across 2 frames, `path[3] == 4` → the machine runs and parks the copy
  in another node; node id (`*(u16*)(m+4)`, §2) tells you which. Not (B) yet.
* `cnt == 0` on 2 consecutive frames with `enabledBit != 0` and `driveEnt != 0` → the producer is gated by
  something not touched by this pass → **(C)**, escalate with the two new suspects cleared.
* `cnt == 0` with `enabledBit == 0` → **(B)** for the component as written; re-test with §5 step 3.

Also worth logging once, because it costs nothing and names the node: `nodeId = *(u16*)(m + 4)` and
`stateId = *(u32*)(*(u32*)(m + 0xA70))` where `m` is the machine root of §2 (they are 107 / 677 while
the copy is in the Ground locomotion node, 378 for the parked population).

`[UNPROVEN]` how to obtain `m` from the mod's handle. `sub_1CC9770` reaches it as `*(_DWORD*)this` for its
own `this`, and `sub_1CC3FA0` as `*(_DWORD*)(*(_DWORD*)this + 160)` (i.e. `+0xA0`) — the two callers use
*different* bases for what is almost certainly the same machine, and I did not trace either back to a
handle the mod holds. Do not write to `m` on this evidence.

---

## 8. Verdict

**(C) undetermined — with the finer gate located, its sufficiency unproven.**

* **A `/` a sub-object or flag exists, and here it is:** `CharacterBehavior`'s `+0x24` sub-object, enabled
  and disabled by its own `vtbl+36(bool)` and toggled by the engine at `0x54DFA0` (vtable slot 21 of
  `0x1E4FAB0`), independently of the component's `m_ObjectFlags` bit. Secondary: `PhysicComponent::
  m_DriveEntity`, an independent motion gate the mod already writes.
* **What is not proven:** that `helper+0xE0` is filled downstream of `+0x24` (or of `m_DriveEntity`).
  The list is built by the human movement/context machine from **data-configured node ids** (§1–§2), and
  the tick entry that pushes into it was **not located** this pass. So neither (A) nor (B) can be declared.
* **The premise correction that matters:** `SetEnabled(false)` on the behaviour component clears one bit
  in that object's header and fires its `vtbl+0xA8`; the vector that `DoEnterFight` consults belongs to a
  **vtable-less `0xA80` scratch block owned by the movement context**, so the two are not trivially
  linked. `do-enter-fight-2026-11-21.md`'s `(B) — the copy's state machine does not run` should be read as
  **unverified**, not established.

### Checks done / not done (so (C) is auditable)

**Done:** `0x1D22EC0` (full) · `0x1D65D40` consumer + `sub_59AA90` reset sites · `0x1CC9770` (full) ·
`0x1CC3FA0` (full) · `0x191B3C0` (full) · `0x1D25800`, `0x1D25870`, `0x1D264C0` (full — the node
predicates) · `0x7130C0` (full) · `0x714080` (full) · `0x7140C0` + its single caller `0x12479D0` (full) ·
vtable dumps `0x1E4FAB0` (64 slots), `0x1E46778` (24) · `xrefs_to` `0x714080` (100+), `0x7140C0` (1),
`0x59AA90` (100+), `0x1D22EC0` (100+), `0x1CC9770` (1), `0x1D65D40` (1, prior pass), `0x54DFA0` (vtable
slot + one 9-byte forwarder at `0x495A60`), `0x7175B0`, `0x73D810`, `0x79F010` (each a vtable slot) ·
byte sweeps: `test [r+4], 4000000h` (185 sites), `mov [r+0x108],r16` (11, none in the human range),
`mov [r+0xE0],r32` (380, none attributable), `mov [r+0x106],…` (0), `mov r32,107` immediates (5 in
`0x1C00000–0x1E00000`) · `known.py 0x6B / 0x2A5 / 677`.

**Not done — each is a stated gap, not a negative:** the body of vtable slot 42 (the `vtbl+0xA8` notify);
the ~60 unread slot bodies of `0x1E4FAB0`; the function that pushes into `helper+0xE0` (byte sweeps for
direct `disp32` stores returned nothing, so it goes through a register-held base and needs a
`xrefs_to`-on-the-vector-object or a live watch); the `+0x1C`/`+0x24` class identities; whether
`m_DriveEntity` gates the movement machine; whether `sub_4061F0(2688,0x10,…)` zero-inits (the ctor zeroes
all `0xA80` bytes itself, so this now only matters for the reuse path).

---

## 9. Provenance

IDA session `b4b087d7` on `AC4BFSP.exe.i64` (imagebase `0x400000`), opened and **closed with save
confirmed** at the end of the pass. `set_bytes`/patching: none. Names used: only the project's own
evidence (`do-enter-fight-2026-11-21.md`, `enter-fight-refusal-2026-11-21.md`, `ai-alert-state.md`,
`IDB-2026-10-29/names.md:111`, `SHIP-RE.md`, `logs/ai/vt_class_map.txt`) plus the reconstructed header
`ref/wt-shipmirror/src/Scimitar/Components/PhysicComponent.h`. No vtable→class label is used as
behavioural evidence (rule: a name is a lead).
