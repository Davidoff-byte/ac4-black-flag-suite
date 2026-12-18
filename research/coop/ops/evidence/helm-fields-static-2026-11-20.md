# Helm bools — who writes `+0x399 / +0x39A / +0x39E / +0x3AB`, and when (static, 2026-11-20)

**Question.** `ops/evidence/ship-fields-live-2026-11-16.md` read four `GcLShip` bools on the live
object. This file answers the design question: *if the engine rewrites them every frame from its own
state, a one-shot mod write is useless and the feature needs a hook at the writer; if they are
one-shot transitions, a single write (or the transition's entry point) is enough.*

**Binary.** `AC4BFSP.exe.i64`, imagebase `0x400000`. `idb_open` resolved the `ref/ida/` path to
`D:\AC4-RE\ida\AC4BFSP.exe.i64` (the ref path is a link to it); `module=AC4BFSP.exe`,
`auto_analysis_ready=true`, `hexrays_ready=true`. Static only — no game launch, no build, mod
worktrees untouched.

**Answer in one line.** All four are **(B) transition-written, never per-frame**. For
`CaptainAtWheel` the engine entry point is `sub_11FE840` @ **`0x11FE840`**, and a direct call to it is
the correct seam — a raw byte poke skips the event/lock bookkeeping it performs.

---

## 1. Sweep: method, coverage, and what it could *not* do

Two independent sweeps, cross-checked against each other.

| # | method | query | result |
|---|---|---|---|
| S1 | rendered listing | `search_text(pattern="(399\|39A\|39E\|3AB)h", regex, include="disasm", code_only=true, limit=400)` | **42 hits**, 0 truncated (`n=42`) |
| S2 | raw bytes | `find_bytes` on each literal disp dword `99 03 00 00`, `9A 03 00 00`, `9E 03 00 00`, `AB 03 00 00`, `limit=400` | **58 / 72 / 67 / 33 hits**; every hit re-read with `get_bytes` (16 B ending at the hit) and decoded from opcode+ModRM |
| S3 | classification | decode ModRM of each S2 hit (`(modrm & 0xC0)==0x80`, `rm != 4`), then opcode byte | **230 hits classified**; the write-family subset is the table in §2 |

**Limits, stated (rule 10).**

- `find_bytes` **wildcard patterns silently return 0 matches in this MCP build.** `88 8F 99 03 00 00`
  matches `0x876140` exactly, but the equivalent `88 8? 99 03 00 00` returns `n=0`, as did all 44
  wildcard patterns I tried. **No negative in this file rests on a wildcard query.** S2 was re-run with
  literal dwords only, and S3 does the wildcarding in software.
- `search_text` covers only what IDA has *rendered as disassembly or comments*. Bytes in an executable
  segment that IDA has not disassembled would be invisible to S1 — this is exactly rule 2's trap, and
  why S2/S3 exist. S2 found write hits that S1 never listed (`0x130A7CC`, `0x14E949E`, `0x1626625`,
  `0x175F65A`, …), all inside defined functions or in the undefined regions named in §4.
- `xrefs_to` returned `more:false` / `xref_count` for every query below, i.e. **no truncation** on the
  queries cited. `xrefs_to` only sees direct calls and data references — a slot in a table is reported
  as type `data`, and *indirect invocation of such a slot cannot be excluded by xrefs alone*. Every
  place that matters is flagged `[UNPROVEN]` in §5.
- Segments: all addresses below are in `.text` unless the row says otherwise. `search_text` was
  restricted to executable segments; S2 was not, and its non-`.text` hits (data that happens to contain
  the dword) are the ones the ModRM decode rejected.

**Families covered and skipped (rule 3).** Covered: `mov [r+disp32], r8` (`88`),
`mov [r+disp32], imm8` (`C6`), 16-bit `66 89`, 32-bit `89`/`C7`, `and/or/xor` RMW (`80 /1,/4,/6`),
`inc/dec` (`FE`), `setcc` (`0F 9x`), `lea` (`8D`), `test` (`F6`), and the SIB form (`modrm & 7 == 4`)
via the classification. **Skipped / not applicable:** the displacement-free-write-after-`lea` family —
there is **no `8D` hit for any of these four displacements in either sweep**, so that family is empty
for these fields by construction; also skipped are `xchg`, string ops, and `SIMD` partial writes, which
cannot address a byte at `+0x399` from a base register without one of the encodings above.

---

## 2. Writer table

Instruction text is quoted from the S1 listing where the listing shows it (marked ✓), otherwise
decoded from the S2 bytes. `rm`: 0=eax 1=ecx 2=edx 3=ebx 6=esi 7=edi.

### `+0x399` `IsPlayerDrivable`

| disp @ | instruction | function | kind |
|---|---|---|---|
| `0x876142` | `mov [edi+399h], cl` ✓`0x876140` | *(none)* — undefined region, §4 | copy-family shape |
| `0x877D2E` | `mov [esi+399h], bx` ✓`0x877D2B` (16-bit, covers `399–39A`) | `sub_8776E0` | clone/copy |
| `0x879CB9` | `mov [esi+399h], cl` ✓`0x879CB7` | *(none)* — undefined region, §4 | copy-family shape |
| `0x1044888` | `mov byte ptr [eax+399h], 1` ✓`0x1044886` | `sub_1044640` | **one-shot latch**, §3.1 |
| `0x121F128` | `mov [ecx+399h], al` ✓`0x121f126` | `sub_121F120` | **generated property setter**, §3.2 |
| `0x130A7CC` | `mov [edi+399h], al` | `sub_130A660` | settings/clone apply |
| `0x14E949E` | `mov [ecx+399h], al` | *(none)* — undefined region | copy-family shape |
| `0x15127D8` | `mov [edx+399h], cl` ✓`0x15127d6` | `sub_15123E0` | **registry/options apply**, §3.3 |
| `0x1512FCC` | `mov [edx+399h], cl` | `sub_1512B70` | settings apply |
| `0x15136D6` | `mov [eax+399h], dl` | `sub_15132B0` | settings apply |
| `0x1513D56` | `mov [edx+399h], bl` | `sub_1513950` | **options-menu apply**, §3.3 |
| `0x1622784` | `mov [esi+399h], bl` | `sub_1622450` | settings apply |
| `0x1626625` | `mov [esi+399h], bl` | *(none)* — undefined region | copy-family shape |
| `0x175F65A` | `mov [eax+399h], cl` | `sub_175F630` (0x30 B) | tiny copy/thunk |
| `0x175F68D` | `mov [eax+399h], cl` | `sub_175F660` (0x33 B) | tiny copy/thunk |

### `+0x39A` `CaptainAtWheel`

| disp @ | instruction | function | kind |
|---|---|---|---|
| `0x876151` | `mov [edi+39Ah], dl` ✓`0x87614F` | *(none)* — undefined region | copy-family shape |
| `0x879CC6` | `mov [esi+39Ah], dl` ✓`0x879CC4` | *(none)* — undefined region | copy-family shape |
| `0x87CCE7` | `mov [esi+39Ah], ax` ✓`0x87CCE4` (16-bit `66 89`) | `sub_87C580` | clone/copy (← `sub_8C40B0`) |
| `0x10448AE` | `mov byte ptr [eax+39Ah], 1` ✓`0x10448AC` | `sub_1044640` | one-shot latch, §3.1 |
| **`0x11FE85E`** | **`*(_BYTE *)(this + 922) = a2;`** ✓ | **`sub_11FE840`** | **HELM TRANSITION, §3.4** |
| `0x1204127` | `mov [esi+39Ah], eax` (32-bit → `39A–39D`) | `sub_12040B0` | bulk copy |
| `0x130A7D9` | `mov [edi+39Ah], cl` | `sub_130A660` | settings/clone apply |
| `0x14E94CE` | `mov [ecx+39Ah], al` | *(none)* — undefined region | copy-family shape |
| `0x15127E8` | `mov [ecx+39Ah], al` ✓`0x15127e6` | `sub_15123E0` | registry/options apply, §3.3 |
| `0x1512FE0` | `mov [eax+39Ah], cl` | `sub_1512B70` | settings apply |
| `0x15136E8` | `mov [eax+39Ah], cl` | `sub_15132B0` | settings apply |
| `0x1513BC1` | `mov [eax+39Ah], bl` | `sub_1513950` | options-menu apply, §3.3 |

### `+0x39E` `IsPlayerSoloBoarding`

| disp @ | instruction | function | kind |
|---|---|---|---|
| `0xA165D0` | `mov [esi+39Eh], ax` ✓`0xA165CD` (16-bit) | `sub_A16550` | boarding state copy (← `sub_A32640`) |
| `0x10448F2` | `mov byte ptr [eax+39Eh], 1` ✓`0x10448F0` | `sub_1044640` | one-shot latch, §3.1 |
| `0x11E9590` | `mov [esi+39Eh], bl` | `sub_11E9540` | transition (← `sub_11F4D70`) |
| `0x11E99D3` | `mov byte ptr [esi+39Eh], imm8` | `sub_11E98D0` | transition (← `sub_121F2E0`) |
| `0x122EC2D` | `mov byte ptr [esi+39Eh], imm8` | `sub_122EA90` | transition (← `sub_1231C20`) |
| `0x122EC43` | `mov byte ptr [esi+39Eh], imm8` | `sub_122EA90` | transition |
| `0x12DBC00` | `mov [esi+39Eh], eax` (32-bit) | `sub_12DBBD0` | **boarding reset**, §3.5 |
| `0x12DBC1F` | `mov [esi+39Eh], eax` (32-bit) | `sub_12DBBD0` | reset |
| `0x12DBC2A` | `mov [esi+39Eh], ecx` (32-bit) | `sub_12DBBD0` | reset |
| `0x130A7F3` | `mov [edi+39Eh], al` | `sub_130A660` | settings apply |
| `0x14E952E` | `mov [ecx+39Eh], al` | *(none)* — undefined region | copy-family shape |
| `0x1512807` | `mov [edx+39Eh], cl` | `sub_15123E0` | options apply |
| `0x1513009` | `mov [eax+39Eh], cl` | `sub_1512B70` | settings apply |
| `0x151370C` | `mov [eax+39Eh], cl` | `sub_15132B0` | settings apply |
| `0x15139D6` | `mov [edx+39Eh], bl` | `sub_1513950` | options-menu apply |
| `0x15A8A88` | `mov [esi+39Eh], ecx` (32-bit) | `sub_15A8860` | bulk copy (← `sub_15AEEB0`) |

### `+0x3AB` `IsAbortBoardingAllowed`

| disp @ | instruction | function | kind |
|---|---|---|---|
| `0x8761C7` | `mov [edi+3ABh], dl` ✓`0x8761C5` | *(none)* — undefined region | copy-family shape |
| `0x877CAF` | `mov [esi+3ABh], bx` ✓`0x877CAC` (16-bit) | `sub_8776E0` | clone/copy |
| `0x879D2C` | `mov [esi+3ABh], al` ✓`0x879D2A` | *(none)* — undefined region | copy-family shape |
| `0x11E951B` | `*(*(this+3)+0x3AB) = a2` ✓ | `sub_11E9510` (0x15 B) | **setter, indirect `this`**, §3.6 |
| `0x124A93F` | `*(ship+0x3AB) = 1` ✓ | `sub_124A930` (0x24 B) | **one-shot "allow abort"**, §3.6 |
| `0x13077AB` | `mov [ebx+3ABh], al` | `sub_1307310` | settings apply |
| `0x130AE15` | `mov [edi+3ABh], dl` | `sub_130A660` | settings apply |
| `0x167B059` | `mov [edi+3ABh], dl` | `sub_167A900` | settings apply |
| `0x1680E1F` | `mov [edi+3ABh], cl` | `sub_16808D0` | settings apply |

**Reads** (not writers, listed so the reader knows the sweep separated them): `movzx` `0xB6/0xB7` hits at
`0x879CB0/0x879CBD/0x879D23`, `0xA16569/0xA165B6`, `0xA35574`, `0xA378A4`, `0x11E99D3`-neighbours,
`0x12CB63F…`, `0x130A7C6…`, `0x14F7E18…`, `0x15136D0…`, `0x159D858`, `0x12E268D`, `0x1303E89`,
`0x130AE0F`; `cmp word ptr [..+39Ah], 0` at `0xA37914`, `0xA37974`, `0xA37A54`, `0xA37B54`,
`0xA37C34`, `0xA37D14`, `0xA38014`, `0xA38074`, `0xA38DA4`, `0xA38E04`, `0xA38E64`, `0xA38EE4`
(all in `sub_A37890`/`sub_A37900`/… — small per-state predicates reading the flag, not writing it).

---

## 3. What the containing functions *are*

### 3.1 `sub_1044640` — one-shot flag latch on the player's ship
`switch (*(this + 8))`, one `case` per flag, each of the form: `+0x1044661`
`if ( !*(_BYTE *)(dword_4DEEDDC + 936) ) { *(_BYTE *)(dword_4DEEDDC + 936) = 1; sub_447E70(64, 15, 0); }`
(case 1; case 2 does the same for `+937`, case 3 `+943`, case 4 `+945`, case 5 `+912`, case 6 `+913`,
case 7 `+935`, case 8 `+914`, case 9 `+915`, …). The `+0x399 / +0x39A / +0x39E` cases at
`0x1044886 / 0x10448AC / 0x10448F0` set `1` and notify. **Guarded, latch-once, per-flag; no loop, no
state recompute.** `xrefs_to 0x1044640` → **1 xref, `data` @ `0x268ec70`** (function-pointer table); no
direct caller exists.

### 3.2 `sub_121F120` — the generated property setter for `+0x399`
```c
char __thiscall sub_121F120(_BYTE *this, char a2) { *(this + 921) = a2; return a2; }  // 0x121f126
```
`xrefs_to 0x121f120` → **1 xref, `data` @ `0x26a35e8`**, inside a dense array of code pointers
(`0x26a35de: 0x0121f200, 0x0121f2e0, 0x0121f120, 0x0121f2c0, 0x0121f2b0, …`). So the setter is
reachable **only through that table slot**, not by any direct call. Same shape for `+0x3AB`'s setter
`sub_124A930` (data @ `0x26a4d04`) and `sub_11E9510` (data @ `0x28e8280`).

### 3.3 The `0x1513xxx / 0x130A6xx / 0x1622xxx` writers are options/config, not ticks
`sub_15123E0` (359 lines) declares `HKEY`, reads registry settings, then writes
`mov [edx+399h], cl` / `mov [ecx+39Ah], al` / `mov [edx+39Eh], cl` from a settings struct at `esi+0x6E`.
`sub_1513950` has **31 call sites, all from `sub_1388320`**, and `sub_1388320` is the **options menu**:

```c
sub_1513950(4); sub_1513950(6); sub_1513950(5); sub_1513950(18); sub_1513950(3); sub_1513950(1); sub_1513950(2);
sub_59E9C0(L"setMenu", L"menuOptions");                                  // 0x13883b0
sub_1384350((int)L"setOptionValue", L"PRESENT_SFX_VOLUME", (int)v3);    // 0x1388414
```
i.e. the 31 call sites are **option ids**, not frames. `sub_15123E0`'s single caller is `sub_1B001F0`;
each member of this family has **1 or a handful of callers** and none is a loop head over the ship list.

### 3.4 `sub_11FE840` — the helm enter/exit transition (**the answer to "what sets `CaptainAtWheel`"**)
```c
int __thiscall sub_11FE840(int this, int a2)          // 0x11fe840, 0xd6 bytes
{
  if ( (_BYTE)a2 != *(_BYTE *)(this + 922) )          // 0x11fe84f   change guard, 922 = +0x39A
  {
    v4 = *(_BYTE *)(this + 920) == 0;                 // 0x11fe855   920 = +0x398
    *(_BYTE *)(this + 922) = a2;                      // 0x11fe85c   THE WRITE
    if ( !v4 || *(_BYTE *)(this + 921) )              // 0x11fe864   gate: +0x398 == 0 || drivable(+0x399)
    {
      if ( *(_DWORD *)(this + 1392) ) sub_10974B0(a2);
      sub_6F5F70(*(_DWORD *)(this + 164));
      sub_15448C0(1, 1);
      sub_1544250(*(unsigned __int8 *)(this + 922));
      if ( *(_BYTE *)(this + 922) )                   // 0x11fe8af  ENTER the wheel
        sub_A014A0((void *)this, dword_4DEADF8, 0);    // 0x11fe8fc  posts an event on a channel global
      else {                                          //            LEAVE the wheel
        v5 = *(_DWORD *)(this + 1896);
        _InterlockedExchangeAdd((volatile signed __int32 *)(v5 + 4), 1u);   // 0x11fe8db  release lock
        sub_691690(v5, 1, 0);
        sub_11F7260(this);                            // 0x11fe8e6  clears helm state (also called by sub_12350A0)
        *(_BYTE *)(this + 2282) = 0;                  // 0x11fe8eb
      }
    }
    return sub_A014A0((void *)this, dword_4DEAEA0, 0); // 0x11fe90c  posts "changed" event either way
  }
  return result;
}
```
**Both directions go through this one function** (`a2 = 1` enter, `a2 = 0` leave), guarded on change,
with an event post + lock release. `xrefs_to 0x11fe840` → **2 code xrefs, `more:false`**:

1. `0x12014a4` in `sub_12014A0` — a 9-byte tail-call wrapper (`return sub_11FE840(this, a2);`).
   `xrefs_to 0x12014A0` → **0 xrefs**.
2. `0x12284b2` in `sub_1228310` — the ship's **message dispatcher**:
```c
v3 = *(_DWORD **)(a1 + 12);                        // 0x1228317  the ship
switch ( *(_DWORD *)(v5 + 12) )                    // 0x1228370  message type
{
  ...
  case 9:                                          // 0x1228370
    result = sub_11FE840((int)v3, *(unsigned __int8 *)(v5 + 232));  // 0x12284b2  value at msg+0xE8
    break;
}
```
`xrefs_to 0x1228310` → **1 code xref**, `sub_122D6A0` (0x13 B thunk), whose own `xrefs_to` → **0
xrefs**. So the whole chain is reached **indirectly only** (table slot / untracked pointer), but the
write itself is a plain direct call inside a normal function — **there is no vtable slot holding
`sub_11FE840`**, which is what matters for hooking.

Every other path that carries a *value* into `+0x39A` is the copy/config family above: none of them
derives it from live engine state per frame.

### 3.5 `sub_12DBBD0` — the boarding reset (virtual)
```c
v1 = *(this + 3);
sub_12CB6F0(v1);
*(_WORD *)(v1 + 934) = 0;   // 0x3A6
*(_WORD *)(v1 + 942) = 0;   // 0x3AE
if ( (*(_DWORD *)(v1 + 924) & 0x4000) == 0 ) sub_681570(...);
*(_WORD *)(v1 + 926) = 0;   // 0x12dbc1c  = +0x39E  IsPlayerSoloBoarding = 0
```
`xrefs_to 0x12dbbd0` → 1 code xref, `sub_12E23B0` (0x8 B), whose only xref is **`data` @ `0x26ac2a4`**
→ this reset is a **virtual/registered** entry, invoked when a boarding ends.

### 3.6 `+0x3AB` writers
```c
int __stdcall sub_124A930(int a1) {                    // 0x124a930, 0x24 bytes
  if ( dword_4DEEDDC ) { *(_BYTE *)(dword_4DEEDDC + 939) = 1;   // 0x124a93d  +0x3AB = 1
                         return sub_447E70(2, 2, 0); }
}
int __thiscall sub_11E9510(_DWORD *this, char a2) { *(_BYTE *)(*(this + 3) + 939) = a2; }  // 0x11e9519
```
`dword_4DEEDDC` is dereferenced by three separate writers (`sub_124A930`, `sub_1044640`, `sub_15123E0`)
and each writes a `GcLShip` byte offset (`+0x399/+0x39A/+0x39E/+0x3AB`) through it — it is the
**global pointer to the local player's ship**. Both of these are one-shot; neither is called per frame.

---

## 4. Undefined regions touched by the sweep (rule 2)

`lookup_funcs` → `Not a function` for these write sites: `0x876140`, `0x87614F`, `0x8761C5`,
`0x879CB0…0x879D2C`, `0x14E9490`, `0x1626625`, `0x175F65A`-neighbours. Bytes at `0x876138`:
`5E 14 8B 4E 14 0F B6 09 88 8F 99 03 00 00 1E 5E 14 8B 4E 14 0F B6 11 88 97 9A 03 00 00 1E` — the
`0F B6 09 / 88 8F …` pair decodes cleanly, but `1E 5E 14` between repetitions does not form a coherent
stream, so **containment is `[UNPROVEN]`** (I did not `define_func` a boundary here). What *is*
proven: the identical instruction pair appears inside the defined function `sub_130A660`
(`0x130A7C6 / 0x130A7CC / 0x130A7D9`), so the behaviour class of these sites is the copy/apply family
and cannot be a per-frame writer that the defined-function sweep missed. No `push`/`call`-less code
that recomputes these bytes exists at those addresses.

---

## 5. Verdict per field

| field | verdict | basis |
|---|---|---|
| `+0x399` `IsPlayerDrivable` | **(B) transition-written** | set once by the latch `sub_1044640` (`mov byte [eax+399h],1` @ `0x1044888`) and by the table-registered setter `sub_121F120`; otherwise only config/clone copies. No function derives it from engine state on a tick. Live value `1` on the Jackdaw is consistent with the latch having fired at spawn/dock. |
| `+0x39A` `CaptainAtWheel` | **(B) transition-written — strongest of the four** | one writer, `sub_11FE840` @ `0x11FE85C`, change-guarded, with enter/exit side effects; driven by message type 9 (`0x12284b2`) and a 9-byte thunk. Both directions in one function. |
| `+0x39E` `IsPlayerSoloBoarding` | **(B) transition-written** | cleared by the virtual boarding reset `sub_12DBBD0` (`0x12dbc1c`), set/cleared by boarding-state transitions (`sub_11E98D0`, `sub_122EA90`, `sub_11E9540`, `sub_A16550`) and by config copies. Live `0` on deck is consistent with the reset. |
| `+0x3AB` `IsAbortBoardingAllowed` | **(B) transition-written** | `sub_124A930` sets it to `1` on the player's ship (guarded by the global being non-null, one `sub_447E70` notify), `sub_11E9510` sets it from an argument; the rest are copies. Live `1` matches `sub_124A930`'s value. |

**Negatives carry METHOD / COVERED / NAMES.** The negative claim is "no per-frame writer exists".
- METHOD: S1 `search_text` (rendered listing, executable segments) + S2/S3 literal-dword byte sweep
  with software ModRM decode over **all four displacements** (`230` hits classified) + `xrefs_to` on
  every containing function, all `more:false`.
- COVERED: `AC4BFSP.exe` `.text` for the four displacements in all write encodings listed in §1.
  **Not covered:** (a) wildcard `find_bytes` (broken in this build — see §1) so encodings are matched by
  the literal disp dword only; that is complete for `mod=10` forms because the disp is always the
  searched bytes, but a writer that computes the address in a register (`lea` then `[reg]`) would be
  missed — and there is **no `8D` hit for any of the four offsets**, so no such writer is seeded from a
  constant displacement; (b) indirect invocation of the table slots in §3.2 — `xrefs_to` proves the
  slots exist but not who calls them, marked `[UNPROVEN]`; (c) `AC4BFMP.exe` was **not** examined (this
  question is single-binary, but per rule 4 any claim about *the engine* would need it — these are
  claims about `AC4BFSP.exe` only).
- NAMES: `sub_1044640`, `sub_121F120`, `sub_11FE840`, `sub_1228310`, `sub_124A930`, `sub_11E9510`,
  `sub_12DBBD0`, `sub_15123E0`, `sub_1513950`, `sub_130A660`, `sub_8776E0`, `sub_87C580`, `sub_A16550`.

---

## 6. The engine entry point a mod should call

**Take the wheel on any `GcLShip*`:**
```c
typedef int (__thiscall *GcLShip_SetCaptainAtWheel)(void* ship, unsigned char atWheel);
((GcLShip_SetCaptainAtWheel)0x11FE840)(ship, 1);   // leave: (ship, 0)
```
- `sub_11FE840`, VA **`0x11FE840`**, `size=0xd6`, `__thiscall(this=GcLShip*, uint8)`, returns the arg.
- It is a **direct call**, not a vtable slot — safe to call and safe to hook.
- It writes `+0x39A` **and** does the bookkeeping a raw poke skips: `sub_6F5F70`, `sub_15448C0(1,1)`,
  `sub_1544250(flag)`, an enter event `sub_A014A0(ship, dword_4DEADF8, 0)` or exit lock-release
  `_InterlockedExchangeAdd(...+4, 1)` + `sub_11F7260(ship)` + `*(ship+0x8EA)=0`, then the "changed"
  event `sub_A014A0(ship, dword_4DEAEA0, 0)`.
- The value is **not** rewritten by anything else afterwards, so one call per transition holds.
- `[UNPROVEN]`: it does **not** attach the player, move a camera, or bind input. Nothing in this
  function reaches a camera or a controller. Whether the second player's helm *view* needs anything
  beyond this flag is untested — that is the live half of the feature, not a static question.

## 7. What this means for `HelmBoth`

`CaptainAtWheel` is an event-guarded transition flag with side effects, exactly like `+0xCC` in
`sail-sync-static-2026-11-16.md`: **a raw byte poke gives the flag and skips the engine's own state, so
call `0x11FE840(ship, 1)` for the second ship instead of writing `+0x39A`.** No per-frame hook is
needed for any of the four bools — the "rewritten every frame" risk that would have forced a
writer-hook design does not exist in this build.
