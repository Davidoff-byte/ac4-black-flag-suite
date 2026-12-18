# Naval: boarding bit 95, naval-list classes, sinking path — static, 2026-11-27

Status: **STATIC ONLY.** Nothing was built and the game was not launched. `src\` was not edited.

```
BINARY  : AC4BFSP.exe, private idb copy D:\AC4-RE\ida-sp3\AC4BFSP.exe.i64, session 6a12fe9d (imagebase 0x400000).
          MP: D:\AC4-RE\ida\AC4BFMP.exe.i64, session a779cbe8 (read-only, find_bytes only).
IDB EDIT: define_func 0x012E32C0..0x012E35D7 in session 6a12fe9d only (it was "Not a function"; prologue 55 8B EC
          found at 0x12E32C0 by a raw scan of 0x12E3000..0x12E3330). No other idb change.
TOOLS   : decompile / disasm (paged: 200 insns per page, because one 1000-insn call returned only 10 lines) /
          find_bytes (limit 10000, every cursor done=true) / xrefs_to (limit 50..1000, more=false everywhere) /
          get_int / get_bytes; ops\tools\known.py for every hash.
NAMES   : no conclusion rests on a function name. Class names come from class-info string pointers that were read
          (0x02692CC4 "WatercraftAttributes", 0x026DBD3C "ShipAISettings"). Property names come from known.py hashes.
