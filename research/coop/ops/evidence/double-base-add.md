# Double base-add at `phase1.cpp:7833/7838` -- verified patch spec (no patch applied)

Date: 2026-11-08 - Binary: `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`,
image base `0x400000` (`decomp/evidence/00FB3220.txt:3-4`). No build, no patch in this dispatch.

**Verdict: safe to apply -- n.** The address is wrong *and* so is the calling convention *and* so is the
argument list. All three must be fixed together, and the callee's object-type precondition is UNPROVEN
(§6). Fixing only the address converts a swallowed exception into a call with a garbage `a1` (§5).

---

## 0. Correction to the dispatch's premise (site location)

The two call sites are **not** in `ConstructGhostBody`. They are in `Phase1::TryShipProbe`:

- `ref/AC4Coop/src/phase1.cpp:7769` -- `void Phase1::TryShipProbe() {`
- `ref/AC4Coop/src/phase1.cpp:7833`, `:7838` -- the two calls
- `ref/AC4Coop/src/phase1.cpp:7885` -- `}` (end of `TryShipProbe`)

`ConstructGhostBody` is a different, unrelated function: `phase1.cpp:1776`
`static void* ConstructGhostBody(void* sourceBody, const HookMath::Transform& tm)`, called at
`phase1.cpp:2002`, and it builds a Havok body (`ghost-gating-maxhp-and-calls.md:190` refers to its
`Hook::CallClassMethod<void,void*,void*>(0x00C4F2A0, body, cinfo)`). It contains no `0x00FB3220` call
(grep over the repo: the only `0x00FB3220` hits in `src/` are lines 7833 and 7838).

So: this bug is on the **F10 ship-inspection probe path**, not on the ghost spawn path (§4).

---

## 1. What the caller expects (quoted)

```cpp
phase1.cpp:7826  // Ship gameplay sub-object: FUN_00fb3220(ship, 0). Try __thiscall first (flag on stack),
phase1.cpp:7827  // then __fastcall (flag in DL) -- convention was ambiguous; log whichever succeeds.
phase1.cpp:7828  {
phase1.cpp:7829      typedef int (__thiscall *ShipSubFn_t)(void* ship, char flag);
phase1.cpp:7830      typedef int (__fastcall *ShipSubFn_f)(void* ship, char flag);
phase1.cpp:7831      int   sub = 0;
phase1.cpp:7832      DWORD exc = 0;
phase1.cpp:7833      __try { sub = ((ShipSubFn_t)(base() + 0x00FB3220))(shipEnt, 0); }
phase1.cpp:7834      __except (EXCEPTION_EXECUTE_HANDLER) { exc = GetExceptionCode(); }
phase1.cpp:7835      if (exc || !readable((void*)(uintptr_t)sub, 8)) {
phase1.cpp:7836          L("[Ship] sub thiscall: exc=0x%08X sub=%p (falling back to fastcall)\n", exc, (void*)(uintptr_t)sub);
phase1.cpp:7837          exc = 0;
phase1.cpp:7838          __try { sub = ((ShipSubFn_f)(base() + 0x00FB3220))(shipEnt, 0); }
phase1.cpp:7839          __except (EXCEPTION_EXECUTE_HANDLER) { exc = GetExceptionCode(); }
phase1.cpp:7840      }
phase1.cpp:7841      void* subp = (void*)(uintptr_t)sub;
phase1.cpp:7842      if (exc || !readable(subp, 8)) {
phase1.cpp:7843          L("[Ship] sub=EXCEPTION/unreadable (exc=0x%08X)\n", exc);
phase1.cpp:7844      } else {
phase1.cpp:7845          uint32_t subVt = *(uint32_t*)subp;
phase1.cpp:7846          L("[Ship] sub=%p subVt=%08X\n", subp, subVt);
```

Caller contract in one line: `int f(shipEnt, 0)`; treat the `int` result as a pointer, require
`readable(result, 8)`, then dump `result[0..0x80]` (4 u32/line, `phase1.cpp:7847-7855`).
Only observable use is the `[Ship] sub=` log line + that dump. **No value is stored, no state is
written by the caller** -- the call exists purely to identify a "ship gameplay sub-object" for RE.

