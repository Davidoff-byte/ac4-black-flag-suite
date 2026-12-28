# AC4BFSP.exe — Ground-Truth Address Register

**Date:** 2026-10-25 · IDB session `390094ed` · image base `0x400000`
**Scope:** verification only. Each address was checked as a real function start
(`lookup_funcs` / `analyze_batch`) and the first 3–4 instructions were read.
Descriptions are given **only** where the first instructions or a small decompile made
them unambiguous; everything else is marked `unclear` rather than guessed.

## Summary

| Metric | Count |
|---|---|
| Addresses supplied | 22 (21 unique — `0x0073BEC0` listed twice) |
| Verified as defined function starts **as given** | 19 / 21 |
| Failed as given, **resolved by adding image base** (RVA mislabel) | 2 / 21 (`0x00344CF0`, `0x0039B8D0`) |
| Addresses that are genuinely bad | 0 |

Both "failures" are the same upstream bug: the values were stored as RVAs. `RVA + 0x400000`
lands on a textbook prologue for both, and both are defined IDA functions at the corrected
VA. Treat them as verified, with the corrected address noted.

## Register

| Address | IDA name | Size | First instructions | Verdict | What it does |
|---|---|---|---|---|---|
| `0x006625D0` | `sub_6625D0` | `0x2D` | `push ebp` / `mov ebp,esp` / `mov eax,[ecx+8]` / `cmp eax,dword_2AC1408` | **verified** | Conditional dispatcher: if `this+8 != dword_2AC1408` tail-calls `sub_65DCB0(...,0)`, else returns `this+8`. Pool/factory guard against a global sentinel. |
| `0x00666C80` | `sub_666C80` | `0x3D` | `push ebp` / `mov ebp,esp` / `mov eax,[ebp+arg_8]` / `mov edx,[ebp+arg_4]` | **verified** | Handle resolver: looks up via `sub_666BB0`, then `*out = byte[obj+0xDD] & 1` and returns `dword[obj+0x2A8]`. |
| `0x00666BB0` | `sub_666BB0` | `0x76` | `push ebp` / `mov ebp,esp` / `movzx eax,ds:word_1E5A380` / `mov edx,[ebp+arg_0]` | **verified** | Registry lookup: builds key `id \| (flags<<28)` and binary-searches a sorted array via `sub_1C67DF0`, returning the payload dword. `a2==0xFFFF` means "none". |
| `0x00652640` | `sub_652640` | `0xD6` | `push ebp` / `mov ebp,esp` / `movzx eax,ds:word_1E5A380` / `push ebx` | **verified** | Find-and-apply by handle: same key construction, scans a container of 124-byte (`0x7C`) records comparing `sub_495700(rec)==key`, then `sub_49BD90` / `sub_49BF90` / `sub_49BDD0`. |
| `0x006528B0` | `sub_6528B0` | `0xC4` | `push ebp` / `mov ebp,esp` / `movzx eax,ds:word_1E5A380` / `push ebx` | **verified** | Sibling of `sub_652640` in the same 124-byte-record container family. Body not studied — **unclear**. |
| `0x006F5F70` | `sub_6F5F70` | `0x1D` | `push ebp` / `mov ebp,esp` / `mov eax,[ebp+arg_0]` / `test eax,eax` | **verified** | Null-safe two-level getter: `if (o && *(o+0xE8)) return *(*(o+0xE8)+0x1C); return 0`. |
| `0x00344CF0` | *(none)* → `sub_744CF0` | `0xC0` | as given: 12 × `00` · corrected: `push ebp` / `mov ebp,esp` / `sub esp,8` / `push ebx`/`esi`/`edi` | **RVA — corrected VA `0x00744CF0`** | Real function at `0x400000+value`. Body not studied — **unclear**. |
| `0x00528200` | `sub_528200` | `0x8B` | `push ebp` / `mov ebp,esp` / `mov eax,[ebp+arg_0]` / `push ebx` | **verified** | Body not studied — **unclear**. |
| `0x0039B8D0` | *(none)* → `sub_79B8D0` | `0x4A` | as given: 12 × `00` · corrected: `push esi` / `mov esi,ecx` / `mov eax,[esi]` / `mov edx,[eax]` / `call edx` | **RVA — corrected VA `0x0079B8D0`** | Virtual dispatch through `this->vtbl[0]` — a thin method wrapper. |
| `0x00A065D0` | `sub_A065D0` | `0x158` | `push ebp` / `mov ebp,esp` / `sub esp,14h` / `push ebx` | **verified** | **Gamepad layer.** One of only two callers of `XInputGetState` — device enumerate / connect check. |
| `0x00A28A50` | `sub_A28A50` | `0x472` | `push ebp` / `mov ebp,esp` / `sub esp,18h` / `push ebx` | **verified** | **Gamepad layer.** The other caller of `XInputGetState` — main per-frame pad state read. |
| `0x00ABF21A` | `XInputGetState` | `0x6` | `jmp ds:__imp_XInputGetState` | **verified** | Import thunk (not a real body). Confirms the pad path is XInput. |
| `0x00734500` | `sub_734500` | `0x10` | `push ebp` / `mov ebp,esp` / `mov eax,[ebp+arg_4]` / `mov edx,[ebp+arg_0]` | **verified** | Trivial indexed setter: `*(this + a3) = a2; return a3;`. |
| `0x009F0B50` | `sub_9F0B50` | `0x10` | `push 1` / `push 0` / `push ecx` / `mov ecx,offset unk_4DD9824` | **verified** | Singleton wrapper: `sub_A200D0(&unk_4DD9824, 0, 1)`. Sits immediately after `sub_9F0AB0`, which is a **shared base-class vtable slot** (see below) — so this is the same base-class method cluster. |
| `0x0073BEC0` | `sub_73BEC0` | `0x125` | `push esi` / `mov esi,ecx` / `lea ecx,[esi+30h]` / `call sub_52E5E0` | **verified** | Operates on an embedded sub-object at `this+0x30`; `sub_52E5E0` is the sub-object's method. Body otherwise **unclear**. |
| `0x00681720` | `sub_681720` | `0x95` | `xorps xmm0,xmm0` / `push ebx` / `push esi` / `mov esi,ecx` | **verified** | Constructor/reset of a character anim-state object — zeroes a 128-bit vector then initialises fields. |
| `0x00679220` | `sub_679220` | `0x54` | `mov ax,[ecx+0FCh]` / `and ax,7` / `jnz` / `mov al,1` | **verified** | Bool motion predicate. `(word[+0xFC]&7)==0` → true; `==5 && (byte[+0x15]&4)==0` → false; `(byte[+0x15]&2)` → true; else float `[+0] >= [+4] - 5e-4`. |
| `0x00681980` | `sub_681980` | `0x2B5` | `push ebp` / `mov ebp,esp` / `sub esp,2Ch` / `push ebx` | **verified** | Alternate anim-update path: this is the `else` target of `sub_734240`. Body otherwise **unclear**. |
| `0x00679750` | `sub_679750` | `0x12F` | `push ebp` / `mov ebp,esp` / `mov dx,ds:word_1E69A10` / `push esi` | **verified** | Seeds a field from global `word_1E69A10` (`.rdata`) — an init routine. Body otherwise **unclear**. |
| `0x00734240` | `sub_734240` | `0x6A` | `push ebp` / `mov ebp,esp` / `push ebx` / `push esi` | **verified** | **Anim dispatcher.** `v5 = a3 & word[+0xD0]`; if `(byte[+0xDC]&0x10)==0` **or** `sub_679220(this+0xE0)` → `vtbl[+0x8C](this,a2,v5,a4)`, else `sub_681980(this+0xE0,a2,v5,a4)`. |
| `0x007342B0` | `sub_7342B0` | `0x5A` | `push ebp` / `mov ebp,esp` / `push ebx` / `push esi` | **verified** | Sibling dispatcher in the same anim class — also calls `sub_679220` (at `0x7342DA`). |
| `0x0073BEC0` | `sub_73BEC0` | `0x125` | *(duplicate of row 15)* | **verified** | Duplicate entry in the dispatch list. |