```

---

## 0. The fact the three questions share: `GcLShip+0x40` is the statechart's active-state bitmap

`sub_9F9E50` is the **only** write site of that bitmap found (see family coverage in §1a). It runs when the generic
statechart **enters** a state:

```
009F9EA0  mov [edx+edi*4], eax              ; append state instance to the active list (this+4, count u16 this+0xA)
009F9EA3  movzx ecx, word ptr [ecx+42h]     ; ecx = state descriptor -> u16 index at desc+0x42
009F9EA7  mov eax, [ebx+40h]                ; ebx = statechart object (the GcLShip) -> bitmap pointer at +0x40
009F9EAC  shr edx, 5 / lea eax,[eax+edx*4] / and ecx,1Fh / mov edx,1 / shl edx,cl
009F9EBF  or  [eax], edx                    ; bitmap[idx>>5] |= 1 << (idx&31)
```
Call chain: `sub_A01BA0` (do transition) -> `sub_A01750` (enter state, single caller of 0x9F9E50 at 0xA01792) -> `sub_9F9E50`.
The matching clear is `sub_9FED90` (exit state), `0x9FEFF3 and [eax], edx`.

Events are posted with `sub_A014A0` = `thiscall(obj, u16 eventId, int 0)`, `retn 8`, which forwards to `[obj+0x20]`
(`0xA014D4 mov ecx,[ecx+20h]`). **Event ids are runtime values, not constants.** `sub_11F20D0` assigns them from a
counter: `0x11F2177 call sub_9F17B0` (`return word_27F63F8++`), then `0x11F2181 mov dword_4DEAD5C, eax`. A mod must
read `*(uint16_t*)0x4DEAD5C` etc. at run time.

### 0a. The GcLShip "health" sub-chart, decoded from `sub_11F20D0` (static descriptors, quoted)

States are made by `sub_9FDF50(desc, 0, parent)` (`0x9FDF50`: `*(this+9)=parent; depth=parent.depth+1`). Transitions are
made by `sub_9F1610(T, 0, from, evt, evt, to)` (`0x9F1610`: `+4 from, +0x10/+0x12 event, +0x14 to`). Descriptor layout,
read from the bytes: `+0x0C` transition list, `+0x14` handler-binding list (`+0x0C` of each binding = callback), `+0x24`
parent, `+0x28` initial child, `+0x42` u16 bit index.

| desc | idx (`+0x42`) | role (from its transitions and handlers) | handler (binding -> fn) |
|---|---|---|---|
| `0x028E9740` | 96 | parent. `+0x28` initial child = `0x028E9568` (read: `0x28E9768 = 028E9568`) | — |
| `0x028E9568` | 91 | **Normal / afloat** (initial) | `0x28E85B4 -> 0x121E640 -> sub_1211EE0` = the **hull regen** |
| `0x028E96D0` | **95** | **Incapacitated / boardable** | `0x28E8604 -> 0x120FBF0 -> sub_1205280` (sinks if > 1000 m, §3) |
| `0x028E9618` | 94 | **Sinking** | `0x28E85C8 -> 0x1224280 -> sub_121F710` (posts the "sunk" event); `0x28E85DC -> 0x1203F40` |
| `0x028E95B8` | 93 | **Sunk** | — |
| `0x028E9678` | 92 | repair/respawn wait | `0x28E85F0 -> 0x12242A0 -> sub_121FC90` (timer -> hull = max -> back to 91) |

Transitions (the from and to states were resolved by tracking `[ebp+var_xx]` from the state-creation sequence; for example
`0x11F2BB9 mov ecx, offset unk_28E96D0` ... `0x11F2BCE mov [ebp+var_8C], eax`):

```
0x11F372A  T 0x4DEB268  evt dword_4DEAD5C  91 -> 95     ("incapacitate")
0x11F374B  T 0x4DEB280  evt dword_4DEAD94  91 -> 92
0x11F376C  T 0x4DEB298  evt dword_4DEADE0  91 -> 94     ("sink")
0x11F37D5  T 0x28E82E0  evt dword_4DEADE0  95 -> 94     ("sink" from boardable)
0x11F3790  T 0x4DEB2B0  evt dword_4DEAD7C  94 -> 93     ("sunk")
0x11F37B1  T 0x4DEB2C8  evt dword_4DEAD98  92 -> 91
```
Cross-check with the static lists: 91's `+0x0C` = `{4DEB268, 4DEB280, 4DEB298}`, 95's `+0x0C` = `{28E82E0}`, 94's = `{4DEB2B0}`,
92's = `{4DEB2C8}` (read from `0x28E9558..60`, `0x28E96CC`, `0x28E9614`, `0x28E9670`).
**No transition leaves 95 except the sink event.**

---

## Q1 — Boarding

### 1a. Every writer of bit 95 — VERDICT: bit 95 = "state `0x028E96D0` is active"; the only bitmap set is `0x9F9EBF`

* `BoardingCondition` predicate A (`0x0121F3B0`) tests bit `*(u16*)(*off_28E9720 + 0x42)`. `off_28E9720` -> `0x028E96D0`
  (get_int). `0x28E9712` = 95.
* The bit is set only when the engine enters state 95. Within this chart that happens only through transition `0x4DEB268`
  (event `dword_4DEAD5C` from state 91). The initial child of 96 is 91, so 95 is never entered as a default state.
* Posters of `dword_4DEAD5C` (xrefs_to, 6 hits; 3 are in the initialiser):
  1. `0x1225C28` in the hull setter `sub_1225A10`, quoted in Q3 — **the normal path**.
  2. `0x1228282` `sub_1228260`: `if (vt[436](ship) <= 0.0) sub_A014A0(ship, dword_4DEAD5C, 0)`. `vt+436` = `0x121F1A0` =
     `return *(float*)(this+0xD0)`, so the condition is hull <= 0. It is a handler bound through `0x26A18D0`; which state it
     is bound to was **not** resolved.
  3. `0x120488A` `sub_12046C0` (handler registered at `0x120FB4C`): posts it when message field `a5[2] == 2` and the
     message handle equals the ship entity (`v5[41]`). The meaning of the message is **UNVERIFIED**.

Encoding families checked for writers of a statechart bitmap (whole image, raw bytes, so undefined code is included).
Seeds: all 56 `movzx r32, word [r32+42h]` (disp8, non-SIB) forms, `0F B7 /r 42`, 1569 hits. Each hit was disassembled
for 16 instructions and checked for `or|and|xor|bts|btr|btc [mem]`. Positive control: 0x9F9EA3 was among the hits.
The hits:
`0x9F9EBF or [eax],edx` (set), `0x9FEFF3 and [eax],edx` (clear). Six unrelated hits were looked at and rejected:
`0x124CB5F`, `0x179D58B`, `0x179D5B0`, `0x10641CB`, `0x12E5D75` (byte flags at other offsets), `0x60E531 xor [esi],ecx`.
`bts/btr/btc` in `0x9F0000..0xA10000`: 0 hits (an insn_query, **no positive control**).
**Not covered:** SIB-addressed `[r+r*s+42h]`, an index loaded through a plain 16-bit `mov`, and whole-bitmap copies
(memcpy or serialization of the mask). So the claim "only setter" is complete for the families above and `[UNPROVEN]`
outside them.

**Condition that sets it** (from the setter, §Q3 quote): hull store with `0 < newHull <= maxHull * ShipAISettings.IncapacitatedHealthRatio`
**and** `v24 != 0`. `v24` is cleared (`0x1225AEC` -> `LABEL_23`) if `GcLShip+0x398 != 0` (the "player ship" byte) **or**
`*(GcLShip+0x540) == 0` (the boardable byte that `sub_1207960` writes). It is also cleared if the attacker handle `+0x5D0`
resolves to an entity and that entity's class is neither 7 nor 12, or `sub_495F80()` is false, or `sub_11BBEF0(...)` is false.
**Correction to boarding-threshold-2026-11-20.md:** `+0x540` is not only predicate B. It is also a **precondition for the
engine ever entering 95**.

### 1b. `params+0x58` — VERDICT: `ShipAISettings.IncapacitatedHealthRatio`, default 0.1

* `sub_163FD20(entity)` (`0x163FD20`) does `sub_5200C0(entity, off_28BD6EC)`. `off_28BD6EC` -> class-info `0x028C14F8`
  (`+0x0C` -> "WatercraftAttributes", size `0xC4`). It then follows the handle at that component's `+0x78`. If there is no
  such object it falls back to `sub_193D8F0(*(entity+0x5C)) + 0x69C`, a global settings object (`sub_193D890`, 0x1AE0 bytes).
* The embedded `+0x69C` object is built by `sub_162A9C0` (`0x193B7E6 call`): vtable `0x026DC920`. Slot 5 `0x162A9B0` returns
  `off_29B68EC` -> class-info `0x029BBFF0`, whose `+0x0C` -> **"ShipAISettings"**, size `0x68`. The ctor writes
  `*(this+22) = 0x3DCCCCCD` (**+0x58 = 0.1f**) and `*(this+23) = 0x40000000` (**+0x5C = 2.0f**).
* Property table at `0x29B6930` (stride 0x20; `+4` hash, `+0x10` = offset<<18):
  `0x29B6AF0: hash 0x7C4250A3, 0x1600000 -> +0x58`, `0x29B6B10: hash 0xC32DA255, 0x1700000 -> +0x5C`.
  `known.py`: `0x7C4250A3 = IncapacitatedHealthRatio`, `0xC32DA255 = IncapacitatedImmunityTime`.
* A per-ship override is possible through WatercraftAttributes `+0x78`. Its values are data and were **not** read.
  `[UNVERIFIED]` whether a given ship uses the default.

### 1c. What must be true on the guest's local copy for boarding — partial

Statically required on the **ship object the guest's engine evaluates** (the guest's local GcLShip, not the host's):
1. `GcLShip+0x540 != 0` — predicate B and the `v24` gate (`sub_1207960(obj,1)`, its existing engine setter).
2. bit 95 — **enter state 95 through the engine**: `sub_A014A0(obj, *(u16*)0x4DEAD5C, 0)` while the ship is in state 91.
   This is better than the current raw `|= 0x80000000` (`SetBoardBit95`). A raw write sets only the bit. It does not
   append the state instance (`0x9F9EA0`), and it does not install 95's handler (`sub_1205280`) or its sink transition
   `0x28E82E0`. It also leaves state 91 active, so **regen keeps running**, because regen is state 91's handler.
3. Boarding sub-chart: parent `0x028EA528` (idx 50, initial child `0x028EA4C8` = idx 48, read at `0x28EA550`). Its children are
   48 and `0x028EA470` = idx 49. `49 -> 48` on `dword_4DEAE04`; `48 -> 49` on `dword_4DEAE0C`. `sub_122DF00` (handler of a
   ship message, message type at `a3+0x34`) posts `4DEAE0C` for type 7 when this ship is the message's second handle
   (`a3+0xA8`). It posts `4DEAE04` for type 12. `sub_1235600` logs `"No Boarding"` when bit 49 is **clear** (it tests
   `off_28EA4C0` -> `0x028EA470`).
   **The producer of the type-7 / type-12 messages, i.e. the code that starts a grapple, was NOT found.** `[UNPROVEN]`.
   So it is not known which side's engine starts the boarding when a guest player grapples.

### 1d. Completion and objective replication — VERDICT: completion is computed; objectives have Start/TryComplete functions

* `sub_12DBDB0(battle, obj)` (7 callers, all in `0x12E31A0..0x12FDA40`) = activate. It calls `sub_14AA010(obj)` (start:
  guard `State != 1`, side effects `sub_162C700(obj+8)` and `obj+0x10 vt[+0x44]`, then `0x14AA033 State = 1`) and appends
  obj to the active list `battle+0x174` (count u16 `+0x17A`).
* `sub_12E32C0` (newly defined) = tick. For each active obj it calls `sub_14AA0B0` (TryComplete: `State==1` and
  `sub_5D0A50(0)` true, then `sub_162C700(+0xC)`, `sub_49AF70(+8)`, `vt[+0x48](+0x10)`, `0x14AA0F6 State = 2`). Then:
```
012E33C0  v35 = (completedCount == activeCount)
012E34DE  cmp byte ptr [ebx+2D4h], 0 ; jnz skip
012E358E  mov eax, dword_4DEE22C ; push 0 ; push eax ; mov ecx, ebx ; call sub_A014A0   ; battle-complete event
```
  **The battle completes when every active objective has State == 2** (and `battle+0x2D4 == 0`). There is no setter, and
  none is needed: if the guest's objective holds State 2, TryComplete returns early (guard `State==1`) and that objective
  counts as complete.
* Replicating the six slots: wire field `objState[6]` (0..2) plus an activation mask. On the guest:
  * host 1, guest 0 -> `sub_14AA010(obj)`. This is the engine's own start, including its side effects. Do not write the
    raw 1 (it skips the side effects).
  * host 2, guest 1 -> raw `State = 2`, which is the engine's own final store at `0x14AA0F6`. This skips the completion
    side effects (`+0xC`, `+8`, `+0x10` vt+0x48). `[UNVERIFIED]` what they draw.
  * Then let the guest's own tick fire `dword_4DEE22C`. Oracle: count the guest's posts of that event.
  * Caveat: `sub_12DBDB0` is the only path into the active list. A slot the guest never activated is **not counted**, so
    the guest must also call `sub_12DBDB0` for slots the host activated. That call does Start, so use it instead of
    `sub_14AA010` when the slot is missing from `+0x174`.

---

## Q2 — noClass

### 2a. Who adds to `[mgr+0x3E8]` — VERDICT: one add, two removes, one clear; every entry is a GcLShip's entity

Raw sweep of `EE 03 00 00` (108 hits) and `E8 03 00 00` (545 hits). Each hit was decoded at `h-2..h-4` and kept when it
decodes as a `[reg+3EEh]` / `[reg+3E8h]` operand. Writers of the u16 at `+0x3EE` in naval-manager code (the functions
also read `+0x3E8` with stride `0xD0`):

| site | insn | function | role |
|---|---|---|---|
| `0x109B607` | `mov [edi+3EEh], ax` (ax = count+1) | `sub_109B500` | **RegisterShip(mgr, entity)**, with dedup: `0x109B543` compares each entry's entity |
| `0x107D2C2` | `add [edi+3EEh], cx` (`--count`) | `sub_107D1D0` | **UnregisterShip(mgr, entity)** |
| `0x107CAF8` | `call sub_1069D20(this+0x3E8)` after `lea` at `0x107CAEB` | `sub_107CAA0` | list reset |
| `0x109B5EE` | `lea ecx,[edi+3E8h]` -> `sub_106A020` | `sub_109B500` | grow |

Callers: `0x109B500` has exactly 1 xref, `0x12350C2` in `sub_12350A0`:
`sub_109B500(v2[348] /*GcLShip+0x570 = mgr*/, ..., v2[41] /*GcLShip+0xA4 = entity*/)`, with `v2 = *(this+0xC)` = the
GcLShip that owns the state. That is the OnEnter of state vtable `0x026A1610` (thunk `0x1236130`).
`0x107D1D0` has 2 xrefs: `0x121F889` (state 94's handler, when the hull is under water, just before posting "sunk") and
`0x12353CB` (`sub_12353B0`, presumably the same state's exit — `[UNVERIFIED]`).
**So the list holds exactly the entities of GcLShips that entered that state**, including the player's Jackdaw
(`0x12352AC` tests `+0x398 / +0x399` right after registering). An entry stays from that state's entry until it sinks
(or until the `0x12353CB` path). An entity without a GcLShip cannot be in the list through this path.
Other `+0x3EE` writers in the image (`0x134508A`, `0x13475FD/0x134760C`, `0x1348325`, `0x16A7DFE`, `0x16B4A01`,
`0x16D5DDF`) belong to other classes (other array owners) and are **not** shown to touch the naval manager.
`[UNVERIFIED]` that they never get a NavalManager `this`.
Families covered: `mov/add/cmp/movzx [reg+disp32]` and `lea reg,[reg+3E8h]`. **Not covered:** a pointer to `+0x3EE`
passed to a callee from outside these functions, and SIB forms.

### 2b. The class field and why it can read 0

* `entity+0x9C` is a generic packed type word. Its 6-bit field at bits 9..14 is written by `sub_6B58A0`
  (`*this ^= (*this ^ (a<<9)) & 0x7E00`). The caller that resolves to the entity is `sub_134DE70`
  (`a1[33] = *a1 + 0x9C; sub_6B58A0(a1[33], *a2)`). That is a **reflection property setter** registered in `sub_1373210`
  (`0x13742AB`, `0x1374AE5`), so the class comes from entity data at load time. It is copied in templates by `sub_6B7A00`.
* **The engine itself classes the list the same way the mod does.** `sub_1096870` and `sub_1096A00` walk `[mgr+0x3E8]` and
  compare `sub_11AA850(entity) == cls`, with the same gate. So a list entry whose gate fails is class 0 for the engine
  as well. `S+0x3C8` is only a cache of `sub_11AA850` and is not a better source.
* **Mod-side causes found in `phase1.cpp`.** Neither is proven to be the 922 — they are code facts, and §2c tests them:
  1. `fillShipState` (phase1.cpp:5200) sets `es.arch` **only if `ShipMirrorEnabled()` or `ShipClassBindMode()` on the
     machine that captures (the host)**. `ShipClassBind` is re-read every second (5194). If the host runs with both 0,
     every record is class 0. "All 20 in a window" fits a host-side flag state.
  2. `GetShipEntity` (4551) takes `hc->+0x00` unconditionally. The engine resolves an entry as
     `entity = h[0] & (h[2] >> 31)` (`0x10968CA`, `0x109B53B`, `0x107D252`). A handle whose `h[2]` sign bit is clear is
     **null for the engine**, but the mod still reads an object there, possibly a stale or unloaded one, and its +0x9C fails
     the gate.
* What kinds of entity have a GcLShip and carry class 0 (rowboats, wrecks, convoy members)? **Not established statically.**
  The 922 are not explained by the engine data until 2c runs.

### 2c. Recommended class source, and the probe that decides it

`cls = (h[2] < 0) ? sub_11AA850(h[0]) : INVALID`. This is engine-equivalent (`0x11AA850`), reading the entity at
`GcLShip+0xA4` = the list entry. Fallback when it is 0: send `raw9C = *(u32*)(ent+0x9C)` and `maxHull = GcLShip+0xB4`. The
guest then matches by `maxHull` within ±1 %, which is the existing proven discriminator.
Probe `[Coop] ShipClassProbe` (default 0, host side, once per 5 s, read-only): for every entry log
`[ShipCls] i=%d h2sign=%d vt=%08X raw9C=%08X tag=%u sub=%03X cls=%u gcl=%p p398=%u maxHull=%.0f state=%s mirror=%d scb=%d`.
Here `state` = the set of bits 91..95 from `GcLShip+0x40`.
PASS = every `cls=0` line falls into a named bucket: `h2sign=0`, `mirror=0 scb=0`, or `tag/sub != 3/0xE8` together with
gcl and maxHull. FAIL = `cls=0` with `h2sign=1`, `tag=3 sub=0E8` and a nonzero raw field, which would be a parsing bug.
Negative control: the local Jackdaw must log `cls=7`.

---

## Q3 — Sinking agreement (D-004)

### 3a. Engine path from hull <= 0 to sunk — VERDICT: an event-driven state machine; the trigger is `sub_A014A0(ship, dword_4DEADE0, 0)`

Hull setter `sub_1225A10` (slot `+0x12C` -> thunk `0x12279B0`), decompile quoted:
```
01225A3F  if (v4 > a2 && (+0x160 & 1)) return;              ; damage blocked by flag
01225A7E  if ((+0x160 & 8) && a2 < 1.0) a2 = 1.0;           ; "unsinkable" flag
01225AEC  if (+0x398 || !*(+0x540)) v24 = 0 (LABEL_23)      ; player ship / not boardable -> no incapacitate path
01225B95  v10 = vt[440]()(maxHull) * ShipAISettings.IncapacitatedHealthRatio
01225BC2  if (v24 && v10>1 && !+0x7C0 && hull>1 && a2<1) a2 = 1.0   ; an eligible ship cannot die in one hit
01225BE0  if (a2 > v10) goto store
01225BEA  if (a2 <= 0)  evt = dword_4DEADE0  (SINK)
01225C05  else if (!v24) goto store; else { if(!pred95) { sub_408D70(IncapacitatedImmunityTime); +0x7C0=1 } evt = dword_4DEAD5C }
01225C33  sub_A014A0(this, evt, 0)
01225C38  +0xD0 = a2 ; sub_1220B60(this)   ; damage tier
```
All posters of the sink event `dword_4DEADE0` (xrefs_to, 7; 3 in the initialiser):
`0x1225BEA` (hull <= 0, above) · `0x12251ED` `sub_1225030` (a timer `+0x6B8` expires while `pred95`, state `0x028EA930`
idx 82) · `0x1205379` `sub_1205280` (state 95's handler: ship more than 1000 m from `sub_105B470(+0x570)`) ·
`0x122E1DA` `sub_122DF00` (ship message type 12 with outcome `a3+0x98 == 4`, i.e. the player chose "sink" after boarding).
After that: state 94 -> `sub_121F710` waits until the hull is below the water line (`v37 > z + 2*(+0x504)`), calls
`sub_107D1D0` (unregister) and posts `dword_4DEAD7C` -> 93.

**Disabled vs sinking:** at a hull store, `0 < h <= ratio*max` **and** eligible (`v24`) -> 95. `h <= 0` -> 94.
Otherwise nothing changes. Once in 95, only the sink event moves the ship on (the timeout, distance or boarding-outcome
paths above).

**Can it be triggered on a mod-driven ship?** Yes. The transition needs only the event and the current state (91 or 95).
It does not read `+0xD0`. Two cautions:
1. A raw `+0xD0` write never posts anything.
2. Driving the guest copy through slot `0x12C` posts whatever the guest's local gates decide. For example a value <= 0
   sinks the ship locally, and the `v24` gates are evaluated against the **guest's** attacker handle. So a guest-side hull
   drive can sink, or fail to incapacitate, on its own.

### 3b. Design — the host decides, the guest applies through the engine

* Host: per ship, `hstate` = the lowest of bits {91,92,93,94,95} set in `*(u32*)(GcLShip+0x40)` (dword 2 = bits 64..95;
  91..95 = bits 27..31). Publish it with the hull percentage. 1 byte, already in the ship lane.
* Guest (player-update thread, the same thread the existing setter calls use):
  * host 95, local 91 -> `sub_1207960(obj,1)` if `+0x540 == 0`, then `sub_A014A0(obj, *(u16*)0x4DEAD5C, 0)`.
  * host 94, local 91 or 95 -> `sub_A014A0(obj, *(u16*)0x4DEADE0, 0)`.
  * host 93 -> nothing. The guest's own 94 handler finishes the sink. If the guest is still in 94 after N s, log it; do not force it.
  * Hull: keep driving through `0x12C`, but **clamp to >= 1.0 while host hstate is 91 or 95**. The host owns the sink.
  * While the guest is in 95, suppress `sub_1205280`'s distance sink. It measures from the guest's own
    `sub_105B470(+0x570)` (`[UNVERIFIED]`: assumed to be the guest's player ship), so a ship near the host can be > 1000 m
    from the guest. Option: guest-side hook that skips the post when the ship is host-owned (flag).
* Flags (all default 0): `[Coop] ShipStateSync`, `[Coop] ShipStateSuppressDist`, `[Coop] BoardObjectiveSync` (exists),
  `[Coop] ShipClassProbe`.
* Oracle lines:
  * `[ShipSt] key=%08X host=%u localBefore=%u posted=%s localAfter=%u` (after = the bits read on the next frame).
  * PASS: `localAfter == host` within 1 frame, for 95 and 94. FAIL: any mismatch held for more than 1 s, or a guest-side
    sink without host 94 (`[ShipSt] UNSANCTIONED sink key=...`, logged from a counter on `dword_4DEADE0` posts per ship).
  * Negative control: an untouched host ship stays 91 on both machines, and a guest post to a ship already in 94 does
    nothing (no transition exists from 94 on `4DEAD5C`).

---

## MP (AC4BFMP.exe, session a779cbe8)

```
CLAIM   : NEGATIVE — AC4BFMP.exe contains none of the naval classes or code above.
METHOD  : find_bytes over the whole image (raw, includes undefined code) for the ASCII names "GcLShip", "ShipAISettings",
          "WatercraftAttributes", "NavalBoardingSettings", "GcLBoardingBattle", "BattleObjective", "Naval"; for the ids
          0x05730419, 0xEFA05EE0, 0x7C4250A3, 0xFA2FED16 (LE); for the exact byte sequences of 0x9F9EA3 (bitmap insert),
          0x1207968 (boardable setter), 0x1225BE0 (hull setter core), 0x109B600 and 0x107D2BB (list add and remove);
          and the register-independent core "C1 EA 05 8D 04 90 83 E1 1F BA 01 00 00 00 D3 E2".
