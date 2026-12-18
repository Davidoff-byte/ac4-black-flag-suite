# guest-crash-dump-2026-11-21 — the invalid critical-section pointer, resolved statically

Static job on `ref/ida/AC4BFSP.exe.i64` (imagebase `0x400000`), IDA MCP session `aad389bf`.
No build, no game, no live run. Companion to `guest-crash-2026-11-21.md` (dump analysis).

## 0. Method / coverage / limits

* **Tools used:** `decompile`, `disasm`, `lookup_funcs`, `xrefs_to` on the opened `.i64`; `py -3.14 ops/tools/known.py`.
* **Coverage:** all nine dump addresses resolved to containing functions, except `0xf1ded5`
  (no function boundary in the idb — CRT bootstrap, see §2 note 9). Every claim below quotes an
  address or a disassembly line from this session.
* **Not covered:** the *writer* of `X+0x104` was **not** identified. This is a static job: there is no
  runtime memory, and no byte-pattern store sweep was available in this session, so "no mod write
  targets `+0x104`" is a statement about the four named write paths only (§4, §7).
* **Names:** `known.py` returns **0 class-map hits** for `0x669420, 0x425c40, 0x57e070, 0xa326d0,
  0x816560, 0xa1daa0, 0x5863d0, 0x6d99e0, 0xa076f0, 0xa1e8d0, 0xa5b4f0`. Struct names here are therefore
  **structural** (recovered from the code), not registry names. Public PDB symbols are known-bad and unused.

---

## 1. The faulting site

`0xd587f9` is the return address *inside* a 10-byte lock thunk:

```
d587f0  mov     eax, [ecx]            ; eax = *wrapper   <-- the CRITICAL_SECTION*
d587f2  push    eax                   ; lpCriticalSection
d587f3  call    ds:EnterCriticalSection
d587f9  retn
```

So `ecx` is a **lock wrapper**: a struct whose first dword holds a pointer to a `CRITICAL_SECTION`.
`sub_D587F0` is used everywhere in this engine as `Lock(&m_pLock)`. The dump's `ecx = 0x000194d2` in
`ntdll!RtlEnterCriticalSection` is therefore **`[wrapper]`**, i.e. the wrapper itself was a valid
pointer and the *pointer it holds* is garbage. Fault: `lock btr [0x194d2],0`, write at `0x194d6`.

Which wrapper? The dump's next game frame `0x0066943e` is exactly 5 bytes after
`call sub_425C40` (`0x669439`) in `sub_669420`, and the only path from `sub_425C40` to `sub_D587F0` is:

```
425d5a  lea     ecx, [esi+104h]       ; wrapper = X + 0x104
425d60  call    sub_D587F0
425d7d  lea     ecx, [esi+104h]       ; leave path
```

with `esi` = `sub_425C40`'s `this`. Hence:

> **`[X+0x104] == 0x000194d2`, where `X` is the object passed to `sub_425C40`.**

Note on the stack listing: the return address *inside* `sub_425C40` (`0x425d65`) is **absent** from the
dump's frame list, while `0x66943e` (its caller) is present. That one missing frame is why the chain has
to be closed by the call-site arithmetic above rather than by adjacency. Everything else in §2 is
adjacent (`call`+N == next address) and was checked instruction by instruction.

---

## 2. Frame table (innermost → outermost)