Side effects the caller *does* depend on: none. The call is a probe. `sub`/`subp` die at the end of
the enclosing block.

---

## 2. The callee at `0x00FB3220` -- decompiled ground truth

Source of truth: `ref/AC4Coop/decomp/evidence/00FB3220.txt:18-62` (pinned binary, measured 2026-11-08)
and `decomp/candidates/00FB3220.cpp:1-25`. Size 338 bytes to the first `int3` run.

### 2.1 Convention: `__cdecl`, proven from the epilogue, not assumed

```
0x00FB3220  55          push ebp
0x00FB3221  8bec        mov  ebp, esp
0x00FB3223  83ec10      sub  esp, 0x10
0x00FB3226  56          push esi
0x00FB3227  8b7508      mov  esi, dword ptr [ebp+8]      ; a1  -> stack arg 1
0x00FB322A  85f6        test esi, esi
0x00FB322C  7507        jne  0xfb3235
0x00FB322E  33c0        xor  eax, eax
0x00FB3230  5e          pop  esi
0x00FB3231  8be5        mov  esp, ebp
0x00FB3233  5d          pop  ebp
0x00FB3234  c3          ret                               ; <-- BARE ret (no N)
```

- Args are read from **`[ebp+8]`** and **`[ebp+0xC]`** -> stack-passed, not register-passed.
- The exit is `c3` = **`ret` with no immediate**, twice (null path at `0x00FB3234`, main path in the tail
  bytes `... 8b e5 5d c3` at `0x00FB3220.txt:20`). A `__stdcall` callee would be `ret 8`; a
  `__thiscall` callee would also clean its stack (`ret 4`/`ret 8`). **Bare `ret` => `__cdecl`.**
- Therefore both `__thiscall` (`7829`) and `__fastcall` (`7830`) typedefs are wrong in *shape as well as
  address*:
  - `__thiscall(shipEnt, 0)` puts `shipEnt` in **ECX** and `0` at `[esp+4]`; the callee reads `a1` from
    `[ebp+8]` = **0** => hits `test esi,esi / jne` and returns 0 => `readable(0,8)` fails => the code falls
    through to the "fastcall" branch even when the address is fixed.
  - `__fastcall(shipEnt, 0)` puts `shipEnt` in **ECX** and the flag in **EDX**; **no** stack args are
    pushed => `[ebp+8]` is whatever the caller's stack happens to hold => garbage dereference.

### 2.2 Behaviour (all lines quoted from `00FB3220.txt`)

```
0x00FB3235  6a01           push 1
0x00FB3237  8d4df0         lea  ecx, [ebp-0x10]          ; temp object on stack
0x00FB323A  e86108ffff     call 0xfa3aa0                 ; sub_FA3AA0(tmp, 1)
0x00FB323F  807d0c00       cmp  byte ptr [ebp+0xc], 0    ; dispatch on a2
0x00FB3243  740f           je   0xfb3254
0x00FB3245  8b06           mov  eax, [esi]               ; vtable of a1
0x00FB3247  8b5068         mov  edx, [eax+0x68]          ; slot +0x68
0x00FB324A  8d4df0         lea  ecx, [ebp-0x10]
0x00FB324D  51             push ecx                      ; arg = &tmp
0x00FB324E  8bce           mov  ecx, esi                 ; this = a1
0x00FB3250  ffd2           call edx                      ; a1->vtbl[0x68](&tmp)
0x00FB3252  eb11           jmp  0xfb3265
0x00FB3254  8d45f0         lea  eax, [ebp-0x10]
0x00FB3257  50             push eax
0x00FB3258  e883837eff     call 0x79b5e0                 ; sub_79B5E0(&tmp)
0x00FB325D  50             push eax
0x00FB325E  8bce           mov  ecx, esi
0x00FB3260  e82b2357ff     call 0x525590                 ; sub_525590(this=a1, eax)
0x00FB3265  8b4df4         mov  ecx, [ebp-0xc]
0x00FB3268  53             push ebx
0x00FB3269  8b5df0         mov  ebx, [ebp-0x10]
0x00FB326C  c1e910         shr  ecx, 0x10
0x00FB326F  8d048b         lea  eax, [ebx+ecx*4]         ; (count>>16) records of 4 dwords
...
0x00FB3273  894508         mov  [ebp+8], eax             ; reuses the arg slot as a cursor
...
tail: 50 8b 42 14 57 ff d0 5f 5b 8b c6 5e 8b e5 5d c3
      push eax / mov eax,[edx+0x14] / push edi / call eax / pop edi / pop ebx /
      mov eax, esi / pop esi / mov esp,ebp / pop ebp / ret
```

