# Object-id writability — is the id a plain tag or a map key?

**Question:** can a co-op mod write the host's object id into the guest's corresponding
object so ids simply match?

**Answer: (B) ids are map keys. Do NOT rewrite them.** The id is simultaneously a value in
one structure and the key of three others, and `GetObjectID` checks the *keyed* structure
first, so a write to the "obvious" field usually does not even change what the engine reports.

Binary: `ref/ida/AC4BFSP.exe.i64` (imagebase `0x400000`, no rebase applied to any VA below).
Session `c95dfc57`, IDA Pro 9.3 + Hex-Rays, live `decompile`/`disasm`/`xrefs_to` on the open
idb. Static only — no game launched, no build.

Method note: this idb already carries symbols and comments from earlier sessions
(`HandleContainer_GetObjectID`, `HandleContainer_ResolveObjectID`, `HandleContainer_MintID`,
`HandleContainer_GetObjectByID`). Those *names* are leads; every claim below is quoted from a
body or instruction dumped in this session. `xrefs_to` positive control: `0xA1F160` returns
**58** code xrefs, `0xA1C9A0` returns 3 — the xref API is live (rule 10b).

---

## 1. `GetObjectID` — it is a 4-path resolver, **not** a field read

`0x9F0B50` (16 bytes, `this` only, plain `retn`). Live disassembly:

```asm
9f0b50  push 1
9f0b52  push 0
9f0b54  push ecx                       ; the OBJECT becomes arg 2
9f0b55  mov  ecx, offset unk_4DD9824   ; ECX = the HandleManager singleton object itself
9f0b5a  call HandleContainer_ResolveObjectID   ; 0xA200D0
9f0b5f  retn
```

Core, `0xA200D0` (204 bytes), decompiled body:

```c
if ( a2 /*object*/ )
{
  sub_D587F0(&dword_4DD601C);                 /* manager lock */
  if ( byte_27F4AC6 )                         /* identity-system gate */
  {
    if ( a4 )                                 /* =1 on the 0x9F0B50 path */
    {
      v4 = sub_A1E8D0(a2, 0, 0);              /* PATH 1: inline 16-byte record table, key = object */
      if ( v4 ) { v5 = *v4; goto LABEL_6; }   /* -> record+0x00 = id_lo */
      v7 = *(_DWORD *)(a2 + 4);               /* object flags */
      if ( (v7 & 0x3FFFF) != 0 && (v7 & 0x10000000) != 0 )
      { v5 = sub_A076A0(a2); goto LABEL_6; }  /* PATH 2: paged handle table, entry+0x0C/+0x10 */
    }
    v8 = sub_A1EC40(a2);                      /* PATH 3: pointer-keyed map at manager+0x04 */
    v5 = v8;
    if ( !v8 && a3 )                          /* PATH 4: mint */
    { v5 = _InterlockedIncrement(this + 2); sub_A1F2F0(a2, v5, 0, 0, 0); }
  }
}
return 0;
```

So the answer to "which field, from which object, at what offset" is **four answers, tried in
order**:

| # | where the id comes from | keyed by | accessor |
|---|---|---|---|
| 1 | inline record table, `registry+0x10`, 16-byte stride, count `u16` at `registry+0x16`, id at record`+0x00` | object pointer (`record+0x08`) or `(id_lo,id_hi)` pair | `0xA1E8D0` |
| 2 | **paged handle table**, `obj+4 & 0x3FFFF` = 1-based slot, entry `+0x0C` = id_lo, `+0x10` = id_hi, stride `0x14`, 0x4000 slots/page, 16 pages, page dir at `reg+0x98` | the object's own flags word | `0xA076A0` |
| 3 | pointer→id map at `registry+0x04` (value is **32-bit** only) | object pointer | `0xA1EC40` → `sub_A5B4F0` |
| 4 | mint: `_InterlockedIncrement(registry+0x08)`, then `sub_A1F2F0` registers | — | `0xA1C9A0` (= `lock xadd [0x4DD982C],1`) |

`0xA076A0` verbatim:

