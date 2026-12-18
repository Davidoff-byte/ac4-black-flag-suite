# GuardStageApply: why `CanEnterFight` refuses (static, AC4BFSP.exe.i64)

Date 2026-11-21. Static only (IDA Pro 9.3, idalib session on `ref/ida/AC4BFSP.exe.i64`, imagebase 0x400000).
No build, no game run. Live numbers quoted from the dispatch (build `19ce4bf`, run 2026-11-21):

```
[GSA] apply=1 copies=34 frames=171833 agree=170414 hostFight=1940 bothFight=1280
      enter try=23 ok=3   exit try=14 ok=7   noTarget=0
```

Question: can `CanEnterFight`'s refusal be fixed, and does it come from the behaviour-disabled copy?

**Short answer:** `CanEnterFight` never looks at the behaviour component, its enabled/streaming state, or
`CharacterController::m_DriveEntity`. On the Ground path it is a **|Δz| < 3.0 m same-level test** plus a
process-global flag bit. `DoEnterFight` (slot 76) has **no gate at all** — it is callable on its own.

---

## 1. Resolved addresses and slots

The plugin call is `FiCall(ig, 75, 1, (uint32_t)&hnd)` with `ig = hg + 0x10`
(`ref/AC4Coop-lobby/src/phase1.cpp:8728,8748`), i.e. the **IHumanGround** interface, whose vptr is
**0x026E7DC0** (ctor `sub_16D8690`, `intention-seam.md:32`). So the vtable in play is 0x026E7DC0,
**not** 0x026E8AE8 (that is the ActorContext/DataContext vtable at `HumanGround+0`).

Vtable identity re-checked here, independently: dword at 0x026E7DC0 = **0x01CB91B0**, which
`intention-seam.md:29` records as `IHumanGround::SetDirection` (slot 0). Match.

| slot | byte offset in vtable | vtable entry address | resolved VA | function size |
|---|---|---|---|---|
| 75 | 0x12C | 0x026E7EEC | **0x1D269F0** | 0x62 |
| 76 | 0x130 | 0x026E7EF0 | **0x1D79A50** | 0x17C |
| 112 | 0x1C0 | 0x026E7F80 | 0x1D26B10 | 0x62 |
| 113 | 0x1C4 | 0x026E7F84 | 0x1D79C30 | 0x17B |
| 154 | 0x268 | 0x026E8028 | 0x1D503A0 | — (Attack) |
| 160 | 0x280 | 0x026E8040 | 0x1D505E0 | — (PerformCombo) |

The entries are absolute VAs (not RVAs): read raw with `get_bytes` and confirmed against
`intention-seam.md` slot 0.

Shape check that 75/76 and 112/113 are the two Can/Do pairs (and not something else): the two `Can`
bodies are byte-for-byte the same 0x62-byte shape (`ensure helper; return Predicate(arg) == 2`) and the
two `Do` bodies the same 0x17C/0x17B shape (`ensure helper; set scope+0x3A8 bit 2; push a state`).

Counter-check on the *other* vtable: slot 75 of 0x026E8AE8 is 0x1B9DDA0, a 0x3E-byte function that takes
**no handle argument** (`sub_1B9DDA0(this)`; tests `*(u16*)(*(*(this+12)+76)+4) == 3`) — unrelated. The
handover's "0x026E8AE8 / 0x026E7DC0" ambiguity is therefore resolved in favour of **0x026E7DC0** for the
plugin's call path; the 0x026E8AE8 slot 75 is a different function and must not be used.

`[UNPROVEN]` the *names*. Neither slot is a named symbol in the idb; "CanEnterFight"/"DoEnterFight" rest on
(a) the `const Handle<Entity>&` argument in the MP/PS3 slot table (`x360-mp-2014-pdb.md:60`, MP 95/96 =
Can/DoEnterFight), (b) the pair shape, and (c) the plugin's own use. No IDA name or RTTI string was found.

---

