# Guard trampoline contract + exception-handling policy (plan item X6)

Date: 2026-11-08. Repo: `bf-coop`. Sources read: `ref/AC4Coop/src/action_guard.cpp` (286 lines, full),
`ref/AC4Coop/src/deref_guard.cpp` (1356 lines), full `__try/__except` sweep of `ref/AC4Coop/src/*.cpp`.
No IDB was opened; every claim below that needs a disassembly is marked **UNPROVEN** with the exact
check to run. No code was changed.

Evidence anchors used: `MODLOG.md:3661-3709` (ORCH cycle 1 / D-022), `dist/builds/pre-deploy-20261108b-AC4Coop.ini`,
`dist/2pc-kit-2026-11-08/{HOST,GUEST}.ini`, `ops/evidence/guard-return-analysis.md`.

---

## 0. The five config keys

| key | owner | default in code | shipped in 2pc-kit-2026-11-08 | writes to the process |
|---|---|---|---|---|
| `GuardNullActionTarget` | `action_guard.cpp` | **0** (`action_guard.cpp:264`) | **absent** -> code default 0 = OFF | patch `0x00679220` + trampoline |
| `GuardNullTarget` | `deref_guard.cpp` Part A | 1 (`deref_guard.cpp:995`) | 1 | 6 x patch (E9) + cave |
| `GuardStaleTarget` | `deref_guard.cpp` Part B | 1 (`:996`) | 1 | 1 x patch + cave |
| `FixNullReturn` | `deref_guard.cpp` Part C | 1 (`:997`) | 1 | 1 x patch + cave |
| `NullReturnObserver` | `deref_guard.cpp` Part D | 1 (`:998`) | 1 | 9-byte prologue detour + trampoline |

Live-state note, verified against the shipped ini: `dist/2pc-kit-2026-11-08/GUEST.ini:83-101` sets
`GuardNullTarget=1 GuardStaleTarget=1 FixNullReturn=1 NullReturnObserver=1` and **has no
`GuardNullActionTarget` line**, so the action guard is governed by the `0` default at
`action_guard.cpp:264` and is OFF — consistent with "OFF since the D-022 crash".
`dist/builds/pre-deploy-20261108b-AC4Coop.ini:18,92,93,99,110` shows the deliberately quiet build:
`GuardNullActionTarget=0 GuardNullTarget=0 GuardStaleTarget=0 FixNullReturn=1 NullReturnObserver=1`.

Doc drift to fix: `MODLOG.md:3674` says "`GuardNullActionTarget` default 1 (`ee52fe0`)", but the source
says `0` (`action_guard.cpp:264`). One of the two is stale. Which one shipped in `7377c756` is
**UNPROVEN** (see U-6).

---

## 1. Hook-by-hook contract

### 1.1 Action guard — `sub_679220` @ `0x00679220` (`action_guard.cpp`)

Site (quoted, `action_guard.cpp:5-6`):

```
//   0x00679220  66 8B 81 FC 00 00 00   mov  ax, word ptr [ecx+0FCh]   <- 7 bytes, stolen whole
//   0x00679227  ...                     and  ax, 7                   <- resume here
```

Stolen bytes: `66 8B 81 FC 00 00 00` (`kPrologue`, `action_guard.cpp:51`), `STEAL_LEN = 7` (`:43`).
Resume is derived, never literal: `const uintptr_t resume = gate + STEAL_LEN;` (`:253`). The site is
patched to `E9 rel32` + 2 x `0x90` by `Hook::DetourFunc` (`:277`).

Entry stub (`action_guard.cpp:158-175`):

```asm
        push edx
        push ecx                        // save node (slot 1)
        push ecx                        // node -> first argument of OnIntercept (slot 2)
        call OnIntercept
        add  esp, 4                     // drop the argument only
        pop  ecx                        // restore node for the original/trampoline path
        pop  edx
        test eax, eax
        jne  guard_fired
        jmp  dword ptr [g_trampoline]
    guard_fired:
        mov  eax, 1
        ret
```

Trampoline emit (`action_guard.cpp:184-195`) — the D-022 fix:

```cpp
    memcpy(t, kPrologue, STEAL_LEN);            // 66 8B 81 FC 00 00 00  mov ax,[ecx+0FCh]
    // `68 imm32; C3` = push <resume>; ret -> an absolute jump that clobbers NOTHING.
    // ... This used to be `FF 25 <resume>`. That encoding is `jmp dword ptr [imm32]` ...
    t[7]  = 0x68;                               // push imm32
    *reinterpret_cast<DWORD*>(t + 8) = (DWORD)resume;
    t[12] = 0xC3;                               // ret
```

Contract:
* **Bytes written**: site = `E9 rel32 90 90` (7 bytes). Trampoline = 7 stolen + 6 (`68 imm32 C3`) = 13.
* **Resume**: `gate + 7` = `0x00679227`, the `and ax,7`. Reached with `[esp]` = the gate's own return
  address, i.e. exactly the stack state the un-hooked function has at that instruction.
