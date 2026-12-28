# Boarding: what `BoardingCondition` actually tests, and where the hull threshold lives — static, 2026-11-20

Status: **STATIC ONLY. Nothing executed, nothing built, game not launched.** Answers OPEN O11's remaining
question ("hull threshold, only 5 % tested") and settles *which* of the two bytes written by the boardable
setter the condition reads. Supersedes the open item at the end of `RUN-2026-11-12-F8-boardable.md`.

```
BINARY : AC4BFSP.exe, idb D:\AC4-RE\ida\AC4BFSP.exe.i64, imagebase 0x400000 (session 124e7ddd).
METHOD : decompile/disasm of BoardingCondition vtbl slot 14; the two predicate targets taken from the live
         GcLShip vtable 0x026A34E8 (slot 102 = +408, slot 92 = +368, slot 44 = +176, slot 36 = +144,
         slot 110 = +440); byte dump of event descriptor 0x028E96D0; decompile of the hull setter chain
         (0x012279B0 -> 0x01225A10) and of 0x01220B60; xrefs_to on 0x028E96D0, 0x028EA4C0, 0x4DEAD5C,
         0x4DEADE0, 0x4DEADC0, 0x011FD840, 0x02707680.
COVERED : 1 binary (SP). AC4BFMP.exe NOT opened. Function boundaries present at every address quoted.
NAMES   : class names from class-info-map.tsv / ops/tools/known.py only. No conclusion rests on a name.
          `known.py 0x028E96D0` = 0 class rows; `known.py 0xFA2FED16` (desc+0x30) = 0 dictionary rows.
```

---

## 1. `BoardingCondition` slot 14 (`0x014A3E30`) — the comparison chain, quoted

The class has exactly one reflected field, `DesiredBoardingState` (Enum) at `+0x2C`
(`v4 = (int)*(this + 11)` = dword offset 0x0B). The chain has **three** exit paths:

```
014A3E3B  v2 = (*this)[23](this)                 ; vtbl+0x5C  -> the condition's target entity/handle
014A3E44  if ((*this)[20](this)) result = **(this+5); else result = 0   ; vtbl+0x50, field +0x14
014A3E59  if (v2 && result) { v4 = *(this+0x2C); ... }
```

* `DesiredBoardingState == 1` → `014A3E67 call sub_11DE0A0(v2)`; result stored at `this+0x10` and returned.
  `sub_11DE0A0` (`0x011DE0A0`) is the *same shape* as the predicate below, against a different event
  descriptor: bit `(*(u16*)(*(0x028EA4C0) + 0x42))` of `*(u32*)(GcLShip+0x40)` — quoted from the decompile:
  `(*(_DWORD *)(*(_DWORD *)(v2 + 64) + 4 * (*((u16*)off_28EA4C0 + 33) >> 5)) & (1 << (*((u16*)off_28EA4C0 + 33) & 0x1F)))`.
  This is the "sinking"-style branch (see §2 note: descriptor 0x028EA4C0 is the event class used by
  `sub_11DE0A0`, `sub_1235600` and `sub_109B120` — 9 xrefs, all in the boarding/report band).
* `DesiredBoardingState == 0` (the default; the state O11 cares about) → the **AND of two virtual
  predicates on the GcLShip object**:

```
014A3E75  push 0
014A3E77  push edi
014A3E78  call sub_FB3220                       ; edi = GcLShip object for the condition's entity
014A3E82  test edi, edi / jz 0x14A3EB1          ; no object -> false
014A3E88  mov eax, [edx+198h]                   ; slot 102 = +408  -> 0x0121F3B0   (predicate A)
014A3E90  call eax / test al, al / jz 0x14A3EB1
014A3E98  mov eax, [edx+170h]                   ; slot  92 = +368  -> 0x011E98B0   (predicate B)
014A3EA0  call eax / test al, al / jz 0x14A3EB1
014A3EA6  mov eax, 1  ; 0x14A3EAC mov [esi+10h], al ; retn
```

**So the condition tests exactly two booleans, and nothing else: no hull ratio, no relative hull, no crew,
no speed, no distance.** Hull and speed influence it only indirectly, because they drive the state that one
of the two booleans reflects (§3).

### 1a. Predicate A — `0x0121F3B0` = "event class 95 is bound/enabled on this GcLShip"

