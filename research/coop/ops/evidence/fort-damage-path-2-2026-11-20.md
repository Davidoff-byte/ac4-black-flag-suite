# Fort tower damage / destroy / victory — pass 2, correct class (2026-11-20)

**Binary:** `ref/ida/AC4BFSP.exe.i64`, imagebase `0x400000` (opened from `D:\AC4-RE\ida\AC4BFSP.exe.i64`).
**IDA session:** `80151d01`, `idb_close(save=true)` at the end.
**Static only.** No build, no game run, nothing in `ref/AC4Coop*` touched.

**What changed this pass:** the previous pass swept `GcLNavalTower+0xC0` — the wrong class. The runtime
objects are `GcLNavalTowerACGA` (`descriptor 0x02A020C8`, `vtable 0x026F7AC0`, size `0x4F0`) and the health
field is **`+0x16C`**. With the right class the whole path is visible: the class's code lives in one
contiguous block, `0x017D0000–0x017F6600`, and every field in the reflection dump is confirmed by a
copy/compare in that block.

## VERDICT — **(B) 2-step sequence**

1. **`0x0017E5DF0` `__thiscall (GcLNavalTowerACGA *this, float damage)`** — the tower's ApplyDamage. It is
   what the engine itself calls from the damage-message handler. `[VERIFIED]` — body below.
   This is the *only* function a mod needs for damage + bar, and it is the same entry the game uses.
2. **Death → disable → phase → victory is not inside that call.** The health clamp posts a 16-bit message
   (`sub_A014A0(tower, id@0x4E1ACCC, 0)`), and `IsFortTowerDisabled` is set by a *separate* observer object
   (`0x0017E97D0`, reachable only through the vtable slot at `0x026F6348`). The Fort then does the phase
   advance in its own message handler (`0x0018A2D00`, case 8). Each hop is `[VERIFIED]` in isolation; the
   **link "damage-clamp message → disable observer" is `[UNPROVEN]`** (that message id is assigned at
   runtime and never appears as a literal).

So: damage is one callable; destruction/victory follows the game's own event chain and should not be
re-implemented by a mod. If it must be forced, the second step is the Fort message handler (shape below),
not a health write.

---

## 1. Field offsets — confirmed by code, not by the dump alone

| field | offset | evidence (VA / instruction or C expression) |
|---|---|---|
| `CurrentHealth` (float) | `+0x16C` (364) | written by damage `0x17DEA8E`, clone `0x17E958F`, init `0x17FC4A1`; read as health at `0x17FA60F` |
| `TowerSettings` (Ref) | `+0x154` (340) | `0x17FC451` `v31 = *(v2+340)` then `_InterlockedExchange((v2+312), v31)` at `0x17FC469` — copied into the weak slot `+0x138` |
| weak `TowerSettings` copy | `+0x138` (312) | `v33 = *(v2+312)`; `(v34 & *v33)` = the settings object (`0x17FC489`) |
| settings field used as max HP | `settings+0xCC` (204) | `0x17FC4A1` `*(float*)(v2+364) = *(float*)((v34&*v33)+0xCC)`; clamp ceiling `0x17DEA31` |
| settings field used as min HP | `settings+0xD0` (208) | clamp floor `0x17DEA36` / `0x17DEA41` |
| owning entity (ObjectPtr) | `+0x174` (372) | `0x17FA42A` compare against the damage message target; `0x17E9817` etc. |
| `IsFortTowerDisabled` (bool) | `+0x2E3` (739) | `0x17E987A` `*(BYTE*)(v1+739) = 1`; `0x17DDC14` `= 0`; clone `0x17E9531` |
| neighbour bool | `+0x2E4` (740) | `0x17E9844` `*(BYTE*)(v1+740) = 0` |
| `TowersAlive` (SmallArray<Handle>) | `+0x118` ptr / `+0x11E` count | clone `0x18A24CA`/`0x18A2503`; removal `0x18A314D`/`0x18A3179` |
| `DestroyedFortEntities` (SmallArray<Handle>) | `+0xC0` ptr / `+0xC6` count | clone `0x18A252B`/`0x18A2537`; dtor `0x1898045`–`0x189805F` (frees `[this+0xC0]`, count `word[this+0xC6]`) |
| remaining-tower counter | `+0x10C` (268) | `0x18A317E` `if ((*(v2+268))-- == 1) …` |
| `FortPhaseCounter` (u32) | `+0x74` (116) | `0x18A31D7` index into phase table; `0x18A326A` `++*(v2+116)` |
| `CurrentFortPhase` | `+0x120` (288) / `+0x124` | `0x18A31ED` `*(float*)(v2+288) = *(float*)entry`, `0x18A31F9` `*(v2+292)=*(entry+4)` |