| # | Address | Function | What it is | Relation to the next frame |
|---|---|---|---|---|
| 1 | `0xd587f9` | `sub_D587F0` `0xd587f0` (0xa) | lock thunk `EnterCriticalSection(*(dword*)ecx)` | called at `0x425d60` with `ecx = X+0x104` |
| 2 | `0x66943e` | `sub_669420` `0x669420` (0x7c) | per-object update: early-out byte `+0x159`, then a lookup by a zero key in the sorted array at `+0x64`/`+0x6A` (`sub_1C67DF0`), slot`+4` → `sub_E10E50` → `+0x2A8` → `+8`, cached at `+0x280`. Calls `sub_425C40([this+0x24])` at `0x669439` when `[this+0x24]` is set | called by the task dispatcher at `0x57e274` |
| 3 | `0x57e276` | `sub_57E070` `0x57e070` (0x2bd) | ConcRT-style task collection: drains an item array (`+0xC0` ptr, `+0xC4` atomic count), invokes a stored callback per item (`call eax` at `0x57e274`, `ecx` untouched), locks its own wrapper at `this+4` (`0x57e130/0x57e183/0x57e251/0x57e2f2`), self-destructs at refcount 0 | its body is reached from the scheduling-ring dispatch (frame 4) |
| 4 | `0xa327a6` | `sub_A326D0` `0xa326d0` (0x135) | ConcRT **scheduler worker loop**: `sub_A16600(&unk_4DD92B0,this)` → `Concurrency::details::SchedulingRing::Id` (`0xa3273f`), TLS slot `+8` save/restore (id at ring`+0xB4`), then `this` vtable `+0x44` (`0xa3279b`), **ring vtable `+0x1C` (`0xa327a4` → returns `0xa327a6`)**, `this` vtable `+0x48` (`0xa327ad`) | the ring's `+0x1C` slot is the work dispatch that runs frames 3→1 |
| 5 | `0xa1db19` | `sub_A1DAA0` `0xa1daa0` (0x8c) | the thread object's **run** method: TLS`+8` ← `[esi+0x12C]`, `sub_A3FAF0([esi+0x130])`, vtable `+0x3C` (`0xa1db04`), `sub_826740(&unk_4DD983C)`, **vtable `+0x38` (`0xa1db17` → returns `0xa1db19`)** = the scheduler in frame 4, vtable `+0x40` (`0xa1db20`), `sub_A270C0` | its entry is the worker thread's virtual slot, invoked at `0x8165cc` |
| 6 | `0x8165ce` | `sub_816560` `0x816560` (0xab) | **worker thread procedure**: `sub_823350`, waits on `+0x10C` (`sub_8175A0`), locks its own wrapper `this+0x94` (same `[wrapper]` pattern), state word `[edi+0x90]` 4→2, **`call [vtable+0x18]` at `0x8165cc`** (frame 5), state→0, `sub_822640([edi+0xC])`, waits on `+0x110` | called at `0x816629` |
| 7 | `0x81662e` | `StartAddress` `0x816610` (0x25) | thread start stub: `call [vtable+0x34]`, then `call sub_816560(esi, esi+4, 0)`, `retn 4` | invoked by the CRT at `0xf1de48` |
| 8 | `0xf1de4b` | `__callthreadstartex` `0xf1de30` (0x41) | CRT thread wrapper: `push [eax+58h]; call [eax+54h]` = the thread body; `retn`/`__endthreadex` | outer edge of the CRT bootstrap |
| 9 | `0xf1ded5` | *(no function)* | just past `__callthreadstartex`'s `retn` (`0xf1de64`); CRT thread bootstrap. `lookup_funcs` → *Not a function*; no prologue scan done (per Rule 2 this is a **gap in the idb**, not evidence). Belongs to `__threadstartex`/`_beginthreadex`'s frame | root of the stack |

**Reading:** this is a **ConcRT worker thread** doing ordinary engine parallel work — thread start →
worker proc → thread object's run method → ConcRT scheduling ring → task collection → a per-object
world/render update → the render-level update that takes `X+0x104`. The mirror is **not** in this stack.

`sub_5863D0` (which holds a data reference to `sub_669420` at `0x587005`) declares the strings
`UpdateWorldComponentAndWorldIsPausedBranch`, `UpdateCullFlagsWorldIsPausedBranch`,
`UpdatePreAIWorldIsPausedBranch`, `UpdateAction…`, `UpdateSkeleton…` — `sub_669420` is one of the
registered **world/render update steps**, not a mod-side function.

