# objectid-anatomy.md — what `m_ObjectID` actually is

**Question.** What are the bits of the 64-bit object id, is it stable enough to be the wire identity
for entity sync, and what does the handle → object resolver do with a stale id?

**Answer.** The id is **`[37:32] = 6-bit version field | [31:0] = 32-bit index`** — 38 meaningful
bits, no type bits. The index is *not* the object's slot; it is a value kept in an object-pointer →
index map, and on the other code path it is read out of the world object directory. There are
therefore **two id provenances in the same function**, one session-local (map counter) and one
apparently authored (directory record). That split decides the verdict at the end.

Corpus root: `C:\Users\Administrator\bf4_re\sp_src`. VAs from `// ==== FUN_... @ ... ====` headers.

---

## 0. Correction to the presumed call chain

> dispatch stated: `GetObjectID 0x9F0B50 → 0x9F0B10 → 0xA38120 → 0xA200D0`

That chain does not exist in the corpus. The `edges` table, read at full length:

```
FUN_009f0b50 -> FUN_00a200d0   part_00064.c:16367      <- direct, no intermediate
FUN_00a1f2f0 -> FUN_00a200d0   part_00066.c:15861
FUN_00a1f2f0 -> FUN_00a1f160   part_00066.c:15855
FUN_00a200d0 -> FUN_00a1ec40   part_00066.c:16756
FUN_00a20ea0 -> FUN_00a1ec40   part_00066.c:17559
```

