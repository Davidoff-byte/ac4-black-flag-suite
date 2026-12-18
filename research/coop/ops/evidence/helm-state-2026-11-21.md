# Helm state: what `sub_11FE840` writes, who reads it, and who arbitrates

date: 2026-11-21 · idb `ref/ida/AC4BFSP.exe.i64` (opened from `D:\AC4-RE\ida\AC4BFSP.exe.i64`), imagebase `0x400000`
session: `8e608338` (closed, `saved:true`)

Scope tags used below: **PROVEN** = instruction quoted in this file, read from the idb this session.
**PARTIAL** = searched a stated band only. **UNPROVEN** = not established.

Object identity note (needed for every offset below): the class that owns the helm flag also
owns `+0xCC`/`+0xD0` from the brief. `sub_11FE280` (0x011FE280) writes `*(this+0xD0)=0x42480000`
(50.0f) at `0x011FE28E` and `*(this+0xCC)=0` at `0x011FE29D`, and `sub_12040B0` resets
`*(this+0x398..0x39B)` at `0x01204124`. So the `this` in `sub_11FE840` is the same object the brief
calls `GcLShip` (vtable `0x026A34E8`) — that identity is consistent with the brief and with the two
call sites (below), and is **not** re-derived here beyond those two write sites.

---

## Housekeeping

`0x12ECE10` was a 4-byte bogus function (created by an earlier prologue probe).

```
before  lookup_funcs: 0x12ece10 -> sub_12ECE10 size 0x4 ; 0x12ece30 -> sub_12ECE30 size 0x2d4
undefine  {addr:0x12ECE10, size:4} -> {addr:"0x12ece10", start:"0x12ece10", size:4}
after   lookup_funcs: 0x12ece10 -> "Not a function"     ; 0x12ece30 -> sub_12ECE30 size 0x2d4 (untouched)
```

Confirmed: bogus item removed, `0x12ECE30` (`GcLBoardingBattle` ctor, 0x2d4 bytes) intact.

---

## Q1 — What `sub_11FE840(ship, flag)` actually writes — **PROVEN**

Signature in the idb: `int __thiscall sub_11FE840(int this, int a2)`; `this` in `ecx`.

Full disassembly (0x011FE840–0x011FE913):

```
011FE840 push ebp
011FE841 mov  ebp, esp
011FE843 mov  eax, [ebp+arg_0]          ; eax = flag (1 = take helm, 0 = leave helm)
011FE846 push esi
011FE847 mov  esi, ecx                  ; esi = this (ship)
011FE849 cmp  al, [esi+39Ah]            ; compare with current helm flag
011FE84F jz   loc_11FE911               ; no change -> return, nothing written
011FE855 cmp  byte ptr [esi+398h], 0
011FE85C mov  [esi+39Ah], al            ; <<< THE WRITE: byte at ship+0x39A = flag
011FE862 jnz  short loc_11FE871
011FE864 cmp  byte ptr [esi+399h], 0
011FE86B jz   loc_11FE901               ; both +0x398 and +0x399 are 0 -> skip side effects
011FE871 mov  ecx, [esi+570h]           ; optional notifier object
011FE877 test ecx, ecx
011FE879 jz   short loc_11FE881
011FE87B push eax
011FE87C call sub_10974B0               ; notify(+0x570 object, flag)
011FE881 mov  eax, [esi+0A4h]           ; owner/controller handle
011FE887 push eax
011FE888 call sub_6F5F70                ; -> controller object (ret *(owner+0xE8)+0x1C)
011FE88D add  esp, 4
011FE890 push 1
011FE892 push 1
011FE894 lea  ecx, [ebp+arg_0]
011FE897 mov  [ebp+arg_0], eax          ; local = controller object
011FE89A call sub_15448C0               ; interface call (id dword_4E04A68), args (1,1)
011FE89F movzx ecx, byte ptr [esi+39Ah]
011FE8A6 push ecx
011FE8A7 lea  ecx, [ebp+arg_0]
011FE8AA call sub_1544250               ; interface call (id dword_4E04A30), arg = flag
011FE8AF cmp  byte ptr [esi+39Ah], 0
011FE8B6 push 0
011FE8B8 jnz  short loc_11FE8F4         ; flag==1 -> enter branch
011FE8BA mov  edx, [esi+0A4h]           ; leave branch:
011FE8C0 mov  eax, [edx+5Ch]
011FE8C3 mov  ecx, [eax+60h]
011FE8C6 mov  eax, [esi+768h]           ; smart-ptr held object @+0x768
011FE8CC push 1
011FE8CE push ecx
011FE8CF mov  edx, esp
011FE8D1 mov  [edx], eax
011FE8D3 add  eax, 4
011FE8D6 mov  edx, 1
011FE8DB lock xadd [eax], edx           ; refcount++ on the +0x768 object
011FE8DF call sub_691690                ; release(v, 1, 0)
011FE8E4 mov  ecx, esi
011FE8E6 call sub_11F7260               ; post-leave check (fires event dword_4DEADF4)
011FE8EB mov  byte ptr [esi+8EAh], 0    ; ship+0x8EA = 0
011FE8F2 jmp  short loc_11FE901
011FE8F4 mov  eax, dword_4DEADF8
011FE8F9 push eax
011FE8FA mov  ecx, esi
011FE8FC call sub_A014A0                ; event(ship, dword_4DEADF8, 0)   [enter]
011FE901 mov  ecx, dword_4DEAEA0
011FE907 push 0
011FE909 push ecx
011FE90A mov  ecx, esi
011FE90C call sub_A014A0                ; event(ship, dword_4DEAEA0, 0)   [always]
011FE911 pop  esi
011FE912 pop  ebp
011FE913 retn 4
```