Fort phase table (new, byte-verified): array `+0x1DC` (476), count `u16 +0x1E2` (482), **stride 24** —
`0x18A31EA` `v35 = *(v2+476) + 24 * v4`.

Class identity anchors re-read this pass:
`0x026F7AC0` slots include `0x017E9260` (clone), `0x017DDA20`, `0x017D91A0`, `0x017DD770` → the ACGA code
block is `0x017D7000–0x017F6600`, which is why the `+0x16C` sweep inside that window is complete (16 hits,
all listed below). `off_29FC984` = `0x02A020C8` (ACGA descriptor) is the allocator table used by the clone
`0x17E927D`; `off_2A12C4C` = `0x02A18520` (GcLNavalFort) is used by the Fort clone `0x18A204F`.

## 2. Q1 — writers of `GcLNavalTowerACGA+0x16C`

Complete list inside the class block `0x017D0000–0x01800000` (16 hits, sweep not truncated) — the four that
write, the rest read:

| VA | function | instruction | kind |
|---|---|---|---|
| `0x17FC4A1` | `sub_17FC230` (init/spawn) | `movss [esi+16Ch], xmm1` — C: `*(float*)(v2+364) = *(float*)((v34&*v33)+0xCC)` | **load-from-template** (settings max HP) |
| `0x17DEA8E` | `sub_17DEA00` | `movss [esi+16Ch], xmm0` — C: `*(float*)(this+364) = v6` | **damage** (`health -= a2`, clamped) |
| `0x17E958F` | `sub_17E9260` (clone) | `fstp [edi+16Ch]` — C: `*(float*)(v4+364) = *(float*)(this+364)` | **copy** (clone/copy-ctor) |
| `0x17F3279` | undefined band, inside the ACGA constructor body (sets `+0xA4/+0xA8/+0xAC`, `+0x138`, `+0x158`…; `xorps xmm0,xmm0` immediately before) | `movss [esi+16Ch], xmm0` | **constructor default (0.0)** |
| *reads* | `0x17DEA19`, `0x17DEB5E`, `0x17DED51`, `0x17DEDB0`, `0x17FA445/602/667/72E`, `0x17DD123`, `0x17E9586`, `0x17EAD8F` | `movss/fld [..+16Ch]` | read-only |
| *skipped family, closed* | `0x17D76C5` | `lea ecx, [esi+16Ch]` inside `sub_17D75F0` | **not the tower** — `sub_17D75F0`'s `this` uses `+0x8`/`+0x1C` and the call target is `sub_6FC9A0` (UI toggle); no float semantics. Recorded, not claimed. |

```
CLAIM:   the class's own writers of +0x16C are exactly {ctor 0x17F3279 (0.0), init 0x17FC4A1
         (settings+0xCC), damage 0x17DEA8E, clone 0x17E958F}. No other instruction in 0x17D0000-0x1800000
         stores to +0x16C.
METHOD:  search_text regex \[e[a-z]{2}\+16Ch\] , code_only, include=disasm, window
         0x17D0000-0x1800000 -> n=16, cursor done=true (not truncated).
         Whole-image support sweep same regex in 4 windows (0x400000-0x800000 n=144, 0x800000-0xC00000
         n=137, 0xC00000-0x1000000, 0x1000000-0x1400000) and 0x1400000-0x1C80000 (n=298) — used only to
         confirm no *class-clustered* writer was missed; hit lists beyond 2000 rendered lines were
         truncated by the tool, so the whole-image intersection is NOT claimed complete.
COVERED: every mnemonic whose rendered operand text contains [reg+16Ch] inside the class block — this
         includes movss/fstp/fld/comiss/addss/subss/mov, and includes the previously skipped
         `lea reg,[reg+16Ch]` + displacement-free-store family (0x17D76C5, evaluated above).
SKIPPED: (a) +16C reached through a computed base (`add reg,16Ch`, `[reg+eax*4]`, pointer arithmetic
         across a small struct) — not swept anywhere; (b) x87 `fst` non-pop into [reg+16Ch] would appear
         in the text sweep, so it is covered inside the window only.
NAMES:   n/a (byte/rendering sweep, not a name filter).
VERDICT: NEGATIVE for other writers inside the class block; the four above are the writers.
```

