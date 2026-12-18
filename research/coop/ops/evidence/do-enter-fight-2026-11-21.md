# DoEnterFight (IHumanGround slot 76, 0x1D79A50) — why it returns 0

Date 2026-11-21. **Static only** (IDA Pro 9.3 / idalib, `ref/ida/AC4BFSP.exe.i64`, imagebase 0x400000,
session `ecd06c22`). No build, no game run, `ref/AC4Coop*` untouched. Live numbers quoted from the
dispatch (build `19ce4bf`, run 2026-11-21):

```
[GSA] force enter gid=4 dz=0.00 target=333F56A0 ok=0     (55 attempts, 0 successes)
[GSA] skip gid=378 copy=…                                (24 copies not in Ground)
[FI]  EXCEPTION 0xC0000005 in slot 160
```

Rules applied: 1 (IDA is the oracle — every claim below is an address in the idb), 2 (function
boundaries checked, all five bodies decompile and disassemble cleanly), 3 (unproven spans are marked),
6 (`[UNPROVEN]` tags carry what was covered), 9 (static first), 10/10a/10b (no hashes appear in this
pass; no `known.py` lookups needed — see §9).

---

## 1. `0x1D79A50` (slot 76, vtable byte 0x130 on `0x026E7DC0`) — full body

0x17C bytes, 115 instructions, `retn 4` at `0x1D79BC9`. Signature from the call site
(`push &Handle<Entity>`; `ecx` = `hg+0x10`): `int __thiscall f(void* this /*IHumanGround*/,
const Handle<Entity>* h)`.

| addr | instruction | meaning |
|---|---|---|
| 1D79A56‑1D79A65 | `mov ecx,dword_2ABE4D4 / push 0Ah / call sub_56B270 / test al,al / jz` | optional debug flag 10 |
| 1D79A67‑1D79A6A | `lea ecx,[esi-10h] / call sub_1CF34A0` | only when flag 10 is set |
| 1D79A6F‑1D79AA9 | `cmp [esi+90h],0 / jnz` … `sub_A085B0(0xA80,16,dword_4DD5EE0)` / `sub_4061F0(2688,0x10)` / `sub_1D22EC0` → `[esi+90h]` | lazily create the 0xA80 helper |
| 1D79AB0‑1D79AB6 | `mov edi,[esi+90h] / cmp [edi+0Ch],0 / jnz` | helper+0xC = the 0x1E00 HumanGroundScope |
| 1D79ABC‑1D79AC0 | `push 0 / mov ecx,edi / call sub_1D49ED0` | lazily create the scope |
| **1D79AC8** | **`or byte ptr [eax+3A8h], 4`** | **sets "in action" bit 2 — done by the function itself** |
| 1D79B11‑1D79B1B | `mov edx,[ebp+arg_0] / mov ecx,[esi+90h] / push edx / call sub_1D65D40` | **the only real work** |
| 1D79B20‑1D79B5A | `cmp [esi+90h],0 / jnz` → lazy-recreate block, two `result = 0` sites | see below |
| 1D79B60‑1D79BB2 | `mov ecx,[esi+90h] / cmp [ecx+0Ch],0 / jz 1D79BC7` | scope exists → tail |
| 1D79BA8‑1D79BB8 | re-ensure scope (`sub_1D49ED0`) | |
| **1D79BC0** | **`and byte ptr [esi+3A8h], 0FBh`** | **clears bit 2 again** |
| 1D79BC9 | `retn 4` | returns EAX, which is `al` from `sub_1D65D40` |

### Every path that returns 0 in `0x1D79A50`

| # | site | condition | reachable? |
|---|---|---|---|
| a | `0x1D79B58` `xor eax,eax` | `[esi+90h] == 0` **after** the call, and the lazy `sub_4061F0` returned 0 | **structurally unreachable**: the helper is created at 1D79A6F/1D79AA9 and nothing in the body clears it, so the `jnz` at 1D79B27 always jumps over this block |
| b | `0x1D79BA0` `xor eax,eax` | same, second block (`1D79B6E`) | **structurally unreachable**, same reason (the `test ecx,ecx / jnz` at 1D79B6C also cannot fall through: `ecx = [esi+90h] ≠ 0`) |
| c | **`0x1D79B1B` → `sub_1D65D40` returns 0** | `sub_15DFE50(helper+0x100, 107) == 0` | **the one that fires** |

