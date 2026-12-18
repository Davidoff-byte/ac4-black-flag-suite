# Ghost liveness — R4 (minted-id registry coverage): **REFUTED**

Binary: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64`,
imagebase `0x400000`. Every instruction quoted below was read live in this session with
`ida.disasm` (the Hex-Rays decompiler fails on all of these VAs — `Decompilation failed at
0xa1f160`, `0xa0bbf0`, same class of failure already noted in `entity-id.md` §method).
Source quotes are from `ref/AC4Coop/src/phase1.cpp` at HEAD.

> **Line-number note (read this before citing `:NNNN`).** The source quotes below were taken from
> the working tree in this session and the text is verbatim. A `grep` run afterwards found the same
> resolver comment/call at `phase1.cpp:4785`/`:4802` instead of the `:4558`/`:4576` they were read
> at — the tree moved ~+227 lines between the two reads (a concurrent edit, not a misquote). VAs and
> quoted text are unaffected; treat the `:NNNN` values as approximate and locate by text.

**Verdict: R4 is not real. A minted id (`hi == 0`) is registered in the id→object map by the
mint path itself and resolves through `0x00A1F160`, the function the mod actually calls.
`ResolveEntityById` therefore cannot return `nullptr` for a live minted ghost, and the per-frame
null-out at `phase1.cpp:9193` cannot fire for that reason.** Two independent facts kill it:

1. `0x00A1F160` does **not** use the map `0xA0BBF0`'s filter guards. It has three sources; the
   third is a `(id_hi → id_lo) → object` hash map written **unconditionally** by the id-assignment
   function, and that function is called from the **mint branch** with the freshly minted id.
2. The `0xA0BBF0` filter itself does **not** exclude "all `hi == 0` ids" — `entity-id.md` §2.2
   inverted the branch. It excludes exactly one band, `hi == 0 && lo ∈ [0xF0000000, 0xF7FFFFFF]`,
   from the *other* map (`mgr+0xA4`), which the mod never reads.

Detail and proof below.

---

## 1. The insert filter in `sub_A0BBF0` — `entity-id.md` §2.2 misread the branch

Live disassembly, `0xA0BBF0`, immediately after `sub_A0BA60` has built the 20-byte record
(`id_lo` in `EDI`, `id_hi` in `EBX`, record in `ESI`):

```asm
a0bd81  mov  eax, edi            ; eax = id_lo
a0bd83  add  eax, 10000000h
a0bd88  mov  ecx, ebx            ; ecx = id_hi
a0bd8a  adc  ecx, 0FFFFFFFFh     ; ecx:eax = id - 0xF0000000  (64-bit, with carry)
a0bd8d  mov  [ebp+0Ch], ecx
a0bd90  jnz  short loc_A0BD99    ; high half nonzero  -> INSERT
a0bd92  cmp  eax, 7FFFFFFh
a0bd97  jbe  short loc_A0BDB1    ; high half zero AND low <= 0x7FFFFFF -> SKIP
a0bd99  mov  edx, dword_4DD5EF8
a0bd9f  mov  ecx, [ebp-4]
a0bda2  push edx
a0bda3  push esi                 ; the 20-byte handle record
a0bda4  push ebx                 ; id_hi
a0bda5  push edi                 ; id_lo
a0bda6  add  ecx, 0A4h           ; &manager->[+0xA4]
a0bdac  call sub_A097D0          ; reverse-map insert
```

The predicate is a **single 64-bit compare**: insert iff `(uint64)id - 0xF0000000 > 0x7FFFFFF`.
The branch at `a0bd90` inserts, `a0bd97` skips. Enumerating it:

| id | inserted into `mgr+0xA4`? |
|---|---|
| `hi >= 1`, any `lo` | **yes** (`id - 0xF0000000 >= 0x100000000`) |
| `hi == 0`, `lo < 0xF0000000` | **yes** (subtraction wraps, result is huge) |
| `hi == 0`, `lo ∈ [0xF0000000, 0xF7FFFFFF]` | **no** (`result ∈ [0, 0x7FFFFFF]`) |
| `hi == 0`, `lo ∈ [0xF8000000, 0xFFFFFFFF]` | **yes** |

So the excluded set is the low-32 **band** `[0xF0000000, 0xF7FFFFFF]`, *not* "every id with a zero
high half". `entity-id.md:219-227` renders the condition as `if (A || B) insert` but then explains
it as if it were `if (A && B) insert` ("The two clauses must hold for the insert to happen"), which
is what produced the conclusion "locally minted ids are never inserted … Only `hi != 0` … gets a
reverse entry." **That conclusion is wrong as stated.** Corrected: *ids in the mint band are
excluded; ordinary `hi == 0` ids are inserted normally.*

Two things follow, and neither helps the shipped feature or hurts it:

* This map (`mgr+0xA4`, reader `sub_A07560`) is **not** what `ResolveEntityById` uses (§3).
* Whether the mint counter's start value puts fresh ids inside `[0xF0000000,0xF7FFFFFF]` is **not
  established statically** — all the singleton's fields read `0` in the IDB because the object is
  runtime-constructed (`get_int 0x4DD982C -> 0`). See UNPROVEN 1.

---

## 2. The mint path registers the id — no filter at all

`sub_A200D0` (`0xA200D0`), the branch that runs only when the caller passes `a3 != 0`
("allow mint"), live disassembly:

```asm
a20163  cmp  [ebp+arg_4], al     ; a3 (mint allowed?)
a20166  jz   loc_A20119          ; no  -> return the current value (0), never mint
a20168  mov  ecx, [ebp+var_4]    ; manager = 0x4DD9824
a2016b  lea  edx, [ecx+8]        ; &manager->mintCounter
a2016e  mov  esi, 1
a20173  lock xadd [edx], esi     ; _InterlockedIncrement
a20177  inc  esi                 ; esi = new id (32-bit)
a2017a  push edi                 ; 0
a2017b  push edi                 ; 0
a2017c  push edi                 ; 0   -> arg4
a2017d  push esi                 ; arg3 = id_lo
a2017e  push ebx                 ; arg2 = object
a2017f  call sub_A1F2F0          ; (manager, object, id_lo, hi=0, 0)
```

`sub_A1F2F0` (`0xA1F2F0`) then does, on its normal path (`byte_27F4AC6 != 0`, `0xa1f32b`
`jnz loc_A1F35D`):

```asm
a1f35d  mov  edx, [ebp+8]        ; object
a1f360  mov  ecx, [edx+4]        ; object flags
a1f365  or   esi, 10000000h
a1f370  lock cmpxchg [edi], esi  ; flags |= 0x10000000  ("has an id")
a1f37e  mov  edi, [ebp+10h]      ; id_hi
a1f384  mov  edx, [ebp+0Ch]      ; id_lo
a1f387  push esi                 ; object
a1f388  push edi                 ; id_hi
a1f389  push edx                 ; id_lo
a1f38a  mov  ecx, ebx
a1f38c  call sub_A1EAE0          ; INSERTS (id_lo, id_hi) -> object into map at *(manager)
a1f391  mov  eax, [ebp+0Ch]
a1f394  push edi
a1f395  push eax
a1f396  push esi
a1f397  lea  ecx, [ebx+4]
a1f39a  call sub_A1DCF0          ; INSERTS object -> (id_lo, id_hi) into manager->[+0x4]
```

`sub_A1EAE0` (`0xA1EAE0`) contains **no comparison of the id at all** — it allocates/creates the
outer bucket (`sub_A61E10`) and stores:

```asm
a1eb63  mov  edx, [ebp+8]        ; id_lo
a1eb69  push esi                 ; outer bucket
a1eb6a  call sub_A61E10
a1eb6f  mov  ecx, [ebp+10h]      ; object
a1eb74  mov  [eax], ecx          ; inner[id_lo] = object
```

So: **mint → `0x00A1F2F0` → `0x00A1EAE0`, unconditional.** A minted id is in the id→object map the
moment it is minted. There is no `hi` test anywhere on this path.

Unrelated side note found while reading: `0xA1F2F0` is reached *only* through `0xA200D0`'s mint
branch in the code read here; it also re-derives the id via `sub_A200D0` when the identity gate is
off (`0xa1f32d`).

---

## 3. What the mod actually calls at HEAD — `0x00A1F160`, three sources, none of them `sub_A07560`

### 3.1 Source

```cpp
// phase1.cpp:4571-4580
static void* ResolveEntityByIdRaw(uint64_t id) {
    if (!id) return nullptr;
    __try {
        if (*(void**)0x04DD601C == nullptr) return nullptr;   // registry lock/service not up
        return Hook::CallClassMethod<void*, void*, uint32_t, uint32_t>(
            0x00A1F160, (void*)0x04DD9824, (uint32_t)id, (uint32_t)(id >> 32));
```

```cpp
// phase1.cpp:4590-4600
static Entity* ResolveEntityById(uint64_t id) {
    void* obj = ResolveEntityByIdRaw(id);
    if (!obj) return nullptr;
    __try {
        if (!readable(obj, 8)) return nullptr;
        if (((ManagedObject*)obj)->GetObjectID() != id) return nullptr;
```

No list scan, no fallback inside either function — a miss is `nullptr`. (The `:4557` comment "the
scan below stays the fallback" refers to *callers* such as `SelectProxySource`, not to this pair.)

### 3.2 `0x00A1F160`, live disassembly (complete, 44 instructions, `retn 8`)

```asm
a1f166  mov  esi, [ebp+8]        ; id_lo
a1f16c  mov  edi, [ebp+0Ch]      ; id_hi
a1f172  test esi, esi
a1f174  jnz  short loc_A1F17E
a1f176  test edi, edi
a1f178  jz   loc_A1F20A          ; (0,0) -> return 0
a1f17e  mov  ecx, offset unk_4DD601C
a1f183  call sub_D587F0          ; lock
a1f188  cmp  byte_27F4AC6, 0
a1f18f  jz   short loc_A1F200    ; identity system disabled -> unlock, return 0

; --- source 1: linear array at manager+0x10, u16 count at +0x16, stride 0x10
a1f191  push edi                 ; arg3 = id_hi
a1f192  push esi                 ; arg2 = id_lo
a1f193  push 0                   ; arg1 = 0  (owner probe = null)
a1f197  call sub_A1E8D0
a1f19c  test eax, eax
a1f19e  jz   short loc_A1F1B8
a1f1a0  mov  esi, [eax+8]        ; entry->owner   <-- returned to the caller
a1f1a8  call sub_AC6580          ; unlock
a1f1ae  mov  eax, esi            ; return owner
a1f1f5  ...                      ; return

; --- source 2: component-slot table
a1f1b8  push edi
a1f1b9  push esi
a1f1ba  mov  ecx, offset unk_4DD5FA0
a1f1bf  call sub_A076F0          ; slot id -> owner
a1f1c4  mov  ebx, eax
a1f1c6  test ebx, ebx
a1f1c8  jz   short loc_A1F1DF
a1f1d6  mov  eax, ebx            ; return

; --- source 3: hash map at *(manager), outer key id_hi, inner key id_lo
a1f1df  mov  ecx, [ebp-4]        ; manager
a1f1e2  push edi                 ; id_hi
a1f1e3  push esi                 ; id_lo
a1f1e4  call sub_A1DC00
a1f1f6  mov  eax, esi            ; return *(found)
```

`sub_A1E8D0` (`0xA1E8D0`) is the array of `{id_lo, id_hi, owner, extra}` the mod's comment
describes — stride `0x10`, `movzx edx, word ptr [esi+16h]` loop bound, match at
`a1e8f3 cmp edi,[ebp+8]` (owner) or `a1e8fa cmp edi,[ebp+0Ch]` + `a1e902 cmp edi,[ebp+10h]`
(key pair). With `arg1 == 0` the owner clause is `entry+8 == 0`, i.e. "match an empty slot".

`sub_A1DC00` (`0xA1DC00`) is the two-level lookup that returns the object:

```asm
a1dc06  mov  ecx, [ecx]          ; map = *(manager)          <-- same map sub_A1EAE0 writes
a1dc0a  push eax                 ; id_hi
a1dc0c  call sub_A5B4F0          ; outer bucket
a1dc1f  push edx                 ; id_lo
a1dc23  call sub_A5B4F0          ; inner bucket
a1dc2f  mov  eax, [eax]          ; -> object
```

Same indirection (`mov ecx,[ecx]` / `mov edi,ecx; mov ecx,[edi]`) as `sub_A1EAE0`'s insert, same
key split (arg2 = `id_hi` outer, arg1 = `id_lo` inner). **These are the same map.**

### 3.3 Answer to "can a minted id be resolved?"

* Minted id (`hi == 0`, any `lo`): sources 1 and 2 may or may not match; source 3 **does**, because
  §2 proves the mint inserted `(lo, 0) → object` into `*(0x4DD9824)`. → `0x00A1F160` returns the
  object. → `ResolveEntityById` returns the entity, and the `GetObjectID() == id` check at `:4595`
  passes because `0x9F0B50` reads the same `(object → id)` map that `sub_A1F2F0` wrote in the same
  call (`a1f39a call sub_A1DCF0`).
* Minted id that has **not** been assigned (object was never given an id): `0x9F0B50` was called
  with `a3 = 0` (`0x9f0b50` `push 1 / push 0 / push ecx`, and `0xA200D0` `a20166 jz` refuses to
  mint), so it returns 0 → `g_ghostObjId == 0` → the liveness test at `:9191` is skipped entirely.
* Therefore there is **no** input for which a *live* minted ghost makes `ResolveEntityById` return
  `nullptr`. R4's causal chain does not exist.

Contrast with `sub_A07560` (the reader named in the dispatch / `entity-id.md` §2.2): it reads
`manager+0xA4`, a **different** map, populated by `sub_A097D0` under the band filter of §1. The mod
never calls `0xA07560` (`git grep 0xA07560` / `A07560` over `src/`: no call site; the only engine
VAs the resolver touches are `0x00A1F160`, `0x04DD601C`, `0x04DD9824`). So even the *unproven* band
question in §1 is moot for this feature.

---

## 4. The liveness site itself (source, HEAD)

```cpp
// phase1.cpp:9185-9202
        // Auto-spawn the ghost ship when the peer is aboard (and none exists yet). ...
        // Ghost liveness: the engine/streamer can free the clone on a world change. g_ghostShip alone
        // would then dangle and block the auto-respawn below, so re-resolve the id recorded at spawn
        // and drop the ref when it no longer names the same entity. Id 0 = unknown (capture failed):
        // probe nothing rather than null a live ghost.
        if (g_ghostShip && g_ghostObjId) {
            __try {
                if (ResolveEntityById(g_ghostObjId) != (Entity*)g_ghostShip) {
                    L("[ShipSync] ghost entity gone (id=%016llX) -> drop ref\n",
                      (unsigned long long)g_ghostObjId);
                    g_ghostShip = nullptr; g_ghostObjId = 0; g_ghostAuto = false; g_ghostAppliedHP = -1.0f;
                }
            } __except (EXCEPTION_EXECUTE_HANDLER) {
                L("[ShipSync] ghost liveness EXCEPTION code=0x%08X\n", GetExceptionCode());
                g_ghostShip = nullptr; g_ghostObjId = 0;
            }
        }
        if (s_shipGhost && g_ghostHasSync && !g_ghostShip) {
            GhostTrack(SpawnGhostShip());
            if (g_ghostShip) { g_ghostAuto = true; L("[ShipSync] auto-spawned ghost ship %p\n", g_ghostShip); }
        } else if (!g_ghostHasSync && g_ghostAuto && g_ghostShip) {
            Phase1::DespawnGhostShip();   // peer disembarked -> hide the auto ghost
        }
```

The guard `g_ghostObjId` in the outer condition is the second half of the protection: with an id of
0 nothing is probed, so an id-less ghost is never dropped here. That is deliberate and already
written down at `:9189-9190`.

---

## 5. What actually protects the ghost — and what would really drop it

Protecting it (proven above):

1. `g_ghostObjId == 0` ⇒ probe skipped (`:9191`), and a ghost that was never assigned an id cannot
   acquire one through the mod's own `GetObjectID` call (`0x9F0B50` hardcodes `a3 = 0`).
2. `g_ghostObjId != 0` ⇒ minted ids are in the map read by `0x00A1F160` (§2, §3), so the resolver
   returns the same pointer that was stored, and `:9193` compares equal.

Remaining ways the ghost can be dropped — all of them *real* lifetime events, not id-namespace bugs:

* the clone is genuinely freed/reclaimed (resolver miss, or a *different* object now carries the id)
  → `:9196` fires → `:9204` immediately respawns it. That produces the "[ShipSync] ghost entity
  gone … -> drop ref" line followed by "[ShipSync] auto-spawned ghost ship …" — a visible
  spawn/drop loop, which is what a "spawns then disappears" symptom would look like if this path
  were responsible.
* `g_ghostHasSync == false` → `:9207` `DespawnGhostShip()` on purpose (peer disembarked). No log
  line.

**Log discriminator (cheap, no new code):** if the user's report corresponds to this code path, the
`"[ShipSync] ghost entity gone (id=…)"` line must appear (repeatedly) in the mod log immediately
before each vanishing. If it does not appear, the despawn is elsewhere (`:9207`, `DespawnGhostShip`,
or the engine), and R4 was never the explanation. No mod log was reviewed in this pass.

---

## 6. Residual hazard found while verifying (not R4, do not conflate)

`sub_A1E8D0` is tried **first** and returns early — `a1f19e jz` only skips when the *entry pointer*
is null, not when the *owner* is null. Its owner clause with `arg1 == 0` is `entry+8 == 0`, so if the
`manager+0x10` array ever holds a slot whose owner has been cleared, `0x00A1F160` returns `0` from
`a1f1a0 mov esi,[eax+8]` and **never reaches sources 2 and 3** — i.e. one stale slot would make the
resolver miss for ids that source 3 could have answered. Whether the engine ever leaves such a slot
in that array was not determined (UNPROVEN 2). This is the only plausible "registry coverage"
mechanism left; it is a *slot-lifetime* question, not a *mint-band* question.

---

## 7. UNPROVEN (do not build on these)

1. **The mint counter's initial value.** All fields of `unk_4DD9824` read `0` in the IDB (BSS,
   runtime-constructed). The band `[0xF0000000, 0xF7FFFFFF]` in §1 is arithmetic from the branch, not
   an observation of where minted ids actually land. The `>= 0xF0000000 ⇒ "minted"` label at
   `phase1.cpp:8380` / `:7050` is the mod's own assumption (and `id-width-audit.md` R2/R3 already
   flag it as high-half-blind). Not needed for the R4 verdict — source 3 has no band filter.
2. **Whether `manager+0x10`'s array can hold a slot with `owner == nullptr`.** Decides whether §6 is
   a real early-return hazard. Needs a live read of `*(0x4DD9824+0x10)` and the count at `+0x16`
   during play.
3. **`byte_27F4AC6` at runtime.** If 0, `0x00A1F160` and `0xA200D0` both return 0/garbage-free
   early — but then `GetObjectID` also returns 0, so `g_ghostObjId` stays 0 and `:9191` never probes.
   Self-consistent, so this cannot resurrect R4; it *can* silence every id-based feature. Not probed.
4. **Whether `SpawnGhostShip()`'s clone is minted or carries an authored id.** Irrelevant to the R4
   verdict (both resolve), but unknown. Nothing in this pass establishes it.
5. **Whether the observed "spawns then disappears" is this code path at all.** No mod log reviewed;
   the discriminator in §5 is the check to run.
6. **`sub_A076F0` (source 2) semantics** were not disassembled; it was only observed to be called
   with `(unk_4DD5FA0, id_lo, id_hi)` and to return a pointer or 0. It is not required for the
   verdict because source 3 alone answers minted ids.
7. **`0x00A1F160`'s xrefs / whether engine code uses it too** was not enumerated; only the mod's
   call site at `phase1.cpp:4576` is proven.
