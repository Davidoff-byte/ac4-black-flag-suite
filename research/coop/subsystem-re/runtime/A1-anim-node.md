# A1 — the anim node at `outer+0xE0`: owner class, slot map, and what clears `+0x114`/`+0x118`

Owner under test: outer ctor `0x73BEC0`, outer vtable `0x1E47678`, embedded node ctor `0x681720`.
All addresses are VAs in `AC4BFSP.exe` (image base `0x400000`). Raw tables:
`bf-coop/subsystem-re/data/a1_anim_refs.tsv` (3,603 rows). Reproduce:
`py bf-coop/subsystem-re/runtime/scan_a1a2.py` then `py .../runtime/_reconcile.py`.

---

## 1. The class that owns the node

### 1.1 It has **no class record** — `ABSENT FROM CORPUS`

The `id_names.tsv` table is re-derivable from the image: a class record is
`+0x0C = char* name`, `+0x10 = parent id`, `+0x14 = id`, `+0x18 = size`, `+0x30 = factory`,
and `id == crc32(name)` (verified on `World` @ `0x027A2710`: name `"World"`, id `FBB63E47`, size `0xAE0`, factory `0x733D90`).
`runtime/records_scan.py` re-derives **6,342 of 6,342** records — exactly the row count of `id_names.tsv`.

Checks run against that table and against the whole image:

| probe | result |
|---|---|
| records whose `factory` == `0x73BEC0` (outer ctor) | **0 of 6,342** |
| records whose `factory` == `0x734080` (outer dtor) | 0 |
| records whose `factory` == `0x4CA8E0` (outer copy-ctor) | 0 |
| records whose `factory` == `0x681720` (node ctor) | 0 |
| dword `0x01E47678` anywhere in `.rdata`/`.data` (i.e. in any record/vtable table) | **0** |
| dword `0x0073BEC0` / `0x00734080` anywhere in `.rdata`/`.data` | 0 / 0 |
| `who.py 0x01E47678` | 3 code refs only: `0x4CA8E0`, `0x734080`, `0x73BEC0` |

So this class is **not registered by name** in the game's class table (only vtables of
data-driven classes are). It exists in `.text` as a vtable + ctor/dtor/copy-ctor triple.
Name/id/size/parent from `id_names.tsv`: **absent — nothing to quote, and nothing was guessed.**
The class is identified by its vtable `0x1E47678` and its ctor `0x73BEC0`.

Measured extent (from the ctors, not from a record): base object **≥ 0x224** (last base store is
`[esi+0x220]` at `0x73BF16`); derived class built by `0x4BAD00` writes up to `+0x2D5` ⇒ **0x2D8**.

### 1.2 The family (all ctors call `0x73BEC0` first, then overwrite the vptr)

| role | ctor | vptr written | evidence |
|---|---|---|---|
| **B — base (node owner)** | `0x73BEC0` | `0x1E47678` @ `0x73BEF1` | `lea ecx,[esi+0xE0]; call 0x681720` @ `0x73BEEB` |
| B — ctor overload | `0x734080` | `0x1E47678` @ `0x734080` | `add ecx,0xE0; jmp 0x678220` (dtor! see §3) |
| B — copy-ctor | `0x4CA8E0` | `0x1E47678` @ `0x4CA90C` | copies `0x34` dwords `src+0x10→this+0x10`, then `call 0x4C8D40` on the node |
| D1 | `0x4BAD00` | `0x1E46FA0` @ `0x4BADB0` | calls `0x73BEC0`; extent `0x2D8` |
| D2 | `0x4ED990` | `0x1E49230` @ `0x4ED998` | calls `0x73BEC0`; tag byte `+0xD4 = 5` @ `0x4ED9B0` |
| D3 | `0x79B490` | `0x1E47770` @ `0x79B4C9` | calls `0x73BEC0` |

Deleting dtor of the base = vtable slot 4 = `0x4CA970`: `call 0x734080` (dtor) → `test byte [ebp+8],1` →
`call 0xF177AA` (operator delete).