## 2. Body of `CanEnterFight` — 0x1D269F0 (slot 75, offset 0x12C)

```
1d269f0  push ebp / mov ebp,esp / push esi
1d269f4  mov esi,ecx
1d269f6  cmp dword ptr [esi+90h],0        ; lazily-created helper (0xA80) at IHumanGround+0x90
1d269fd  jnz 1d26a36
   ...    sub_A085B0(0xA80,16) / sub_4061F0(2688,0x10) / sub_1D22EC0 -> [esi+90h]
1d26a36  mov edx,[ebp+arg_0]              ; arg_0 = &Handle<Entity> (the plugin's &hnd)
1d26a39  mov ecx,[esi+90h]
1d26a3f  push edx
1d26a40  call sub_1D02DF0                 ; ecx = helper, arg = &handle
1d26a45  cmp eax,2
1d26a4a  setz al                          ; true only when the predicate returns 2
1d26a4f  retn 4
```

So `CanEnterFight` is a **dispatcher**: it has no conditions of its own; everything is in
`sub_1D02DF0(helper, &handle)` (0x1D02DF0, called with `ecx = helper`, confirmed by
`mov ecx,[esi+90h]` at 0x1D26A39).

`sub_1D02DF0` (0x1D02DF0), decompiled + disassembled:

```
1d02df0  mov edi,ecx                      ; ecx = helper
1d02df8  mov eax,[edi+118h]               ; helper+0x118 (set to helper+0x108 by ctor sub_1D22EC0)
1d02dfe  movzx eax,word ptr [eax+6]       ; u16 dispatch id
1d02e02  mov esi,1                        ; default result = 1 (refuse)
1d02e07  cmp eax,4         -> [edi+0Ch]   ; scope; sub_1CEDC90(&handle)
1d02e42  cmp eax,0x58 (88) -> sub_1D00E80(1); sub_11A0470(&handle)
1d02e86  cmp ax,0x87  (135)-> sub_1D01000(1); sub_16998E0(&handle) / sub_1699BF0
         otherwise return 1
```

The Ground branch (id 4) is the one that matters here, because the guard copy's HumanGround is the
ground context (`HumanGroundStage 1/4`, `statechart.md:43`). `sub_1CEDC90` (0x1CEDC90) — full asm:

```
1cedcae  mov edi,ecx                      ; ecx = helper+0xC = HumanGroundScope (0x1E00, ctor sub_1D47180)
1cedcb0  mov ecx,[eax]                    ; eax = &handle -> handle[0] (entity object pointer)
1cedcb2  mov eax,[ecx+8]                  ; entity+8
1cedcb5  mov esi,[ecx]                    ; entity+0  (handle/uid word)
1cedcb7  sar eax,1Fh
1cedcba  and esi,eax                      ; valid = (entity+0) & (bit31 of entity+8)
1cedcbc  jz  loc_1CEDD6F                  ; INVALID HANDLE -> skip the distance test entirely
1cedcc2  mov ecx,[edi] / mov edx,[ecx+108h] / mov eax,[edx+4]
1cedccd  mov ecx,[eax+9Ch] / and cl,7 / cmp cl,1
1cedcd9  jnz loc_1CEDD6F                  ; no position on SELF -> skip the distance test
1cedcdf  mov ecx,[eax+8] / call sub_6BC3A0 (or lea eax,[eax+10h])   ; SELF world pos float4 at +0x30
1cedcfb  mov ecx,[esi+8] / call sub_6BC3A0 (or lea eax,[esi+10h])   ; TARGET world pos float4 at +0x30
1cedd41  movss xmm0,[ebp-18h]             ; self.z
1cedd4a  subss xmm0,[ebp-8]               ; target.z
1cedd4f  andps xmm0,xmmword_1E4F110       ; fabs
1cedd56  comiss xmm0,ds:flt_1E3FEAC       ; 0x40400000 = 3.0f (bytes verified)
1cedd5d  jb  loc_1CEDD6F
1cedd5f  mov eax,3 / retn 4               ; |dz| >= 3.0 m  -> REFUSE (3)
1cedd6f  ... sub_5FC110 / sub_667230(0,0) -> dword[eax+14h]
1cedd8a  shr eax,5 / and al,1 / dec al / neg / sbb / add eax,3
         ; bit5 == 0 -> 2 (ACCEPT), bit5 == 1 -> 3 (REFUSE)
```