```c
return *(_DWORD *)(*(_DWORD *)(*(this + 38) + 12 * (((*(_DWORD *)(a2 + 4) & 0x3FFFFu) - 1) >> 14))
                 + 20 * (((*(_DWORD *)(a2 + 4) & 0x3FFFF) - 1) & 0x3FFF) + 12);
```

**Consequence for the "just write the field" plan:** the id is *not* stored inside `Entity`.
The only per-object field is the 14-bit slot index in the object's flags dword at `+0x04`
(`& 0x3FFFF`), and that is the *address* of the id, not the id. Writing "the id" therefore
means writing into the manager's array, at the slot the object points at — and that is copy 2
of 4, while `GetObjectID` consults copy 1 first.

Interface note (matches `entity-id.md` §1.2): the Hex-Rays proto for `0x9F0B50` says
`int __thiscall(void*)` and the callee's `retn` is plain, but the returned 64-bit value is real
— `0xA200D0` returns `edx:eax` and `sub_A076A0` returns the pair. Do not enable "return hi".

---

## 2. Where the id is written — allocation time, `0xA0BBF0`

`sub_A0BBF0` (0xA0BBF0, 483 bytes) is the paged-table populator
(`HandleManager::HandleContainer` allocator). It mints if the caller passed 0:

```c
v7 = v17;
if ( !v17 ) v7 = HandleContainer_MintID(&unk_4DD9824);   /* 0xA1C9A0 */
```

and then fills the entry. Live disassembly of the fill (free-list branch; the page-extension
branch at `0xA0BD65`/`0xA0BD68` is byte-identical in effect):

```asm
a0bd30  lea  eax, [ecx+eax*4]      ; address the entry; the store sites are what matter
a0bd33  mov  ecx, [eax+4]
a0bd36  xor  edx, edx
a0bd38  mov  [eax], edx            ; entry+0x00 = object = 0
a0bd3a  mov  [eax+4], edx          ; entry+0x04 = soft refcount = 0
a0bd3d  mov  [eax+8], edx          ; entry+0x08 = hard refcount = 0
a0bd40  mov  [eax+0Ch], edi        ; entry+0x0C = id_lo   <-- THE WRITE
a0bd43  mov  [eax+10h], ebx        ; entry+0x10 = id_hi
```

Entry layout, all 20 bytes accounted for and none left over:

| off | size | field | writer(s) seen |
|-----|------|-------|----------------|
| +0x00 | 4 | object pointer | `a0bd38` (zero), `0xA0BA60` `*a1 = a2` on bind |
| +0x04 | 4 | soft refcount | `a0bd3a`, `_InterlockedExchangeAdd(v5+4,1)` in `0xA0BDE0` |
| +0x08 | 4 | hard refcount | `a0bd3d`, `CreateReference` |
| +0x0C | 4 | **id_lo** | `a0bd40` / `a0bd68` |
| +0x10 | 4 | **id_hi** | `a0bd43` / `a0bd68`-pair |

**Written once, at allocation, inside the HandleContainer family** — then the identity is
*copied into three indexes in the same breath*, which is the part that makes renumbering hard:

* `0xA1F2F0` (register) → CAS `obj+4 |= 0x10000000`, then
  `sub_A1EAE0(id_lo, id_hi, obj)` and `sub_A1DCF0(obj, id_lo, id_hi)`;
* `0xA1DCF0` does `obj+4 = (id_hi << 18) | (obj+4 & 0xFF03FFFF)` — **id_hi is mirrored into
  the object's own flags dword** — and stores `id_lo` into the pointer-keyed map;
* `0xA1E860(id_lo, id_hi, obj)`, called from the bind path `0xA0BA60`, maintains the
  pointer map (`sub_A5F7D0(this+4, obj)`) and `sub_A1DC40(id_lo, id_hi)`;
* and only ids in a special range reach the global reverse map:
  `if ( ((u32)v7 >= 0xF0000000) + HIDWORD(v7) != 1 || (u32)(v7 + 0x10000000) > 0x7FFFFFF )
     sub_A097D0(...)`.