### 1.3 Field map — outer object `B` (from `0x73BEC0`, `0x734080`, `0x7340A0`, `0x4CA8E0`)

| off | type | what | evidence |
|---|---|---|---|
| `+0x00` | ptr | vptr `0x1E47678` | `0x73BEF1` |
| `+0x10` | 0x20 bytes | default block copied from statics `0x2ABEB50`/`0x2ABEB60` (one-time init guarded by bit0 of `0x2ABEB70`) | `0x73BF21`–`0x73BF52` |
| `+0x30` | obj | embedded member, ctor `0x52E5E0` | `0x73BEC3` |
| `+0xD0` | u16 | 0 (count/size) | `0x73BED0` |
| `+0xD2` | u16 | mask; set from `param+0x12` by `0x7340A0` | `0x7340DA` |
| `+0xD4` | u8 | **class tag** — derived classes write 3 (`0x4CA960`) and 5 (`0x4ED9B0`); read by the cast helper `0x733FB0` | `0x4CA960` |
| `+0xD8` | f32 | 0 | `0x73BEE3` |
| `+0xDC` | u16 | `0x90` mode/flags; bit4 (`0x10`) gates "use own node" vs global path, bit3 (`0x08`) and bit6 (`0x40`) also tested | `0x73BEDC`, `0x734020` |
| `+0xE0` | **node[0x128]** | **the embedded anim node** | `0x73BEEB` |
| `+0x1F8` | ptr | **owner back-pointer = `this`**, aliases `node+0x118` (`0xE0+0x118=0x1F8`) | `0x734103` |
| `+0x210`..`+0x220` | 5×dword | five dwords, dword-copied by the copy-ctor | `0x4CA91A`–`0x4CA951` |

### 1.4 Field map — node `N` at `outer+0xE0` (ctor `0x681720` + node methods)

| off | type | what | evidence |
|---|---|---|---|
| `+0x00/04/08` | f32×3 | zeroed | `0x681735`–`0x68173E` |
| `+0x0C` | dword | zeroed | `0x681743` |
| `+0x10`,`+0x12` | u16×2 | zeroed; set from descriptor by `0x6795B0` | `0x681746`, `0x6795E3` |
| `+0x14` | u8 | zeroed | `0x681749` |
| `+0x15` | u8 flags | bits0-2 cleared by ctor (`and 0xF8`); bit0 set at `0x68571A` | `0x681727` |
| `+0x16` | u8 | set to 6 by `0x6795B0` | `0x6795F3` |
| `+0x20`,`+0x80` | obj | members, ctor `0x52E5E0` | `0x68174C`, `0x681757` |
| `+0xE0` | dword | zeroed | `0x681762` |
| `+0xE4` | u8 | zeroed; set to 1 by the copy `0x693CE0` | `0x681768`, `0x693CEB` |
| `+0xE8` | obj | member, ctor `0x55DC10` | `0x68176E` |
| `+0xFC` | u16 flags | tested `&7` by `0x6817C0` | `0x6817C9` |
| `+0x100` | dword | zeroed | `0x681774` |
| `+0x104`,`+0x108` | **ptr** | zeroed by ctor; **freed** by dtor `0x678220` via `0x69AC30(ptr, size, [node+0x124])` | `0x678241`–`0x678262` |
| `+0x10C`,`+0x110` | **ptr** | zeroed by ctor; **freed** by dtor via `0x76D8D0` | `0x678262`–`0x67829A` |
| `+0x114` | **ptr** | **Slot A — target interface pointer** (Entity-family; downcast `0x733FB0`; vcalls `+0x1C`,`+0x24`,`+0x7C`,`+0x9C`) | §2 |
| `+0x118` | **ptr** | **Slot B — owner back-pointer** (outer writes its `this` here; downcast `0x733FB0`; vcalls `+0x1C`,`+0x2C`,`+0x30`,`+0x90`,`+0xA8`) | §2, `0x734103` |
| `+0x11C`,`+0x120`,`+0x124` | 3×dword | from descriptor param `[0..2]` by `0x6795B0`; `+0x124` is the allocator handle used to free `+0x104/+0x108` | `0x6795BA`–`0x6795D9` |