### Condition list, in order

| # | condition | what it reads | value needed |
|---|---|---|---|
| 0 | lazily created helper | `[IHumanGround+0x90]` | non-null (created on first call; `sub_1D22EC0`) |
| 1 | **dispatch id** | `u16 *(*(helper+0x118)+6)`; helper+0x118 = helper+0x108 by ctor (`sub_1D22EC0`: `result[70]=result+66`) | **4** to take the Ground path (88/135 take other paths; anything else returns 1 = refuse) |
| 2 | handle resolves | `Handle<Entity>` arg: `*(&h)+0`, `*(&h)+8` bit31 | **inverted**: if invalid the distance test is *skipped* and the call can still return 2 |
| 3 | self has a position | `[scope] -> +0x108 -> +4`; `flags & 7 == 1` at +0x9C | `== 1` (else skip to #5) |
| 4 | **vertical proximity** | `abs(self.z - target.z)` of the float4 at `+0x30` of both position objects | **< 3.0f** (`flt_1E3FEAC`), or refuse with 3 |
| 5 | process-global flag | `*(sub_667230(0,0) + 0x14) & 0x20` | **clear** (set -> refuse with 3) |

Not present anywhere in this path: behaviour component enabled state, streaming status,
`CharacterController::m_DriveEntity`, faction/hostility, cooldown, fight-stage value.

---

## 3. Which condition fails for a behaviour-disabled copy?

**None of the behaviour-component tests exist** — so the refusal is *not* "because the copy is disabled",
in the sense the dispatch asked about. The only frame-varying, distance-dependent gate is #4, and it is a
**vertical** (z-only) test of at most 3 m. The available live numbers point there:

- `noTarget = 0` — the handle always resolved, so #2 never even short-circuits (and #2 on its own can only
  make the call *succeed*).
- 3 successes out of 23: a constant gate (context id, global bit) would have to toggle mid-run; a spatial
  gate of a *mirror copy* (whose y matches the **host guard**, while the target is the **guest player**)
  toggles naturally with stairs, rooftops, ledges and the inter-floor distance.
- `CanExitFight` succeeded 7/14 — the exit predicate (`sub_1CF5530`) has no distance term, which is what a
  pure range gate would predict (it still fails sometimes, so there is a second, rarer gate in exit).

`[UNPROVEN]` which of #1, #4, #5 fires on a given frame: that needs one log line at the call site (see §7).
What *is* proven is that #1/#4/#5 are the complete candidate set — there is no behaviour-state read to
blame.

Why "behaviour disabled" still correlates: a copy whose behaviour component is disabled keeps its
HumanGround/scope alive (both are lazily created by the Can/Do calls themselves, and both exist because
the calls return 2 or 3 rather than crashing), but it stands where the **mirror** put it — the host
guard's position — not next to the guest player. The refusal is an artefact of *who the target is versus
where the copy is*, not of the component being off.

---

## 4. Minimal set of facts to make the call succeed

Either of these:

- **Satisfy the gate**: handle resolves (already true), copy and target within 3 m vertically, global bit
  clear, dispatch id 4. Nothing about the behaviour component has to change — **do not re-enable it**. If
  it were re-enabled the copy would start running its own AI (its own detection/fight decisions), which is
  exactly what `ApplyGuards` (`phase1.cpp` `SetEnabled(false)`, `m_DriveEntity=false`) prevents; the two
  AI's would then fight for the same entity.