---

## 3. Which object owns the lock

`X` is reached two ways, both verified:

* `sub_669420` → `sub_425C40(*(this + 0x24))` (`0x669432: mov ecx,[edi+24h]`, `0x669439: call`)
* `sub_6D99E0` → `sub_425C40(*(this + 0x7C))` (`sub_6D99E0` line 1) — the same class from a per-entity update

Layout recovered from `sub_425C40` (`0x425c40`, quoted above) and its callees:

| offset | use |
|---|---|
| `+0x04C` | ptr; `[+0x14]` and `[+0x20]` are floats compared against `0.0005` (`0x425c49`) |
| `+0x088` | `WORD`; `(w >> 3) & 7` = the **render level (0..3)** used as `v5` (`0x425d43`) |
| **`+0x104`** | **`CRITICAL_SECTION*`** — the field that is `0x194d2` |
| `+0x120` | byte flag set to 1 |
| `+0x128` | object id passed to `sub_769200(id, 0, level)` (`0x425d78`) |
| `+0x130` | ptr passed to `sub_76FCA0(ptr, level, 0xFFFF)` (`0x425da2`) |
| `+0x134` | ptr; `[+0x90]` cached and compared with the new level (`0x425d47`) |
| `+0x2D0..+0x310` | 64 bytes re-initialised from the shared identity template `0x2ABE5A0`…`0x2ABE5D0` (initialised under `dword_2ABE5E0`) |
| `+0x335`, `+0x336` | bytes; `+0x336` carries bit `0x40` = "level valid" (`0x425c75-0x425c87`) |

So: a **per-entity world/render object** with a 3-bit render level, two render-state blocks
(`+0x128`, `+0x130` — both objects whose first `OWORD` is written by `sub_769200`), a level source
pointer at `+0x134` and a 4×4 template region. It is not the handle container, not the resolver, not a
mod-created proxy: it is engine-side game state. A friendly registry name is **[UNPROVEN]** (`known.py`
has no entry; binding it needs RTTI/class-info, not done here).

**`X` was alive at the fault.** Before reaching `0x425d5a` this path *read* `[X+0x4C]`, `[X+0x88]`,
dereferenced `[X+0x134]` and read `[[X+0x134]+0x90]`, and branched on the result. A freed or bogus `X`
would have faulted on one of those reads. It did not — **exactly one dword, `[X+0x104]`, is wrong** while
the rest of the object reads sane. That is a live-object field corruption, not a use-after-free of `X`.

---

## 4. Corruption candidate

**Shapes that do *not* fit.** `0x194D2` = 103,634 = `0x0001_94D2`. Any real pointer in this image is
≥ `0x400000`; truncating one to 16 bits would leave `0x0000_xxxx`, not `0x0001_xxxx`. So it is **not** a
truncated code/heap pointer, and (given §3) not the `+0x104` of a freed object either. Its shape — top
16 bits `0x0001`, bottom `0x94D2` — is what a **16-bit store over the high half of the pointer**
(`[X+0x106]`) or a plain small-integer dword store leaves behind.

**The four named mod writes, as they actually write** (all addresses verified this session):

| path | what it writes |
|---|---|
| `Entity::SetGlobalMatrixInternal` `0x528200` | `sub_63C2D0(a2,a3)` (transform, project-verified at `Entity+0x10`), dword RMW `*(this+0x50) \|= 0x20000` (`0x5282xx`), `call [vtable+0x80]`, then per child `call [vtable+0xBC](child, this+0x10)`. Covers `+0x10..+0x50` of *an Entity*. |
| hull setter `0x1225A10` | `float` at `+0xD0`, plus `+0x444`, `+0x570`, `+0x45C`; vtable `+0xB0`/`+0x90` |
| sail setter `0x1220960` | rejects `a2 > 3` outright (`if (a2 > 3) return;`), writes the level to `*(this+0x158)`, reads `+0xCC`, `call [vtable+0x1D8]` |
| resolver retry `0xA1DC00` | writes nothing; returns `*(dword*)slot` — **no lock** (§5) |