Node size = **0x128** (ctor's last store is `+0x124`; `+0x128` is the start of the next outer field region).

---

## 2. Every access to `[node+0x114]` / `[node+0x118]`

### 2.1 Enumeration and reconciliation

Two independent decoders over the whole `.text` (VA `0x401000`, vsize `0x1A389F2`):

* per-function scan driven by the 133,789 corpus function headers (`scan_a1a2.py`)
* blind resync linear sweep of the section (`_reconcile.py`)

```
A1: sweep=3603 sweep-in-function=3603 sweep-outside=0 ; tsv=3603 ; extra(inside fn)=0 ; tsv-missing-from-sweep=0
```

**3,603 of 3,603 accounted for.** Breakdown of the 3,603 rows:

| split | count |
|---|---|
| disp `0x114` | 1,349 |
| disp `0x118` | 2,254 |
| READ | 2,133 |
| WRITE | 983 |
| LEA (address taken) | 468 |
| RMW | 19 |
| base = `[esp]`/`[ebp]` (stack local, not this struct) | 32 |

Of the 983 writes, **43 store a literal 0** (any width) anywhere in `.text`; **1** of them is on this node (`0x68571E`).

### 2.2 Attribution to *this* node (evidence, not heuristic)

The node is embedded by value, so its methods are called with `ecx` = node. Scanning every
`lea ecx,[reg+0xE0]` whose following `call` lands in the node code cluster gives **33 call sites
into 17 node methods** (`_node_calls.py`):

```
006782C0 00678320 00678370 00679220 006792E0 006795B0 006796D0 00679750 006798A0
0067B400 0067DB40 0067DCD0 00681570 00681720 00681980 00685360 00693CE0
```

plus three functions reached with `ecx` = node from the owner family: `0x681720` (ctor),
`0x4C8D40` (copy-assign, called from `0x4CA8E0` @ `0x4CA912`), `0x678220` (destroy, called from
`0x734080`). `0x6817C0` completes the set: it is invoked from owner vtable slot `0x734120` and its body
tests `[this+0xFC] & 7` and dereferences both slots (node layout). Call-graph closure of that seed set
(depth 2) covers 101 functions.

**65 instructions in 14 of those functions touch `+0x114`/`+0x118`** — this is the node's own
access set (full table below). The other 3,538 rows are accesses to *other* structures that
happen to have a field at those offsets (this is expected: `0x114/0x118` are common in large structs);
they are in the TSV with their own base register, and none is claimed as a node access.
Accesses made through a pointer to the node obtained from some *other* object's field cannot be
proven without points-to analysis and are marked **UNVERIFIED** — the 65 rows are a proven lower
bound, the 3,603 rows are the complete superset.

| insn VA | func VA | +off | access | operand | bytes |
|---|---|---|---|---|---|
| `004C8D8C` | `004C8D40` | +0x4C | READ | `edx, dword ptr [edi + 0x114]` | `8b9714010000` |
| `004C8D92` | `004C8D40` | +0x52 | WRITE | `dword ptr [esi + 0x114], edx` | `899614010000` |
| `004C8D98` | `004C8D40` | +0x58 | READ | `eax, dword ptr [edi + 0x118]` | `8b8718010000` |
| `004C8D9E` | `004C8D40` | +0x5E | WRITE | `dword ptr [esi + 0x118], eax` | `898618010000` |
| `006782CE` | `006782C0` | +0xE | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `006782DD` | `006782C0` | +0x1D | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `006782FE` | `006782C0` | +0x3E | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `00678326` | `00678320` | +0x6 | READ | `dword ptr [esi + 0x114], 0` | `83be1401000000` |
| `00678333` | `00678320` | +0x13 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `00678344` | `00678320` | +0x24 | READ | `dword ptr [esi + 0x118], 0` | `83be1801000000` |
| `0067834D` | `00678320` | +0x2D | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `00678373` | `00678370` | +0x3 | READ | `dword ptr [esi + 0x114], 0` | `83be1401000000` |
| `0067837C` | `00678370` | +0xC | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `0067838C` | `00678370` | +0x1C | READ | `dword ptr [esi + 0x118], 0` | `83be1801000000` |
| `00678395` | `00678370` | +0x25 | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `006792EA` | `006792E0` | +0xA | READ | `dword ptr [esi + 0x114], 0` | `83be1401000000` |
| `006792F7` | `006792E0` | +0x17 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `00679304` | `006792E0` | +0x24 | READ | `dword ptr [esi + 0x118], 0` | `83be1801000000` |
| `00679311` | `006792E0` | +0x31 | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `006795FD` | `006795B0` | +0x4D | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `00679615` | `006795B0` | +0x65 | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `006796D6` | `006796D0` | +0x6 | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `006796E5` | `006796D0` | +0x15 | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `00679702` | `006796D0` | +0x32 | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `0067970F` | `006796D0` | +0x3F | READ | `dword ptr [esi + 0x114], 0` | `83be1401000000` |
| `0067971E` | `006796D0` | +0x4E | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `0067972B` | `006796D0` | +0x5B | READ | `dword ptr [esi + 0x118], 0` | `83be1801000000` |
| `0067973A` | `006796D0` | +0x6A | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `006797D6` | `00679750` | +0x86 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `006797E4` | `00679750` | +0x94 | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `00679814` | `00679750` | +0xC4 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `00679826` | `00679750` | +0xD6 | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `00679868` | `00679750` | +0x118 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `0067DBF3` | `0067DB40` | +0xB3 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `0067DC0C` | `0067DB40` | +0xCC | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `0067DC2B` | `0067DB40` | +0xEB | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `0067DC45` | `0067DB40` | +0x105 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `0067DC81` | `0067DB40` | +0x141 | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `00681792` | `00681720` | +0x72 | WRITE | `dword ptr [esi + 0x114], ebx` | `899e14010000` |
| `00681798` | `00681720` | +0x78 | WRITE | `dword ptr [esi + 0x118], ebx` | `899e18010000` |
| `006817DF` | `006817C0` | +0x1F | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `0068183A` | `006817C0` | +0x7A | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `00681923` | `006817C0` | +0x163 | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `0068193F` | `006817C0` | +0x17F | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `0068195C` | `006817C0` | +0x19C | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `00681A25` | `00681980` | +0xA5 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `00681A3D` | `00681980` | +0xBD | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `00681AE7` | `00681980` | +0x167 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `00681B05` | `00681980` | +0x185 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `00681B23` | `00681980` | +0x1A3 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `00681B49` | `00681980` | +0x1C9 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `00681B61` | `00681980` | +0x1E1 | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `00681B75` | `00681980` | +0x1F5 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `00681B90` | `00681980` | +0x210 | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `0068549A` | `00685360` | +0x13A | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `006854E0` | `00685360` | +0x180 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `00685520` | `00685360` | +0x1C0 | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `00685566` | `00685360` | +0x206 | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `006855F0` | `00685360` | +0x290 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `00685636` | `00685360` | +0x2D6 | READ | `ecx, dword ptr [esi + 0x114]` | `8b8e14010000` |
| `0068566A` | `00685360` | +0x30A | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `006856B0` | `00685360` | +0x350 | READ | `ecx, dword ptr [esi + 0x118]` | `8b8e18010000` |
| `0068571E` | `00685360` | +0x3BE | WRITE | `dword ptr [esi + 0x114], 0` | `c7861401000000000000` |
| `00693CF2` | `00693CE0` | +0x12 | READ | `eax, dword ptr [edi + 0x114]` | `8b8714010000` |
| `00693CF8` | `00693CE0` | +0x18 | WRITE | `dword ptr [esi + 0x114], eax` | `898614010000` |

### 2.3 The writers (exactly six, plus one aliased writer)

| writer | slot | value | when |
|---|---|---|---|
| `0x681792` (`0x681720` ctor) | `+0x114` | 0 | construction |
| `0x681798` (`0x681720` ctor) | `+0x118` | 0 | construction |
| `0x4C8D92` (`0x4C8D40` copy-assign) | `+0x114` | `[src+0x114]` | copy/assign of a node |
| `0x4C8D9E` (`0x4C8D40` copy-assign) | `+0x118` | `[src+0x118]` | copy/assign of a node |
| `0x693CF8` (`0x693CE0`) | `+0x114` | `[other_node+0x114]` (sets `+0xE4=1`) | "adopt target from another node" — reached from outer slot `0x7343E0` |
| `0x68571E` (`0x685360`) | `+0x114` | **0** | tail of the detach path, see §3 |
| `0x734103` (`0x7340A0`, **outer** method) | `+0x118` (as `[this+0x1F8]`) | `this` | re-init/assign of the owner — this is how Slot B becomes non-zero at all |

Raw `bdis` lines:

```
  00681792  mov      dword ptr [esi + 0x114], ebx
  00681798  mov      dword ptr [esi + 0x118], ebx
  004C8D8C  mov      edx, dword ptr [edi + 0x114]
  004C8D92  mov      dword ptr [esi + 0x114], edx
  004C8D98  mov      eax, dword ptr [edi + 0x118]
  004C8D9E  mov      dword ptr [esi + 0x118], eax
  00693CF2  mov      eax, dword ptr [edi + 0x114]
  00693CF8  mov      dword ptr [esi + 0x114], eax
  0068571E  mov      dword ptr [esi + 0x114], 0
  00734103  mov      dword ptr [esi + 0x1f8], esi
```

---

## 3. What clears the slot, and when?

**One line:** construction zeroes both (`0x681720` @ `0x681792`/`0x681798`); at runtime `+0x114`
is cleared **only** at `0x68571E`, the exit block of node method `0x685360`, after that method has
issued the detach vcalls on both slots — and `+0x118` is **never** cleared; the node destructor
`0x678220` clears neither (it frees only `+0x104/+0x108/+0x10C/+0x110` and `+0xE0`).

Evidence for the "never cleared" half:

* the destructor `0x678220` has **0 accesses** to `0x114`/`0x118` in the 3,603-row table
  (`Select-String a1_anim_refs.tsv "\s00678220\s"` → 0 matches); its body clears
  `+0x104`, `+0x108`, `+0x10C`, `+0x110`, `+0xE0` and tail-calls the `+0xE8` member dtor:

```
  006782A0  mov      dword ptr [esi + 0xe0], edi
  006782A6  pop      edi
  006782A7  lea      ecx, [esi + 0xe8]
```

* of the 43 literal-zero stores to `0x114/0x118` in the whole `.text`, only `0x68571E` lies inside
  the node method set; none writes `+0x118` on this node.
* the corpus agrees at source level: `part_00029.c:14034  *(undefined4 *)(in_ECX + 0x114) = 0;` is
  the last statement of `FUN_00685360`, preceded by `(**(code **)(**(int **)(in_ECX + 0x114) + 0x1c))()`,
  `...+0x24` on `+0x114`, and `...+0x1c`/`...+0x90` on `+0x118` — a detach-then-clear of Slot A only.

**Consequence for the lifecycle blocker:** a destroyed node leaves `+0x114` and `+0x118` intact
when it is destroyed through `0x678220` (no poisoning, no nulling). Slot B always points at the
owner, so it dangles exactly when the owner is freed; Slot A dangles whenever the target entity is
freed without this node's `0x685360` detach path having run first. There is no engine-side
`nullptr`-on-destroy for either slot.