## Vtables

### `0x01E4A128` — ship `EntityGroup` vtable

Six slots read with `get_bytes`; every value resolves to a defined function in `.text`.

| Slot | Offset | Value | IDA name | Size | Note |
|---|---|---|---|---|---|
| 0 | `+0x00` | `0x00503480` | `sub_503480` | `0x21` | `push ebp`/`mov ebp,esp`/`push esi`/`mov esi,ecx`/`call sub_4FFE70`/`test [ebp+arg_0],1` — textbook **scalar deleting destructor** shape (cleanup, then free if the "own" flag is set). **Yes, slot 0 points into a plausible function.** |
| 1 | `+0x04` | `0x009F0AB0` | `sub_9F0AB0` | `0x37` | **Shared base-class port.** This exact function is also slot 1 of the player-controller vtable `0x026FA898`. |
| 2 | `+0x08` | `0x00505770` | `sub_505770` | `0xCC` | class-specific |
| 3 | `+0x0C` | `0x00503600` | `sub_503600` | `0xF6` | class-specific |
| 4 | `+0x10` | `0x01243A70` | `nullsub_25` | `0x3` | no-op |
| 5 | `+0x14` | `0x004EE350` | `sub_4EE350` | `0x6` | tiny thunk |

**Verdict: real vtable, not data garbage.** Caveat: the presence of the *shared* slot
`0x9F0AB0` together with a deleting destructor at slot 0 is more consistent with a
**base-class vtable** than with an `EntityGroup`-specific one. The label "ship EntityGroup
vtable" should be treated as *unconfirmed* — what is confirmed is that this is a live
vtable for a class that shares its slot-1 base port with the player controller.

### `0x1E47678` — outer anim class vtable (from 2026-10-23 analysis)

First 8 slots. **Confirmed live vtable** — every slot resolves, and slots 4–7 form a
coherent MSVC ordering (dtor → init/assign → update → dispatch).