Summary, with the parts that are *proven*:

- **Returns `a1`.** `mov eax, esi` immediately before the epilogue, `esi = [ebp+8] = a1`. The `xor eax,eax`
  path returns 0 for a null `a1`. So `sub` is **not** a newly constructed sub-object -- it is the same
  pointer that was passed in.
- **Mutates:** fills the stack temp via `sub_FA3AA0(tmp,1)`, then either
  (a2 != 0) calls `a1->vtbl[0x68]` with `&tmp`, or (a2 == 0) `sub_525590(a1, sub_79B5E0(&tmp))`;
  then walks the container described by `tmp` (`[ebp-0x10]`, `[ebp-0xC]>>16` records) and calls a global
  function's `vtbl[0x14]` once per record. Nothing outside `a1` and that container is written *by this
  evidence*; the per-record callback's writes are outside the read tail.
- Consistent with the earlier note `ops/evidence/ghost-identity-implementation.md:135`
  ("`sub_FB3220` iterates the manager's ship collection") -- a **collection/manager apply-and-iterate**
  helper, gated on a boolean.

### 2.3 What it plausibly is in ghost context -- stated as unproven

`a1` is used both as a virtual object (`[a1]->vtbl[0x68]`) and as a collection target
(`sub_525590(a1, ...)`, then iteration). That fits "manager/collection apply over the ship list, a2 selects
fast-path (single virtual call) vs rebuild (re-collect then apply)". The *purpose* (spawn? refresh?
visibility refresh? `m_IsOnShipEntity` rebind?) is **not established** -- the loop body past `0xFB327E`
was not read (`00FB3220.txt:64 "... tail:"`). **Do not name it.**

Smallest safe call shape given the evidence:
`int (__cdecl *)(void* a1, char a2)` with `a1 = shipEnt`, `a2 = 0` -- i.e. exactly what the caller already
*intends*, but with the calling convention and the address corrected.

---

## 3. Correct literal: `base() + 0x00BB3220` (RVA form)

- `base()` is `GetModuleHandle(NULL)` = PE `ImageBase` = `0x400000` (`00FB3220.txt:12`, `:4`).
- `0x400000 + 0x00FB3220 = 0x013B3220` -- **not this unit** (`00FB3220.txt:13-14`). That address is
  inside another function whose tail is
  `0x013B3271 pop edi / 0x013B3272 mov eax,esi / 0x013B3274 pop esi / 0x013B3275 pop ebx /
  0x013B3276 pop ebp / 0x013B3277 ret 8` (`00FB3220.txt:70-72`) -- you land mid-body needing ebx/ebp, which
  a bare `call` has not set up. This is the exception the log reports.
- The intended callee `0x00FB3220` has RVA **`0xBB3220`**, and `0x400000 + 0xBB3220 = 0x00FB3220`.

**Which form matches the file.** Every engine call in this file is written as `base() + <RVA>`, with the
decompiled **VA** in the adjacent comment. Reference pair, 30 lines above the bug:

```cpp
phase1.cpp:7700  L("[ShipSpawn] requesting ship-dude spawn (FUN_01082810)\n");
phase1.cpp:7703  ShipSpawnReqFn fn = (ShipSpawnReqFn)(base() + 0x00C82810);
```
`0x400000 + 0x00C82810 = 0x01082810` = the `FUN_01082810` named in the comment. So the literal after
`base()` is an **RVA**, and the leading `0x00` is just zero-padding -- it does not mean "VA".