So `0x1D79A50` has exactly **one** live return-0 source: the value of `sub_1D65D40`.

### `sub_1D65D40` (0x1D65D40, 84 insns, `retn 4` at 0x1D65E5C) — the whole return-0 set

`v4 = *(u16*)(*(helper+0x118) + 6)` at `0x1D65D4A‑0x1D65D50` (= helper+0x10E, because the helper ctor
sets `helper+0x118 = helper+0x108`).

| # | site | branch text | state word tested | applies when |
|---|---|---|---|---|
| **1** | **`0x1D65D58` not taken → `0x1D65D72` `jz loc_1D65E56`** | `cmp eax,4 / jnz` … `mov [ebp+arg_0],6Bh / lea ecx,[esi+100h] / call sub_15DFE50 / test al,al / jz` | **107 (0x6B)** | **`gid == 4` — the live case** |
| 2 | `0x1D65DA9` `jz loc_1D65E56` | `cmp eax,58h (88)` … `mov [ebp+arg_0],106h / call sub_15DFE50` | 262 (0x106) | `gid == 88` |
| 3 | `0x1D65DE6`→`0x1D65DF9`, then `0x1D65E11` `jz loc_1D65E56` | `cmp ax,87h (135)` … `15Ah` then `167h` | 346 then 359 | `gid == 135` |
| 4 | `0x1D65DC8` `jnz loc_1D65E56` | `cmp ax,cx` where `cx = 87h` — falls to the exit for any *other* id | none | **any `gid` ∉ {4, 88, 135} → this is the `gid == 378` path** |

All four converge on `0x1D65E56 pop edi / pop esi / 0x1D65E58 xor al,al / retn 4`.

The "soft" path `0x1D65E1C mov edi,80000000h` (id 359) makes `test edi,edi / js` at 0x1D65E2C skip the
push, but still returns **1** at `0x1D65E4D mov al,1`. It is not a return-0 path.

### `sub_15DFE50` (0x15DFE50) — what the test actually is

```
15dfe54  mov eax,[ecx]          ; data pointer   (helper+0x100)
15dfe5b  lea ebx,[eax+edi*4]    ; end = data + 4*count   (count = u16 at helper+0x106)
15dfe60  cmp eax,ebx / jz  -> return 0        ; EMPTY LIST RETURNS 0 IMMEDIATELY
15dfe85..  linear scan of dwords for *a2 (here 107); found -> return 1 else 0
```

A 4-way unrolled linear search for the dword `107` in the vector at `helper+0xE0` (data ptr
`helper+0x100`, count `u16` at `helper+0x106`). **Count 0 ⇒ return 0 without touching memory.**

### Ranked by likelihood given `gid == 4`

1. **#1, `0x1D65D72` — state word 107 absent from the path/state vector.** It is the *only* return-0
   reachable at `gid == 4`; #2/#3 need 88/135 and #4 needs the id to be something else. There is no
   ranking to do — the set has one member.
2. (a)/(b) in `0x1D79A50` are [UNPROVEN-by-construction]-unreachable alloc-failure stubs; they cannot
   explain a deterministic 0/55 and would also mean the helper never existed, which contradicts the
   other calls succeeding on the same handle.

---

## 2. What the caller must have set beforehand (per return-0 path)

| path | caller-side precondition |
|---|---|
| **#1 (`107`)** | **A state vector at `helper+0xE0` whose count (`u16 helper+0x106`) is non-zero and whose dwords include 107.** The helper ctor `sub_1D22EC0` (0x1D22EC0) initialises it as `helper+0x100 = helper+0xE0` and `helper+0x104 = 0x00080008` (u16 count = 8 at 0x106, u16 cap = 8 at 0x104) but **does not write the eight dwords at 0xE0..0xFC** — they are whatever the 0xA80 pool block held (zeroed if `sub_4061F0` zero-inits). The same ctor stores `helper+0x118 = helper+0x108`, and the header at 0x108 is a matching inline vector: 8 u16 slots at 0x108..0x117, data ptr at 0x118, `{u16 count; u16 cap}` = `0x00080008` at 0x11C. |
| **#1, the "state 107 exists" check named in the previous pass** | Confirmed and located: `0x1D65D5E lea ecx,[esi+100h]` + `0x1D65D64 mov [ebp+arg_0],6Bh` + `0x1D65D6B call sub_15DFE50` — the *same* predicate `CanEnterFight` uses (`sub_1D02DF0`), but queried with **107** here instead of by context. |
| **#1, `scope+0x3A8 \|= 4`** | **Not a precondition — the function does it itself**: set at `0x1D79AC8`, cleared at `0x1D79BC0` (`and ...,0FBh`) on the way out. Nothing for the caller to do, and nothing to leave set. |
| **#1, scope pointer** | `[helper+0xC]` must exist — created lazily at `0x1D79ABC` (`sub_1D49ED0`), so also not caller-side. |
| **#1, target/handle** | None. `sub_1D65D40` passes `&handle` into the context callback only (`0x1D65E40 call ecx`); it never validates it, never reads a position, never reads a faction, never reads the behaviour component. |
| #2/#3 | ids 262 / 346 / 359 respectively in the same vector. Same vector, different word. |
| #4 | nothing — the id itself is outside the handled set. No caller-side fix exists. |