### Damage semantics — `sub_17DEA00` (0x17DEA00, `__thiscall(int this, float a2)`)

```c
v3 = *(_DWORD **)(this + 312);            /*0x17dea07  weak ptr -> TowerSettings */
result = (int)v3[2] >> 31;  v5 = result & *v3;   /*0x17dea12/15 handle deref */
if ( v5 ) {
  v6 = *(float *)(this + 364) - a2;       /*0x17dea21  health -= amount */
  if ( v6 > *(float *)(v5 + 204) )  v6 = *(float *)(v5 + 204);   /*0x17dea31/33 clamp to max */
  v7 = *(float *)(v5 + 208);
  if ( v7 >= v6 ) {                       /*0x17dea41  health <= min */
    sub_A014A0((void *)this, dword_4E1ACCC, 0);                  /*0x17dea53  post message */
    result = *(_DWORD *)(*(_DWORD *)(this + 372) + 92);
    if ( result && *(_DWORD *)(result + 2292) ) { … sub_1067630(…); }   /*0x17dea65..7b */
    v6 = v7;                              /*0x17dea88  pin at min */
  }
  *(float *)(this + 364) = v6;            /*0x17dea8e  THE health write */
}
```

`sub_A014A0` (`0x00A014A0`) is `__thiscall (void *this, __int16 id, int arg)` — it builds a 16-byte
struct and calls `sub_A00FD0`. **The event id is 16-bit, read from the dword at `0x004E1ACCC`, which is
`00 00 00 00` in the image** → the id is assigned at runtime, so it cannot be resolved by `known.py`
(that tool resolves 32-bit CRCs; these are 16-bit message types).

## 3. Q2 — writers of `+0x2E3 IsFortTowerDisabled`

Whole-image sweep for the displacement returned **7 hits**, one of them a store of `1`:

| VA | function | instruction | meaning |
|---|---|---|---|
| `0x17E987A` | `sub_17E97D0` | `mov byte ptr [esi+2E3h], 1` (C: `*(_BYTE *)(v1+739) = 1`) | **sets disabled = true** |
| `0x17DDC14` | `sub_17DDBF0` | `mov byte ptr [esi+2E3h], 0` | clears it (fight (re)start / reset) |
| `0x17E9531` | `sub_17E9260` | `mov [edi+2E3h], cl` (clone copy) | not a decision |
| `0x17E951A` | `sub_17E9260` | `movzx ecx, byte ptr [esi+2E3h]` | clone read |
| `0x109614F` | `sub_10960F0` | `cmp byte ptr [eax+2E3h], 0` | external reader (different class) |
| `0x14AF803`, `0x14BD34A` | `sub_14AF480`, `sub_14BCB10` | 32-bit store / `lea` at `+2E3h` | different class (layout coincidence) |

```
CLAIM:   exactly one site in AC4BFSP.exe sets IsFortTowerDisabled = 1: 0x17E987A in sub_17E97D0.
METHOD:  search_text \[e[a-z]{2}\+2E3h\] over 0x400000-0x1000000 (n=0) and 0x1000000-0x1C80000 (n=7),
         cursor done=true on both — i.e. the whole executable range is covered, 7 hits total.
COVERED: every instruction whose rendered operand text contains [reg+2E3h], any mnemonic.
SKIPPED: the family `add reg,2E3h` / computed base (same caveat as Q1); a bool could also be set through
         a 32-bit `or [reg+2E0h], 0x800000` style bitfield write — not swept.
NAMES:   n/a.
VERDICT: NEGATIVE for other setters in the covered families; 0x17E987A is the disable point.
```

