# Sail setter on a `DuplicateShip` clone — what faults, and what a clone needs (static, 2026-11-20)

**Binary:** `ref/ida/AC4BFSP.exe.i64`, imagebase `0x400000`. All addresses are VAs in that idb.
**Evidence class:** static decompile + disasm of the `.i64`, cross-checked against the live clone dump in
`ghost-gclship-substitution.md` (lines 90–105) and the live exception in `SESSION-2026-11-20.md`.
**Trigger:** live call `sub_1220960(ghostShip /*0x3024CF80*/, 1 or 2, …)` → `0xC0000005` caught by SEH, while
the same call on a real `GcLShip` succeeds.

**Answer in one line.** The visual block is **null-guarded**; the crash is in the unconditional event tail —
`0x1220A79` takes `[ship+0xA4] + 0xC8` and `0x1220A87` calls `sub_11B0280`, whose first instruction
(`0x11B0286 mov eax,[edx]`) **dereferences that pointer**. A `DuplicateShip` clone has **`+0xA4 == 0`**
(live-measured), so the read is at address `0xC8` → AV. The `+0xCC` write at `0x1220A59` happens *before* the
fault, so the ghost's state already changes today; only the two events are lost.

---

## 1. Full body of `sub_1220960` (`GcLShip::SetSailState`)

Decompiled, Hex-Rays, addresses from the idb (verbatim):

```c
void __thiscall sub_1220960(_DWORD *this, unsigned int a2, char a3)
{
  v3 = a2;                                          /*0x1220967*/
  if ( a2 > 3 ) return;                             /*0x1220970*/
  v5 = *(this + 51);                                /*0x1220976*/   this+0xCC  SailState (old)
  *(this + 344) = v5;                               /*0x122097c*/   this+0x560 <- old
  if ( v3 == v5 ) return;                           /*0x1220984*/
  if ( *((_BYTE *)this + 920) )                     /*0x122098a*/   gate A: this+0x398  IsPlayerShip
  {
    if ( *((_BYTE *)this + 940) )                   /*0x1220998*/   gate B: this+0x3AC  PlaySoundWithSailStateChangedE3
    {
      v6 = (*(int (__thiscall **)(_DWORD *))(*this + 472))(this);   /*0x12209ad*/  vtable slot 0x1D8 -> 0x13FDBA0
      v7 = v6;                                      /*0x12209af*/
      if ( v6 )                                     /*0x12209b3*/   NULL-GUARD: v7 == 0 -> skip everything
      {
        if ( v3 == 3 )            sub_596770(v6 + 236);            /*0x12209c5*/  v7+0xEC
        else if ( v3 == 1 ) {
          v8 = *(this + 51);                        /*0x12209cc*/   old, read again
          if ( v8 == 0 )      sub_596770(v7 + 140);  /*0x12209d6*/  v7+0x8C
          else if ( v8 == 2 ) sub_596770(v7 + 188);  /*0x12209ea*/  v7+0xBC
          else goto LABEL_20;
        } else if ( v3 == 2 ) {
          if ( *(this + 51) == 1 ) sub_596770(v6 + 164);            /*0x1220a01*/  v7+0xA4
          else goto LABEL_20;
        } else if ( v3 == 0 ) sub_596770(v9 = v6 + 212);            /*0x1220a07*/  v7+0xD4
        sub_6FC9A0(0);                              /*0x1220a16*/
        sub_6F8E80(v18);                            /*0x1220a23*/
LABEL_20:
        if ( *(this + 51) == 3 ) { sub_596770(v7 + 260); /*0x1220a3b*/ v7+0x104
                                   sub_6FC9A0(0); sub_6F8E80(v18); }
      }
    }
  }
  v17 = *(this + 41);                               /*0x1220a52*/   this+0xA4  (ObjectPtr Self, cls=Entity)
  *(this + 51) = v3;                                /*0x1220a59*/   WRITE SailState  (mov [esi+0CCh], ebx)
  a2 = sub_6F5F70(v17);                             /*0x1220a6a*/
  sub_15442E0(&a2);                                 /*0x1220a6d*/
  v10 = sub_10828B0();                              /*0x1220a77*/   event object
  sub_11B0280(*(this + 41) + 200);                  /*0x1220a87*/   <<< event+0xC = refcounted(+0xA4's +0xC8)
  *(_DWORD *)(v10 + 52) = 3;                        /*0x1220a8f*/   event type 3
  *(_DWORD *)(v10 + 116) = *(this + 344);           /*0x1220a9c*/
  *(_DWORD *)(v10 + 112) = *(this + 51);            /*0x1220aa5*/
  *(_BYTE  *)(v10 + 198) = 0;  *(_BYTE *)(v10 + 199) = a3;         /*0x1220aa8/0x1220aaf*/
  sub_649FE0(sub_128C950());                        /*0x1220abd*/   publish type 3
  if ( *((_BYTE *)this + 920) )                     /*0x1220ac2*/   gate A again
  {
    v13 = *(_DWORD **)(*(this + 41) + 92);          /*0x1220ad1*/   mov ecx,[ecx+5Ch]   <<< hard deref +0x5C
    if ( v13 && (v14 = sub_70E810(v13)) != 0 )
    {
      v15 = sub_10828B0();                          /*0x1220af2*/
      sub_4096F0(*(this + 41));                     /*0x1220af4*/   null-safe (else &dword_4DD5F8C)
      sub_16A8F70(&a3);  v15[13] = 45;              /*0x1220b09*/   event type 45
      v15[29] = *(this + 344); v15[28] = *(this + 51);
      sub_64A020(v15, v14);                         /*0x1220b25*/   publish type 45
    }
  }
}
```