COVERED : SP = positive control for every pattern (GcLShip 5, Naval 50, each id >= 1, each sequence 1 hit); MP = 0 for all.
          The generic statechart exists in MP in some form ("0F B7 49 42" = 44 hits), but not with this exact insert sequence.
NAMES   : the strings are only used as presence tests.
```
So MP gives no naval equivalent. The statechart mechanics (event post / enter / bitmap) were not matched in MP, and that
is not needed for these questions.

---

## Implementation plan (no src change made)

| # | lane | wire | thread | oracle | control |
|---|---|---|---|---|---|
| Q1 | replace raw `SetBoardBit95` with `sub_A014A0(obj,*(u16*)0x4DEAD5C,0)` after `sub_1207960(obj,1)`, behind `[Coop] BoardEnterEngine=0` | host `hstate` | player-update | `[Board] S2e bit95=1 bit91=0 regenStopped=1` (hull is not restored over 5 s at less than max) | S1 (setter only) must stay `bit95=0`; untouched ship `bit91=1` |
| Q1d | objectives: activate with `sub_12DBDB0` / `sub_14AA010`, complete with raw `2` | `objState[6]`, `activeMask` | player-update | guest posts `dword_4DEE22C` when the host does; `[CoordS] obj ... after2s==applied` | slots the host never activated stay 0 |
| Q2 | `ShipClassProbe`; fix the h2 sign; capture `arch` without depending on flags | `arch`, `raw9C`, `maxHull` | host capture | `[ShipCls]` lines all bucketed | Jackdaw `cls=7` |
| Q3 | `ShipStateSync`, hull clamp, distance-sink suppression | `hstate` | player-update | `[ShipSt]` PASS/FAIL above | untouched ship stays 91; a post in 94 is a no-op |

Every engine call above needs a `decomp/units.json` receipt: `0xA014A0`, `0x1207960`, `0x12DBDB0`, `0x14AA010`, `0x11AA850`.

## UNVERIFIED / UNPROVEN

1. The producer of ship messages type 7 and 12 (`sub_122DF00` input), i.e. the grapple/board start path (1c).
2. Bitmap writers outside the covered families (SIB, 16-bit mov index, bulk copy or serialization).
3. The state binding of `sub_1228260` (hull <= 0 -> `4DEAD5C`) and the meaning of `sub_12046C0`'s message (`a5[2]==2`).
4. Whether per-ship WatercraftAttributes `+0x78` overrides IncapacitatedHealthRatio (0.1 default) for real ships.
5. What `sub_408D70(IncapacitatedImmunityTime)` arms, and its unit (the old note's "30000 ms *" is not re-verified).
6. That `sub_105B470(GcLShip+0x570)` is the local player's ship (used by the 1000 m sink).
7. The objective completion side effects (`+0xC`, `+8`, `+0x10` vt+0x48) that a raw State=2 skips.
8. Which entity kinds produce `cls=0` (2b): runtime only, decided by the 2c probe. The two mod-side causes are code facts, not yet tied to the 922.
9. `0x12353CB` as a second unregister path (the state exit), and the other-class `+0x3EE` writers never seeing a NavalManager.
10. Posting `4DEAD5C` from outside the engine's own call sites while the statechart is mid-dispatch. The event is queued
    (`sub_A00FD0` branch `*(+8)+60 > 0`), which reads as safe; not run.