With a correct base, **none of them lands on `X+0x104`**: SGM's 64-byte matrix starts at `+0x10` and
ends at `+0x50`; sail is `+0x158`; hull is `+0xD0`/`+0x444`. And SGM's flag write is an OR of `0x20000`,
which cannot produce `0x194D2`; the sail level is constrained to `0..3`, which cannot either.

**Wrong-base hypotheses (explicitly unverified).** A mis-resolved/mis-typed `this` is the only way a
named path reaches `X+0x104`: sail's `+0x158` with `this = X-0x54`, or hull's `+0xD0` with
`this = X+0x34`. Neither reproduces `0x194D2` from the values those setters carry (level 0..3, a
speed float), so this is a *mechanism*, not the answer.

**Why it crashes on the mirror build anyway.** Parking proxies at `y=-100000` makes the render-level
branch (`0x425d43` → `0x425d5a` → `0x425d60`) fire for every parked proxy on every level change, at
frame rate. A `+0x104` that has been bad for a while therefore gets **dereferenced within milliseconds**
of the proxies going up — which is exactly the correlation the dump shows (`scene change` → `ShipSync`
driving the ghost → death). The mirror is the *trigger surface*, not necessarily the writer.

**What would settle the writer:** a 4-byte hardware write watchpoint on `X+0x104` while the proxies are
parked (`ba w4 <X+0x104>`), or a static enumeration of *all* store families to that offset — not done
here, tagged **[UNPROVEN]** per Rule 3.

---

## 5. Is the miss/scan path itself unsafe?

The three-step resolver, from `HandleContainer_GetObjectByID` `0xA1F160` (quoted from disasm):

```
a1f17e  mov  ecx, offset dword_4DD601C
a1f183  call sub_D587F0                    ; global container lock
a1f188  cmp  byte_27F4AC6, 0  / jz → unlock+return 0
a1f195  mov  ecx, ebx  (ebx = container in ecx) ; push edi; push esi; push 0
a1f197  call sub_A1E8D0                    ; (1) linear scan, locks 0x4DD601C again
a1f1ba  mov  ecx, offset byte_4DD5FA0
a1f1bf  call sub_A076F0                    ; (2) paged registry, locks [byte_4DD5FA0+0x7C]
a1f1e4  call sub_A1DC00                    ; (3) trie fallback — takes no lock at all
```

`byte_4DD5FA0 + 0x7C == 0x4DD601C` — the "global" in (2) **is** the same wrapper as in (1); the
`CRITICAL_SECTION` is recursive, which is why three nested locks are fine.

Findings:

1. **The scan does take a lock before touching the container** (`0xA1E8D0: mov esi,ecx; mov
   ecx,offset dword_4DD601C; call sub_D587F0` — so Q5's premise "locks without validating" is
   half-right). But it validates **nothing else**:
   `movzx edx, word ptr [esi+16h]` / `mov esi, [esi+10h]` — a count and a bare array pointer, walked by
   `while (v8[2] != a2 && (*v8 != a3 || v8[1] != a4)) { ++v6; v8 += 4; }` with no allocation bound. A
   corrupt count is an out-of-bounds walk that returns `&array[4*i]`, whose `+8` becomes the returned
   "object pointer". (Compression note: IDA renders `sub_A1F160`'s call as `sub_A1E8D0(0, a1, a2)`; the
   disassembly shows `mov ecx, ebx` — the container is passed in `ecx`. Trust the disassembly.)