`0x009F0B10` has **no edge to `0xA200D0`** (and none to `0xA38120`'s callees). Its body only calls
`0xA38120`, `0xA2B630`, `0x1426100`. `0x9F0B10` and `0x9F0B50` are two *different* accessors that
happen to be neighbours:

```c
// 0x009F0B50  part_00064.c:16362  — the id getter (thunk)
void FUN_009f0b50(void) { undefined4 in_ECX; FUN_00a200d0(in_ECX,0,1); return; }

// 0x009F0B10  part_00064.c:16348  — object wrapper get-or-create
undefined4 FUN_009f0b10(undefined4 param_1)
{
  uVar1 = FUN_00a38120(PTR_DAT_027f27c4,param_1);
  FUN_00a2b630();
  FUN_01426100(uVar1);
  return uVar1;
}
```

`0xA38120` (`part_00067.c:14768`) is **allocate-or-pass-through**, with no failing lookup at all:

```c
int FUN_00a38120(int param_1,int param_2)
{
  if (param_2 == 0) {
    uVar1 = *(undefined4 *)(param_1 + 0x18);            // class descriptor: instance size
    uVar2 = FUN_00a085b0(uVar1,*(byte *)(param_1 + 0x58) & 0x7f,DAT_04dd5ee0);  // allocator
    param_2 = FUN_004061f0(uVar1,1,uVar2);
    (**(code **)(param_1 + 0x30))(param_2);             // constructor via descriptor
  }
  return param_2;
}
```

So `0xA38120(desc, x)` = *"if `x` is null, construct one; otherwise hand `x` straight back"*. It can
never say "this id is dead". Keep that in mind for §3.

---

## 1. The composition

### 1a. The packer — `0xA1EC40` (`part_00066.c:15479`)

```c
ulonglong FUN_00a1ec40(int param_1)
{
  ...
  puVar1 = (undefined4 *)FUN_00a5b4f0(*in_ECX,param_1,0);   // map: object ptr -> record
  if (puVar1 != (undefined4 *)0x0) {
    return CONCAT44(*(int *)(param_1 + 4) >> 0x12,*puVar1) & 0x3fffffffff;
  }
  return 0;
}
```

Decomposed:

| Bits | Source | Meaning |
|---|---|---|
| `[31:0]` | `*puVar1` — the value stored in the map record for this object pointer | assigned 32-bit **index** |
| `[37:32]` | `(*(u32*)(obj + 4) >> 0x12)`, masked by `0x3fffffffff` | **6-bit version field** |
| `[63:38]` | cleared by the mask | unused |

`0x3fffffffff` is exactly `2^38-1`, so the mask is what proves the version field is 6 bits wide: a
`>> 0x12` of a `u32` yields 14 bits, and only the low 6 of those survive into the id.

### 1b. The field writer — `0xA1DCF0` (`part_00066.c:14506`)

The version field's width is confirmed independently by the code that *writes* it:

```c
      *(uint *)(param_1 + 4) = uVar1 & 0xff03ffff | param_3 << 0x12;
```

`0xff03ffff` preserves bits `[17:0]` and `[31:24]`; `param_3 << 18` fills bits `[23:18]` — **exactly 6
bits**. `param_3` is supplied by the registration path (`0xA1F2F0` → `0xA1DCF0`).

### 1c. The flags dword at `obj+4`

Every reader/writer above agrees on one bitfield layout in the dword at object offset `+0x04`:

| Bits | Mask | Meaning | Evidence |
|---|---|---|---|
| `[17:0]` | `0x0003ffff` | **object-directory slot serial, 1-based** (0 = none) | `0xA076A0`: `uVar2 = (*(uint *)(param_1 + 4) & 0x3ffff) - 1;` |
| `[23:18]` | `0x00fc0000` | **version** (6 bits), copied into id bits `[37:32]` | `0xA1DCF0`, `0xA1EC40` |
| `[27:24]` | `0x0f000000` | preserved, not touched by either function | mask `0xff03ffff` |
| `28` | `0x10000000` | **"has a persistent ObjectID"** | `0xA200D0` fast-path gate |
| `[31:29]` | `0xe0000000` | preserved | mask `0xff03ffff` |

There are **no type bits** in the id. Class/type information lives elsewhere (the class descriptors
passed to `0xA38120`); nothing in the id or in `obj+4` encodes an entity type.

### 1d. The "fast" path — `0xA200D0` (`part_00066.c:16728`), the real body of `GetObjectID`

```c
  if (param_3 != '\0') {
    puVar3 = (ulonglong *)FUN_00a1e8d0(param_1,0,0);          // (1) alias table
    if (puVar3 != (ulonglong *)0x0) { uVar4 = *puVar3; goto LAB_00a20119; }
    if (((*(uint *)(param_1 + 4) & 0x3ffff) != 0) &&
        ((*(uint *)(param_1 + 4) & 0x10000000) != 0)) {      // (2) has directory slot + flag
      uVar4 = FUN_00a076a0(param_1);
      goto LAB_00a20119;
    }
  }
  uVar4 = FUN_00a1ec40(param_1);                             // (3) session map
  if ((uVar4 == 0) && (param_2 != '\0')) {                   // (4) allocate on demand
    piVar1 = (int *)(in_ECX + 8);
    LOCK(); iVar2 = *piVar1; *piVar1 = *piVar1 + 1; UNLOCK();
    uVar4 = (ulonglong)(iVar2 + 1U);
    FUN_00a1f2f0(param_1,iVar2 + 1U,0,0,0);
  }
```

Four things to take away:

1. **There are two id provenances.** Path (2) reads an id out of the object directory;
   path (3) synthesises one from a pointer-keyed map. Both are returned by the *same* function.
2. **The runtime counter is at `registry + 8`**, incremented `LOCK`-ed, assigned as `iVar2 + 1`
   (1-based, monotone), and the version argument passed to registration is **`0`** on this path —
   i.e. runtime-assigned ids are `version = 0`.
3. `param_2` (2nd arg) = "may allocate", `param_3` (3rd arg) = "may use the persistent directory".
   `GetObjectID` (`0x9F0B50`) passes `(obj, 0, 1)` → *never allocates, prefers persistent*.
   The non-allocating pure variant is `0xA20EA0`, which calls `0xA1EC40` only.
4. `FUN_00a1f2f0` first tries `FUN_00a1f160(newIndex, version)` and **returns early if that id already
   resolves to an object** — so registration never overwrites a live id.

### 1e. The persistent path — `0xA076A0` (`part_00065.c:17578`)

```c
  uVar2 = (*(uint *)(param_1 + 4) & 0x3ffff) - 1;
  if (uVar2 != 0xffffffff) {
    iVar1 = *(int *)(*(int *)(in_ECX + 0x98) + (uVar2 >> 0xe) * 0xc);   // chunk, 0xE = 16384
    return CONCAT44(*(undefined4 *)(iVar1 + 0x10 + (uVar2 & 0x3fff) * 0x14),   // id_hi @+0x10
                    *(undefined4 *)(iVar1 + 0xc  + (uVar2 & 0x3fff) * 0x14));  // id_lo @+0xc
  }
  return 0;
```

So: the directory is a **chunked array** (chunk size 16384 = `>>0xe`, chunk descriptor stride `0xc`,
record stride `0x14` = 5 dwords) reached through `registry + 0x98`, and the record at
`+0xc/+0x10` holds a **64-bit value that is returned verbatim as the ObjectID**.

*Hypothesis (strong, unverified):* `rec[+0xc]` / `rec[+0x10]` are the **authored** ObjectID from the
cooked world data. Corroboration: the same module (`part_00067.c`) carries the runtime object-database
SQL `"SELECT ContainerID FROM ObjectDirTAB WHERE ObjectID = %llu;"` and
`"... WHERE ObjectID IN (SELECT TargetObject FROM CrossRefTAB ...)"` — i.e. this subsystem does have a
table-shaped object directory keyed by 64-bit `ObjectID`s. **Not verified:** the layout of the first
three dwords of the 0x14-byte record (they are not read by `0xA076A0`).

### 1f. Net encoding

```
 id (38 significant bits, stored in 64)
 ┌─────────────── 37..32 ───────────────┬──────────────── 31..0 ────────────────┐
 │ version (6)  = obj[4] >> 18          │ index (32)                              │
 │   persistent path: from directory    │   persistent path: directory rec[+0xc]  │
 │   runtime path   : param_3 (== 0)    │   runtime path   : registry[+8] counter │
 └──────────────────────────────────────┴─────────────────────────────────────────┘
```

---

## 2. Stability

### Statically answerable

**(i) Slot reuse cannot alias an id.** The id's low 32 bits are *not* the directory slot: the slot is
`obj+4[17:0]`, and the id index comes from a map value (`0xA1EC40` path) or from the directory record
(`0xA076A0` path). Two different objects that occupy the same slot serial therefore produce different
ids, provided the map/directory entry is rewritten. Evidence: `0xA1EC40` reads `*puVar1` from a map
keyed by the **object pointer**, not from the slot; `0xA076A0` translates slot → record → stored id.

**(ii) The runtime index is monotone within one registry instance.** `0xA200D0` only ever increments
`registry+8`; nothing in the read functions decrements it. So a freed runtime id is not handed to a
new object *within one registry lifetime*. Evidence: the `LOCK(); *piVar1 = *piVar1 + 1;` block plus
the absence of any store to `registry+8` elsewhere in `0xA1FC40`/`0xA20EA0`/`0xA076A0`/`0xA1DCF0`.

**(iii) Version is 0 for runtime ids and non-zero (hypothesis) for authored ids.** `0xA200D0` passes
`param_3 = 0`; the persistent path does not use the version field at all (it returns the directory's
own 64 bits). So the two provenances are distinguishable *by shape* only if authored ids happen to
carry a non-zero version — which we cannot assume.

### Needs a live probe

**(iv) Are ids stable across a level / world reload?** It depends on whether the registry object
(whose `+8` counter and `+0x98` directory chunk list live in it) survives the transition and whether
`DAT_027f4ac6` (the global "id system enabled" byte tested by `0xA200D0`, `0xA1F160`, `0xA20EA0` and
`0xA1F2F0`) is toggled. Probe: read `registry+8` and `registry+0x98` before and after a memory
transition; if `+8` resets, session-local ids restart and every id held by a peer becomes ambiguous.

**(v) Are ids stable across a respawn?** Static answer is conditional: same object → same id
(`0xA1F2F0` early-returns when `0xA1F160` already resolves); new object → new index. Which one the
respawn path does is not visible from these four functions.

**(vi) Does a freed object's map entry persist?** If `0xA1E8D0`'s alias table keeps an entry after
destruction, `0xA200D0`'s path (1) would hand back a stale id for a *reused object pointer* — the one
way slot reuse could alias. Probe: destroy + recreate at the same address and compare.

---

## 3. Handle → object resolution, and its failure mode

### The resolver with a failure path: `0xA1F160` (`part_00066.c:15768`)

```c
int FUN_00a1f160(int param_1,int param_2)      // (id_lo, id_hi)
{
  if ((param_1 != 0) || (param_2 != 0)) {
    if (DAT_027f4ac6 != '\0') {
      iVar1 = FUN_00a1e8d0(0,param_1,param_2);
      if (iVar1 != 0) { iVar1 = *(int *)(iVar1 + 8); return iVar1; }   // (a) alias table -> object
      iVar1 = FUN_00a076f0(param_1,param_2);                          // (b) directory lookup
      if (iVar1 != 0) return iVar1;
      iVar1 = FUN_00a1dc00(param_1,param_2);                          // (c) map lookup
      return iVar1;
    }
  }
  return 0;
}
```

**Failure mode: it returns `0` (null) — a clean, testable miss.** Three ordered strategies, each of
which can miss independently. This is the function an entity-sync layer must use to reject a stale id;
`0x9F0B10`/`0xA38120` cannot do that job (§0).

Note the reverse table `0xA1E8D0` (`part_00066.c`, called as `(table, lo, hi)`): it linear-searches a
record array (`count` at `table+0x16`, base at `table+0x10`, **stride 4 dwords**) matching either
`rec[2] == objectPtr` or `rec[0] == lo && rec[1] == hi`, and `0xA1F160` takes `rec[+8]` as the object.
`0xA200D0` calls it with `(0,0)` and takes `*rec` instead — **the same table is indexed two ways with
opposite field roles.** That inconsistency is unresolved; do not build on `0xA1E8D0`'s layout without a
probe.

### The wrapper that cannot fail: `0x9F0B10` / `0xA38120`

`0x9F0B10(id)` → `0xA38120(classDescriptor, id)` → *if `id == 0`, construct; else return `id`
unchanged* → `0xA2B630()` → `0x1426100(wrapper)`. Consequences:

* a **stale id never returns null**; you get a wrapper object for a dead id;
* a **zero id silently becomes a fresh object**, so "not found" is indistinguishable from "create me
  one";
* therefore `0x9F0B10` is a *rehydration* primitive (matching `00-targets/entity-identity.md`'s reading
  "the canonical resolver"), not a validity check.

---

## 4. Verdict

**`m_ObjectID` is suitable as a wire identity only for the persistent (authored) ids; runtime ids are
session-scoped and require a mapping layer. Plan for the mapping layer regardless.**

Why:

1. **The encoding is fine for the wire.** 38 bits, no type bits, unambiguous split
   (`version:index`), and it already round-trips through the save file — `MissionConditionSaveData`
   elements are serialised by `0xA51910`, which calls `GetObjectID` (`0x9F0B50`) at
   `part_00066.c:17516`. The engine's own persistence format *is* an ObjectID-keyed format, so an
   ObjectID-keyed protocol is native rather than bolted on.

2. **But a runtime id is an allocation order, not an identity.** `0xA200D0`'s path (3) hands out
   `registry[+8]++`, and `0xA1EC40` stores it in a pointer-keyed map. Two clients that stream
   geometry and spawn AI in different orders will assign the same index to different objects and
   different indices to the same object. Only the directory path (`0xA076A0`, gated on
   `obj+4 & 0x10000000`) reads an id that could be *authored* — and even that is a hypothesis until
   someone compares `GetObjectID` for the same world entity on two machines.

3. **Nothing rejects staleness at the level where replication happens.** `0x9F0B10` is a
   construct-or-passthrough (§3), so a peer applying "move object 0x0001_0000_1234" to a dead id gets a
   *live empty wrapper*, not an error. The only function with a real miss is `0xA1F160`, and it is the
   *reverse* direction (id → object), which is exactly what an apply-side needs — so the apply path
   must call `0xA1F160` itself and translate `0` into "drop + request resync".

### Recommended shape (Hypothesis)

* **Session table.** On first sight of a replicated object, allocate a wire id
  `(u16 kind | u16 generation | u32 local index)` and keep `wire → m_ObjectID` **per client**.
  Generation increments on re-registration, which is what makes tombstones work.
* **Tombstones.** On despawn, keep `{wire id, last seen m_ObjectID, frame}` for N frames and answer
  late updates with "gone". This is mandatory because `0xA1F160` returns `0` (a *success* signal, not
  an error) and `0x9F0B10` would happily resurrect.
* **Reuse `m_ObjectID` verbatim only after (iv) and (v) are answered.** If world reloads keep the
  registry counter monotone and the directory path is authored, `m_ObjectID` alone can serve as the
  wire id with tombstones and no table.

### Single decisive experiment

Read `GetObjectID` (`0x9F0B50`) for the *same* NPC on two clients in the same mission, then reload the
memory and read it again. Three outcomes:
* equal + unchanged across reload → wire id can be raw `m_ObjectID`;
* equal but changes on reload → still usable, but must be re-keyed per level load;
* unequal → mapping layer is mandatory (the expected result, given path 3).

---

## Static pass — 2026-10-27

Static only, no game launch. IDB `AC4BFSP.exe.i64`, imagebase `0x400000`, session `4f76b23d`, saved after
commenting. (Note: the IDB was **not** open at start — `idb_list` returned `count: 0`; the existing `.i64`
was opened, not re-imported.)

Every claim below cites an address and the instruction at it. Anything I could not close is marked
**UNRESOLVED** with what would close it.

**Process note (not an engine fact), 2026-10-27.** Three of our documents disagreed about this id: `resolver-signatures.md` said `0x9F0B50` returns the low 32 bits only, `hook-gating-and-identity-audit.md` said the id is stored in the container and not obtained from a call, and `COOP-MASTER-PLAN.md` said it comes "via GetObjectID". All three were partly right; no two were fully right. The binary settled it: the accessor returns a full u64 in **EDX:EAX** *and* the storage is the container/table — an accessor and a storage location are not in competition.
The lesson, plainly: a decompiler prototype (`int`) was treated as evidence about the calling convention for days, and then a human correction made from documents rather than disassembly propagated the same error into `COOP-MASTER-PLAN.md`.
Rule to apply next time: when two documents disagree about a return width, disassemble the epilogue. Nothing else settles it.

### T1 — Container layout (pinned)

The container has **no symbol** in the binary. It is reached from a global, not from the entity:

```
container  = byte_4DD5FA0                       ; fixed global
dirArray   = *(u32*)(0x4DD5FA0 + 0x98)           ; a076b4: mov ecx,[ecx+98h]
pageBase   = *(u32*)(dirArray + page*12)         ; a076c0: lea esi,[edx+edx*2]  (=page*3)
                                                 ; a076c3: mov ecx,[ecx+esi*4]  (x4 => 12 B)
entry      = *(u64*)(pageBase + slot*20 + 0xC)   ; a076cb: lea edx,[eax+eax*4]  (=slot*5)
                                                 ; a076ce: mov eax,[ecx+edx*4+0Ch]  (+0xC, lo)
                                                 ; a076d2: mov edx,[ecx+edx*4+10h]  (+0x10, hi)
```

| property | value | proof |
|---|---|---|
| handle field | `u32` at `obj+4`, **low 18 bits** | `a076a6 mov eax,[eax+4]` · `a076a9 and eax,3FFFFh` |
| handle encoding | **1-based**, `page = (h-1)>>14`, `slot = (h-1)&0x3FFF` | `a076ae dec eax` · `a076bc shr edx,0Eh` · `a076c6 and eax,3FFFh` |
| null handle | `h == 0` → returns 0 immediately | `a076af cmp eax,-1` · `a076b2 jz loc_A076DB` · `a076db xor eax,eax` |
| page-directory stride | **12 bytes** (3 dwords) | `a076c0 lea esi,[edx+edx*2]` then `a076c3 [ecx+esi*4]` |
| slots per page | **0x4000 = 16,384** | `a076c6 and eax,3FFFh` |
| max pages | **16** (handle space is exactly 18 bits) | `a076a9 and eax,3FFFFh` |
| **entry stride** | **20 bytes (0x14)** | `a076cb lea edx,[eax+eax*4]` (=slot×5) · `a076ce [ecx+edx*4+0Ch]` (×4 ⇒ 20) |
| **id offset in entry** | **+0xC, 64-bit** (lo @+0xC, hi @+0x10) | `a076ce` / `a076d2`; both halves live in `edx:eax` at `a076d8 retn 4` |
| count / capacity field | **NONE in the container** | no bound check on `slot` beyond the 0x3FFF mask |

**Stride is 20. The audit doc's 20-byte / `+12` claim is CONFIRMED** (`hook-gating-and-identity-audit.md:165,184,277`
and `entity-identity.md:8-9` stand). What changes is the *shape*: it is a **two-level paged table**
(16 pages × 16,384 slots), not a flat array, and the id is a **genuine contiguous `u64`** — the reader loads
both halves (`a076ce`+`a076d2`) and returns them in `edx:eax`.