```
0121F3B0  return (*(_DWORD *)(*(this + 16) + 4 * (*((u16*)off_28E9720 + 33) >> 5))
                  & (1 << (*((u16*)off_28E9720 + 33) & 0x1F))) != 0;
```
`*(this+16)` = dword offset 16 = **GcLShip+0x40**, a *pointer* to a dword bitmask (the setter loads it the
same way: `01207987 mov esi,[eax+40h]`). `off_28E9720` is a static pointer initialised by the 702-line
initialiser `sub_11F20D0` to the descriptor **0x028E96D0**; its byte at `+0x42` is `0x5F`:

```
0x028E96D0: 00 00 00 00 00 00 00 00 | 00 C0 00 00 | CC 96 8E 02 | ...
0x028E9712: ... at +0x42: 5F 00          ; = 95
0x028E96D0+0x30 = 0xFA2FED16             ; not in the AC4Tweaker dictionary (known.py)
```
→ **index 95, i.e. dword 2 of the mask, bit 31 (`0x80000000`)**. Same bit test family the setter uses for
its own notify before dispatch (`0120797C..0120799F`, `off_28EBFB0+0x42` = class 135).

The mask is *not* a hull/health value: the two consumers of `GcLShip+0x40` found here are (a) the setter,
which uses it to decide whether *anyone is subscribed* to its notify class before posting, and (b) the two
`BoardingCondition` predicates. Reading: `GcLShip+0x40` is the per-object **event-subscription bitmap**
(the set of event classes delivered to this ship), and predicate A = "a handler for event class 95 is
currently attached". *(Interpretation labelled: the bit is written somewhere I did not locate — §5 — so the
mask semantics are inferred from its two readers, not from a writer.)*

### 1b. Predicate B — `0x011E98B0` reads **GcLShip+0x540**, not `+0x3A9`

```
011E98B0  return *(_BYTE *)(((int (__thiscall *)(void *))*(_DWORD *)this + 176)(this) + 144);
```
`[vtbl+176]` for GcLShip (slot 44) = **`0x0121F290`**:
```
0121F290  char *__thiscall sub_121F290(char *this) { return this + 1200; }   ; 1200 = 0x4B0
```
and `144` = `0x90` → `0x4B0 + 0x90 = 0x540`.

**Predicate B is a plain byte read of `GcLShip+0x540`.** This is the decisive fact for Q3: the setter
`sub_1207960` writes `+0x3A9` *and* `+0x540` (`01207970`, `01207976`); the condition reads only `+0x540`.
Writing `IsBoardable` (`+0x3A9`) alone would leave the condition false.

---

## 2. Where the "boardable" bit 95 comes from — the hull path, quoted

Live (2026-11-12) established bit 95: `0 -> 1` when hull was driven to 5 %. The only code that both
*reads* predicate A and branches on a hull level is the engine hull setter chain:

`GcLShip` slot `+0x12C` = `0x012279B0` → `0x01225A10` (size 0x322). Core of it:

```
01225A13  v2 = a2                                      ; new hull HP
01225A1E  v4 = *(float*)(this + 208)                   ; this+0xD0 = current hull (see 01225CE8: hull/max)
01225A36  if (v4 > a2) { ... downgrade gates ... }
01225B45  if (!*(this + 1092))                          ; lazily cached params object
01225B58      v8 = (*this)[144](this)                  ; slot +0x90 -> 0x00840330 = *(this+0xA4) entity handle
01225B63      *(this + 1092) = sub_163FD20(v8)         ; component lookup -> params
01225B70  v9 = *(this + 1092)
01225B82  v11  = (*this)[440]                          ; slot +440 -> 0x0121F170 = *(float*)(this+0xB4) = MAX HULL
01225B88  v23  = *(float*)(v9 + 88)                    ; params+0x58  (float)
01225B92  v10  = v11(this) * v23                       ;  >>> THRESHOLD = maxHull * params[+0x58] <<<
01225BC2  if (!v24 || v10 <= 1.0 || *(u8*)(this+1984) || *(float*)(this+208) <= 1.0) v13 = a2;
01225BE0  if (v13 >  v10) goto LABEL_45                ; hull still above threshold -> nothing happens
01225BE8  if (v13 >  0.0) {
01225C05      if (!(*this)[408](this)) {               ; predicate A (bit 95) still false
01225C1C          sub_408D70(*(float*)(v9 + 92));      ; arm a timed event: base + 30000 ms * params[+0x5C]
01225C21          *(u8*)(this + 1984) = 1;             ; "already armed"
01225C28      }
01225C33      sub_A014A0(this, dword_4DEAD5C, 0);     ; post the "crippled / boardable" event (u16 id)
01225C38  }
01225C38  else  sub_A014A0(this, dword_4DEADE0, 0);    ; hull <= 0 -> the "sinking" event
01225C38  *(float*)(this + 208) = a2;                  ; store hull
01225C47  sub_1220B60(this);                           ; damage-tier update (see 2b)
```