The bug is precisely that line 7826 took the VA `FUN_00fb3220` from the decomp and pasted it where an RVA
belongs. Consistent fix: **`base() + 0x00BB3220`**. (A bare `0x00FB3220` also works if the image never
relocates, but it contradicts the file's convention and breaks under ASLR/ImageBase change -- do not use it.)

---

## 4. Reachability and exception swallowing

- `Phase1::TryShipProbe` is **not** on the ghost spawn path. It runs only when the F10 request flag is set:
  `phase1.cpp:8636  if (g_shipReq)  { g_shipReq  = 0; Phase1::TryShipProbe();  }  // F10: ship/boarding probe (net + local)`
  and `phase1.h:40  void  TryShipProbe();      // log ONE guarded [Ship] diagnostic block (F10) -- observation only`.
  So: manual, one-shot, F10, `g_shipReq` only. `ConstructGhostBody` (1776/2002) never reaches it.
- The exception **is** swallowed -- three guards, all `EXCEPTION_EXECUTE_HANDLER`:

```cpp
phase1.cpp:7833  __try { sub = ((ShipSubFn_t)(base() + 0x00FB3220))(shipEnt, 0); }
phase1.cpp:7834  __except (EXCEPTION_EXECUTE_HANDLER) { exc = GetExceptionCode(); }        // per-call
phase1.cpp:7838  __try { sub = ((ShipSubFn_f)(base() + 0x00FB3220))(shipEnt, 0); }
phase1.cpp:7839  __except (EXCEPTION_EXECUTE_HANDLER) { exc = GetExceptionCode(); }        // per-call
phase1.cpp:7770  __try {                                                                   // whole body
phase1.cpp:7882  } __except (EXCEPTION_EXECUTE_HANDLER) {
phase1.cpp:7883      L("[Ship] EXCEPTION during ship probe (code=0x%08X)\n", GetExceptionCode());
```

Live-log match is exact: the *second* `__except` sets `exc`, then `phase1.cpp:7843` prints
`[Ship] sub=EXCEPTION/unreadable (exc=0x%08X)`. Note `exc` is reset to 0 at `7837`, so the code printed
belongs to the `__fastcall` attempt -- the `__thiscall` attempt typically returns `0` (not an exception)
because `a1` reads as 0. **Both attempts are broken**, and both failure modes are silent by design.

---

## 5. Risk of fixing the address alone -- and the call the evidence supports

Fixing only `0x00FB3220 -> 0x00BB3220` while keeping `__thiscall`/`__fastcall` is **worse than the bug**:

1. `__thiscall` attempt: `a1` arrives as `0` (`[ebp+8]` gets the pushed `0`, ECX holds `shipEnt`) => callee
   takes the `xor eax,eax` exit => returns 0 => `readable(0,8)` fails => still falls through to the
   "fastcall" fallback. The bug's symptom is unchanged, so the fix looks like it "didn't work".
2. `__fastcall` attempt: `a1 = [ebp+8]` = leftover caller stack word. The callee then does
   `mov eax,[esi]; mov edx,[eax+0x68]; call edx` -- an indirect call through an arbitrary pointer at an
   offset of an arbitrary object, plus `sub_525590(a1, ...)` and a container walk with `count>>16`.
   That is a **wild write/call**, and SEH only catches the resulting AV -- it does not catch the writes that
   succeed into random memory before the AV. This is the real regression risk.

Therefore: the address, the convention **and** the typedef must change together, and `a1` must be the
object the callee expects. What the evidence supports:

```cpp
// convention proven at 0x00FB3234 (c3 = bare ret) and args at [ebp+8]/[ebp+0xC]
typedef int (__cdecl *ShipSubFn_t)(void* a1, char flag);
__try { sub = ((ShipSubFn_t)(base() + 0x00BB3220))(shipEnt, 0); }
```

Arguments `(shipEnt, 0)` are **correct for the callee's shape** -- `a1` = the ship entity (the same pointer
its own comment calls "ship"), `a2 = 0` = the non-virtual branch. What is **not** proven is that `shipEnt`
is a legal `a1`: the callee treats it as something with a vtable (`[a1]` -> `+0x68`) *and* as a collection
acceptable to `sub_525590`. The ship entity's first dword is a vtable (log field `shipEntVt`,
`phase1.cpp:7792`), so the vtable deref is plausible; whether `sub_525590` accepts an *entity* rather than a
*manager* is exactly the unproven part. If it does not, `a2 = 0` is the branch that corrupts memory, while
`a2 = 1` would only need the vtable (narrower blast radius, one virtual call).