Safe enumeration loop (no count field exists): `for page in 0..15`, **skip if `dirArray[page*3] == 0`**
(pages are lazily allocated; nothing guarantees contiguity), then `for slot in 0..0x3FFF`. Bound = 262,143
handles total.

The **registry** that GetObjectID consults is a *different* global, `0x4DD9824`:

| registry field | meaning | proof |
|---|---|---|
| `+0x04` | pointer→id map root | `0xA1EC40`: `sub_A5B4F0(*this, a2, 0)`; `a20153 lea ecx,[esi+4]` |
| `+0x08` | **monotonic id counter** | `a2016b lea edx,[ecx+8]` · `a20173 lock xadd [edx],esi` |
| `+0x10` | inline record array base | `0xA1E8D0`: `*(u32*)(this+16)` |
| `+0x16` | `u16` record count | `0xA1E8D0`: `*(u16*)(this+22)`; stride 16 B (`v8 += 4` dwords) |

### T2 — Writers and readers of the id

**Writer classification — 5 sites located, 4 classified (80%):**

| # | site | instruction | class |
|---|---|---|---|
| 1 | `0xA20173` | `lock xadd [edx], esi` (edx=`ecx+8`, ecx=registry `0x4DD9824`) | **(b) monotonic counter** |
| 2 | `0xA1DCF0` | `*(u32*)sub_A61E10(this,a2,0) = a3` (id_lo → ptr→id map) | (a) copy-from-source |
| 3 | `0xA1DCF0` | CAS `obj+4 ← (id_hi<<18) \| (v4 & 0xFF03FFFF)` | (a) copy (packs id_hi[13:0] into obj+4 bits 18–31) |
| 4 | `0xA1EAE0` | `*(u32*)sub_A61E10(v7,a2,0) = a4` (id_lo → id→obj map) | (a) copy-from-source |
| 5 | paged `entry+0xC` / `+0x10` | — | **CLOSED 2026-10-27** — see `### Writer #5 - the paged-table populator` (non-zero stored verbatim; zero minted `0xF0000001+n`) |