### Is that the destruction moment? — `sub_17E97D0` (0x17E97D0, `__thiscall(observer *this)`)

```c
v1 = *(this + 3);                         /*0x17e97d1  the tower (observer holds it at +0xC) */
sub_17D91C0(v1);                          /*0x17e97d7  tower-side teardown/tick */
…
sub_17CC560(v1);                          /*0x17e9839 */
*(_BYTE *)(v1 + 740) = 0;                 /*0x17e9844  +0x2E4 cleared */
sub_1051B90(-1);                          /*0x17e986f  only if +0x3CC non-null */
result = *(_DWORD *)(v1 + 972);           /*0x17e9874  +0x3CC */
*(_BYTE *)(v1 + 739) = 1;                 /*0x17e987a  IsFortTowerDisabled = true   <-- the write */
if ( result )
  return sub_11C9AD0("FIGHT_FORT_STOP", *(_DWORD *)(v1 + 372), *(_DWORD *)(v1 + 128),
                     result, *(_DWORD *)(v1 + 976));   /*0x17e98a6 */
```

`"FIGHT_FORT_STOP"` exists exactly once in the image (`0x0026DB698`, `find_regex FIGHT_FORT` → n=1), so the
stop action is unambiguous. **Answer: yes — this is the tower's "fight over / disabled" moment**, and it is
an *action* (`sub_11C9AD0(name, entity, …)`) plus the flag, not a health write. It does **not** touch
health, `Fort+0x118`, `Fort+0xC0` or the phase counter.

`0x17EEF40` is a 5-line thunk `return sub_17E97D0(this)`; its only reference in the image is the **vtable
slot at `0x0026F6348`** (`find type:data_ref` → 1 match, no code_ref). Which class owns that vtable, and the
caller that invokes slot `+0x88`, were **not** established — `[UNPROVEN]`. This is the missing link between
"health reached min" and "IsFortTowerDisabled = true".

## 4. Q3 — the destroy sequence (Fort side)

`sub_18A2D00` (0x18A2D00, `__thiscall(fort *this, int *msg)`, 286 lines) is **GcLNavalFort's message
handler**: it switches on `msg[16]` (`case 3,4,5,6,7,8,9,12,14,16,17`) after gating on
`msg[15]`'s handle vs `*(this+96)`. Case 8 is the tower-destroyed message — its body removes the tower from
`TowersAlive`:

```c
case 8:
  v29 = deref(msg[14]);                                   /*0x18a3108  the destroyed tower handle */
  if ( v29 == deref(*(this+276)) ) { … sub_A014A0(this, dword_4E1F0C8, 0); }   /*0x18a3116..3b */
  /* find it in TowersAlive (+0x118) */
  v31 = *(_DWORD *)(v2 + 280);                           /*0x18a314d  +0x118 array */
  while ( deref(*(v31)) != v29 ) { ++v30; v31 += 4; if (v30 >= *(u16*)(v2+286)) goto LABEL_60; }
  sub_11B44C0(v30);                                      /*0x18a3179  SmallArray::RemoveAt(index) */
LABEL_60:
  if ( (*(_DWORD *)(v2 + 268))-- == 1 )                   /*0x18a317e  remaining towers 1 -> 0 */
      sub_A014A0((void *)v2, dword_4E1F0DC, 0);           /*0x18a3197  LAST TOWER GONE */
  else { … sub_FA5450(*(v2+112), v34, *(u16*)(v2+170), 1); }   /*0x18a31c8  progress update */
  /* phase advance */
  v4 = *(_DWORD *)(v2 + 116);                             /*0x18a31d7  FortPhaseCounter */
  if ( v4 < *(unsigned __int16 *)(v2 + 482) ) {
      v35 = *(_DWORD *)(v2 + 476) + 24 * v4;              /*0x18a31ea  phase entry */
      *(float *)(v2 + 288) = *(float *)v35;               /*0x18a31ed  CurrentFortPhase (+0x120) */
      *(_DWORD *)(v2 + 292) = *(_DWORD *)(v35 + 4);       /*0x18a31f9 */
      sub_18896C0(v35 + 8);
      *(_BYTE *)(v2 + 308) = *(_BYTE *)(v35 + 20);
      v36 = deref(*(v2 + 300));
      if ( v36 && *(_BYTE *)(v2 + 308) ) {
          *(_DWORD *)(v2 + 120) = v36;                    /*0x18a3238  +0x78 slot */
          sub_A014A0((void *)v2, dword_4E1F0E0, 0);       /*0x18a3246  PHASE CHANGED */
      }
  }
  v37 = *(float *)(v2 + 124) - *(float *)(v2 + 288);      /*0x18a3250 timer */
  *(float *)(v2 + 124) = v37; if ( v37 < 0.0 ) *(float*)(v2+124) = 0;
  ++*(_DWORD *)(v2 + 116);                                /*0x18a326a  FortPhaseCounter++ */
```