| Slot | Value | IDA name | Size | Note |
|---|---|---|---|---|
| 0 | `0x01426100` | `nullsub_26` | `0x1` | no-op |
| 1 | `0x01426100` | `nullsub_26` | `0x1` | no-op |
| 2 | `0x01243A70` | `nullsub_25` | `0x3` | no-op |
| 3 | `0x01243A70` | `nullsub_25` | `0x3` | no-op |
| 4 | `0x004CA970` | `sub_4CA970` | `0x21` | **scalar deleting destructor** — `sub_734080()`, then `operator delete(this)` if `a2 & 1` |
| 5 | `0x007340A0` | `sub_7340A0` | `0x74` | **initialiser / assign**: copies 4 dwords from `src+0..0xC` → `this+0x210..0x21C`, words `src+0x10/0x12` → `this+0xD0/0xD2`; calls `vtbl+0xB8`, `vtbl+0x84`; sets `dword[this+0x1F8] = this`; `sub_6795B0(src)` |
| 6 | `0x00734120` | `sub_734120` | `0x19` | **update/tick**: `vtbl+0x88(this)`, then `sub_6817C0(this+0xE0)` |
| 7 | `0x00734240` | `sub_734240` | `0x6A` | **dispatch** (see register row) |

Four leading no-op slots before the destructor at `+0x10` is unusual for a vtable *start*.
Two readings: (a) the class genuinely implements a 4-method interface with stubs, or
(b) `0x1E47678` is `+0x10` into a larger table. Reading (a) is better supported here —
`sub_7340A0` writes `dword[this+0x1F8] = this` and the destructor calls `sub_734080` with
the same `this`, so slot indices are consistent with the object's own vptr value.
**Flagging (b) as an open question for whoever works the anim pipeline next.**

## Derived class layout — outer anim object (vtable `0x1E47678`)

Proven by the bodies of `sub_7340A0`, `sub_734120`, `sub_734240`, `sub_6817C0`:

| Offset | Type | Proven by | Meaning |
|---|---|---|---|
| `+0x000` | vptr | all | vtable `0x1E47678` |
| `+0x0D0` | `WORD` | `7340A0` writes it, `734240` reads it as an AND-mask | anim flag mask |
| `+0x0D2` | `WORD` | `7340A0` | second mask/param word |
| `+0x0DC` | `BYTE` | `734240` tests bit `0x10` | dispatch gate (see player-vs-npc.md — **hypothesis**) |
| `+0x0E0` | object | `734120`, `734240` pass `this+0xE0` to the anim predicates | **embedded child object** (the thing the anim belongs to) |
| `+0x1F8` | `DWORD` | `7340A0` writes `this` | self-backpointer |
| `+0x210..0x21C` | 4 × `DWORD` | `7340A0` copies 4 dwords from init data | likely 4 floats (transform/params) |

Character anim-state object (the `+0xE0` child), proven in `identity-check`'s cluster and
`sub_6817C0` / `sub_679220`:

| Offset | Type | Meaning |
|---|---|---|
| `+0x000`, `+0x004` | `float` | compared by `sub_679220` with a `5e-4` epsilon |
| `+0x015` | `BYTE` | flags: bit 1 tested true, bit 2 tested (state-5 special case), bits 0/2 cleared by `sub_6817C0` via `&= 0xFA` |
| `+0x0FC` | `WORD` | low 3 bits = motion-state enum (values 0, 5, 6 observed); bits 6–7 = 2-bit sub-mode (`>>6 & 3` in `sub_6817C0`); bit 3 tested at `0x681880` |
| `+0x114` | `ptr/handle` | dereferenced via `sub_733FB0` by `sub_6817C0`; **this is the field `mov ecx,[esi+114h]` touches at `0x681AE7` / `0x6797D6`** |
| `+0x118` | `ptr/handle` | second handle, same treatment |

## Cross-reference counts (useful anchors)

* `dword_2AC1408` — 8 xrefs (`.data`) — sentinel used by `sub_6625D0`.
* `sub_679220` — **15 xrefs**, clustered at `0x734xxx` (`sub_734240`, `sub_7342B0`,
  `sub_734420`, `sub_734460`, `sub_7344A0`), plus `sub_497750`, `sub_497780`, `sub_49C250`,
  `sub_49C2E0`, `sub_4ADB40`, `sub_66E2D0`, `sub_736410`, `sub_7398E0`, `sub_739B30`.
  The `0x734xxx` cluster is the anim class family.
* `XInputGetState` (`0xABF21A`) — exactly **2** callers: `sub_A065D0`, `sub_A28A50`.
* `dword_2AC40F0` — **15,935 xrefs** → core engine singleton (allocator/env), *not* a
  player registry. Do not use it as a player-pointer hop.
* `"Player"` string `0x1E401F0` — 4 xrefs, all `std::string` constructors.
* `"g_MainPlayerPosition"` (`0x2004037`, duplicate `0x2582277`) — **0 xrefs**.