Counts: **1 counter (25% of located id-stores), 3 copy-from-source (75%), 0 hash-of-name/path (0%)**, 1 unresolved.

Not an id writer but easy to confuse with one: `0xA1F2F0` @`0xa1f376` CAS `v8 | 0x10000000` on `obj+4`
writes the *flag*, not the id.

> **Strongest single piece of evidence for authored-vs-runtime: `0xA20173 lock xadd [edx], esi`.**
> It is the **only place a new id value is minted**, and it is an atomic increment of `[0x4DD9824+8]`.
> There is no multiply, no rotate, no table-driven hash anywhere on the mint path — the value is a counter
> residue, not derived from a name, path, or GUID. `sub_A200D0` is the only caller.

**Readers:**

* `0xA076A0` (paged table) — **exactly one caller**: `sub_A200D0` @`0xa20147` (`xrefs_to` count = 1).
* `0xA1EC40` — ptr→id map read (`a20153 lea ecx,[esi+4]`, then `*(u32*)v2`).
* `0xA1E8D0` — registry inline 16-byte-record table scan (matches on `obj`).
* `0xA1F160` — id → object **existence** lookup (the only real miss path; returns `0`).
* `0xA1EAE0` — builds an id-keyed map, so the id **is** used as a hash key internally (`sub_A5B4F0`).
* Save-game: §5 line 283 above claims `0xA51910` serialises `MissionConditionSaveData` via `GetObjectID`.
  **Not re-verified in this pass** — treat as doc-sourced, not confirmed here.

**Reuse after destroy.** No decrement and no reset of the counter was found.
`xrefs_to 0x4DD982C` returns **1 data xref (`0x1E323C1`) and zero code writes** — the `xadd` reaches it as
`ecx+8`, so it produces no xref. Within a process the mint path is strictly monotone ⇒ ids are not recycled.
Two caveats, both **UNRESOLVED**: (i) whether a level/streaming unload resets `[0x4DD982C]` (would need a
watchpoint in game, which this static pass cannot do); (ii) the handle in `obj+4` shares the dword with
`id_hi[13:0]`, so a freed-and-reused handle keeps a stale `id_hi` until `sub_A1DCF0` rewrites bits 18–31 —
a recycled handle can briefly pair a new slot with an old high half.

### T3 — The `0xA076A0` directory path

* **Returns the same u64 as the container id** — literally `entry+0xC`/`+0x10` (`a076ce`/`a076d2`). It is not
  a different id space.
* **The gate is two conditions, not one** (`sub_A200D0`):
  `a20133 test eax,3FFFFh` → handle must be non-zero, **and**
  `a2013a test eax,10000000h` → flag must be set.
  Only then `a20147 call sub_A076A0` with `ecx = byte_4DD5FA0`.