### Exact effects

| what | object | offset | type | value |
|---|---|---|---|---|
| helm flag (**the state**) | ship/`GcLShip` | **`+0x39A`** | `uint8` | `flag` (0 or 1) |
| gate: side effects disabled | ship | `+0x398` | `uint8` | read only here |
| gate: force side effects | ship | `+0x399` | `uint8` | read only here |
| leave branch: cleared | ship | `+0x8EA` | `uint8` | `0` |
| leave branch: held object | ship | `+0x768` | smart-ptr `obj*` | refcount++ then `sub_691690(v,1,0)` |
| controller handle | ship | `+0x0A4` | `obj*` | read, used for both interface calls |
| optional notifier | ship | `+0x570` | `obj*` | read, `sub_10974B0(flag)` if non-null |

Nothing else on the ship is written. `+0x39A` is written **even when** the side-effect gate
(`+0x398 == 0 && +0x399 == 0`) suppresses everything else — i.e. the flag write is unconditional,
the consequences are conditional (`0x011FE85C` vs `0x011FE86B`).

### "Flag" vs "moves a player into a seat"

It **sets a flag and dispatches notifications** — it does not move a player itself. Evidence:
no position/camera/entity-placement write exists in the function; instead it

1. null-checks `ship+0x570` and calls `sub_10974B0(flag)`;
2. resolves the ship's controller object from `ship+0xA4` (`sub_6F5F70`: `ret *(*(a1+0xE8)+0x1C)`) and
   sends **two interface calls** on it: `sub_15448C0(obj, 1, 1)` (id `dword_4E04A68`) and
   `sub_1544250(obj, flag)` (id `dword_4E04A30`). Both are userpurge wrappers of the form
   `if (!*a1) return 3; sub_A00CB0(*a1, id, 0); while(...) v[12](v[10], args…)` — i.e. resolve an
   interface id on the object, then dispatch a virtual call with the supplied arguments;
3. fires script/game events on the ship: `sub_A014A0(ship, dword_4DEADF8, 0)` when entering,
   `sub_A014A0(ship, dword_4DEAEA0, 0)` always;
4. on leaving, releases the object held at `+0x768` and clears `+0x8EA`.

`dword_4E04A30`, `dword_4E04A68`, `dword_4DEADF8`, `dword_4DEAEA0` are **all zero in the static
image** (verified with `get_bytes` at 0x4E04A30, 0x4E04A68, 0x4DEADF0, 0x4DEAEA0) — they are
runtime-assigned ids, so there is no hash to resolve with `known.py`; the event/interface *names*
are runtime-only and cannot be read statically. The two interface calls' *semantics* ("hand control
to / take control from the owning player") is a **reading of the call shape, not proven** — what is
proven is that they are dispatched on the `ship+0xA4`-derived controller object with `(1,1)` and
with the flag.

Two game call sites only (`xrefs_to 0x11FE840`, xref_count = 2):

* `0x012014A0 sub_12014A0` — `push ebp; mov ebp,esp; pop ebp; jmp sub_11FE840` (4-instruction thunk;
  a vtable/`__thiscall` trampoline, keeps `ecx`).
* `0x012284B2` inside `sub_1228310` — the ship's message handler, case 9 (see Q4).

The live probe from the earlier session called it directly, not through either site.

---

## Q2 — Is there a reader? — **PROVEN for the field, PARTIAL for the getter**