`[SCOPE]` "never again": **COVERED** = both allocation branches of `0xA0BBF0`, plus every
HandleContainer-family function reachable from it (`0xA0BA60`, `0xA0BDE0`, `0xA0BB40`,
`0xA1F2F0`, `0xA1DCF0`, `0xA1E860`, `0xA1EAE0`, `0xA097D0`). **SKIPPED** = a raw
`mov [reg+0Ch]` displacement sweep across all 131,573 defined functions; the current MCP tool
set cannot express "every store to slot+0x0C of a 0x14-stride array", so a stray writer
outside this family is `[UNPROVEN]`.

Note that the *entry* is not permanently bound to one object: `0xA0BA60(entry, obj)` sets
`entry+0x00` on rebind (`if ( !*a1 ) *a1 = a2;`), so handle slots are recycled while the id
travels with the slot. An id is therefore a **handle-slot name**, not a name of the object.

---

## 3. Is the id used as a lookup key? **Yes — three by-id paths, one of them in gameplay code**

### 3.1 `HandleContainer_GetObjectByID(id_lo, id_hi)` — `0xA1F160`, **58 code xrefs**

```c
if ( !a1 && !a2 ) return 0;
sub_D587F0(&dword_4DD601C);
if ( !byte_27F4AC6 ) { unlock; return 0; }
v2 = sub_A1E8D0(0, a1, a2);          /* inline 16-byte table, key (id_lo,id_hi) */
if ( v2 ) { v3 = *(_DWORD *)(v2 + 8); unlock; return v3; }   /* record+0x08 = object */
v5 = sub_A076F0(a1, a2);             /* paged manager, id->object map */
if ( v5 ) { unlock; return v5; }
v6 = sub_A1DC00(a1, a2);             /* second id->? map */
unlock; return v6;
```

### 3.2 `sub_A076F0(id_lo, id_hi)` — the reverse index, **two-level map keyed on the id**

```c
v5 = (_DWORD **)sub_A5B4F0(*(_DWORD *)(this + 164), a3 /*id_hi*/, 0);   /* outer map */
if ( v5 && (v6 = (int **)sub_A5B4F0(**v5, a2 /*id_lo*/, 0)) != nullptr && (v7 = *v6) != nullptr )
  return *v7;                                                            /* -> object */
```

`this+164` is `+0xA4` — the inverted index of the same singleton that owns the page array at
`+0x98`. Outer key = id_hi, inner key = id_lo, value derefs to the object.

### 3.3 `sub_A1DC00(id_lo, id_hi)` — same shape, second map

```c
v3 = (_DWORD **)sub_A5B4F0(*this, a3 /*id_hi*/, 0);
if ( v3 && (v4 = sub_A5B4F0(**v3, a2 /*id_lo*/, 0)) != 0 ) return *(_DWORD *)v4;
```

### 3.4 `sub_A07560(id, &cachedObj)` — id → 20-byte **entry** (`FindHandleById`)

Called by `0xA0BB40` (0x49 bytes) and by `0xA0BBF0`; it tries the object map, then the
component-slot table, then the `+0xA4` two-level map, and returns the container record.

### 3.5 `0xA0BDE0(id)` — get-or-create handle by id, the engine's public entry point

```c
v5 = sub_A0BBF0(a2, HIDWORD(a2), a3);        /* find-or-create the handle for this id */
_InterlockedExchangeAdd((v5 + 4), 1u);       /* pin it */
```

### 3.6 Positive proof that id→object is a *gameplay* path, not just an allocator detail

`sub_104EEB0` (naval band, 0x104EEB0) does, as its first branch:

```c
if ( sub_56B270(10) && sub_104B2C0(a4)
     && (ObjectByID = HandleContainer_GetObjectByID(0xA4655D10, 11)) != 0 )   /* hi = 0xB */
  *a2 = sub_A0BDE0(byte_4DD5FA0, 0, ObjectByID);   /* id -> handle -> object */
```

A hardcoded authored id (`0xA4655D10`, namespace `hi = 11`) is resolved through the by-id path
inside real naval gameplay code. Authored ids therefore carry a non-zero high half; locally
minted ones (`_InterlockedIncrement` on a dword) have `hi = 0`.