2. **`0xA1DC00` takes no lock and validates nothing.** It descends two tries
   (`sub_A5B4F0(*this, a3, 0)` then `sub_A5B4F0(**v3, a2, 0)`) and returns `*(dword*)slot` — the raw
   first dword of a slot. It is safe *only* because `0xA1F160` holds `0x4DD601C` across the call. **A
   direct caller of `0xA1DC00` (the mirror's retry path) is an unlocked read of a trie the game mutates
   (`0xA0BBF0` id writer), and can return a torn/partial pointer with no validation whatsoever.**
3. **Not this crash.** Different wrapper (`&dword_4DD601C`, a static, vs `X+0x104`, an instance field);
   a NULL/never-initialised container here would be a **read** fault at `0x10`/`0x16`, not a **write** at
   `0x194d6`; and the dump's top game frame is not in this family. (Caveat stated honestly: one frame of
   the dump is missing, so this exclusion rests on the wrapper identity and fault type, not only on
   adjacency.)

---

## 6. Verdict

**(A)-shaped ownership, (B) excluded, (C) for the writer.**

* The corrupt lock belongs to **`X`, field `+0x104`** — a pointer-to-`CRITICAL_SECTION` inside the
  per-entity world/render object reached as `*(update+0x24)` / `*(entity+0x7C)`. Every other field of `X`
  read sane on the same path, so `X` was live and this one dword is clobbered.
* **(B) is excluded for this dump**: the miss/scan path locks the *global* wrapper `0x4DD601C` before
  reading its container, and its failure mode is a read fault, not this write fault. It remains a real
  hazard for a *direct* `0xA1DC00` caller and must be hardened (§7) — but it is not the crash.
* **The corrupting write is not identified.** None of the four named paths reaches `X+0x104` with a
  correct base, and `0x194D2` does not match any value those setters can carry. Status: **`[UNPROVEN]`**,
  with the exact experiment that would close it named in §4.

### Minimal guards

1. **Fix-class (do first, cheap):** stop manufacturing the deref. `y=-100000` parking forces the
   `+0x104` lock on every level change; park proxies **behind the camera inside the scene's own culling
   region** (or disable/remove them) instead of teleporting them. This converts an immediate crash into
   (at worst) a latent corruption and buys soak time without hiding the fault.
2. **Write-guard (mod-side, prevents a wrong-base corruption at the source):** before *every*
   `SetGlobalMatrixInternal` / hull / sail call, verify the pointer really is an `Entity`:
   `*(DWORD*)ptr == 0x026A34E8` (the ship/Entity vtable recorded in `MODLOG.md`) — drop and re-resolve on
   mismatch. A mis-typed `this` is the only mechanism by which a mod write can reach an unrelated field.
3. **Resolver-guard (the (B) hardening):** never call `0xA1DC00` directly. Either call `0xA1F160`
   (which owns `0x4DD601C`) or take `0x4DD601C` yourself (`sub_D587F0(&dword_4DD601C)` /
   `sub_AC6580(&dword_4DD601C)`) around the retry — that makes the retry see a consistent trie.
4. **Diagnostic (closes §4):** 4-byte hardware **write** watchpoint on `X+0x104` with the proxies parked;
   log the writer, then delete the watchpoint. Until then the writer stays `[UNPROVEN]`.

---

## 7. Negative register (METHOD / COVERED / NAMES)

| claim | METHOD | COVERED | NAMES |
|---|---|---|---|
| `0xf1ded5` is not in a function | `lookup_funcs` (+`disasm` of the neighbourhood); no prologue scan | one address | idb gap, **not** evidence of absence |
| no registry name for the 11 functions | `known.py` on each address | class map + 820k hash dict | 0 hits ⇒ unnamed, not unclassified |
| no named mod write targets `X+0x104` | decompiled `0x528200`, `0x1225A10`, `0x1220960`, `0xA1DC00` and read every store | **those four paths only** | a fifth path is not excluded |
| the scan validates no count/alloc bound | `disasm` of `0xA1E8D0` and `sub_A5B4F0` | both functions read | — |
| `0x194D2` is not a truncated pointer | arithmetic on image base and the value | value shape | freed-memory origin not excluded |