Instruction-level confirmations (raw disasm, verbatim):

```
1220960  push ebp / mov ebp, esp / sub esp, 18h
122096d  cmp ebx, 3            1220970  ja loc_1220B2B
1220976  mov eax, [esi+0CCh]   122097c  mov [esi+560h], eax     1220982 cmp ebx,eax / jz loc_1220B2B
122098a  cmp byte ptr [esi+398h], 0      ; jz 0x1220A52   <- gate A skips the WHOLE visual block
1220998  cmp byte ptr [esi+3ACh], 0      ; jz 0x1220A52   <- gate B same
12209a5  mov eax, [esi]        12209a7  mov edx, [eax+1D8h]     12209ad call edx   ; v7
12209b1  test edi, edi         12209b3  jz loc_1220A52           ; v7 NULL-GUARDED
1220a52  mov edx, [esi+0A4h]   1220a58  push edx
1220a59  mov [esi+0CCh], ebx                                             ; THE WRITE
1220a79  mov eax, [esi+0A4h]   1220a7f  add eax, 0C8h   1220a84 push eax
1220a87  call sub_11B0280
1220acb  mov ecx, [esi+0A4h]   1220ad1  mov ecx, [ecx+5Ch]
```

### 1.1 Every pointer dereference, in order

| # | instr addr | what it loads | from | faults if absent? |
|---|---|---|---|---|
| 1 | `0x1220976` | old `SailState` | `ship+0xCC` | no (in-object) |
| 2 | `0x122098a` | gate A byte | `ship+0x398` | no |
| 3 | `0x1220998` | gate B byte | `ship+0x3AC` | no |
| 4 | `0x12209a5/0x12209a7` | vtable word | `[ship]` → `+0x1D8` | no — a clone keeps vtable `0x026A34E8` (live-verified) |
| 5 | `0x13fdba0` (inside getter) | `ship+0x60` | `ecx=ship` | no — **null-checked** at `0x13fdba3` |
| 6 | `0x13fdba7` | `[ship+0x60]+0x14` → control block | — | **yes** if `ship+0x60` is non-null garbage |
| 7 | `0x13fdbaa/0x13fdbad` | `[ctrl]`, `[ctrl+8]` | — | yes, same condition |
| 8 | `0x59677a` (`sub_596770`, called at `0x12209c5/ea/01/11/3b`) | `*(v7+off)` | `v7` | **yes** if `v7` is non-null garbage; guarded only by the `0x12209b3` non-null test |
| 9 | `0x1220a52` | `ship+0xA4` | — | load only |
| 10 | `0x6f5f86` (`sub_6F5F70`) | `[a1+232]` → `[v2+28]` | `ship+0xA4` | **null-safe** (`if (a1 && ...)`) |
| 11 | `0x15442f6` (`sub_15442E0`) | `*a1` | the value from #10 (0 if #10 gave 0) | **null-safe** (`if (!*a1) return 3`) |
| 12 | `0x1220a79/84` | address `[ship+0xA4]+0xC8` | — | arithmetic only |
| 13 | **`0x11b0286`** (`sub_11B0280`, called `0x1220a87`) | **`*(DWORD*)([ship+0xA4]+0xC8)`** | `ship+0xA4` | **YES — prime fault.** `+0xA4==0` ⇒ read at `0xC8`; valid `+0xA4` but null `+0xC8` ⇒ `0x11b0294` reads `[0+4]` ⇒ AV at `4` |
| 14 | `0x1220ac2` | gate A byte | `ship+0x398` | no |
| 15 | `0x1220ad1` | `[ship+0xA4]+0x5C` | — | **yes** if `+0xA4==0` (AV at `0x5C`) — but **only when `+0x398 != 0`** |
| 16 | `0x70e810` | `[v13+0x7F8]` → `+4` | `[entity+0x5C]` | yes if `[entity+0x5C]` garbage |
| 17 | `0x4096f3/0x409702` (`sub_4096F0`) | `[[ship+0xA4]+0xC8]` | — | **null-safe**: `else *this = &dword_4DD5F8C` |
| 18 | `0x11b0286` (2nd `sub_11B0280`, `0x1220afc`) | refcount of #17's result | — | no (always a valid smart ptr) |