* **`0x10000000` does not mean "authored".** It is set by the engine's own registration path:
  `0xA1F2F0` @`0xa1f376` CAS `v8 | 0x10000000`, executed *after* an id is minted or supplied. Every object
  that owns an id carries it.

**Verdict:** the doc's reading of the gate as "authored/persistent world entity" (`objectid-anatomy.md:171-175,
287-292`) is **NOT supported**. The gate selects *"has a non-zero 18-bit handle **and** has a registered id"*.
The extra `0x3FFFF` condition (omitted in the doc) is the one that actually separates handle-bearing streamed
objects from pointer-only runtime objects.

Whether the **value** stored at `entry+0xC` is authored (identical on two machines) is **UNRESOLVED**
— **DONE 2026-10-27, see `### Writer #5 - the paged-table populator` below**. It would
be closed by locating writer #5 (the page allocator — the populator of `entry+0xC`) and tracing its source, or
by reading `entry+0xC` for a known world object in two independent processes.

### T4 — Verified read recipe

**Option A — call the engine (preferred; no index recovery needed):**

```
u64 id = GetObjectID64(entity);
// 0x9F0B50: entity in ECX; returns u64 in EDX:EAX; no stack args (`retn`).
//   typedef unsigned __int64 (__fastcall *Fn)(void* entity);
// 9f0b50: push 1 / push 0 / push ecx / mov ecx,offset unk_4DD9824 / call sub_A200D0
```

**`0x9F0B50` IS a u64 source.** Its IDA prototype is `int`, and `sub_A200D0` is declared `signed __int32` —
but `sub_A200D0` never truncates: every return path sets `edx:eax` (`a20123 mov edx,edi`, `a2014e mov edi,edx`,
`a2015b mov edi,edx`) and the thunk `0x9F0B50` does not touch `edx`. Declared as `unsigned __int64`, the high
half survives. **Correction to `resolver-signatures.md:393`.**

**Option B — inline, branch 2 only (every step on `Entity*`, no container enumeration needed):**

```
u32 h = *(u32*)((char*)entity + 4);          // a076a6  mov eax,[eax+4]
if ((h & 0x3FFFF) && (h & 0x10000000)) {     // a20133 / a2013a
    u32 i    = (h & 0x3FFFF) - 1;            // a076a9, a076ae
    u32 dir  = *(u32*)(0x4DD5FA0 + 0x98);    // a076b4
    u32 page = i >> 14;                      // a076bc
    u32 slot = i & 0x3FFF;                   // a076c6
    u32 base = *(u32*)(dir + page*12);       // a076c0/a076c3
    u64 id   = *(u64*)(base + slot*20 + 0xC);// a076cb/a076ce/a076d2
}
```

**The index is recoverable from the entity pointer** (bits 0–17 of `entity+4`). We do **not** need to enumerate
the container and match by pointer. `Entity*` is the only input.

Full branch order in `sub_A200D0` (this is why a single call can return ids from three different stores):

```
1  registry inline table (0xA1E8D0)         -> u64, return
2  paged handle table (0xA076A0)            -> u64, return   [needs handle && 0x10000000]
3  ptr->id map        (0xA1EC40 @this+4)    -> u64, return
4  lazy mint: lock xadd [this+8]  + register via 0xA1F2F0
```

### T5 — Verdict — **PREDICTION ONLY, not verified**

This is a static **prediction**. It cannot decide the experiment; only the two-client live read can.

The code makes a **mixed** result most likely, and it is *not* the flat "path 3 ⇒ unequal" the doc expected:

* Objects that arrive with a non-zero 18-bit handle and a pre-registered id take **branch 2** and read a
  `u64` out of the paged table — stability depends entirely on UNRESOLVED writer #5 (**CLOSED 2026-10-27: the table is filled both from parsed data and from the minted band — see Writer #5 below**). If that table is filled
  from level data, these ids are **equal across clients (outcome 1 or 2)**.
