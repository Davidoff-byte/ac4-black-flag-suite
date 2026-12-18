# Skeleton / bone-index stability — AC4 Black Flag (plan item **E4**)

Question: **are bone/articulation indices stable between two human bodies**, so pose can be
replicated by index, or must a per-rig mapping be built?

**Answer: indices are NOT stable across archetypes. No bone-name or hash table exists in the
runtime skeleton. A per-rig structural mapping is required and is what the project already uses.**

All quotes below are VA-tagged. Live numbers are from dumps already on disk
(`logs/hier_20261009_*`); static numbers are from `C:\Users\Administrator\ac4-decomp\<VA>.c`
and IDA 9.3 (`AC4BFSP.exe.i64`, imagebase `0x400000`).

---

## 1. The representation the existing tools assume

| tool | assumed representation | where the assumption came from |
|---|---|---|
| `tools/pose_mirror.py` | player pose = **233 bones × 32 B** (`3×f32` translation, pad, `4×f32` quaternion); target ("ghost") rigs = **16 B packed i16**; a per-bone-count index map `bone_map_v2.txt` / `k_pose_map_<N>` | live dumps, not the binary. Docstring: *"reads player float pose (233 bones) + ghost packed pose (217) from newest hier dir"* — count and stride are **read from the dump**, never derived from a definition. |
| `tools/bone_map.py` | hierarchy entries are **7 bytes** each; v1 map is **identity** over the shared prefix; sibling field = "span" (`e[1]`), level = `e[4] >> 5` | live read of `bones*7+16` bytes. The 7 is an *observation*, and its correctness is re-checked by the fact that `bones*7` matches the dumped file length exactly (§3). |
| `tools/emit_bone_map.py` | maps are keyed **by bone count** (`bone_map_<ent>_<bones>.txt` → `k_pose_map_<bones>`), `-1` = unmapped | consequence of the maps being per-rig; the header itself lists 12 distinct rigs (70, 72, 74, 75, 76, 77, 79, 81, 83, 115, 117, 217 bones). |
| `tools/pose_diff.py` | dumps are 16 B/bone, `--skip 384` for a c14 header | dump-only assumption. |
| `tools/skel_cmp.py`, `rig_survey.py`, `hier_dump.py` | skeleton chain is `entity+0x60` component array → component whose first dword is `0x01E41E58` → `+0x134` skeleton → `+0xA0` hierarchy, `+0xA4` pose, `+0x90` mode; bone count at `hier+0x3E` | live probing; §2 confirms the tag is a real vtable. |

**Nothing in `tools/` derives the rig from the binary.** The 233/217/70–117 numbers are all
observed at runtime; that is exactly the gap this item closes.

---

## 2. Static: who owns the skeleton, and the layout

### 2.1 The live `C14_TAG` is a real class

`ops/evidence/class-info-map.tsv` (`vtable_va  class_info_va  class_id  class_name`):

```
0x01E41E58	0x02749420	1912448839	SkeletonComponent	32767	32767
0x01E59890	0x0277FB88	2507411529	Bone	32767	32767
```

`0x01E41E58` is exactly the constant every probe uses as `C14_TAG` (`hier_dump.py:23`,
`rig_survey.py`, `skel_cmp.py`). So `c14` **is** the `SkeletonComponent` instance.
`Bone` is a separate registered class (vtable `0x01E59890`, id `2507411529`).

### 2.2 `SkeletonComponent` ctor — `sub_4498F0` (VA `0x4498F0`)

The vptr is written at `0x4498FD` (xref of `0x01E41E58`); IDA does not mark that address as a
function boundary, but the enclosing function is `sub_4498F0`:

```
4498f5: mov esi, ecx
4498f7: lea ecx, [esi+240h]
4498fd: mov dword ptr [esi], offset off_1E41E58     ; vptr = SkeletonComponent
449903: call sub_716620
449908: mov ecx, esi
44990a: call sub_4319F0
44990f: mov eax, [esi+128h]                          ; owned pointer, released
44992e: lea ecx, [esi+60h]                           ; subobject at +0x60
44993f: lea ecx, [esi+1C8h]                          ; subobject at +0x1C8
449950: mov [esi+1AEh], cx                           ; u16 counters/ids
449957: mov [esi+1C6h], cx
449961: mov [esi+1A6h], ax
449968: mov [esi+1B6h], dx
44998a: mov edi, [esi+338h]                          ; owned pointer at +0x338
4499c6: mov edi, [esi+48h]                           ; owned pointer at +0x48
4499fd: mov edi, [esi+1FCh]
449a2d: mov edi, [esi+4Ch]
```

What this establishes: the object owns several pointer members (+0x48, +0x4C, +0x50, +0x128,
+0x1FC, +0x338) and three subobjects (+0x60, +0x1C8, +0x240), plus u16 fields around +0x1A6
… +0x1CE. **Nothing in the ctor builds a bone table** — no loop, no count, no allocation sized
by a bone number. The skeleton object at `+0x134` is not touched at all here.