* **Clobbered**: EDX and ECX are saved/restored by the detour. On the trampoline path the only register
  written before the resume is AX (by the stolen instruction itself) — identical to the original. On the
  fired path EAX is set to 1 and the function returns without executing its prologue; the stack is
  balanced (`push ecx` x2 popped, `push edx` popped, argument dropped by `add esp,4`).
* **Flags are NOT preserved** on the trampoline path (`test eax,eax` before the `jmp`); see §2.3.
* **Absolute target**: `68 imm32` bakes the VA; valid only because the image is not relocated
  (`action_guard.cpp:33`). Under relocation the detour's `gate` is already relocated and `resume` is
  derived from it, so the immediate is still correct.

Return-value subtlety worth shipping a check for: the engine's own "return 1" is `B0 01 C3` =
`mov al,1; ret` (visible in the pattern at `action_guard.cpp:41`, which is byte-matched before patching,
so those bytes are verified). Our fired path emits `mov eax,1` (`:172`). The engine writes AL only; we
write all 32 bits. For a boolean `__thiscall` this is almost certainly invisible, but it is a real
difference — see U-2.

### 1.2 Null-target guards, Part A — six sites in `sub_679750` / `sub_681980` (`deref_guard.cpp`)

Site table (`deref_guard.cpp:192-199`) is expressed as **offsets from the function base**, so no literal
code VA reaches the patcher; the two bases come from a pattern scan with a literal fallback gated on
`BuildGate::Trusted()` (`:528-548`). Each site is byte-verified (`memcmp` against `EXP_114`/`EXP_118`,
`:572`) before any patching.

Patch is a 6-byte data overwrite (`deref_guard.cpp:489-511`):

```cpp
    BYTE patch[STEAL_LEN];
    patch[0] = 0xE9;
    *reinterpret_cast<int32_t*>(patch + 1) = Rel32(at + 5, cont);
    patch[5] = 0x90;
    ...
    for (size_t k = 1; k < STEAL_LEN; ++k) dst[k] = patch[k];   // tail first
    dst[0] = patch[0];                                         // then the jump opcode
```

i.e. `E9 rel32 90` over `8B 8E 14/18 01 00 00`. The E9 opcode lands last so a thread mid-instruction is
never left with a half-rewritten load.

Stub emit (`deref_guard.cpp:391-483`), 72-byte stub, verbatim structure:

```asm
    push eax
    push edx
    mov  ecx,[esi+OFF]
    test ecx,ecx
    jz   <reject>
    cmp  ecx,0x00010000        ; MIN_TARGET_PTR
    jb   <reject>
    cmp  ecx,0x7F000000        ; MAX_TARGET_PTR
    jae  <reject>
    mov  eax,[ecx]             ; vtable pointer -- ecx is readable by now
    sub  eax,IMAGE_BASE
    cmp  eax,IMAGE_SIZE
    jae  <reject>
    ; accept
    pop  edx
    pop  eax
    jmp  <cont>
 ; reject
    pop  edx
    pop  eax
    jmp  <record>
 ; record (18 bytes)
    lock inc dword ptr [hits]
    mov  dword ptr [lastNode], esi
    jmp  <skip>
```

Contract:
* **Resume**: `cont` = site+6 (the instruction the stolen load would have fallen through to);
  `skip` = the engine's own "no target" target for that site. Accept jumps to `cont`; reject jumps to
  `skip`. The stolen load is re-executed first, so ECX at both targets is the value `mov ecx,[esi+OFF]`
  produced — the source states this explicitly (`:675-677`).
* **Clobbered**: EAX and EDX are preserved across *both* exits (2 pushes, 2 pops per exit); ECX is
  written only by the stolen load and never again; ESI/EDI/EBX untouched (`:379-382`). Flags are
  clobbered and **not** restored.
* **Position independence**: every branch inside the cave is either `rel32` computed against the final
  cave address (`Rel32(stub+16, reject)` etc., `:409,419,427,448,458,468`) or an absolute immediate
  (`sub eax,imm32`, `cmp eax,imm32`, `lock inc [abs32]`, `mov [abs32],esi`). The stub has no assumption
  about where it sits beyond "within +-2 GB of every site", which `CaveInRange` enforces
  (`MAX_CAVE_DELTA = 0x7FFF0000`, `:135,337-346`). It is not "position independent" in the PIC sense;
  it is *address-baked*, which is equivalent here because the cave is allocated once and never moves.
  The source says the same at `:375-377`.

### 1.3 Stale-target guard, Part B — `0x006795FD` (`deref_guard.cpp:663-724`)

Same 6-byte `E9 rel32 90` patch, same `BuildStub` (72 + 18), its own cave (`STALE_CAVE_SIZE = 256`,
`:93`). Reuses the 8.2 logic with `fieldOff = 0x114`. `cont` = `0x00679603` (`test ecx,ecx`), `skip` =
`0x00679611` (`mov byte ptr [ebp+8],0`). Site **and both jump targets** are byte-verified before patching
(`:693-701`). Installed independently of Part A so the two can be A/B'd
(`GuardNullTarget=1 GuardStaleTarget=0` reproduces the previous build, `:992-994`).

### 1.4 Null-return fix, Part C — caller wrap at `0x006817FA` (`deref_guard.cpp:727-840`)