Gates: `ship+0x398` = **`IsPlayerShip`** (`[77400899]`), `ship+0x3AC` = **`PlaySoundWithSailStateChangedE3`**
(`[11C58A8D]`) — both from the ship class-info table in `feature-classes-2026-11-16.md` (fields 16/17). Either
being `0` skips the entire six-way visual block and lands on `0x1220A52`. **Neither gate protects the tail.**
`ship+0xA4` is class-info field 5, **`ObjectPtr Self`, `cls=Entity`** (`[DB79965D]`, same file, line 243).

---

## 2. What `v7` is

Slot read verified by bytes, not by inference:

```
0x26A36C0  a0 db 3f 01   ->  0x013FDBA0     (vtable 0x026A34E8 + 0x1D8 ; vtable[0] = 0x01224C20)
0x26A36C0+4             ->  0x0121F250     (next slot, unrelated)
xrefs_to 0x13FDBA0 -> 2 data refs: 0x26A36C0 (GcLShip slot 0x1D8) and 0x26BE368 (another class' vtable)
```

The getter, verbatim (disasm of `0x13FDBA0`, 14 instructions):

```
13fdba0  mov eax, [ecx+60h]      ; ship+0x60  -- the handle / ObjectPtr
13fdba3  test eax, eax           ; jz -> return 0
13fdba7  mov eax, [eax+14h]      ; control block
13fdbaa  mov ecx, [eax+8]        ; flags dword
13fdbad  mov eax, [eax]          ; raw pointer
13fdba f sar ecx, 1Fh / and eax, ecx   ; keep ptr only if the sign bit of [ctrl+8] is set
13fdbb5  xor eax, eax / retn
```

Decompiled: `v1 = *(this + 24); if (v1) return (*(DWORD*)(*(DWORD*)(v1+20)+8) >> 31) & **(DWORD**)(v1+20); return 0;`