Counter-check on the "previous pass" claim that there is "no gate at all" in slot 76: that was based on
`sub_1D65D40` having no **range/faction/enable** gate. It does have exactly one **state-existence**
gate, and the live 0/55 says that gate is what is failing.

---

## 3. Which one is it — and the branch a behaviour-disabled copy fails

**The branch is #1, `0x1D65D72`.** Evidence:

1. It is the only return-0 reachable at `gid == 4` (§1). With `id == 4` and `dz ≈ 0` reported live, and
   `CanEnterFight` bypassed, no other code in the chain can produce 0. 55/55 zeros at one site is
   consistent with a single deterministic branch, not with a spatial or random gate.
2. The vector is a **per-tick snapshot, not a static table**: both state dispatchers *consume* it
   immediately after the check — `sub_59AA90(helper+0xE0)` at `0x1D65E21` (and at `0x1D782F4` in the
   sibling dispatcher `sub_1D77D20`), which zeroes the count (`0x59AA93 cmp word [this+0x26],0` →
   `0x59AA9C mov word [this+0x26],0`) and resets the inline-storage flags. A table that is emptied
   after every query is rebuilt by something else between calls; that something is the state machine.
3. The vector is the **state path** of this HumanGround, read the same way by every sibling context
   dispatcher: `sub_1D6F7F0` reads `*(u16*)(*(this+0x118)+4)` (= path[2]) and `+6` (= path[3]);
   `sub_1D77D20` (0x1D77D2A‑0x1D77E51) reads `v5[2]..v5[6]`; `sub_1D3C020` (0x1D3C027‑0x1D3C22F) reads
   `+4`/`+6`. A copy whose behaviour component is disabled and whose `m_DriveEntity` is false never
   ticks that machine, so its path vector stays at the constructor's empty/zero state and never
   contains a live leaf id.
4. `sub_1D65D40` has **exactly one caller in the whole binary** — `0x1D79B1B` inside `0x1D79A50`
   (`xrefs_to 0x1D65D40` → 1 result). So the slot-76 path is the *only* entry to this dispatcher; there
   is no engine-side call that would populate the vector for us.

**Ordered runtime check that distinguishes the candidates (fields to log, no new code):**