`0x006817FA` is a 5-byte `E8 rel32` call, replaced by `E9 rel32` (no trailing NOP — the next byte is
`8B` of `mov edi,eax`, `:759-761`). Trampoline emit (`deref_guard.cpp:821-828`):

```cpp
    t[0] = 0xE8;                                              // call sub_733FB0
    *reinterpret_cast<int32_t*>(t + 1) = Rel32(t + 5, (const void*)callee);
    t[5] = 0x85; t[6] = 0xC0;                                 // test eax,eax
    t[7] = 0x75; t[8] = 0x05;                                  // jnz +5  (lands on +14)
    t[9] = 0xE9;                                               // jmp epilogue
    *reinterpret_cast<int32_t*>(t + 10) = Rel32(t + 14, (const void*)epilogue);
    t[14] = 0xE9;                                              // jmp cont
    *reinterpret_cast<int32_t*>(t + 15) = Rel32(t + 19, (const void*)cont);
```

Contract:
* **Stack**: the trampoline is **jumped to, not called**, so at entry `[esp]` is exactly what the
  original `call` instruction saw. The re-issued `E8` pushes its own return address, the callee's `ret`
  pops it. NULL leaves through the function's own epilogue `5F 5B 5E 8B E5 5D C3`
  (`pop edi; pop ebx; pop esi; mov esp,ebp; pop ebp; retn`, verified at `:757`), which unwinds the
  caller's frame exactly once. Net stack change on every path: zero.
* **Clobbered**: EAX carries the callee's own return value on both paths; no other register is touched
  before the branch; flags are clobbered by `test eax,eax` (neither target reads them — `mov edi,eax`
  and a `pop` chain). ECX reaches the callee unmodified, i.e. still `[esi+0x114]`.
* **Why it is the cleanest of the four**: it removes a *guaranteed* crash path without rewriting any
  engine bytes that remain live. The dereference at `0x00681817` stays byte-for-byte intact; it is simply
  never reached with `edi == 0`.

### 1.5 Null-return observer, Part D — `sub_733FB0` prologue (`deref_guard.cpp:842-977`)

Read-only in behaviour, not in memory: it detours the function entry.

```cpp
    memcpy(t, NO_PROLOGUE, NO_STEAL_LEN);              // 8B C1 / 0F B6 88 D4 00 00 00
    // `FF 25 <slot>` is jmp dword ptr [slot], i.e. THROUGH the dword at `slot`, ...
    t[9]  = 0xFF;
    t[10] = 0x25;
    *reinterpret_cast<DWORD*>(t + 11) = (DWORD)(uintptr_t)(t + 15);
    *reinterpret_cast<DWORD*>(t + 15) = (DWORD)(func + NO_STEAL_LEN);
```

**This is the correct use of `FF 25`**: the operand is `t + 15`, a *data slot in the trampoline*, and
that slot holds `func + 9`. Contract: 9 stolen bytes (`:116-119`), `E9 rel32` + 4 x `0x90` patched by
`Hook::DetourFunc` (`:966`). The detour body (`:882-900`) saves the caller's return address, calls the
trampoline, logs on EAX==0, then `pop edx; ret` to the real caller. The observed function body runs on a
frame 8 bytes deeper than the original — harmless here because `sub_733FB0` is `__thiscall` with **no
stack arguments** (the call site is followed directly by `mov edi,eax`, `:846-848`), and it has a second
exit via `jmp sub_4956E0` whose `ret` pops the same slot (`:848-850`), which is why the observer
intercepts at entry rather than at a return.

Register contract: EAX saved/restored around the logging call; EBX/ESI/EDI/EBP never touched; EDX is
used but is call-clobbered by the ABI. Flags are clobbered at function entry, which is legal — flags are
call-clobbered.

---

## 2. Why `FF 25` was wrong, and when each form is correct

### 2.1 The two decodings

| bytes | meaning | target |
|---|---|---|
| `FF 25 <imm32>` | `jmp dword ptr [imm32]` | **the dword stored at** `<imm32>` |
| `68 <imm32> C3` | `push imm32; ret` | `<imm32>` itself |

Both are 6 bytes. They differ only in whether the operand is a *pointer to* the destination or the
destination.

### 2.2 The D-022 crash, reconstructed

The old trampoline emitted `FF 25` with `<imm32> = resume = 0x00679227`. The CPU therefore read the
dword at `0x00679227` — which is the first four bytes of `and ax,7`, i.e. `66 83 E0 07` =
`0x07E08366` — and set EIP to `0x07E08366`. `MODLOG.md:3703-3709` records exactly that:
"`FF 25` treats `resume` as the address of a *pointer*. The dword stored at `0x679227` is ... `0x07E08366`."
That matches the crash address reported for the 2026-11-08 run. The detour's own return path was fine;
only the continuation jump was wrong.

The bug is an idiom transplant: `deref_guard.cpp:957` legitimately writes `FF 25`, because there the
operand **is** a slot address (`t + 15`) and the destination lives in that slot. `action_guard.cpp`
copied the encoding and kept the *target* as the operand, dropping the slot. Same opcode, different
meaning of the operand. Any future trampoline must state which of the two it is writing.