---

## 4. What breaks if the id is rewritten

Five copies of the identity exist for one object:

| # | structure | keyed by | value |
|---|---|---|---|
| 1 | inline 16-byte table `reg+0x10` | object ptr **and** `(id_lo,id_hi)` | id at `+0x00`, object at `+0x08` |
| 2 | paged array, entry `+0x0C`/`+0x10` | `obj+4 & 0x3FFFF` | id |
| 3 | pointer map `reg+0x04` | object ptr | id_lo (32-bit) |
| 4 | index map at `+0xA4` (two-level) | `(id_hi, id_lo)` | object / entry |
| 5 | `obj+4` bits 18..31 | the object | id_hi mirror |

Rewrite #2 only, and:

* **#1 still answers first.** `0xA200D0` with `a4=1` calls `sub_A1E8D0(obj,…)` before the
  paged path, so `GetObjectID` keeps returning the **old** id for any object present in the
  inline table. The mod's write appears to have no effect — the classic "I wrote it and nothing
  changed" symptom.
* **#3 still returns the old id_lo** as soon as #1 misses.
* **#4 is orphaned under the old key**: `FindById(newId)` returns 0, `FindById(oldId)` returns
  this object. Since the old id is unique to this object in this run, that is not a *wrong*
  object — it is a permanently unreachable-by-new-id object. Anything the engine addresses by
  the host's id will fail, and `0xA0BDE0(hostId)` would **create a second handle for the same
  id** pointing at nothing, i.e. two live containers that both claim `hostId`.
* **#5 desynchronises** `obj+4` from the table for authored (`hi != 0`) objects; the
  component-slot read `sub_A076A0` and the flags test `(v7 & 0x3FFFF) && (v7 & 0x10000000)`
  then disagree with the table.
* ids and the map keys are 32-bit-in-a-64-bit-container with `hi` as a namespace. Writing a
  host id whose `hi` differs from the local namespace moves the object to another map bucket
  entirely.

**Can a rebuild/insert be forced afterwards? No.** `0xA1F2F0` is the only register entry and it
refuses both directions:

```c
if ( HandleContainer_GetObjectByID(a3, SHIDWORD(a3)) ) return unlock;   /* id taken */
...
LODWORD(v7) = HandleContainer_ResolveObjectID(this, a2, 0, 0);
if ( v7 ) { if ( a5 ) { if ( v7 != a3 ) return unlock; ... } }          /* object already has an id */
```

There is no remove/rekey export: `sub_A5B4F0`-based maps are reached only through the
insert/read wrappers (`0xA1EAE0`, `0xA097D0`, `0xA1DC00`, `0xA076F0`), none of which take an
"old key". Forcing a rebuild would mean re-implementing the engine's map node surgery from the
mod, against a structure whose node layout is only partly reversed (`sub_A5B4F0` dispatches on
node tags `0x11/0x12/0x14` with 8-byte slots and bitmap pages — a tagged-node map, *not* a flat
array; exact node format `[UNPROVEN]`).

---

## 5. Alternative tag field — **none proven; do not use the obvious candidate**

* **Handle record (20 bytes): full.** Table in §2 — every byte has a writer at allocation.
  There is no spare dword; the stride is exactly `0x14`.
* **`entry+0x10` (id_hi) is *not* free**, although every local producer writes 0. It is read
  by `sub_A076A0` (returned as the high half), used as the outer map key in `sub_A1DC00` /
  `sub_A07560`, tested in the `0xA0BBF0` insert filter, and mirrored into `obj+4` by
  `0xA1DCF0`. Using it as a mod tag would re-bucket the object.
* **`obj+4` is full**: bits 0..17 = component/slot index (`& 0x3FFFF`), bit 28
  (`0x10000000`) = "registered", bits 18..31 = id_hi (`(a4 << 18) | (v4 & 0xFF03FFFF)`).