**Do-not-fix-without:** (i) the `__cdecl` typedef change above; (ii) a decision, backed by RE, that
`shipEnt` is the object kind `a1` expects. Absent (ii), the smallest *safe* action is to **delete the probe
call block (7828-7857)** rather than to enable a call whose second argument selects a collection walk on a
possibly wrong type.

---

## 6. UNPROVEN

1. The callee's **purpose/name**. Loop body past `0xFB327E` unread (`00FB3220.txt:64`); no symbol.
2. Whether `shipEnt` (a ship `Entity*`) is a legal `a1`. Proven only that it has a vtable dword; **not**
   that `sub_525590` accepts an entity rather than a collection manager.
3. `sub_525590`, `sub_79B5E0`, `sub_FA3AA0` semantics -- not decompiled in this dispatch.
4. Whether `a2 = 1` is the safer flag for a ship entity. Reasoned from the disasm (vtable-only path) but
   **not** executed or verified live.
5. Whether the return value was ever meant to be a sub-object. Disasm says `return a1`, so the
   `[Ship] sub=...` log on a *fixed* call would re-dump bytes already printed by the `ent+0x00..` dump at
   `phase1.cpp:7804-7814`. Not a bug, but the log would be misleading -- flag it in the log text.
6. ASLR status of `AC4BFSP.exe` (no `DYNAMICBASE` check performed); this is why the RVA form is mandated
   rather than merely preferred.

---

## 7. Exact one-line replacements

**Typedef (required, or the calls below are still mis-shaped)** -- replace `phase1.cpp:7829-7830`:

```cpp
    typedef int (__thiscall *ShipSubFn_t)(void* ship, char flag);
    typedef int (__fastcall *ShipSubFn_f)(void* ship, char flag);
```
with:
```cpp
    typedef int (__cdecl *ShipSubFn_t)(void* a1, char flag);   // 0x00FB3220: args at [ebp+8]/[ebp+0xC], bare ret
```

**Site 1** -- `phase1.cpp:7833`, replace:
```cpp
            __try { sub = ((ShipSubFn_t)(base() + 0x00FB3220))(shipEnt, 0); }
```
with:
```cpp
            __try { sub = ((ShipSubFn_t)(base() + 0x00BB3220))(shipEnt, 0); }   // VA 0x00FB3220 = base()+RVA 0xBB3220, __cdecl
```

**Site 2** -- `phase1.cpp:7838`, replace:
```cpp
                __try { sub = ((ShipSubFn_f)(base() + 0x00FB3220))(shipEnt, 0); }
```
with (the `__fastcall` retry is meaningless once the convention is `__cdecl`; either drop the retry or make
it the same `__cdecl` call -- do **not** keep `ShipSubFn_f`):
```cpp
                __try { sub = ((ShipSubFn_t)(base() + 0x00BB3220))(shipEnt, 0); }
```

Also stale after the fix: `phase1.cpp:7826-7827` comment ("Try `__thiscall` first ... then `__fastcall` ...
convention was ambiguous") -- the convention is no longer ambiguous; `c3` settles it.

**Equivalence, for the record:** `0x00FB3220` (VA) == `base() + 0x00BB3220` because
`base() == 0x400000` and `0x400000 + 0xBB3220 = 0xFB3220`. Every other engine call in the file uses the
second form (`phase1.cpp:7703` vs its `FUN_01082810` comment at `7700`), so the second form is the one to
write.