### 2.3 Is `68 imm32; C3` always safe here?

No form is universally safe. The precise conditions:

**`FF 25 <imm32>` is correct iff**
1. `<imm32>` is a readable dword, and
2. the dword it holds is the destination, and
3. that slot is written before the instruction executes and lives as long as the trampoline.
(It touches no register and no flag. It does cost one extra dependent load.)

**`68 imm32; C3` is correct iff**
1. `[esp]` holds a dword that *should* be discarded — true only when the trampoline was reached by
   `jmp` (or is itself a tail fragment), never when it was reached by `call`. In `GuardDetour` the path
   is `jmp dword ptr [g_trampoline]` (`action_guard.cpp:170`), so `[esp]` is the gate's own return
   address and the push/ret pair nets to zero: `[RA]` -> `[resume][RA]` -> `ret` -> EIP=resume,
   `esp=[RA]`. If someone "improves" this to `call`, the pair pops the call's own return address and the
   stray original RA is left on the stack -> guaranteed imbalance. This is the contract to enforce.
2. `esp` points at writable committed stack. Always true at a function boundary on Win32 x86 (no red
   zone, stack grows on demand and a fault there would be a genuine stack overflow).
3. The destination fits in 32 bits. True for this image (`0x00400000`-based, non-ASLR,
   `action_guard.cpp:33`).
4. No CET shadow stack / CFG policy is enforced for the module — a `ret` to an arbitrary address trips a
   shadow-stack check on CET-enabled hardware. AC4BFSP.exe is a 2013 32-bit binary and no CET has been
   observed; treat as **UNPROVEN** (U-7) but low risk.

Within those conditions `68 imm32; C3` is strictly better than `FF 25` for a tail jump: same size, no
data slot, no dependent load, and it clobbers **nothing** — `push` and `ret` do not touch flags.

**Flags.** Neither jump form preserves flags, and the detour does not either: `test eax,eax` at
`action_guard.cpp:168` is the last flag-writing instruction before the trampoline. At this site that is
harmless because the resume instruction is `and ax,7` (`66 83 E0 07`), which writes all arithmetic flags
before anything can read them, and the stolen instruction itself (`mov ax,[ecx+0xFC]`) reads no flags.
The general rule: a trampoline may clobber flags **iff** no instruction between the stolen instruction
and the first flag-writing instruction in the resumed stream reads flags. For a stolen `mov`, that is
automatic.

**Stack.** Same reasoning: the trampoline must be a tail jump so the stack it sees is the stack the
original instruction saw. Both `68 imm32; C3` and `FF 25` satisfy that; only `call`-entered
trampolines break it.

---

## 3. Shipping configuration

Verification gates shared by all guards:
(a) the running binary's hash equals the deployed build (`7377c756` for the fixed action guard);
(b) the unit's own log shows the install lines with resolved addresses, from the process that ran;
(c) at least one fire of the guard's counter during a 10-minute session, quoted from the log;
(d) no new execute AV in the crash log / WER for that session;
(e) the A/B is run on the **same** save + same cell so hit counts are comparable.

| guard | ship? | reason | must verify before turning on |
|---|---|---|---|
| `GuardNullActionTarget` | **ON, after a supervised run** | The only guard that prevents the action-lane crash *at its source*: it answers the gate "does this node have a bound target?" and returns 1 so the caller takes its at-rest path. But it is the only guard that **changes engine logic** rather than filtering a bad load, so it needs behavioural evidence, not just absence of crashes. Currently OFF. | 1. A run on the fixed trampoline with `[AG] guard installed (steal=7, resume=...)` and `[AG] hits>0`, no AV at `0x07E08366`. 2. An A/B (0 vs 1) on the same cell comparing puppet pose deltas — the guard must not change the local player's motion. 3. Caller audit of `0x00679220` for the `mov eax,1` vs `mov al,1` difference (U-2). 4. Reconcile the code default (0) with `MODLOG.md:3674` (U-6). |
| `GuardNullTarget` (6 sites) | **ON** | Pure safety net: re-executes the stolen load, preserves EAX/EDX/ECX, and only diverts to the engine's own skip target when the pointer is null or outside `[0x10000, 0x7F000000)`. It cannot invent state. Already ON in both shipped kits. | Flags-at-skip check (U-1): the first flag-consuming instruction at each of the six `skip` targets must be a flag writer. Once, not per run. Plus the shared gates. |
| `GuardStaleTarget` (1 site) | **ON** | Same shape, one site, byte-verifies site + cont + skip before patching. Highest-value single site: it is the loader that produced `EIP=0x0073448F, EDX=0xFFFFFFFF`. | Same as above; also confirm `0x00679611` is the correct "no target" resume and that ECX is not read between it and the next write (U-1). |
| `FixNullReturn` (Part C) | **ON** | Removes a deterministic crash (callee returns NULL by design; the original code falls into `movzx ecx,[edi+0x2B6]` with `edi == 0`). No engine bytes inside the function are modified; the wrap is a caller-side branch. Cleanest of the five. | Confirm the epilogue bytes still match (the installer already byte-checks, `:802`), and that a NULL return is observed at least once with the process surviving. |
| `NullReturnObserver` (Part D) | **OFF for the shipping co-op build; ON in the lab kit** | Read-only in *behaviour*, not in *cost*: it detours `EntityHandle_GetEntity`, a hot resolve function, adding a `call`/`push`/`pop`/`test` to every invocation, and it is a second prologue patch that can break on a rebuilt EXE. Its value is evidence, not correctness. | Measure frame time / resolve-call rate with 0 vs 1 (U-9). If the cost is under noise, keeping it ON is defensible; until measured, ship it OFF. |