* `sub_A014A0(obj, id, 0)` takes a **`__int16 a2`** (event *id*, not a descriptor pointer) — it wraps
  `sub_A00FD0` (deliver). So `dword_4DEAD5C` / `dword_4DEADE0` / `dword_4DEADC0` are u16 ids living in
  BSS (`0x4DEAD50…` reads as zeros on disk, assigned by `sub_11F20D0` at start-up).
* `v24` (the gate that must be non-zero) is computed at `01225AF5..01225B41`:
  `v24 = 1; if (v5) { v6 = (*(u32*)(v5+156) >> 9) & 0x3F; if (!sub_495F80() || (v6 != 7 && v6 != 12)) v24 = 0;
  if (!sub_11BBEF0(sub_105B470(*(this+1392)), *(this+164))) v24 = 0; }`
  → **the crippled path only exists for ship-type codes 7 and 12** (ship "class" bits 9..14 of `[v5+0x9C]`),
  and only when `sub_495F80()` and the entity check pass. That is the reason an arbitrary entity cannot be
  driven into this state by a hull write.

### 2b. Adjacent but *different* thresholds (`0x01220B60`) — do not confuse them

`sub_1220B60` (called at the end of every hull write) computes a three-level **damage tier** and nothing
about boarding:

```
v3 = *(float*)(this + 180)             ; maxHull
v4 = *(float*)(this + 208)             ; hull
v6 = *(float*)(*(this+1400) + 1376) * v3;   if (v6 < v4) { v6 = *(float*)(*(this+1400)+1372) * v3; if (v6 < v4) tier=0 else tier=1 } else tier=2;
*(float*)(this+212) = v6;  *(this+216) = tier;  if (tier > old && old != 3) -> notify (sub_1135B40(756,0), cmd 46)
```
Those fractions (`params+0x55C`, `params+0x560`) are *visual/audio* tiers, not the boarding gate.

---

## 3. Why 5 % worked

The live run set hull `900 -> 45` (5 %). That satisfies `01225BE0`: `newHull (45) <= maxHull (900) *
params[+0x58]`, so execution falls into the `01225BE8` branch, which **arms the timer and posts the crippled
event**; the observable consequence in that same run was **bit 95 = 1 (`pred408` 0 -> 1)**. Combined with
`+0x540 = 1` from the setter, both predicates were true and `BoardingCondition` returned 1 (the engine's own
slot-14 call — that is the oracle the harness scored, not a human).

5 % is therefore **not a constant**: it is simply below whatever `params[+0x58]` is. **The numeric value was
not read** — `params+0x58` is a float in a runtime-resolved component, so its value lives in data
(archetype/mission/gameplay params), not in the instruction stream. `[UNPROVEN]` its value; the single live
sample only proves `params[+0x58] >= 0.05` for that ship.

**Which of the setter's two writes does the condition read?** → `+0x540` only (§1b). `+0x3A9`
(`IsBoardable`, reflection) is what `ActionShipBoardable` reads/saves (`014E4A6B`) and what other engine code
consults; it is *not* part of the condition.

---

## 4. What a mod calls, for a chosen AI ship, without touching hull

The state the condition wants is exactly two things; both are settable:

```c
obj = sub_FB3220(shipEntity, 0);          // 0x00FB3220, returns GcLShip (vt 0x026A34E8)
sub_1207960(obj, 1);                      // 0x01207960 (__thiscall, retn 4): +0x3A9=1, +0x540=1,
                                          //   posts notify class 135  -> predicate B (0x011E98B0) true
((uint32_t*)*(uint32_t*)(obj + 0x40))[2] |= 0x80000000u;   // predicate A (0x0121F3B0) true: class 95, dword 2, bit 31
```
Preconditions / caveats:
* `*(u32*)(obj+0x40)` must be non-null. The setter itself dereferences it unconditionally at `01207987`, so
  on a live GcLShip it is always valid (confirmed on the 2026-11-12 objects, which returned 0 from
  predicate A without faulting).
* **No hull write, no distance, no speed and no `BoardingDecisionMenuMask (+0x13C)` /
  `IsAbortBoardingAllowed (+0x3AB)` are required by `BoardingCondition`** — those are the *player-side menu*
  gates, a separate subsystem (`BoardingDecisionMenuOperator` 0x02721B90 / `...Data` 0x02720348). Whether the
  in-game prompt additionally needs them is `[UNPROVEN]` — the 2026-11-12 session produced the prompt after a
  *real* hull drop, so menu-side state was populated by the normal path there.