- **Bypass the gate**: call slot 76 directly (see §5). `DoEnterFight` performs no handle/range/state
  validation.

---

## 5. `DoEnterFight` (0x1D79A50, slot 76, offset 0x130) — the alternative lever

```
1d79a50  ...
1d79a56  mov ecx,dword_2ABE4D4 / push 0Ah / call sub_56B270   ; global "flag 10" (debug?), optional
1d79a67  lea ecx,[esi-10h] / call sub_1CF34A0                 ; HumanGround-level pre-step, only if flag 10
1d79a6f  ensure helper at [esi+90h]                           ; same lazy create as Can
1d79ab0  mov edi,[esi+90h]
1d79ab6  if (![edi+0Ch]) sub_1D49ED0(0)                       ; lazily create the 0x1E00 scope
1d79ac5  mov eax,[edi+0Ch]
1d79ac8  or byte ptr [eax+3A8h],4                             ; set "in this action" bit
1d79b11  ... call sub_1D65D40(&handle)
```

`sub_1D65D40` dispatches on the **same** id (`word [*(helper+0x118)+6]`), checks that the per-context
entry state id (107 for Ground / 262 for 88 / 346,359 for 135) is present in the context's state list via
`sub_15DFE50`, then pushes state 3235 (`sub_1D632E0`), installs the callback (Ground: `sub_1D41080`) and
calls it with the handle. `sub_1D41080` writes `*(*(*(a1+0xA0)+0xA70)) = 352`, then calls
`sub_18674C0(handle, 1, 0)`.

There is **no distance, handle-validity, faction or enable check** in this body. The only precondition it
still needs is #1 (`id ∈ {4,88,135}`), because it reads the same dispatch word.

So: `CanEnterFight` → if it returns 0, **still call slot 76** when the handle is one the plugin resolved
itself. The residual risk is a fight-entry animation/state on an out-of-range copy; it does not touch the
copy's AI.

**Stage writer:** `[UNPROVEN]` — no `m_HumanGroundStage` writer was enumerated in this pass (rule 3 not
satisfied), and the "write the stage field" route is not recommended before that enumeration. The stage is
produced by the state machine (`sub_1D41080` writes 352 into a state word), not by a setter.

---

## 6. Verdict

**(A) the refusal is a gate we can satisfy** — with one correction to the premise: the gate is **not** the
disabled behaviour component. `CanEnterFight` = `handle-or-no-position` → `|Δz| < 3.0 m` → one global flag
bit, with a dispatch-id prefix. Minimal recipe: keep the behaviour component disabled, and either place
the copy within 3 m of the target vertically, or call **`DoEnterFight` (0x1D79A50, vtable 0x026E7DC0 slot
76, offset 0x130) directly** when `Can` refuses — it has no gate.

---

## 7. One-line confirmation still owed (cheap, live)

Log, in `GsaOwnUpdate` before the call: `id = *(u16*)(*(*(hg+0x10)+0x90)+0x118)+6` (guard with `readable`),
`dz = copy.z - target.z` from the two entity transforms, and
`(*(uint32_t*)(sub_667230(0,0)+0x14) >> 5) & 1`. Those three values decide #1/#4/#5 on the spot. Until
that runs, the *attribution among the three* stays `[UNPROVEN]`; the *absence* of any behaviour-state test
is proven above.

## Provenance

IDA session 813ec01f on `ref/ida/AC4BFSP.exe.i64` (imagebase 0x400000). Functions read:
0x1D269F0, 0x1D79A50, 0x1D26B10, 0x1D79C30, 0x1D02DF0, 0x1CEDC90, 0x1D65D40, 0x1D41080, 0x1D22EC0,
0x1D49ED0, 0x1D47180, 0x16F1A40, 0x5FC110, 0x667230, 0x1B9DDA0, 0x1B9FF30; vtable dwords read at
0x026E7DC0 and 0x026E8AE8; constant 0x1E3FEAC read as 0x40400000.