**Guards that cannot be justified:** none of the five is unjustifiable, but two are conditional:
`GuardNullActionTarget` must not ship on the strength of "it stops the crash" alone — it is a semantic
intervention; and `NullReturnObserver` should not ship merely because it is "read-only", because it is
still a hot-path detour.

Interaction to record (derived from the emit, **UNPROVEN** in a log, U-11): with `FixNullReturn=1`, a
NULL return from `sub_733FB0` at `0x006817FA` comes back to the Part-C trampoline (`cave+5`), not to
`0x006817FF`. The Part-D observer logs `[esp]` as the caller, so its `[NO] null return -> caller 0x...`
lines will name a cave address, not the original site. That is expected, not a bug — but it means a
caller histogram taken with both guards on cannot be compared with one taken with Part C off.

---

## 4. Exception-handling inventory

Sweep: every `__try` in `ref/AC4Coop/src/*.cpp`. Comment-only mentions are excluded. **Total: 110
`__try` blocks in 5 files** (`action_guard.cpp` 2, `combat_observe.cpp` 2, `deref_guard.cpp` 3,
`dllmain.cpp` 2, `phase1.cpp` 101).

Definition used: **PROD** = reachable from the shipping frame hook / capture / apply / despawn path with
no debug flag. **PROBE** = only from `Probe*` / `Try*Probe` / `CombatTest*` / `Dump*` / `Watch*` /
`Arm*` / `Scan*` debug entry points, or an install-time one-shot. **SHARED** = a read helper used by
both.

### 4.1 Production (57 sites)