`sub_11B44C0` (`0x011B44C0`) is verified to be **`SmallArray::RemoveAt(unsigned index)`**: swap-with-last
(`_InterlockedExchange` at `0x11b44ec`), release the evicted ref, then `--*(this+3)` (count at `+0xC` of the
array header) at `0x11b4543`. So the tower handle is **removed** from `Fort+0x118`.

**Does anything move it to `Fort+0xC0`?** Not in this function, and not found:

```
CLAIM (negative): no append into Fort+0xC0 (DestroyedFortEntities) was found in
                 0x1800000-0x18B4000, the whole GcLNavalFort code region.
METHOD:  search_text \[e[a-z]{2}\+0?C0h\] 0x1800000-0x18A0000 -> n=56; 0x18A0000-0x18B4000 -> n=9
         search_text \[e[a-z]{2}\+0?C6h\] (the count) same window -> n=7
         search_text (add|sub|lea) e..,(0C0h|\[e..\+0C0h\]) same window -> n=16
COVERED: the +0xC0 displacement, its u16 count +0xC6, and lea/add/sub into it.
         The only hits that touch the *array* are: sub_18A2030 (clone: copies +0xC0/+0xC6 into a new fort),
         sub_1897EC0 (GcLNavalFort destructor — sets vtable 0x026FD400 at 0x1897ECD and frees [this+0xC0],
         count word[this+0xC6] at 0x1898045-0x189805F), sub_188CB20 (Fort deserializer), sub_18A1670
         (accessor). No insert/append site.
SKIPPED: an append through a *generic* SmallArray::Add(Grow) whose `&array` is computed without a 0xC0
         displacement (e.g. `lea eax,[ebp+0C0h]` with ebp = fort base is covered, but `mov eax,[esi+0x10]; add
         eax,0C0h`-style chains are only partly covered by the add/lea sweep), and any append done by an
         external "fort state" object that stores its own copy.
NAMES:   n/a.
VERDICT: UNPROVEN (not NEGATIVE) — the +0x118 removal is verified; a matching +0xC0 insert is not.
```

**Answer to Q3:** the destroy sequence is
`tower disable (0x17E97D0, sets +0x2E3, posts FIGHT_FORT_STOP)` →
`Fort message case 8 (0x18A2D00)`: `SmallArray::RemoveAt` on `+0x118` (`0x18a3179`),
`--*(Fort+0x10C)` (`0x18a317e`), last-tower event `dword_4E1F0DC` (`0x18a3197`),
`CurrentFortPhase` reload from the 24-byte phase table (`0x18a31ed`), phase event `dword_4E1F0E0`
(`0x18a3246`), **`++*(Fort+0x74)` (`0x18a326a`)**.
So **yes, `+0x74 FortPhaseCounter` advances (incremented per destroyed tower) and `+0x120 CurrentFortPhase`
is rewritten** — quoted above. The `+0x118 → +0xC0` move is **not** observable: the destroyed handle leaves
`+0x118` and the `+0xC0` insert was not found.

`0x1B8F690` and `0x1B84B60` are **refuted as Fort removers**, and their real identity also pins
`FortTowerManager`:

- `0x1B8F690` is the **`FortTowerManager` copy-constructor** — `v4 = sub_A38120(off_2A8BFC4, a2)` at
  `0x1b8f6ae` (the class-info record at `0x02A8BFC4` whose first dword is the descriptor `0x02A911C0`;
  bytes `c0 11 a9 02 | 01 00 00 02 | 64 88 cb 9f | dd ee 0b d8` — base hash `0xD80BEEdd` = `GcLAbstract`,
  same as `GcLNavalTowerACGA`). Its field copy matches the reflection dump exactly:
  `*(v4+128)=*(this+128)` … `*(v4+131)` → `+0x80..+0x83` (`+0x81 PlayerShipInFortRange`), and
  `sub_A09AB0((int*)(v4+44), v11, 4, …)` at `0x1b8f75b` + `sub_A2B720(*(v4+44), *(this+44),
  u16[this+50], 0)` at `0x1b8f777` → **`+0x2C RuntimeTowers` is a `SmallArray<ObjectPtr>` with 4-byte
  elements**, count at `+0x32`.
- `0x1B84B60` is its **destructor/clear** (`0x1b84b6e` frees `[this+20]` with `u16[this+26]`, releases the
  weak refs at `+0x1C`, `+0x48`, `+0x60`, `+0x6C`, then `sub_5B1390`).

Neither reads or writes `Fort+0x118`/`Fort+0xC0`/`Fort+0x74`, so the pass-1 "only plausible removers"
hypothesis is dead on the body, not on the name.

## 5. Q4 — the victory trigger

Two runtime-assigned message slots do the work:

| VA | what | where |
|---|---|---|
| `0x004E1F0DC` (all zero in image) | **last tower destroyed** | posted at `0x18A3197` when `(*(Fort+0x10C))-- == 1` |
| `0x004E1F0E0` (all zero in image) | **fort phase changed** | posted at `0x18A3246` after `CurrentFortPhase` is reloaded |
| `0x0026DB698` `"FIGHT_FORT_STOP"` | per-tower fight end | `sub_11C9AD0("FIGHT_FORT_STOP", tower+0x174, tower+0x80, *(+0x3CC), *(+0x3D0))` at `0x17E98A6` |

```
CLAIM:   the victory condition is the remaining-tower counter Fort+0x10C reaching 0; the notification is a
         16-bit message id held in dword_4E1F0DC, posted from 0x18A3197. The id value itself is UNPROVEN —
         the global is zero in the image and assigned at runtime.
METHOD:  decompile 0x18A2D00 (complete, 286 lines) + get_bytes 0x4E1F0DC/0x4E1F0E0 (8 zero bytes each)
         + decompile 0xA014A0 (id is __int16, forwarded to 0xA00FD0).
COVERED: the fort's message switch and both posts.
SKIPPED: the consumer of the id (mission/objective system) — not traced; `AC4BFMP.exe` was not opened
         (rule 4: this pass covers AC4BFSP.exe only).
NAMES:   the only literal is "FIGHT_FORT_STOP"; no AAE_* event hash is involved in this path.
VERDICT: the trigger is an in-engine message post from the Fort, not a direct mission call; name of the
         mission-side handler = UNPROVEN.
```

Note for anyone re-checking: the `AAE_*` hash constants from pass 1 are a **different** channel. This path
uses 16-bit message types (`__int16 a2` in `sub_A014A0`), which is why `find_bytes` for `0xD6E653D6` etc.
found nothing — that was a correct negative for the wrong mechanism.

## 6. Q5 — the recipe

### Step 1 — apply damage `[VERIFIED]`

```
VA          0x0017E5DF0      (call it at RVA 0x17E5DF0 - 0x400000, i.e. base+0x13E5DF0)
conv        __thiscall
args        ecx = GcLNavalTowerACGA* (an element of FortTowerManager+0x2C RuntimeTowers,
                  or any element of Fort+0x118 TowersAlive — both are GcLNavalTowerACGA)
            [esp+4] = float damage (positive)
returns     _DWORD* (the entity's damage-notify result; ignorable)
```