**The state is a plain field: `uint8` at `GcLShip+0x39A`.** There is no accessor returning a bool and
no "who holds the helm" field. Every read is inline:

| addr | function | instruction | meaning |
|---|---|---|---|
| `0x011F7263` | `sub_11F7260` | `cmp byte ptr [esi+39Ah], 0` | post-leave check (fires `dword_4DEADF4`) |
| `0x011FE849` | `sub_11FE840` | `cmp al, [esi+39Ah]` | change detection |
| `0x011FE89F` | `sub_11FE840` | `movzx ecx, byte ptr [esi+39Ah]` | arg to interface call |
| `0x011FE8AF` | `sub_11FE840` | `cmp byte ptr [esi+39Ah], 0` | enter/leave branch |
| `0x01203FEA` | `sub_1203FE0` | `cmp byte ptr [esi+39Ah], 0` | same notifier shape as `sub_11F7260` |
| `0x01220DD3` | `sub_1220C30` | `cmp byte ptr [esi+39Ah], 0` | read-only gate |
| `0x012322FC` | `sub_1232260` | `cmp [ecx+39Ah], al` | compare-to-value (equals/copy test) |
| `0x012335D8` | `sub_1232BB0` | `cmp [esi+39Ah], al` | compare-to-value |
| `0x01233666` | `sub_1232BB0` | `cmp byte ptr [esi+39Ah], 0` | gate |
| `0x0123531B` | `sub_12350A0` | `cmp byte ptr [edi+39Ah], 0` | gate |
| `0x0130A7D0` | `sub_130A660` | `movzx ecx, byte ptr [esi+39Ah]` | read for object copy |
| `0x013CE1CD` | — | `cmp byte ptr [eax+39Ah], 0` | gate (function boundary undefined) |

Writers of `+0x39A` are only three, all accounted for:

```
011FE85C mov [esi+39Ah], al          ; sub_11FE840  -- the only live writer
01204124 mov [esi+39Ah], ax          ; sub_12040B0  -- reset/init: WORD 0 at +0x39A(+0x39B)
0130A7D7 mov [edi+39Ah], cl          ; sub_130A660  -- copies +0x398..+0x39B onto a new object
```

**Who/which player holds it:** there is no holder field. The nearest thing to "which entity" is
`ship+0x0A4` — the object the ship hands helm changes to, and the entity a helm *request* is
checked against (Q4). `ship+0x570` is a second object whose entity is resolved with `sub_105B470`
and compared against a foreign requester (`0x0122858D`). Neither is written by `sub_11FE840`.

A mod that needs "is this ship player-helmed" reads **one byte: `*(uint8_t*)(ship + 0x39A)`**.

Coverage caveat (rule 6): the `+39Ah` sweep covered `.text` **0x01100000–0x01400000 only**
(15 hits, quoted above). Code outside that band (HUD/UI, script bindings at 0x1xxxxxx) was not
swept — an external read there is possible and **untested**, not excluded.

---

## Q3 — Rudder and throttle — **PARTIAL / mostly NOT FOUND**

What is proven:

* `+0xCC` and `+0xD0` on this class are written by the reset path only:
  `sub_11FE280`: `011FE28E mov dword ptr [esi+0D0h], 42480000h` (50.0f) and
  `011FE29D mov dword ptr [esi+0CCh], 0`.
  `sub_12040B0` (init): `01204124 mov [esi+39Ah], ax` (helm word 0), `*(this+0xD0)=50.0f` at
  `0x012040CE`, digit-blob init of `+0x8EA`-family flags at `0x012040D9`–`0x01204118`.
* A 16-byte control-state copy exists in the ship message handler:
  `0x012284BF movaps xmm0, xmmword ptr [edi+0F0h]` → `*((_OWORD*)ship + 80) = *(_OWORD*)(msg+0xF0)`,
  i.e. **ship+0x500..0x50F ← message+0xF0..0xFF** (decompiled line `/*0x12284C7*/`, case 0xD).
  0x500 is adjacent to the boarding predicate at `+0x540`; it is the only bulk control-shaped
  transfer found. Its field meanings (throttle/rudder?) are **UNPROVEN** — no writer of the
  individual floats was located.

NOT FOUND (patterns run, this session):