| file:line | function | path | a swallowed exception hides |
|---|---|---|---|
| `action_guard.cpp:109` | `OnIntercept` | PROD (hook callback) | A hostile ECX or a guard-page race mid-read. Returns 0 = original behaviour. Fail-open is the documented contract (`:115-116`: an escaping fault would set `s_faulted` and disable the hook permanently). **Justified** — but it also silently converts a genuinely corrupt node into normal execution, counted only in `g_badReads`. |
| `phase1.cpp:942` | `computeSceneKey` | PROD | Returns 0. The sync layer then cannot distinguish "scene changed" from "scene hash failed" -> spurious or suppressed resync. |
| `phase1.cpp:959` | `worldLastLoadCellId` | PROD | Returns 0 = "unknown cell" -> cell-transition detection silently disabled. |
| `phase1.cpp:1002` | `ReadShipHullHP` | PROD | Returns false -> caller treats the ship as having no readable HP; hull reads stop for that ship with no marker. |
| `phase1.cpp:1021` | `WriteShipHullHP` | PROD | Returns false -> an HP write is silently skipped. Sender and receiver diverge with no error path. |
| `phase1.cpp:1039` | `WriteShipHullHPRaw` | PROD | Same, raw write path. A partial float write is possible if the fault lands between the guard and the store. |
| `phase1.cpp:1059` | `CaptureLocalState` | PROD | **Returns false = stop sending.** The receiver keeps applying stale state; looks like packet loss. |
| `phase1.cpp:1306` | `ApplyRemoteState` | PROD | **Partial apply** over 352 lines: position applied, animation/state not. Visible rubber-banding indistinguishable from network trouble. |
| `phase1.cpp:1676` | `DespawnPuppet` | PROD | Swallow skips the clear of `g_puppet` / `g_puppetVtbl` -> a dangling global that the next frame dereferences. Direct feeder for a UAF. |
| `phase1.cpp:1750` | `HavokAlloc` | PROD | Returns null; the caller proceeds to construct a body with no memory. |
| `phase1.cpp:1799` | `ConstructGhostBody` | PROD | A half-built Havok body is returned/leaked. |
| `phase1.cpp:1817,1825,1837,1878` | `DuplicateShip` | PROD | Four nested regions -> a duplicate entity that exists in some registries and not others. |
| `phase1.cpp:1895` | `SpawnGhostShip` | PROD | Partial spawn: entity allocated, not registered (or vice versa). |
| `phase1.cpp:2170` | `DespawnGhostShip` | PROD | Leak / half-destroyed ship still in the naval manager. |
| `phase1.cpp:2217` | `GetNavalManager` | PROD | Returns null; every caller then skips naval work silently. |
| `phase1.cpp:2247` | `GetLocalShip` | PROD | Returns null = "player has no ship", even when they do. |
| `phase1.cpp:2397,2411,2464,2490` | `CaptureShips` | PROD | Partial packet. `:2411`/`:2490` are single-line vtable calls to `0x00A1D0D0` -> a bad vtable is swallowed and the ship is simply omitted (`crc = -1`). |
| `phase1.cpp:2537` | `FindLocalShipByObjId` | PROD | Object id read faults -> `id = 0` -> ship not found; the caller may spawn a duplicate. |
| `phase1.cpp:2567` | `ApplyShips` | PROD | Partial apply: some ships updated, the rest keep last frame's state. |
| `phase1.cpp:2667` | `HostHpSvcValid` | PROD | Returns false -> the host HP service is treated as absent; health sync silently stops. |
| `phase1.cpp:2872` | `GuestObjEntGone` | PROD | The gone/not-gone answer flips silently -> either a zombie entity or a destroyed live one. |
| `phase1.cpp:3232` | `AiVtOf` | PROD | Returns 0 -> the object is classified by a vtable id that does not exist. |
| `phase1.cpp:3560,3802` | `CaptureGuards` | PROD | Partial guard packet; `:3802` sets `readOk = false` and continues with a partially filled entity. |
| `phase1.cpp:4192` | `ResolveEntityByIdRaw` | PROD | Returns null -> "entity gone"; a live entity is dropped from apply. |
| `phase1.cpp:4212` | `ResolveEntityById` | PROD | Same, typed wrapper. |
| `phase1.cpp:4259` | `GuestObjFindResolve` | PROD | Returns 0 -> object not found; caller may re-create it. |
| `phase1.cpp:4314,4326` | `ApplyRelayedHealth` | PROD | **Partial write**: `life` applied, position (or vice versa) not. Health desync that self-corrects on the next packet — or never does if the fault repeats. |
| `phase1.cpp:4357` | `ApplyGuards` | PROD | 284-line body. Partial apply including the `RemoveEntity` path; a swallow after removal but before re-validation leaves a removed entity still referenced elsewhere. **Highest-value narrow target.** |
| `phase1.cpp:4667,4753` | `GuestDeathScan` | PROD | Partial scan; `:4753` sets `ok = false` but the outer state has already advanced. |
| `phase1.cpp:4842` | `EntitySyncTick` | PROD | The whole tick is dropped. Logs `[Ident] EXC 0x...` (`:4869`) — the only production site that reports the code. |
| `phase1.cpp:6372` | `MirrorVisualDeath` | PROD | Partial death mirror: ragdoll/death bits applied to some mirrors, not others. |
| `phase1.cpp:6395` | `KillGuardEntity` | PROD | Partial kill (HP set, entity not retired, or the reverse). |
| `phase1.cpp:6403` | `KillGuardEntityQuiet` | PROD | Same, silently by design. |
| `phase1.cpp:6539` | `CorpseLatchTick` | PROD | Latch not set -> the same corpse is processed every tick. |
| `phase1.cpp:6584,6612` | `GuestKillMirrorEntity` | PROD | Partial kill; `:6612` sets `prepared = false` after `:6584` may already have written HP. |
| `phase1.cpp:6698` | `ApplyPeerHealth` | PROD | `looksCharacter = false` -> the wrong entity class is assumed for a live entity. |
| `phase1.cpp:6851` | `TickDieClipWatch` | PROD | Returns immediately; the watch never advances and never reports why. |
| `phase1.cpp:7240` | `isPlayerUpdate` | PROD | Returns false -> the frame hook treats a player update as an NPC update (or skips it). |
| `phase1.cpp:7441` | `engineLoading` | PROD | Returns **false** on a fault -> the mod believes the game is not loading and touches state mid-load. This is the wrong default. |
| `phase1.cpp:7918` | `IdentityBandTick` | PROD | Partial identity bind -> wrong name/band for a peer. |
| `phase1.cpp:8190` | `OnFrame` | PROD (outermost) | **Everything in the frame hook.** Any fault anywhere below becomes a silently skipped frame. This is what converts a deterministic crash into a desync with no trace. |
| `phase1.cpp:8636,8683,8714,8785,8800` | `OnFrameInner` | PROD | Liveness check, vtable latch, and three apply regions -> a fault drops the rest of the frame. `:8636` is the `readable() && *(void**)g_puppet == g_puppetVtbl` check the recent audit flagged as the site of a per-frame freed-pointer virtual call. |
| `phase1.cpp:9005` | `playerInWorld` | PROD | Returns false -> the mod stops acting for the player. |

### 4.2 Probe / debug / install (53 sites)