So `v7` is **the object behind the weak/refcounted handle at `ship+0x60`**, returned only when that handle's
validity bit (sign bit of `[ctrl+8]`) is set. It is **not** the `RegisteredWatercraftSail` array at
`GcLShip+0x154`: `sub_1220960` never touches `0x154`, never reads a `SmallArray` size, and addresses
`v7+0x8C…+0x104` directly with `lea`.

Shape of the object: six **embedded 24-byte polymorphic cue objects**, stride `0x18`:
`+0x8C`, `+0xA4`, `+0xBC`, `+0xD4`, `+0xEC`, `+0x104`. Six slots = the six `(new, old)` transitions the code
selects (0→1, 2→1, 1→2, →3, 0, old==3), not four states. Each is copied through the 24-byte copy-ctor
`sub_596770` (which patches the temp's vptr to `off_1E43694` at `0x596780/0x59678d`), then
`sub_6FC9A0(temp, 0)` and `sub_6F8E80(temp)` fire/release it.

**Identity: `[UNPROVEN]` in the class-name sense** — it is the ship's sail-visual / wind-animation controller
(the six transition cues), owned outside `GcLShip` and reached through a handle at `+0x60`, **not** the
`WatercraftSail` component array and **not** `GcLShip+0x154`. What is proven: the access path, the null guard,
the six `0x18`-stride cues, and the 24-byte copy/fire sequence.

---

## 3. Which deref faults on a clone

**`0x1220A87` → `sub_11B0280` → `0x11B0286 mov eax,[edx]`, with `edx = [ship+0xA4] + 0xC8`.**

Two independent supports:

1. **The live clone has `+0xA4 == 0`.** `ghost-gclship-substitution.md` lines 93–105 (live dump of clone
   `0x437F4470`): `+0xA4` = **0**, whereas the ctor `sub_1224300` would write `{ -1, 0 }` — the clone is "a
   field copy over a fresh allocation from `sub_A38120`", so `+0xA4` was never bound. `+0xA4 = 0` ⇒
   `0x1220A7F add eax, 0C8h` yields `0xC8`, and `0x11B0286` reads `[0x000000C8]` ⇒ `0xC0000005`.
2. **State 2 throws too.** With `old == 0`, `new == 2` never touches `v7` (it goes `0x12209EF → 0x1220A28 →
   0x1220A52`); with `old == 1` it takes `v7+0xA4`, which is null-guarded first. In every path the tail at
   `0x1220A52…0x1220A87` runs unconditionally, and that tail is the only deref of a field that a clone does
   not have.

Why the visual block is *not* the fault: `0x12209B1 test edi,edi / jz 0x1220A52` guards `v7`; and on the ghost
`ship+0x60` is a service pointer written by `sub_1234CE0`, so the handle's validity bit is clear and the
getter returns 0 anyway. If `+0x398 == 0` (the ctor writes 0, `0x12244C5`) the block is skipped outright.

**Corollary, and it is important:** the write `mov [esi+0CCh], ebx` is at `0x1220A59`, *before* the faulting
call at `0x1220A87`. So the exception does **not** prevent the state change — it is thrown after the field has
been committed. That is testable: read `ship+0xCC` after catching the exception.

**The engine itself treats `+0xA4 == 0` as legal elsewhere.** `sub_12350A0` (`0x1235150`) does
`push [edi+0A4h]; call sub_6F5F70` → `sub_15442E0(&tmp)` with the same two values, i.e. the null-safe pair.
Only `sub_1220960` adds the unguarded `+0xC8` deref in `sub_11B0280`.

---

## 4. Is there a path that sets `+0xCC` without the visual work?

* **Wrapper `0x1220B40` skips nothing** — disasm is the whole function:
  `push ebp / mov [ebp+arg_0] → eax / push 0 / push eax / call sub_1220960 / pop ebp / retn 4`.
  It is `SetSailState(ship, state)` → `sub_1220960(ship, state, 0)`; `a3` only reaches event byte `+0xC7`
  (`0x1220AAF`). Same body, same tail.
* **Two gates skip the visuals but not the tail:** `+0x398` (`IsPlayerShip`) and `+0x3AC`
  (`PlaySoundWithSailStateChangedE3`). Even with both `0`, execution resumes at `0x1220A52` and still hits
  `sub_11B0280`.
* **Early-return paths that never reach the tail:** `0x1220970` (`state > 3`) and `0x1220984`
  (`new == old`, after `+0x560` has already been written). Neither writes `+0xCC`.
* **Other writers of `ship+0xCC`,** from a listing sweep `search_text "0CCh], "` over
  `0x1200000–0x1250000` (control run on the same range returns the known `0x1220A59`, so the query is not
  silently empty):
  * `0x1220A59` `sub_1220960` — the setter (dword, from `ebx` = the validated state).
  * `0x12243AC` `sub_1224300` — **GcLShip ctor**, `mov [esi+0CCh], eax` (init to 0).
  * **`0x1235135` `sub_12350A0`** — `mov dword ptr [edi+0CCh], 0` followed at `0x123514B` by
    `push 0; push 1; call sub_1220960`. This is the engine's own **silent reset to `Up`**: the raw write makes
    the next setter call a no-op only if the target state is 0; here it sets `old = 0` so `setter(1)` runs its
    visual branch. It is a *second writer*, and it is a GcLShip method (it also touches `+0x5D4`, `+0xA4`).
  * `0x12221DF` `sub_1222030` — **different class** (its own vtable `off_26A3060`): the `0xCC` offset
    collides. Same for `0x120A524`, `0x120EA66`, `0x1213162`, `0x12135B3`, `0x121E416`, `0x123A76E/7CB/928`,
    `0x124E77F` — none of them read/write `+0x560`, so none is the sail setter.
  * Families covered: `mov [reg+disp32], reg/imm` and `cmp/movss/movzx` reads. **Not covered:**
    `lea reg,[reg+0CCh]` + displacement-free store (the pattern at `0x1209361` shows `lea` is used in this
    band), and computed bases (`mov ecx,[obj]; mov [ecx+0CCh], …` with a different register held live).
    Therefore "exactly one writer" is **`[UNPROVEN]`**; what is proven is that `0x1220A59` and `0x1235135`
    are writers on `GcLShip`, and that the ctor zeroes it.

**Conclusion:** there is no engine entry point that sets `+0xCC` to an arbitrary state and skips the tail. Only
a raw field write (`0x1235135`'s pattern) avoids it, and that skips `+0x560`, the visuals and both events.

---

## 5. What a clone needs to survive the setter

| requirement | why | clonable from the source ship? |
|---|---|---|
| `ship+0xA4` = a valid `Entity*` (GcLShip's `ObjectPtr Self`) | read at `0x1220A52`, `0x1220ACB`, `0x1220AEE` | **Yes — it is a plain dword field.** The mod already binds it for the HP path (`ghost-gclship-substitution.md` step 2). It must point at an entity object that is *live*, not the source's. |
| `[[ship+0xA4] + 0xC8]` ≠ 0 (a refcounted object) | `0x11B0286` reads it, `0x11B0294` incs `[ptr+4]` | **Probably** — `entity+0xC8` is entity-side state, not ship-side; a `DuplicateShip`'d / newly constructed entity should carry it. **`[UNPROVEN]`** — one read decides it. |
| (`[[ship+0xA4]+0x5C]` valid, only if `+0x398 != 0`) | `0x1220AD1` → `sub_70E810` | entity-side; only reached for the `IsPlayerShip` tier |
| `ship+0x60` → handle whose `[+0x14]` control block has the sign bit of `[+8]` set | only the **visual** block; getter returns 0 otherwise | **No.** `+0x60` is a handle/registration into a render-side registry (`sub_1234CE0` writes `ship+0x60 = sub_5200C0(ship+0x164, sub_10A9E80())`). Pointing the clone's `+0x60` at the source's object would animate the **source's** sails. The six cues live *inside* that object, so they cannot be cloned by copying `GcLShip` fields. |
| `ship+0x398`, `ship+0x3AC` = 1 | needed for any visual at all | copied by the field copy, but meaningless without `v7` |

So: **crash-free is achievable (A). Visible sail motion on the ghost is not** — the six-cue object is behind a
weak handle owned by the source ship, and sharing it drives the source's rigging. `v7` itself is not clonable
from the source; the sail *visual* on a ghost has to be accepted as absent (or produced by giving the ghost a
real sail-visual registration, which is a separate subsystem, `[UNPROVEN]`).

---

## 6. Verdict

```
CLAIM: calling sub_1220960 on a DuplicateShip clone faults because the clone's +0xA4 (ObjectPtr Self,
       cls=Entity) is 0 and the setter unconditionally dereferences [+0xA4]+0xC8 at 0x11B0286.
METHOD: decompile + full disasm of 0x1220960 (0x1220960-0x1220B30), disasm of 0x13FDBA0, 0x596770,
        0x6F5F70, 0x11B0280, 0x4096F0, 0x15442E0, 0x1220B40, 0x1235120-0x1235190; get_bytes at
        0x26A36C0 / 0x26A34E8; xrefs_to 0x13FDBA0 and 0x1220960; search_text "0CCh], " over
        0x1200000-0x1250000 with a control run that returned the known 0x1220A59.
COVERED: AC4BFSP.exe only (AC4BFMP.exe not searched - not needed, this is SP ship code); deref table
         complete for the function; gate bytes +0x398/+0x3AC read in code; "one writer" NOT covered
         (lea+store and live-base-register families skipped) -> that sub-claim is [UNPROVEN].
NAMES: class-info names +0xA4 ObjectPtr Self [DB79965D], +0x398 IsPlayerShip [77400899],
       +0x3AC PlaySoundWithSailStateChangedE3 [11C58A8D] from feature-classes-2026-11-16.md;
       function names in the idb are absent (sub_*), so nothing here rests on a name.
VERDICT: A - fix the clone (bind +0xA4 to a live Entity whose +0xC8 is populated). Visual sail motion
         remains absent; that half is B.
```

**Verdict: (A), with (B) as the accepted remainder.**

**What the mod should call:** ensure `*(void**)((char*)ghost + 0xA4)` points at the ghost's own live `Entity`
with a non-null `entity+0xC8`, then `sub_1220960(ghost, state, 0)` — i.e. `0x1220B40(ghost, state)`. If
`+0xA4` cannot be bound, use **(B)**: write `+0xCC` raw (nothing else), because the setter's own write at
`0x1220A59` lands anyway before the exception, and the only thing the tail adds is event types 3 and 45.

**Decisive live test (PASS/FAIL, no opinion needed):** log `ExceptionInformation[1]` (the violation address)
from the existing `__except`.

* `0x000000C8` → `+0xA4` is null ⇒ (A).
* `0x00000004` → `+0xA4` is valid, `[entity+0xC8]` is null ⇒ bind/repair the entity's `+0xC8`, still (A).
* anything else → this analysis is wrong; re-open before changing anything.

Second, free, check in the same run: read `ghost+0xCC` right after the catch. It must equal the requested state
(the write precedes the fault). If it does not, the fault is **before** `0x1220A59` and the candidate becomes
`v7` (i.e. `ship+0x60` holds a stale non-null handle) — say so and reopen §3.

---

## 7. Status of the `[UNPROVEN]` item from `sail-sync-static-2026-11-16.md`

`GcLShip` vtable slot `0x1D8` → `0x13FDBA0` is now **verified by bytes**: `get_bytes 0x26A36C0` =
`a0 db 3f 01` = `0x013FDBA0`, and `0x26A36C0` is `vtable_base 0x026A34E8 + 0x1D8` (vtable[0] = `0x01224C20`,
the same table the live clone carries). The getter's *semantics* (weak handle at `ship+0x60`, six `0x18`-stride
cues) are proven; the **concrete class name of the object is still `[UNPROVEN]`**.