### 2.3 `Anim::SkeletonComponentInitialize` — `sub_45AA90` (VA `0x45AA90`)

```
if ( dword_27BF080 == 2 )
    (*(... + 44)) (..., "::Anim::SkeletonComponentInitialize");
v4 = a2;
result = sub_7145C0(a2, a3);
...
      v8 = *(unsigned __int16 *)(this + 42);          // this+0x2A: count
      v10 = *(_DWORD **)(*(_DWORD *)(this + 36) + 4 * v9);   // this+0x24: array
```

This is the *component-list* fixup: it walks an array at `this+0x24` of length `*(u16*)(this+0x2A)`
and erases duplicate entries. It is **not** skeleton construction and contains no bone data.

### 2.4 The hierarchy object (live, `hier+0x3C` / `+0x48`)

`logs/hier_20261009_221627/4642B0F0_hier_head.bin`, first 0x50 bytes (233-bone player body):

```
30: 90 D0 C2 38 88 00 83 00 20 D2 01 38 E9 00 E9 00
40: 00 F6 32 FD 02 00 02 00 30 73 C2 38 21 01 E9 00
```

* bytes `0x3C..0x3F` = `E9 00 E9 00` → **u16 @ +0x3C = 233, u16 @ +0x3E = 233**
* bytes `0x48..0x4F` = `30 73 C2 38 21 01 E9 00` → `{ptr 0x38C27330, u16 0x0121=289, u16 0x00E9=233}`

The same file for a 75-bone crowd body (`44429F30_hier_head.bin`):

```
30: E0 3F 81 46 88 00 76 00 60 B7 51 42 4B 00 4B 00
40: B0 EF A5 FC 01 00 01 00 E0 EA 91 46 50 00 4B 00
```

* `+0x3C/+0x3E` = `4B 00 4B 00` → **75, 75**. Confirms `+0x3C`/`+0x3E` is the bone count
  (written twice), not an unrelated size field.
* `+0x48` = `{ptr 0x4691EAE0, u16 0x0050=80, u16 0x004B=75}` — the entries array
  (`hier_dump.py` reads it as `bones*7+16` bytes; the dump lengths match exactly:
  70 bones → 506 B = 7·70+16, 233 → 1647 B = 7·233+16).

Other `{ptr, u16, u16}` triples in the same header carry counts of **1065** (`+0x58`, `+0x68`),
**7** (`+0x50`, `+0x70`) and **6** (`+0x78`) — none is the bone count, so none is a
per-bone array in the first 0x80 bytes.

---

## 3. The bone table

Entries are 7 bytes (`entries.bin` = `bones*7 + 16`), parsed from the live dumps:

```
233 (4642B0F0): ffe80000 300002 | 00260100 200104 | 01000200 200305 | 01000300 200205
217 (46C2ADA0): ffd80000 300002 | 00250100 200104 | 01000200 200305 | 01000300 200205
 72 (46ADE2C0): ff470000 300002 | 00060100 200104 | 01020200 300505 | 02010300 300605
 75 (44429F30): ff4a0000 300002 | 00080100 200104 | 01020200 300505 | 02010300 300605
```

Observed per entry `[b0 b1 b2 b3 b4 b5 b6]`:

| field | observation (all four rigs) |
|---|---|
| `b0` | `0xFF` on entry 0 only; otherwise an index `< i` → **parent index**, `0xFF` = root |
| `b1` | `0xE8`=232 (233 rig), `0xD8`=216 (217), `0x47`=71 (72), `0x4A`=74 (75) on the root → equals `boneCount-1` on entry 0 |
| `b2..b3` | `00 00, 01 00, 02 00, 03 00, …` → **the entry's own index**, monotonic |
| `b4` | `0x30` on the root, `0x20`/`0x30` elsewhere |
| `b5` | differs per rig (`0x0E` vs `0x07` vs `0x01`) |
| `b6` | `2,4,5,5,5,5…` — rises with depth; equals at the same index in 96 % of a 233 vs 217 comparison |

**A 7-byte entry cannot hold a 32-bit name hash.** There is no name string, no crc32 field, and
no per-bone array of size `boneCount` other than the entries array itself in the header.

String evidence (IDA strings cache, then the decomp tree): the only skeleton-related literals are
profiler scopes and errors — `::Anim::SkeletonComponentInitialize`, `Anim::SkeletonUpdate`,
`Anim::SkeletonPostUpdate`, `SkeletonGatherComponents`, `ActionUpdateBones`,
`CinematicActionClip::OnTryAttachAnimationToControlledEntity : Error : there's no Skeleton on this
entity`. A search of all 12 572 indexed string literals for `bone`, `skel`, `pelvis` returns only
those scope names — **no bone-name table in the image**.

---

## 4. Stability verdict

Measured on the dumped entry arrays (bytes at the same index):