* `DesiredBoardingState` (BoardingCondition `+0x2C`) must be `0` for this pair to be evaluated at all; the
  mission author sets it, and `ActionSetBoardingParams` (0x026EFC40, size 0xDC) is its writer.
* If bit 95 is written directly, the *event* that would normally accompany it is not posted. Whether
  subscribers need that event is `[UNPROVEN]`; the condition does not.

---

## 5. VERDICT — **(B) threshold is data, and the predicate is a writable bit**

```
CLAIM: (A) false — there is no code constant for the boarding hull threshold; (C) false — the full state
       is not reachable only through the engine setter.
METHOD: decompile of 0x014A3E30 (slot 14), 0x0121F3B0, 0x011E98B0, 0x0121F290, 0x0121F170, 0x00840330,
        0x012279B0, 0x01225A10, 0x01220B60, 0x011DE0A0, 0x0163FD20, 0x00408D70, 0x00A014A0, 0x01228260,
        0x01224C70, 0x01220960; byte dump of 0x028E96D0; xrefs_to on the 8 data addresses listed in the header.
COVERED: AC4BFSP.exe only (MP not opened). Bit-95 *writer* NOT located: the families examined are the ones
         already recorded as negative in RUN-2026-11-12-F8-boardable.md (an `or [base+idx*4], mask` sweep
         seeded from `[desc+0x42]` within 14 instructions) — I did not re-run it and did not cover
         `bts`, writes through a pre-offset base, or `mov`-temp-`or`-`mov` forms. Therefore the *source* of
         bit 95 is `[UNPROVEN]` at instruction level; the *behaviour* (hull drop -> bit 95 = 1) is
         live-verified (1 ship, 1 sample).
NAMES  : 0 of the conclusions uses a function/class name; class ids are from class-info-map.tsv.
VERDICT: B  (threshold = `GetMaxHullHP() * *(float*)(params+0x58)`, compared as `newHull <= threshold`;
         params = the ship-entity component cached at `GcLShip+0x444` by `sub_163FD20`. Candidate identity:
         `SoloBoardingParams` — 0x60 bytes, ctor `0x19457F0` sets `+0x4C = 8`, tail floats at `+0x58/+0x5C`;
         `[UNPROVEN]`, because `sub_163FD20` resolves the component by type at run time.)
```
Practical consequence: **a mod never needs the threshold.** It needs `GcLShip+0x540 != 0` and bit 95 of
`((u32*)*(u32*)(GcLShip+0x40))[2]`.

---

## 6. Live test — specified, **NOT RUN** (this dispatch was static-only)

Harness: existing `[Coop] BoardableTest` path (`RUN-2026-11-12-F8-boardable.md`), which already reads
`+0x3A9`, `+0x540`, `vtbl[+408]()`, `vtbl[+368]()` and calls slot 14 of a real `BoardingCondition`.

| step | action | expected |
|---|---|---|
| C1 control | second AI ship, untouched, 900/900 hull | `bit95=0`, `+0x540=0`, condition = 0 |
| S0 | target ship as spawned (`flag` whatever it is) | record; if `+0x540=1` first call `sub_1207960(obj,0)` |
| S1 control | `sub_1207960(obj,1)` only, **hull untouched** | `+0x540=1`, `bit95=0`, condition = **0** (must stay false — this is the 2026-11-12 negative reproduced) |
| S2 | `((u32*)*(u32*)(obj+0x40))[2] \|= 0x80000000` | `bit95=1`, `+0x540=1`, **condition = 1**, hull still 900/900 (assert unchanged) |
| S3 | 20 s of samples, then the human approaches | condition stays 1; prompt/boardability observed by the human |

**PASS** = `[E] ev=boardtest verdict=PASS` with `hull unchanged` and condition slot 14 returning 1 at S2/S3,
plus C1 and S1 both false. **FAIL** = condition stays 0 at S2, or the hull changed, or C1/S1 turn true.
Control = C1 (untouched ship) and S1 (setter only) — both must remain false; that is what separates
"bit 95 is what the condition was missing" from "anything makes it true".

Not covered by this test: whether the player-facing prompt needs `BoardingDecisionMenuMask (+0x13C)`,
`IsAbortBoardingAllowed (+0x3AB)` or the AI's own boarding desire; the numeric value of `params+0x58`; and
whether bit 95 alone (without the crippled event) is enough for the AI's own behaviour (it is enough for
`BoardingCondition`, which is all this note claims).