| target | method | coverage | result |
|---|---|---|---|
| dedicated rudder-angle writer | `search_text "+0CCh"`, disasm, `code_only` | 0x01100000–0x01400000 | 200 hits returned (page limit), overwhelmingly unrelated classes sharing offset 0x0CC; no ship-class float writer isolated |
| helm-flag writer sweep | `find_bytes "9A 03 00 00"` | whole image | 72 raw hits; the 15 that decode as `+39Ah` accesses in 0x01100000–0x01400000 were enumerated and are all listed in Q2 |
| sail/throttle field names | `search_text "+39Ah"` / `"+398h"` | 0x01100000–0x01400000 | confirms `+0x398/0x399/0x39A` form one flag block (`+0x398..+0x39B` copied as `+0x394..+0x3AF`-family in `sub_130A660`); no float neighbours visible at `+0xCC` in this class that are control values |
| a per-tick writer of `+0x39A` | writer enumeration above | 0x01100000–0x01400000 | none — only `sub_11FE840`, reset, copy |

So: the *helm* control field is fully mapped; the *continuous* control values (wheel angle, sail
throttle/state) were **not** located in the budget available. `+0xCC` behaves as a discrete state
(dword, 0 on reset, compared against 1/2/3 in other members of this band: `0x011F5B51 cmp dword ptr
[ecx+0CCh],2`, `0x012068BD cmp dword ptr [esi+0CCh],2`), which is *consistent* with the brief's
"sail state" but does not by itself prove the units or the writer.

If a per-tick writer exists for rudder/throttle, what it does with a mod-written value is
**UNPROVEN** — it was not found, so no statement is made.

---

## Q4 — Authority / conflict semantics — **PROVEN (helm path)**

The helm message is applied only by `sub_1228310` (ship message handler). Object resolution at the
top of the function: `v3 = *(_DWORD*)(a1 + 12)` — i.e. the ship — and the **sender** is extracted
from the message's ref-counted handle at `msg+16` (`edi+0Ch` is the message kind):

```
1228349 mov  eax, [esi+0A4h]      ; ship+0xA4 : the entity the ship is controlled by
122834F mov  [ebp+arg_0], ecx     ; ecx = sender entity (from msg+16 handle, 1228342-1228347)
1228352 cmp  ecx, eax
1228354 jnz  loc_1228570          ; sender != ship[0xA4] -> DO NOT apply the command
122835A mov  edx, [edi+0Ch]       ; else switch on message kind
122835D add  edx, 0FFFFFFFEh      ; kind-2, 54 cases
1228363 ja   def_1228370
1228370 jmp  ds:jpt_1228370[edx*4]
```

The apply site (case 9, `kind == 11` in the switch numbering, jump entry `0x01228377`):

```
12284A8 movzx eax, byte ptr [edi+0E8h]   ; requested state from message+0xE8
12284AF push  eax
12284B0 mov  ecx, esi                    ; this = ship
12284B2 call sub_11FE840                 ; apply
```

The **foreign-sender** path — a helm command from anyone who is not `ship+0xA4` — does not reach
`sub_11FE840`. It can only be parked:

```
1228570 mov  ecx, [edi+0Ch]              ; message kind
1228573 sub  ecx, 8
1228576 jz   short loc_12285BC           ; kind 10 -> separate branch
1228578 dec  ecx
1228579 jnz  def_1228370                 ; only kind 11 (== case 9) continues
122857F mov  ecx, [esi+570h]             ; ship+0x570 : the controller/possessor object
1228585 test ecx, ecx
1228587 jz   def_1228370
122858D call sub_105B470                 ; -> entity held by that controller
1228592 cmp  eax, [ebp+arg_0]
1228595 jnz  def_1228370                 ; not our entity -> drop
122859B cmp  byte ptr [esi+961h], 0      ; ship+0x961 : "accept parked helm request"
12285A2 jz   def_1228370
12285A8 mov  cl, [edi+0E8h]
12285AF mov  [esi+963h], cl              ; ship+0x963 <- requested value (PARKED, not applied)
```

Answers, from the engine's own code:

* **Who may helm:** the entity stored/handled at `ship+0xA4`. Any other sender's request is
  rejected for application.
* **Two players on one ship (both via messages):** the second player's request never reaches
  `sub_11FE840`; at best it lands in `ship+0x963` (`+0x961` permitting). The engine therefore already
  arbitrates *message-driven* helm changes by sender identity.
* **A command for a ship whose `+0xCC`/control is driven elsewhere:** the `+0xCC` value plays no part
  in this guard; the guard is purely sender-vs-`+0xA4` (plus the `+0x570` controller identity in the
  parked path). There is **no epoch, sequence number, or timestamp** anywhere in the path — the
  arbiter is identity, not time.