| order | field (read with `readable`) | what it proves |
|---|---|---|
| 1 | `cnt = *(u16*)(helper+0x106)` and the first `cnt` dwords at `helper+0xE0` | `cnt == 0` ⇒ the vector was never filled (branch #1 confirmed, verdict (B)); `cnt > 0` **without** 107 ⇒ it is filled with something else (still #1, but rebuild is happening — log next frame to see whether it changes) |
| 2 | `p2 = *(u16*)(*(helper+0x118)+4)`, `p3 = *(u16*)(*(helper+0x118)+6)` | `p2/p3 == 3/4` ⇒ the copy really is in the Ground node; anything else (e.g. 377/378) ⇒ the copy is in another context node and slot 76 is the wrong lever |
| 3 | `cnt` sampled on two consecutive frames | unchanged ⇒ no rebuild (state machine not ticking ⇒ (B)); changing ⇒ the rebuild path exists and 107 can be made to appear |
| 4 | `(u8)sub_56B270(10)` (`dword_2ABE4D4` flag) | only matters for the optional `sub_1CF34A0(this-0x10)` pre-step at 0x1D79A67; **not** a return value |
| 5 | `*(u8*)(scope+0x3A8)` before/after the call | confirms the function's own set/clear (0x1D79AC8 / 0x1D79BC0); a bit already set before the call is not a gate |

If check 1 shows `cnt == 0` **and** check 3 shows no rebuild, the answer is (B): this call cannot serve
a behaviour-disabled copy, because the gate is "the copy's own state machine has reached the Ground
leaf", which a disabled copy never does.

---

## 4. The `gid == 378` population

`378` is the value of the **same u16 the dispatchers switch on** (`*(u16*)(*(helper+0x118)+6)`,
helper+0x10E) — but it is **not a context id from the movement enum** (4 Ground, 6 InAir, 7 Ledge,
8 Walling, 9 NarrowObject, 10 Swim, 30 Climbing, 31 Hanging). It is a leaf of a **different path node**,
and the parent is readable one field earlier:

```
sub_1D6F7F0 (0x1D6F7F0, 0x23A bytes):
  0x1D6F7F7  mov ecx,[esi+0x118]        ; path header
  0x1D6F7FD  movzx eax,word [ecx+4]     ; path[2]  -> 3 / 0A3h(163) / 16Dh(365) / 179h(377)
  0x1D6F8BB  movzx ecx,word [ecx+6]     ; path[3]
  0x1D6F8C7  cmp cx,17Ah (378)   ; leaf 378  -> callback sub_1CD4190, push state 786
              cmp cx,17Bh (379)   ; leaf 379  -> push state 788
sub_1D3C020 (0x1D3C020, 0x21C bytes):
  0x1D3C02D  movzx eax,word [v3+4]  ; path[2] case 179h
  0x1D3C11E  movzx eax,word [v3+6]  ; path[3]
  0x1D3C12A  cmp ax,17Ah -> predicate sub_BB4A80 -> push state 786
```

So `gid == 378` means **path = (…, path[2] = 377 / 0x179, path[3] = 378, …)**: the copy's HumanGround
FSM is parked under node **377**, leaf **378**, *not* under node **3**, leaf **4** (Ground). Node 377's
own enter-predicate for leaf 378 is `sub_BB4A80` (0xBB4A80, **8 bytes**: `mov eax,1 / retn` — it
returns 1 = *refuse*) and the other leaf (379) is `sub_1990C50` (0x1990C50, writes states 1..4 and
`0x7F7FFFFF` = FLT_MAX).

**Would such a copy ever accept an enter fight? No.** Both slots refuse it by construction, before any
precondition can matter:

- `CanEnterFight` (`sub_1D02DF0`): the id is not 4 / 0x58 / 0x87 → falls through to the default
  `mov esi,1 ... return 1` (refuse).
- `DoEnterFight` (`sub_1D65D40`): `0x1D65DC8 jnz loc_1D65E56` → `0x1D65E58 xor al,al` → **0**.

`[UNPROVEN]` the *name* of node 377 / leaf 378. What was covered: `sub_1D6F7F0`, `sub_1D3C020`,
`sub_1CC3FA0` (which writes the FSM state word to 378: `**(_DWORD**)(*(*(_DWORD*)this+160)+2672) =
378` at `0x1CC3FB1` and `*a2 = 378` at `0x1CC3FD2`, then installs `nullsub_26` as the state callback —
exactly the shape of `sub_1D41080`'s `… = 352`), and the immediate sweep for 378 in the binary (11
sites). The two readings consistent with all of that, both **unverified**: (a) a *non-movement / scripted
or custom-action* context (supported only by the leaf predicate being a hard stub and by nothing else);
(b) a *duplicate/mirror-parking* node (supported only by the PDB field `+1d1 m_IsDuplicaInCustomAction`,
`x360-mp-2014-pdb.md:96`, whose PC offset shift is itself unverified). Do **not** build on either name.
What *is* proven and sufficient for the design: 378 ⇒ not Ground ⇒ both enter-fight slots refuse.

---

## 5. `[FI] EXCEPTION 0xC0000005 in slot 160` (PerformCombo, 0x1D505E0) — separate bug

Slot 160 is `0x1D505E0` (`0x026E7DC0 + 0x280`); it lazily creates the same helper (0x1D505E6‑0x1D50620),
lazily creates the scope (`0x1D50636 call sub_1D49ED0`), then walks a **three-hop chain with no null
check at the first hop**: `0x1D5063E mov esi,[ecx+0Ch]` (ecx = scope ⇒ `[scope+0xC]` = the entity's
human/FSM object), `0x1D50641 cmp dword ptr [esi+74h],0` — this dereferences `esi` **before** any test,
so a null `[scope+0xC]` faults at address `0x74`. Only `[esi+0x74]` is guarded
(`0x1D50647 push 0 / 0x1D5064B call sub_1D3A630`), and its result is used as `ecx` for
`0x1D50663 call sub_1861540`. Inside `sub_1861540` the first unguarded deref is
`0x186154B call sub_1D42020` → `sub_1D42020` reads `*(this+0xC)` and then `[v1+0x78]`, and immediately
after, `0x186155B mov eax,[edi]` / `0x186155D mov ecx,[eax+108h]` / `0x1861563 mov edx,[ecx+4]` /
`0x1861566 mov eax,[edx+9Ch]` dereferences `*(_DWORD*)this` with no check. Most likely null deref, in
order: **(i)** `[scope+0xC] == 0` on the guest puppet (fault at `0x74`, or a null `ecx` propagated into
`sub_1D42020`) — the guest's mirrored copy has a lazily created scope (so the null is not the scope
itself) but the scope was never bound to a live human object; **(ii)** `*(_DWORD*)this == 0` inside
`sub_1861540` at `0x186155D`/`0x1861566` (fault near `0x108`/`0x9C` within the first page — a
`0xC0000005` on a small address is the signature of this pattern); **(iii)** the combo/attack struct's
`+200` owner pointer used at `0x18615AE` — that one *is* guarded (`if (a2)` at `0x18615AC`), so it can
only fault if a non-null but dead struct was passed. `[UNPROVEN]` which of (i)-(iii) fired: the SEH
report carries no faulting address. Cheap triage: log the fault address from the SEH record — a value
≤ 0xFFF means an offset-off-null (i)/(ii) and it names the hop; a heap-range address means (iii).