* Objects without a handle (lazily minted crowd/AI) take **branch 4** → `lock xadd` ⇒ **outcome 3 (unequal)**.
* Nothing in the branch order makes the authored table authoritative for the *whole* world; branch 1 (the
  registry's inline 16-record table) can also shadow it.

Since guards/NPCs are streamed in client-dependent order and a given entity's branch is not knowable without
evaluating it, **a mapping layer remains the safe design** — but it must be built per-branch, not as a blanket
translation, and branch 2 may make it unnecessary for static world props.

**Live-test recipe (exact expressions).** On **each** client, for the same NPC, log:

```
u32  h      = *(u32*)(entity + 4);
u64  id     = GetObjectID64(entity);                       // 0x9F0B50, u64
int  branch = ((h & 0x3FFFF) && (h & 0x10000000)) ? 2 : 4; // which store served it
// log: (mission_id, entity_ptr, h, id, branch, frame, save_slot)
```

* **Pass (outcome 1):** for the same NPC, `id` and `h` are **equal** on both clients, and `id` is unchanged
  after a save + reload.
* **Pass (outcome 2):** `id` equal across clients but **changes on reload** → usable, must be re-keyed per
  level load.
* **Fail (outcome 3):** `id` differs across clients for the same NPC → mapping layer mandatory.
* Record `branch` with every sample: samples with `branch=4` differing while `branch=2` agree confirms the
  mixed prediction. Compare `h` too — **equal `h` with unequal `id`** would mean the paged table itself is
  repopulated per process, which is the one result that would kill the authored hypothesis outright.

### What this pass corrects

1. `0x9F0B50` **is** a `u64` source (returns `edx:eax`); the `int` prototype is what truncates.
   (`resolver-signatures.md:393`).
2. The `0xA076A0` gate is `obj+4 & 0x3FFFF` **and** `obj+4 & 0x10000000`; the second bit is set by the
   registry itself and therefore does **not** mark authored data. (`objectid-anatomy.md:171-175,287-292`).
3. The container is a **two-level paged** structure (12-byte page descriptors, 0x4000 slots/page, 16 pages).
   Stride 20 and id at `+0xC` are confirmed; there is **no count field**.
4. The id is stored **split** on the map path: `id_lo` in the ptr→id map, `id_hi[13:0]` packed into
   `obj+4` bits 18–31 (`0xA1DCF0` CAS) — it is contiguous (`u64`) only in the paged table.

### UNRESOLVED

* **Writer #5 — CLOSED 2026-10-27** (see the subsection of that name): what populates paged `entry+0xC/+0x10`, and from what source. *Closes with:* the page
  allocator function (likely inlined; text search in this IDB is unreliable — it missed
  `and eax,3FFFFh` at `0xA076A9` that I had disassembled by hand), or a two-process read of `entry+0xC`.
* Whether `[0x4DD982C]` is reset on level/streaming unload. *Closes with:* in-game write watchpoint.
* Whether `0xA51910` really serialises ids into the save (doc-sourced only here).
* Fields 2 and 3 of the 12-byte page descriptor (only offset 0 was read). *Closes with:* the page allocator.
* `sub_A1E8D0`'s record semantics (`+0x10` array, `+0x16` count, 16-byte records) — what the 4 dwords mean.
  Branch 1 depends on it.

### Writer #5 — the paged-table populator

Static only, IDA session `4f76b23d` (`idb_save` done). Every claim below is an instruction I disassembled this
pass; predictions are labelled.

**The container is `::Engine::HandleManager::HandleContainer`** — `sub_A0BBF0` pushes the literal
`aEngineHandlema` = `"::Engine::HandleManager::HandleContaine..."` at `0xA0BC13`. `ecx` = `byte_4DD5FA0`
(verified at the only real caller: `406c49 mov ecx, offset byte_4DD5FA0`).

#### T1 — page allocator and what descriptor fields 1–2 are

Container fields, all confirmed by instructions:

| off | meaning | evidence |
|---|---|---|
| `+0x98` | pointer to 12-byte descriptor array | read `a076b4 mov ecx,[ecx+98h]`, `a07513`, `a075a1`, `a0bcc8`; address taken `a0bcf6 lea ecx,[esi+98h]` |
| `+0x9C` | u32 flag word (bit14 gates "destroy page range", bit15 gates "free the array") | `a0afcd mov eax,[esi+9Ch]; shr eax,0Eh; not al; test al,1` and `a0b002 shr eax,0Fh` — both inside the destructor `sub_A0AF90` |
| `+0x9E` | **u16 live page count** | `a07504 movzx ebx, word [ecx+9Eh]`, `a07643`, `a0bcc1`, `a0bcec` |

Descriptor, 12 bytes, all three fields now known:

| off | meaning | evidence |
|---|---|---|
| `+0` | page base pointer | `a088a3 mov [edi],eax` (eax = alloc), read back `a076c3 mov ecx,[ecx+esi*4]`, `a0bd50 mov edx,[ecx]` |
| `+4` | slot count, always `0x4000` | `a088e9 mov [edi+4],ebx`; ebx = the `0x4000` pushed at `a0bd17 push 4000h` |
| `+8` | **intra-page free-list head index**, `-1` = page full | `a088ec mov dword [edi+8],0`; scan `a0bcd8 cmp dword [ecx+8],0FFFFFFFFh`; consume `a0bd4d mov eax,[ecx+8]`, `a0bd50 mov edx,[ecx]`, `a0bd58 mov edx,[eax+4]`, `a0bd6b mov [ecx+8],edx`; push back `a0bd46 mov [esi+8],ecx` (ecx = taken entry's `+4`) |

Field 2 is **not** an id range and **not** an authorship/ownership tag — it is a slot index into the page's
singly-linked free list. Field 1 is a count, never anything else.

**The page allocation is exactly 0x50000 bytes**, inside `sub_A08810(desc, count)`:

```
a08834 mov ebx,[ebp+arg_0]        ; count = 0x4000
a08837 lea esi,[ebx+ebx*4]        ; 5*count
a0883a add esi,esi                ; 10*count
a0883c add esi,esi                ; 20*count = 0x4000*0x14 = 0x50000
a08893 call sub_4061F0            ; alloc(size, 1, tag)
a088a3 mov [edi],eax              ; desc[0] = base
a088a5 call _memset               ; page zeroed
a088c2 or  dword [eax+ecx+8], 4000000h   ; entry+8 pre-alloc flag
a088d4 mov [eax+ecx+4],edx        ; entry+4 = next free index
a088da mov dword [eax+ecx+4],-1   ; last entry terminates the list
a088e9 mov [edi+4],ebx            ; desc[1] = count
a088ec mov dword [edi+8],0        ; desc[2] = free head = 0
```

**Descriptor writer census: 2 functions, 3 store groups.**
1. `sub_A08810` at `a088a3`/`a088e9`/`a088ec` — writes all three fields for a brand-new page. Sole caller:
   `sub_A0BBF0 a0bd1e`.
2. `sub_A0BBF0` at `a0bd46` and `a0bd6b` — writes field 2 only (free-list head maintenance).

No instruction anywhere in `0xA07500–0xA0BE00` stores to `[reg+98h]`; the array itself only moves through the
vector helpers `sub_A0A8B0` (grow, `a0bcf6`/`a0bcfc`) and `sub_A07AD0` (destroy range, `a0aff7`), plus the
free at `a0b030` in the destructor.

Entry layout (20 B) as written by the allocator + inserter: `+0` unused, `+4` free-list link (then bumped as a
refcount by `sub_A0BDE0 a0be2c lea edx,[edi+4]; lock xadd`), `+8` pre-alloc `0x4000000` flag (then bumped as a
second counter by `sub_A0BE50 a0be9c lea edx,[edi+8]; lock xadd`), `+0xC` id_lo, `+0x10` id_hi.

#### T2 — every writer of `entry+0xC` / `entry+0x10`

**One logical writer, one function: `sub_A0BBF0`.** Four store instructions, two control paths, one source.

| # | addr | instruction | value produced by | class |
|---|---|---|---|---|
| W1 | `0xA0BD40` | `mov [eax+0Ch], edi` | `a0bc23 mov [ebp+var_C],ecx` (arg_0 lo) → `a0bca7 mov edi,[ebp+var_C]`; **or** `a0bcbd mov edi,eax` from `sub_A1C9A0` | **(b) copied from caller** / (c) minted when caller passed 0 |
| W2 | `0xA0BD43` | `mov [eax+10h], ebx` | `a0bcaa mov ebx,[ebp+var_C+4]` (arg_0 hi); **or** `a0bcbf mov ebx,edx` from `sub_A1C9A0` (always 0) | same |
| W3 | `0xA0BD65` | `mov [eax+0Ch], edi` | identical, free-slot-reuse branch (`a0bd4d` entry) | same |
| W4 | `0xA0BD68` | `mov [eax+10h], ebx` | identical | same |

The fork is `a0bcad mov ecx,edi; a0bcaf or ecx,ebx; a0bcb1 jnz loc_A0BCC1` — **non-zero id is stored verbatim**
(no registry lookup, no record copy, no arithmetic); **zero id goes to `a0bcb8 call sub_A1C9A0`**, which is
`a1c9a0 add ecx,8; a1c9a3 mov eax,1; a1c9a8 lock xadd [ecx],eax; a1c9ac inc eax; a1c9ad xor edx,edx` with
`ecx = &unk_4DD9824` (`a0bcb3`) — i.e. **class (c), minted from `0x4DD982C`**. There is **no (b)-from-registry**
or (a)-from-stream writer at all inside the table code: the table's id always arrives as a function argument.

`sub_A0BBF0` has exactly **two callers**, both 0x6C-byte pass-through wrappers that only choose which entry
counter to bump:

* `sub_A0BDE0` — `a0be25 call sub_A0BBF0`, then `a0be34 lock xadd [entry+4]`, counts `dword_4DD5F90`. 100+ callers.
* `sub_A0BE50` — `a0be95 call sub_A0BBF0`, then `a0bea4 lock xadd [entry+8]`, counts `dword_4DD5F94`. 100+ callers.

Both bail out without inserting (returning the sentinel `&dword_4DD5F8C`) when `id==0 && owner==0`
(`a0bde9 or eax,[arg_0+4]; a0bdef jnz` / `a0bdf1 cmp [arg_8],eax; a0bdf4 jnz`).

**Class (a) is now proven on a concrete caller — the id comes out of a data file.** `sub_406AE0`:

```
406aef  "_patch" via off_1E3E3B8, path built with "%s%s" (aSS), opened 406b32 sub_A3F020 / 406b05 sub_A3EF40
406b4f  mov eax,[ecx]                       ; record count from the parsed container (var_2DC)
406b6c  mov edi,[ecx+eax+8]                 ; u64 field A of the record
406b70  mov eax,[ecx+eax+0Ch]               ; u64 field B of the record
406b77  cmp edi,10h / 406b7c test eax,eax   ; (0x10,0) pairs skipped
406bda  mov [ecx+eax*8],edi
406be6  mov [edx+eax*8+4],ecx               ; staged as an 8-byte pair in a local array
406c40  mov ecx,[esi+4] ; 406c43 mov eax,[esi] ; 406c45 push 0 ; 406c47 push ecx ; 406c48 push eax
406c49  mov ecx, offset byte_4DD5FA0
406c4e  call sub_A0BE50                     ; <- the file's u64 is inserted verbatim
```

So one entire population of the paged table is **authored/loaded (a)**: value read from a parsed file, staged
on the stack, pushed as the `u64` argument, stored at `a0bd65`/`a0bd68` unchanged.

#### T3 — registration does **not** populate the paged table

`sub_A1F2F0` in full (`a1f2f0`–`a1f3d0`), call-by-call: `a1f2fb sub_D587F0` (lock on `unk_4DD601C`),
`a1f30a sub_A1F160` (existing-id lookup), `a1f360–a1f376` CAS `obj+4 |= 0x10000000` (`a1f365 or esi,10000000h;
a1f370 lock cmpxchg [edi],esi`), `a1f38c sub_A1EAE0` (id→obj), `a1f39a sub_A1DCF0` (id_lo→map, id_hi→obj+4),
`a1f397 lea ecx,[ebx+4]` = registry+4 (the ptr→id map), `a1f3b4 sub_A1F160` + `a1f3b9 add esi,10000000h;
a1f3c4 adc edi,-1` on the failure return.

**No reference to `byte_4DD5FA0`, `+0x98` or `+0x9E` appears anywhere in it.** Registration writes only the
`0x10000000` flag, the id→obj map, the ptr→id map and the `obj+4` hi split. The paged table is written **only**
by `sub_A0BBF0`, reached from `sub_A0BDE0`/`sub_A0BE50` — a different subsystem (`HandleManager`), not the
`ObjectId` registry.

`sub_A1DCF0` what it really writes:

```
a1dcf9 mov esi,[ebp+arg_8]        ; id_hi
a1dd00 shl esi,12h                ; id_hi << 18
a1dd03 mov ecx,[edx+4]            ; obj+4
a1dd08 and edi,0FF03FFFFh         ; keep bits 0-17 and 24-31, clear 18-23
a1dd0e or  edi,esi
a1dd15 lock cmpxchg [ebx],edi     ; obj+4 = (id_hi<<18) | (obj+4 & 0xFF03FFFF)
a1dd32 call sub_A61E10            ; get map slot (ecx = registry+4)
a1dd37 mov ecx,[ebp+arg_4]        ; id_lo
a1dd3c mov [eax],ecx              ; *slot = id_lo
```

**Verdict on the existing comment: mechanism verified, consequence corrected.** The AND is
`0xFF03FFFF`, so bits 0–17 (the handle) are **preserved across the store** — the handle
`obj+4 & 0x3FFFF` is *not* clobbered and our extraction is safe. The OR is *not* masked to 6 bits, though:
`id_hi<<18` also ORs into bits 24–31, so `0x10000000` is never *cleared* by this path but **could be OR-set** by
`id_hi` bit 10. Every producer observed this pass passes `id_hi = 0` (`sub_A1C9A0 a1c9ad xor edx,edx`; the file
path's pair is `(lo,hi)` with hi read but never used above 18 bits), so in practice bits 18–31 remain flag bits.
*Prediction, not verified:* a non-zero `id_hi` ≥ `0x400` would corrupt `obj+4` bits 24–31.

#### T4 — save path and the counter

**(a) Save path — `0xA51910` serialises the id, not the registry record.** It is a "write one object into the
stream" routine (emits the literal `"Value"` at `a51962`). It does not read the table itself; it asks the
resolver:

```
a519d6 call sub_A1D0D0        ; *ecx -> vtable+0x14 -> +0x14  (object-side id getter)
a519d1/a519d6 ...
a51a0f mov ecx,ebx ; a51a11 call sub_A48080   ; sub_A48080: a480d1 call sub_A200D0 with ecx=&unk_4DD9824
a51a16 mov [ebp+var_1C],eax
a51a19 mov [ebp+var_1C+4],edx ; <- the u64 id
a51a34..a51a41 push edx / push eax / ...      ; pushed into the field writer's varargs
```

`sub_A48080` is `GetObjectIdForWrite`: `a480cb push esi; a480cc mov ecx,offset unk_4DD9824; a480d1 call
sub_A200D0` — i.e. **the full resolver**, path 2 included, so whatever the paged table holds is what gets
written out. That upgrades "an id survives a save" from doc-sourced to instruction-level for this routine; it
does **not** prove the load side re-inserts it into the paged table (that would need the matching reader).

**(b) Counter — the earlier census is confirmed literally and refuted in meaning.** `xrefs_to 0x4DD982C`
returns exactly **1 xref, 0 code xrefs**, at `0x1E323C1`, typed `data` only because no function is defined
there. It is an instruction:

```
.text:01E323C1   mov     dword_4DD982C, 0F0000000h
```

That is a **store and an initialiser/reset to `0xF0000000`, not to 0**. Two indirect increments exist and are
invisible to xrefs: `0xA1C9A8 lock xadd [ecx]` with `ecx = &unk_4DD9824+8` (`a1c9a0 add ecx,8`), and `0xA20173`
(path 4 of the resolver). Consequence, corroborated by `sub_A0BBF0` itself:

```
a0bd81 mov eax,edi ; a0bd83 add eax,10000000h   ; id - 0xF0000000
a0bd88 mov ecx,ebx ; a0bd8a adc ecx,0FFFFFFFFh  ; borrow
a0bd90 jnz ...     ; a0bd92 cmp eax,7FFFFFFh ; a0bd97 jbe
a0bda6 add ecx,0A4h ; a0bdac call sub_A097D0    ; only these ids also go to the registry record array
```

i.e. the insert path treats **[0xF0000000, 0xF8000000) as the minted band** and only registers those into
`this+0xA4`. **Minted ids start at `0xF0000001`** and are allocation-ordered; anything below `0xF0000000` came
from a caller, i.e. from data.

#### T5 — Verdict: **MIXED, cleanly discriminated by range** (static evidence, plus one prediction)

**Static evidence (verified instructions):**

* The paged table never invents an id unless the caller passes `0` (`a0bcad`–`a0bcb8`). It stores caller values
  verbatim at `0xA0BD40`/`a0bd43` (new page) and `0xA0BD65`/`a0bd68` (recycled slot).
* At least one population is **AUTHORED**: `0x406C40`–`0x406C4E` inserts a `u64` pair read out of a parsed data
  file into `byte_4DD5FA0` via `sub_A0BE50`. Those ids can match across clients by construction.
* A second population is **MINTED**: any object inserted with `id == 0` gets `0xF0000001+n` from the counter at
  `0x4DD982C` (`sub_A1C9A0`), which is allocation order and cannot match across clients.
* Registration (`sub_A1F2F0`) is orthogonal to both: it never touches the table, so `obj+4 & 0x10000000` still
  means only "id known", never "authored".

**Prediction (not yet tested):** on the wire, `id >= 0xF0000000` ⇒ minted ⇒ unequal across clients;
`id < 0xF0000000` ⇒ came from caller/data ⇒ expected equal for the same entity in the same level.

**Strongest single address: `0xA0BD40`** — the one store that puts an id into the table, fed by `a0bca7`
(caller value) or `a0bcbd` (mint).

#### What this closes from the previous UNRESOLVED list

* **Writer #5 — CLOSED.** `sub_A0BBF0` (+ wrappers `sub_A0BDE0`/`sub_A0BE50`); source = caller-supplied id,
  minted only on 0. Authored path proven at `0x406C40`–`0x406C4E`.
* **Descriptor fields 2 and 3 — CLOSED.** `+4` = slot count, `+8` = free-list head; page = `0x50000` B.
* **Counter reset — CLOSED statically.** `0x1E323C1 mov dword_4DD982C, 0F0000000h`.
* **`0xA51910` save — CLOSED for the write side** (serialises the resolved `u64`); load side still open.
* Still open: `sub_A1E8D0` record semantics (branch 1), and the load-side re-insert.

## Property-Ptr round-trip and the persistence band — 2026-10-27

`0xA51910` is the **object-reference ("Ptr") property serialiser**, not a save-record writer of its own. It
marshals one named property into an abstract stream held at `[this+8]`, and the **same vtable slots both read
and write** — the direction is the byte at `[stream+6]` (`a519e2`). Ten distinct callers
(`0x785A10`, `0x785BC0`, `0x7896B0`, `0xA52540`, `0x12E6760`, `0x136F780`, `0x1453170`, `0x1453950`,
`0x15035B0`, `0x154F720`), i.e. generic templated marshalling rather than one bespoke save record.

**Correcting an earlier over-specific claim.** "The save path serialises the id" should read: *a generic Ptr
property serialiser writes the id; whether the `.sav` stream is one of its users is unproven* — settling it
needs the vtable of `[this+8]` at a live call site.

Record shape: element `"Value"` carries the u64 id (`"ClassID"` prefixes it in the second mode), followed by
a validity/status byte. On the read path the loaded id is **resolved**, never re-registered —
`a51e80 call sub_A1F160` is the three-tier id→object lookup (`sub_A1E8D0` → `sub_A076F0` → `sub_A1DC00`).
No call to `sub_A0BDE0` / `sub_A0BE50` / `sub_A0BBF0` exists anywhere in the function (550-instruction
scan), so this path never inserts into the paged table.

### The band rule (verified, `a51c92`–`a51cd8`)

```
a51c94  cmp edi, 0FFFFFFFFh      ; low half
a51c99  mov edx, [ebp+var_1C+4]
a51c9c  test edx, edx
a51ca0  jmp short loc_A51CCC     ; 0xFFFFFFFF:0  -> NULL
a51ca7  add ecx, 10000000h
a51caf  adc eax, 0FFFFFFFFh
a51cb8  cmp ecx, 7FFFFFFh
a51cc0  mov eax, [ebx+74h]       ; mode field
a51ccc  xorpd xmm0, xmm0         ; id nulled
a51cd8  mov edi, [ebp+var_1C]
```

- `0xFFFFFFFF:0` is the **null-id sentinel** and is nulled. This corroborates the crash finding: the
  `EDX=0xFFFFFFFF` at `EIP=0x73448F` was a null reference, not a destroyed object.
- Any id in `[0xF0000000, 0xF7FFFFFF]` is nulled when `[this+0x74] ∈ {0,3}`, i.e. that band is treated as
  **non-persistent runtime reference** space.

**Correction to a companion claim.** "The band is the paged-handle id space because
`0xF0000000 & 0x10000000 != 0`" is **invalid reasoning**: it masks an *id value* with a flag bit that lives in
a *different field* (`obj+4`). The conclusion still holds, but on the serialiser's own nulling rule plus the
mint counter initialising to `0xF0000000` — not on the mask. Do not cite the mask.

### Consequence

Wire ids must be **below `0xF0000000`**, or host-assigned. That is the same boundary the runtime mint counter
produces, now confirmed independently from the persistence side.