* **Caveat that matters for a mod:** the guard lives in the *message handler*. A direct call to
  `sub_11FE840(ship, 1)` — which is what the previous session's probe did, and what a co-op grant
  would do — **bypasses the sender check entirely**. Two direct calls therefore last-writer-wins,
  with both firing the leave/enter notifications (`+0x768` release, `+0x8EA=0`, events). The engine
  will not fight the write (no per-tick writer of `+0x39A`), but it also will not referee direct
  calls.

---

## Q5 — Minimal apply expressions

**Grant / revoke helm — PROVEN**

```c
// x is the GcLShip logic object (the object whose vtable is 0x026A34E8 and that owns +0xCC/+0xD0,
// +0x39A, +0x540). NOT the entity and NOT the controller.
typedef int (__thiscall *HelmLeverFn)(void *ship, int on);
((HelmLeverFn)(IMAGE_BASE + 0x11FE840))(ship, 1);   // grant
((HelmLeverFn)(IMAGE_BASE + 0x11FE840))(ship, 0);   // revoke
```

Proof that `x` is the ship logic object and not the entity: the apply site passes exactly the
handler's ship pointer — `0x012284B0 mov ecx, esi` where `esi = *(_DWORD*)(a1+12)` and the same
`esi` is dereferenced at `0x01228349 mov eax, [esi+0A4h]` for the sender guard and at
`0x0122857F mov ecx, [esi+570h]` for the controller; and the function writes `[esi+39Ah]`,
`[esi+8EAh]`, `[esi+768h]` — all ship fields. It is `__thiscall` (`this` = `ecx`), `retn 4` (one
stack arg).

**Setting the flag by hand (equivalent, fewer side effects):**

```c
*(uint8_t*)(ship + 0x39A) = 1;   // no notifications, no +0x768 release, no events
```

Persistence: **a raw write to `+0x39A` persists.** Enumerated writers (Q2) are `sub_11FE840`
(the lever), `sub_12040B0` (init/reset, writes WORD 0), and `sub_130A660` (copies the flag onto a
newly created object). None is a per-tick ticker, so this does **not** repeat the hull lesson
(`+0xD0` needed a setter because regen `sub_1211EE0` rewrote it). The cost of a raw write is
behavioural, not thermodynamic: the controller object is never told, `+0x768` is never released on
revoke, and the enter/leave events never fire.

**Set rudder / set throttle — NOT ESTABLISHED.** No field or call is quoted, because none was
identified (Q3). Candidate only: the 16-byte copy into `ship+0x500` from `msg+0xF0`
(`0x012284BF/0x012284C7`, case 0xD). Do not build on it without a decompile of the per-tick
sailing update.

---

## Q6 — Verdict

**(A) for the helm itself — the engine already arbitrates, and nothing fights the write.**
Two independent reasons, both quoted above:

1. no per-tick writer touches `+0x39A`; the only writers are the lever, init/reset, and an
   object-copy;
2. the message path enforces owner identity (`0x01228352 cmp ecx, eax` /
   `0x01228354 jnz loc_1228570`), parking foreign requests at `+0x963` instead of applying them.

**But** "the engine arbitrates" only covers commands that arrive as messages. A co-op grant that
calls `sub_11FE840` directly is unguarded, so it is still *possible* for two players to fight over
one helm — not because the engine overwrites the flag, but because nothing serialises the two
direct calls and each one fires notifications/releases. Therefore:

* no epoch/anti-fight rule is needed to stop the engine from undoing a helm grant;
* a lightweight holder rule (who may call the lever, and a monotonic sequence so a stale grant does
  not override a newer revoke) is still wanted for determinism in co-op, and it must live in the
  mod because the engine has **no** epoch/sequence/timestamp concept in this path.

**(C) for rudder/throttle.** Fields and writers not located; see Q3 for exactly what was searched.

---

## Open items (next job)

1. Decompile the per-tick sailing update and the per-tick writer of `+0xCC`, and the two floats
   behind the `ship+0x500..0x50F` copy (`msg+0xF0`, case 0xD) — that is the shortest route to
   throttle/rudder.
2. Sweep `.text` outside 0x01100000–0x01400000 for `+39Ah` (HUD/UI at 0x1xxxxxx) to close the Q2
   coverage gap.
3. Resolve `dword_4E04A30` / `dword_4E04A68` / `dword_4DEADF8` / `dword_4DEAEA0` at runtime (they
   are zero in the image) — that names the two controller interface calls and the enter/leave
   events fired by `sub_A014A0`.
4. Identify `ship+0xA4`'s type (`sub_6F5F70` → `*(*(a1+0xE8)+0x1C)`) and `ship+0x570`'s
   (`sub_105B470`) — these are the two arbiters named in Q4.