---

## 6. Verdict

**(B) — `DoEnterFight` cannot serve a behaviour-disabled copy.**

The gate that fires is `0x1D65D72` (`sub_15DFE50(helper+0x100, 107) == 0`, i.e. the copy's own state
path does not contain the Ground leaf 107). It is not a flag the caller can set, not the `scope+0x3A8`
bit (which the function sets and clears itself), and not a distance/faction/enable test — there is no
such test anywhere in slot 76. The path vector is a per-tick snapshot consumed at `0x1D65E21`, produced
by the copy's state machine, which by design does not run for a behaviour-disabled, `m_DriveEntity=false`
mirror.

**The correct route** is to bypass the state-existence gate and drive the state push directly, i.e.
replicate the tail of `sub_1D65D40` (`LABEL_12`, 0x1D65E21‑0x1D65E48) for the Ground case:

```
sub_59AA90(helper+0xE0)                  ; 0x1D65E21  — consume/reset, same as the original
*(u32*)(helper+0x120) = sub_1D41080      ; 0x1D65D78  — the Ground enter-fight callback
sub_1D632E0(3235 /*0xCA3*/)              ; 0x1D65E33  — push
sub_1D41080(helper, &handle)             ; 0x1D65E40  — writes state -11 then 352, calls sub_18674C0(handle,1,0)
sub_1D659D0(3235)                        ; 0x1D65E48  — pop
```

`sub_1D41080` (0x1D41080) itself is short and unguarded: `**(_DWORD**)(*(_DWORD*)(*a1+0xA0)+0xA70) = -11`,
then `if (!*(_DWORD*)(*(_DWORD*)(a1[3]+0xC)+0x74)) sub_1D3A630(0)`, then `sub_18674C0(a2,1,0)`, then
`… = 352` and `…+1168 = nullsub_26`. Note it has the **same null-deref shape as slot 160**
(`*(*(actor+0xA0)+0xA70)` with no check), so null-guard those two hops before calling it.
`[UNPROVEN]` that the pushed state actually produces a fight entry on a copy with no ticking state
machine — that needs one live probe (PASS = a second identical call after the push, or a state-word
read-back of 352 at `*(*(actor+0xA0)+0xA70)`; FAIL = no change).

Gating condition to choose between (A) and (B) at runtime, single line: **`cnt = *(u16*)(helper+0x106)`**
and whether 107 is among the dwords at `helper+0xE0`. `cnt == 0` (or 107 absent, stable across frames)
⇒ (B), take the bypass. `cnt > 0` and 107 present ⇒ the 0 came from somewhere else and this analysis
is incomplete.