| file:line | function | path | note |
|---|---|---|---|
| `action_guard.cpp:83` | `Readable` | SHARED | The fault **is** the answer; hiding it is correct. |
| `combat_observe.cpp:178` | `Readable` | SHARED | Same. |
| `combat_observe.cpp:236` | `FormatBytes` | PROBE | Returns a truncated hex dump; acceptable. |
| `deref_guard.cpp:214` | `ReadSizeOfImage` | INSTALL | Fails closed: `Init()` installs nothing if the PE header cannot be read (`:1036-1039`). Correct. |
| `deref_guard.cpp:279` | `DrainCounters` | DIAG | Skips a site whose counter is unreadable; the counter is not the engine. Acceptable. |
| `deref_guard.cpp:322` | `ReporterThread` | DIAG | "Never let the reporter take the process down" (`:325`). Correct, but it also means a reporting bug is invisible — it should increment a `g_reportFaults`. |
| `dllmain.cpp:223` | `sampleOnce` | **UNCLASSIFIED** | Sampler; call site not read in this pass (U-5). |
| `dllmain.cpp:484` | `InstallMultiInstance` | INSTALL | One-shot; failure leaves the game single-instance, non-fatal. Acceptable. |
| `phase1.cpp:216` | `readable` | SHARED | The fault is the answer. |
| `phase1.cpp:472,519,551` | `TrySpawnPuppet` | PROBE | Partial spawn left behind; probe only. |
| `phase1.cpp:626` | `TryCrowdProbe` | PROBE | Selector lookup. |
| `phase1.cpp:793` | `TryCrowdProbe` | PROBE | Single-line duck-typed vtable call. |
| `phase1.cpp:828` | `TryCrowdProbe` | PROBE | Id lookup. |
| `phase1.cpp:846` | `TryCrowdProbe` | PROBE | `__try`/**`__finally`** around `Duplicate` so `End()` always runs — correct use, not a swallow. |
| `phase1.cpp:849` | `TryCrowdProbe` | PROBE | `BuildEntityWithSelector`; partial entity possible. |
| `phase1.cpp:881` | `TryCrowdProbe` | PROBE | Read-back. |
| `phase1.cpp:1699,1714,1726` | `TryShipCtorProbe` | PROBE | |
| `phase1.cpp:1912` | `TryShipDupProbe` | PROBE | |
| `phase1.cpp:4961,4971` | `ProbeEntityEnum` | PROBE | |
| `phase1.cpp:5357` | `ProbeGuardHealthMap` | PROBE | |
| `phase1.cpp:5405` | `ScanNPCHealth` | PROBE | |
| `phase1.cpp:5487,5529` | `ProbeReverseWalk` | PROBE | Logs the code. |
| `phase1.cpp:5573` | `KillNearestGuard` | PROBE | Test kill; logs the code. |
| `phase1.cpp:5665` | `ProbeDeathDiff` | PROBE | |
| `phase1.cpp:5780` | `ArmLifeWriteTrap` | PROBE | |
| `phase1.cpp:5892` | `ArmGuardPage` | PROBE | Arms a guard page; a swallow here can leave the trap armed. |
| `phase1.cpp:5952` | `FindNearestSoldierTo` | PROBE | Shared with the test kill path. |
| `phase1.cpp:6003,6010` | `WatchTargetTick` / `WatchDeadBitTick` | PROBE | Single-line `if (req) __try {...}`. |
| `phase1.cpp:6191` | `WbTrap` | PROBE (vectored handler) | **A `__try` inside an exception handler.** Swallowing here means a fault while handling a fault is dropped; the handler then returns its normal disposition. Highest-risk *probe* site. |
| `phase1.cpp:6959` | `ScanShipHealth` | PROBE | |
| `phase1.cpp:7185` | `ProbeInputState` | PROBE | |
| `phase1.cpp:7449` | `TrySceneProbe` | PROBE | |
| `phase1.cpp:7499,7507` | `TryShipSpawn` | PROBE | |
| `phase1.cpp:7533` | `TryShipDriveProbe` | PROBE | |
| `phase1.cpp:7570,7633,7638` | `TryShipProbe` | PROBE | `:7633`/`:7638` are single-line `__try` around an ABI-ambiguous call; logs the code. |
| `phase1.cpp:7699` | `ProbeIdentityOnce` | PROBE | |
| `phase1.cpp:7860` | `ProbeTransform` | PROBE | |
| `phase1.cpp:7896` | `IdentityIdOf` | PROBE | Single-line. |
| `phase1.cpp:8051` | `CombatTestObserve` | PROBE | Single-line. |
| `phase1.cpp:8085,8145` | `CombatTestKill` | PROBE | |
| `phase1.cpp:8180` | `CombatTestTick` | PROBE | Single-line, logs the code. |
| `phase1.cpp:9075` | `DumpPlayerInfo` | PROBE | |

### 4.3 Top 5 to narrow or remove

1. **`phase1.cpp:8190` `OnFrame`** — the outermost `__try` around the entire frame hook. Every other
   production swallowing site is *inside* it, so its existence means no fault in co-op code can ever be
   visible. Narrow it to the engine-call boundaries (the `::OnFrameInner` body) and let the rest of the
   hook be exception-transparent, so a fault at least reaches `OnFrameInner`'s own sites and gets a code
   logged. Evidence it matters: the audit's per-frame freed-pointer virtual call is exactly the class of
   fault this outer handler converts into "one frame fewer".
2. **`phase1.cpp:4357` `ApplyGuards`** — 284 lines, one handler, contains entity removal. A swallow is
   indistinguishable from "the guard list was empty". Narrow to per-guard, and make removal a two-phase
   operation (validate -> remove -> re-validate) so an exception can only land between phases where the
   state is consistent.
3. **`phase1.cpp:1676` `DespawnPuppet`** — a swallow here leaves `g_puppet`/`g_puppetVtbl` dangling,
   which is the input to the per-frame UAF at `:8636`. Clear the globals *first*, then do the risky
   teardown, so no exception can leave a stale pointer.
4. **`phase1.cpp:1306` `ApplyRemoteState`** — 352 lines of partial-apply surface. Split by concern
   (transform / animation / state) with one handler each and a per-part success flag, so a fault costs
   one subsystem instead of leaving the pose half-applied.
5. **`phase1.cpp:1059` `CaptureLocalState`** — returns false and the send is skipped with no counter and
   no log. At minimum increment a counter and surface it in the throttled summary; today a total send
   outage looks identical to "nothing changed".

Runner-up: `phase1.cpp:7441` `engineLoading` returns **false** on a fault, i.e. the failure default
asserts "the game is not loading". That default should be `true` (fail closed: assume loading, touch
nothing).

### 4.4 Policy this should encode

* **Probe path**: swallowing is allowed. It must increment a counter; it must not call `Log()` from
  inside the handler (re-entrancy — the handler runs with the stack already compromised).
* **Production path**: `__except (EXCEPTION_EXECUTE_HANDLER)` is only acceptable if it (a) records
  `GetExceptionCode()`, (b) increments a per-site counter, (c) makes the *caller* able to tell that the
  unit of work did not complete, and (d) cannot leave a multi-step write half-done. Sites that only
  satisfy (d) but not (c) — `ApplyShips`, `ApplyGuards`, `CaptureGuards` — are the ones to fix.
* **No nesting**: never put a `__try` inside a `__finally` body that must run (the `:846`/`:849` pair is
  the only current instance and is correctly ordered).
* **Never around code holding an engine lock**: an exception mid-`__try` unwinds the stack but not the
  lock. None of the current sites is known to hold one; that is **UNPROVEN** (U-8), not cleared.

---

## 5. UNPROVEN

| # | claim | why unproven | exact check |
|---|---|---|---|
| U-1 | The six Part-A `skip`/`cont` targets and the Part-B `skip` do not read flags set by the stub | Emit clobbers flags (`deref_guard.cpp:379-382` says so); target semantics were taken from source comments (`:173-179`, `:663-677`), not a fresh disassembly | Disassemble each `cont`/`skip` VA and confirm the first flag-consuming instruction is a flag writer. Six sites + `0x00679603`/`0x00679611`. |
| U-2 | `mov eax,1` in `GuardDetour` (`action_guard.cpp:172`) is equivalent to the engine's `mov al,1` (`B0 01 C3`, pattern at `:41`) | Upper 24 bits of EAX differ from the original early return | Disassemble the callers of `0x00679220`; confirm they use AL / `test eax,eax`, never the full value. |
| U-3 | No caller treats `sub_679220`'s result as anything other than a boolean | Derived from the decompiled signature comment (`:8-12`), not from call sites | Same pass as U-2: list all xrefs to `0x00679220`. |
| U-4 | `FF 25 <slot>` at `deref_guard.cpp:957` is correct in the field | Correct by construction from the emit (slot = `t+15`, holds `func+9`); no run log was read this pass | A run with `NullReturnObserver=1`: expect `[NO] observer installed ... tramp=0x...` and no AV. |
| U-5 | `dllmain.cpp:223` `sampleOnce` is production or probe | Call site not read | Read `dllmain.cpp` around the `sampleOnce` caller and the ini gate. |
| U-6 | Which default for `GuardNullActionTarget` is in build `7377c756` | `action_guard.cpp:264` says 0; `MODLOG.md:3674` says 1 | Check the built object / the deployed ini; the shipped kit omits the key, so the code default governs. |
| U-7 | `push imm32; ret` is safe with respect to CET shadow stack / CFG | No CET observed on a 2013 x86 binary, but not inspected | `dumpbin /headers` for CET markers; confirm the host has no shadow-stack policy for this exe. |
| U-8 | No production `__try` body holds an engine lock at the point of a fault | Not audited | Inspect the lock take/release pairs inside `ApplyGuards`, `ApplyShips`, `CaptureGuards`. |
| U-9 | `NullReturnObserver`'s cost on `EntityHandle_GetEntity` is negligible | Not measured | Frame-time A/B, `NullReturnObserver=0` vs `1`, same cell, 60 s each. |
| U-10 | The VAs in the six-site comment table (`deref_guard.cpp:152-159`) still describe this build | Taken from the comment; the table itself is offsets and is byte-verified at runtime, so a stale comment is cosmetic | Re-resolve `LITERAL_FUNC_A/B` and diff the six resolved sites against the comment. |
| U-11 | With `FixNullReturn=1`, the Part-D caller attribution becomes a cave address | Derived from the emit (`t+0` call -> return address `t+5`) | Run both guards on and read the `[NO] null return -> caller 0x...` lines. |
| U-12 | The `[AG]` guard does not change the local player's action state when it fires | It returns 1 from a gate the engine would otherwise answer from node state | A/B run with pose delta capture, `GuardNullActionTarget=0` vs `1`. |