Body (`0x17E5DF0`): `sub_17DEA00(this, a2)` → health write → then
`if (*(this+0x164)) sub_19E5B20(&a2)` and a component lookup on `*(this+0x174)` with a virtual call through
`+0xB4` — i.e. it also notifies the owning entity. Use this, not a raw field write: the clamp, the min
message and the notify all live here.

Bar: `+0x16C` is the value the health logic normalises — `v13 = sub_FFFED0(*(v3+364), settings+0xD0,
settings+0xCC)` at `0x17FA60F`, compared against `settings+0xF0` for a warning threshold. Consistent with
"the bar reads this field"; the actual UI widget was not traced `[UNPROVEN]` in the strict sense.

Do **not** call `0x17DEA00` directly unless you also want to skip the entity notify; it is the inner half.

### Step 2 — destruction (`[VERIFIED]` in parts, `[UNPROVEN]` link)

If damage brings health to `settings+0xD0` (usually 0), `sub_17DEA00` posts the message at `0x17DEA53` and
the tower's own observer chain is expected to run `0x17E97D0` (sets `+0x2E3 = 1`, posts
`"FIGHT_FORT_STOP"`). The caller of that path is the vtable slot `0x026F6348+0x88` — **not established**.
The Fort then handles case 8 of `sub_18A2D00`, which is `[VERIFIED]` to remove from `+0x118`, decrement
`+0x10C`, post the last-tower/phase messages and `++Fort+0x74`.

Forcing the rest without the missing link means fabricating the message struct that `sub_18A2D00` expects
(`msg[14]` = destroyed-tower handle, `msg[15]` = fort handle, `msg[16]` = 8, plus the clamp fields at
`msg[20..24]`) — the exact struct is **not** reconstructed here, so that step is `[UNPROVEN]` and must not
be shipped as-is.

### How a mod gets the tower pointers `[VERIFIED]`

`FortTowerManager+0x2C` is a `SmallArray<ObjectPtr>` — element size 4, count at `+0x32`
(`sub_A09AB0(…,4,…)` `0x1b8f75b`, `sub_A2B720` `0x1b8f777`, clone of descriptor `0x02A911C0`). Each element
is a weak/ref `ObjectPtr`; deref with the same handle idiom the engine uses everywhere:
`p = *(int*)elem; if (p && ((*(int*)(p+8) >> 31) & *p)) obj = (void*)p;`
(see `0x17fa3f8`, `0x18a2d17` for the exact shape).

### What a mod should do

1. Call `0x17E5DF0(tower, N)`. The bar follows because it is the same field the engine writes.
2. Let the game own the death → disable → phase → victory chain. Do not emulate it; do not write `+0x2E3`
   or `Fort+0x74` from the mod.

### Verdict: **(B)** — one callable for damage (verified), the destroy/victory cascade is the engine's own
message chain with one unproven hop (the `+0x88` slot caller). It is not `(C)`: the pieces are all named, and
the damage call is safe on its own.

## 7. Method ledger

- `idb_open` → `80151d01` (idalib, `D:\AC4-RE\ida\AC4BFSP.exe.i64`, imagebase `0x400000`);
  `idb_close(save=true)` at the end.
- Tools: `search_text` (regex, code_only, windowed), `find_bytes`, `find(type=code_ref|data_ref)`,
  `find_regex`, `get_bytes`, `decompile`. No `define_func` was needed: the constructor band containing
  `0x17F3279` decompiles only from a boundary IDA does not have, and its bytes
  (`f3 0f 11 86 a8/ac 00 00 00`, `c7 86 a4 …`, `xorps xmm0,xmm0`) are unambiguous inline init, so it is
  reported as "constructor default" rather than re-based.
- `search_text` timeouts from pass 1 did not recur: every window was < 0x1400000 bytes of code and returned
  `cursor.done = true`. The largest single result (298 hits, 0x1400000-0x1C80000) was rendered truncated —
  flagged in §2 COVERED.
- No hash was resolved via `known.py` this pass because **no 32-bit hash appears in this path**; the ids are
  16-bit runtime-assigned message types. All-zero globals are stated as such, not guessed.