---

## 7. Exact runtime fields to log (no new code)

```
helper      = *(uint32_t*)(hg + 0x10 + 0x90)      // IHumanGround+0x90
pathHdr     = *(uint32_t*)(helper + 0x118)        // == helper+0x108 by ctor
p3_dispatch = *(uint16_t*)(pathHdr + 6)           // what the plugin already logs as gid
p2_parent   = *(uint16_t*)(pathHdr + 4)           // NEW — 3 for Ground, 377 for gid 378
pathCnt     = *(uint16_t*)(helper + 0x106)        // state-vector count (0 => gate fails)
pathData    = *(uint32_t*)(helper + 0x100)        // == helper+0xE0 normally
path[i]     = *(uint32_t*)(pathData + 4*i)  i<pathCnt
scope       = *(uint32_t*)(helper + 0x0C)
scope3A8    = *(uint8_t*)(scope + 0x3A8)          // before and after the call
flag10      = (uint8_t)sub_56B270(10)             // optional pre-step only
```

Print `p2_parent` alongside `p3_dispatch` from now on: `(3, 4)` = Ground, `(377, 378)` = the population
that must be skipped, and any other pair tells you where a copy actually is.

---

## 8. Provenance

IDA session `ecd06c22` on `ref/ida/AC4BFSP.exe.i64` (imagebase 0x400000), opened and **closed with
save confirmed** at the end of the pass. Functions decompiled **and** disassembled/read this pass:
`0x1D79A50` (115 insns, full), `0x1D65D40` (84 insns, full), `0x15DFE50`, `0x59AA90`, `0x1D632E0`,
`0x1D659D0`, `0x1D49ED0`, `0x1D22EC0`, `0x1D41080`, `0x1D77D20`, `0x1D6F7F0`, `0x1D3C020`, `0x1CC3FA0`,
`0x1D505E0` (slot 160, full), `0x1861540`, `0x1D42020`, `0xBB4A80`. Xref queries: `0x1D65D40` (1
caller: `0x1D79B1B`), `0x1D3C020` (1 caller: `0x1D3F5A0`), `0x59C660` (many). Immediate sweep for 378:
11 sites, the relevant three inside `sub_1D6F7F0`, `sub_1D3C020`, `sub_1CC3FA0`. Cross-checked against
`ops/evidence/enter-fight-refusal-2026-11-21.md` (slot table, vtable 0x026E7DC0) and
`ops/evidence/x360-mp-2014-pdb.md:60,82,95-99` (slot names, field offsets).

Not covered this pass (stated so it is not mistaken for a negative): the writer of the eight u16 slots at
`helper+0x108..0x117` (the state path) and of the eight dwords at `helper+0xE0..0xFC`; the identity/name
of context node 377; whether `sub_4061F0(2688,0x10,…)` zero-initialises (affects whether the path starts
empty or stale). Each is a one-log-line question at runtime (§7) and none of them changes the verdict.

---

## CORRECTION (2026-11-21, after ops/evidence/ai-off-seam-2026-11-21.md)

The verdict (B) above rests on a premise that is **not proven**. The vector at `helper+0xE0` is not the
behaviour component output: its owner is a vtable-less `0xA80` scratch block (`0x1D22EC0` writes no vtable
and zeroes the whole block; count words at `helper+0x106` and `helper+0x11E` both start 0, capacities
`0x8008`). The ids inside it are **movement-machine nodes configured in data** -- `0x1CC979A` sets 107
together with 677, reached from transition dispatcher `sub_191B3C0` case 6. So "`SetEnabled(false)`
empties the vector" is unverified, and (B) must be read as `[UNPROVEN]` until a live `cnt` read settles it.

What is proven: `SetEnabled` (`0x714080`) is a header bit (bit 26) plus a virtual notify; it gates only
callers that test it. A finer gate exists -- `CharacterBehavior+0x24`, enabled through its own `vtbl+36`
and toggled by the engine at `0x54DFA0`.

The recipe to test, in one run: keep the header bit and `m_DriveEntity`, disable only
`[bhv+0x24]->vtbl+36(0)`, and log `cnt = *(u16*)(helper+0x106)` plus the node id. `cnt>0` with 107 present
=> the seam works; `cnt>0` without 107 => the machine ticks but the wrong node; `cnt==0` => (B) stands.