| pair | parent | span | flags | f5 | level | order-preserving LCS (level,flags) |
|---|---|---|---|---|---|---|
| 233 vs 217 (both human) | 59/217 (27 %) | 124/217 (57 %) | 43/217 (20 %) | 77/217 (35 %) | **208/217 (96 %)** | 83/217 (38 %) |
| 233 vs 72 (crowd) | 14/72 (19 %) | 22/72 (31 %) | 8/72 (11 %) | 5/72 (7 %) | **66/72 (92 %)** | 23/72 (32 %) |

* The **depth sequence** (`b6`) is almost identical at the same index between two human rigs
  (96 %), i.e. the two rigs were authored in the *same canonical depth order*.
* The **parent links** are not: 27 %. The 217 rig is the 233 rig with bones removed/inserted, so
  every parent index after the first difference shifts.
* Across archetypes (233 vs 72, 115, 117, 81…) even the counts differ, so index equality is
  meaningless.

**Verdict: index → bone is per-archetype, not global. It is stable only within one skeleton asset**
(the same rig loaded twice yields the same 7-byte table). Between two *different* human bodies
(233 vs 217) the first 8 indices happen to agree and then diverge.

### 4.1 Provenance of `pose_mirror_maps.generated.hpp` (side finding)

An LCS alignment of `(level, flags)` between the 233-bone player and the 72-bone crowd rig yields
pairs `(0,0) (1,1) (4,2) (5,3) (6,4) (7,5) (14,6) (16,7) (40,8) (41,9) (42,10) (43,11) …`, i.e.

```
0, 1, 4, 5, 6, 14, 15, -1, 40, 41, 42, …
```

which is **the first row of `k_pose_map_72`**. The shipped maps are therefore **structural
alignments of the 7-byte hierarchy**, not name lookups. (Measured here independently; the
generator that produced `bone_map_v2.txt` is not in `tools/`.)

---

## 5. Mapping plan (no name/hash available)

Because there is no name or hash to key on, the only statically supported key is the
**hierarchy topology itself**.

1. **Canonical rig**: player / `ch==32` / 233 bones (the only rig that carries full float
   transforms and is the one every map targets).
2. **When**: one table per *distinct rig*, built once at bind (or lazily on the first pose packet),
   cached by `(boneCount, hash(entries[]))`. Two bodies with the same 7-byte table share one map.
3. **How**: align `(level, flags)` sequences with LCS, then repair ambiguities with
   `(parent, subtreeEnd)` and reject pairs whose parent chain does not map consistently;
   unmapped bones stay `-1` and keep the receiving rig's own local transform (what
   `pose_mirror.py` already does).
4. **Cost**: `233 × N ≤ 233 × 233 = 54 k` DP cells, one pass, microseconds; memory
   2 B per bone per rig. No per-frame cost after bind.
5. **Quality ceiling**: the 38 %/32 % LCS rates above show `(level, flags)` alone is a weak key —
   it is what produced the existing maps and their `-1` holes (e.g. `k_pose_map_72[7] = -1`,
   `k_pose_map_70[7] = -1`). If a stronger key is wanted it must come from the **asset**, not the
   runtime table (below), or from a *semantic* rig survey (which bone moves when the character
   walks), which is live work, not this item.

---

## 6. UNPROVEN

1. **Field semantics.** `b0 = parent`, `b1 = subtree end`, `b2..b3 = own index`, `b6 = depth`
   are *inferred from the data* (root carries `count-1`, own index is monotonic, `b6` rises with
   depth and matches 96 % across rigs). No decompiled reader of the 7-byte entry was located, so
   the mapping of fields to engine meaning is unconfirmed.
2. **No code path traced** from hierarchy construction to the `+0x48` entries pointer or the
   `+0x3C` count. Hex-Rays failed at `sub_4498F0` (`error at 0x449945`) and `sub_45A830`
   (`error at 0x45a882`), so neither could be quoted as C. Only disassembly is quoted above.
3. **Whether forge skeleton assets carry bone names.** `tools/forge_names.txt` (48 MB) contains
   at least one bone-ish literal (`128_NewBone`, line 1492629), but no skeleton asset was opened,
   so the asset-side name table is neither confirmed nor denied.
4. **The `{ptr,1065,1065}` arrays** at hierarchy `+0x58` / `+0x68` and the `7`/`6`-sized ones at
   `+0x50` / `+0x70` / `+0x78` are unidentified. They are not bone-count sized, but their contents
   were never dumped.
5. **Role of class `Bone`** (vtable `0x01E59890`, id `2507411529`). Its ctor `sub_62D710` only
   shows `*this = &off_1E59890; sub_A385C0(this + 24, 1); … sub_A1C980(this);` — a resource
   handle at `+0x60`, no name field observed. Its relation to the 7-byte runtime entries is
   unknown.
6. **Coverage.** Only 12 rigs (70–233 bones) were sampled. Human NPCs of other archetypes, and
   the 217-class "Edward" bodies in other missions, were not surveyed.
7. **IDB state.** The IDA session opened for this item (`AC4BFSP.exe.i64`, session `17569938`)
   expired server-side before the final call (`Session not found`) and was therefore not
   explicitly closed. No write was made to the IDB.