* **`Entity`/`ManagedObject` spare region: `[UNPROVEN]`.** A negative here requires a
  displacement read-sweep (`who reads [entity+0xNN]`) over the whole text, which the current
  MCP surface cannot express (`find(type:"code_ref")` is dead in this idb — rule 10b). No
  layout map in `ops/evidence/` records an unused entity field either
  (`entity-*.md`, `classes-vs-instances-2026-11-21.md`, `component-type-ranges.md`,
  `class-descriptor-sizes.md` searched for unused/spare/pad: no hit).

**And the field is not needed.** The engine's id is already a *stable, per-run-unique local
correlation key*; the mod's problem is only to know which local object corresponds to which
remote object. That mapping belongs in mod-owned memory, which is exactly what `g_mirror[]`
(`hostId -> proxy entity`) already does. `ShipMirror` is not avoiding the problem — it is
already doing the only correct thing.

---

## 6. Verdict

**(B) ids are map keys — do NOT rewrite; keep the side map.**

* **METHOD:** live Hex-Rays `decompile` + `disasm` + `xrefs_to` on `ref/ida/AC4BFSP.exe.i64`
  (imagebase `0x400000`), session `c95dfc57`. Every structure named above was read out of a
  body dumped in this session; nothing is inferred from a symbol name alone. Positive control
  for the xref API: `0xA1F160` → 58 code xrefs.
* **COVERED:** `0x9F0B50`, `0xA200D0`, `0xA0BBF0` (+ `a0bd30`–`a0bd43` instructions),
  `0xA0BB40`, `0xA0BA60`, `0xA0BDE0`, `0xA1C9A0`, `0xA1E8D0`, `0xA1EAE0`, `0xA1DCF0`,
  `0xA1E860`, `0xA097D0`, `0xA076A0`, `0xA076F0`, `0xA1DC00`, `0xA1EC40`, `0xA1F2F0`,
  `0xA1F160`, `0xA07560`, `0xA5B4F0`, `0x104EEB0`; both allocation branches of the writer;
  all four `GetObjectID` paths; all three by-id lookup paths.
* **NAMES (leads, not evidence):** `HandleContainer_GetObjectID`,
  `HandleContainer_ResolveObjectID`, `HandleContainer_MintID`,
  `HandleContainer_GetObjectByID` — pre-existing idb symbols.
* **NOT COVERED / skipped:** a global store-displacement sweep for `[reg+0Ch]` (stray writers
  outside the HandleContainer family); the internal node format of `sub_A5B4F0`'s map;
  `MP` binary (`AC4BFMP.exe.i64` was not opened — if MP replicates ids over the wire, its
  serialiser is the place to check how ids are remapped between peers, and that would be the
  strongest prior art for this design; **not examined here**).

---

## 7. The one experiment that would confirm it live

Static prediction, falsifiable, ~30 s, no gameplay needed:

1. **Control (before any write):** for the Jackdaw, collect four values — `GetObjectID`
   (`0x9F0B50`), the paged entry `+0x0C` reached via `obj+4 & 0x3FFFF`, `GetObjectByID(id)`
   (`0xA1F160`), and the pointer map value (`0xA1EC40`). All four must agree and be non-zero
   (this also settles `byte_27F4AC6`).
2. **Intervene:** write `0xDEADBEEF` into the paged entry `+0x0C` only.
3. **Re-read the same four.**

* **If (A) were true** (the id is a plain tag), `0x9F0B50` returns `0xDEADBEEF` immediately.
* **(B) predicts:** `0x9F0B50` still returns the **old** id (inline table wins),
  `GetObjectByID(oldId)` still resolves the ship, `GetObjectByID(0xDEADBEEF)` returns 0, and
  the paged entry reads back `0xDEADBEEF` — i.e. the field changed and the identity did not.
* **Restore** the original 8 bytes. Any divergence from these four lines falsifies the model
  in §4 and must be recorded before touching the design.

A second, cheaper confirmation that needs no write: resolve the authored id `0xA4655D10`
(`hi = 0xB`) from a naval object and check that `0xA0BDE0` returns the *same* object twice —
it is the engine's own `GetOrCreateHandle(id)`.
