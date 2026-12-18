# AC4 bone name map — re-test of "skeleton/pose parity is impossible" (E4)

Date: 2026-11-10. Binary under test: **`AC4BFSP.exe.i64`** (single-player), idb
`D:\AC4-RE\ida\AC4BFSP.exe.i64`, IDA session `071259a1`, imagebase `0x400000`.
The MP binary (`AC4BFMP.exe`) was **not** opened for this item — every claim below is SP-only (rule 4).

External finding under test: an AnvilNext 2.0 (Ghost Recon Wildlands, x64) RE note placed the
name map in the *rig descriptor* as `rig+0x50` = sorted `{u32 crc32(name), u16 node index}`,
count at `rig+0x5A`, node records 16 B, identity = `crc32(Autodesk HumanIK name)`.

**Verdict: (a) — AC4 1.x has a bone name map.** The hash function is the same, the resolution
function and its offsets are below, and the engine itself uses it. `skeleton-map.md` §3
("a 7-byte entry cannot hold a 32-bit name hash → no name/hash table exists") is **wrong about
the conclusion, right about the 7-byte array** — the map is not in that array.

---

## 1. What was searched before, and why it missed

`skeleton-map.md` anchored on `SkeletonComponent` (vtable `0x01E41E58`, class id `1912448839`)
and on the live-parsed hierarchy object `[component+0x134]`:

| anchor | observed shape |
|---|---|
| `hier+0x3C` / `+0x3E` | u16 bone count, written twice (233/233, 75/75) |
| `hier+0x48` | `{ptr, u16 289, u16 233}` → 7-byte entry array, file length `bones*7+16` |
| entry bytes | `{parent, count-1, own index, flags, depth}` — 7 B, raw from the live dump |
| strings | all 12 572 indexed literals searched for `bone`/`skel`/`pelvis` → only profiler scopes |

Two method gaps, both of the rule-6 kind:

1. **A hash table has no strings.** A literal search cannot see `crc32("Head")`; the earlier
   negative used a string sweep as its main instrument. `skeleton-map.md` §6.3 even flags that no
   asset was opened.
2. **The 7-byte array is not the rig descriptor.** The map lives one indirection away, in a
   *sorted 8-byte array* reached through a pointer field, not in the per-bone 7-byte list. The
   earlier note only enumerated arrays *inside the first 0x80 bytes of the hierarchy dump*.

---

## 2. The identity function is zlib CRC-32 (not a hypothesis)

Implemented zlib/IEEE CRC-32 (reflected, poly `0xEDB88320`, init/xorout `0xFFFFFFFF`) and hashed
the external document's four HumanIK names. All four reproduce its constants **exactly**:

| name | computed | document |
|---|---|---|
| `Head` | `0x07C159A2` | `0x07C159A2` ✅ |
| `LeftHand` | `0xB675F36C` | `0xB675F36C` ✅ |
| `RightHand` | `0x75F94D30` | `0x75F94D30` ✅ |
| `Hips` | `0xDED10611` | `0xDED10611` ✅ |
| `Reference` | `0x2C52CBB0` | `0x2C52CBB0` ✅ |
| `Skeleton` | `0x24AECB7C` | (control) |
| `Bone` | `0x95741049` = **2507411529** | (control) |

Independent cross-check from *this* binary, not the document: `ops/evidence/class-info-map.tsv`
lists class `Bone` with class id **2507411529** — which is exactly `crc32("Bone")`. AC4's class ids
are name CRC-32s, so the same identity function is native to this build.

This is not a new claim: `ops/evidence/crc-name-oracle.md` already establishes the project-wide
oracle "every class id is `zlib.crc32(class_name)`" (index row: CURRENT). This item only applies
that existing oracle to **bone** names. (`ops/tools/known.py crc32` was run first, per rule 7, and
returned that file — the prior art was re-read, not re-derived.)

---

## 3. The five CRC32 probes (`find_bytes`, little-endian dword, `limit=1000`)

`find_bytes` was given all seven patterns in one batch, `limit=1000` (rule 10: `limit=10000` would
have silently returned 10). No pattern came near the limit — the largest result was 53 — so these
counts are complete, not pages.

| # | probe | bytes | hits |
|---|---|---|---|
| 1 | `crc32("Head")` | `A2 59 C1 07` | **53** |
| 2 | `crc32("LeftHand")` | `6C F3 75 B6` | **36** |
| 3 | `crc32("RightHand")` | `30 4D F9 75` | **23** |
| 4 | `crc32("Hips")` | `11 06 D1 DE` | **23** |
| 5 | `crc32("Reference")` | `B0 CB 52 2C` | **40** |
| + | **positive control** `crc32("Skeleton")` | `7C CB AE 24` | **9** |
| + | **positive control** `crc32("Bone")` | `49 10 74 95` | **17** |

Both controls hit, so a miss would have been meaningful; there were no misses to interpret.
**ENC (encoding families swept):** 4-byte little-endian dword equality, whole file, all sections;
matches span code (`0x4317AC`) to data (`0x2AB6A04`). **Not swept:** big-endian / byte-reversed,
16-bit-truncated hashes, seeded variants (Murmur/FNV/XXH). Not needed — the identity function is
proven by §2, and every doc constant was located.

---

## 4. What the hits are

### 4.1 Static name lists in `.rdata` (the "known HumanIK names" tables)

`0x1E70040` — 26 consecutive dwords; the five probed hashes sit at table positions 0,1,4,5,12,22:

```
1E70040: B0 CB 52 2C   Reference
1E70044: CB C1 0E 53   Spine          (crc32("Spine") = 0x530EC1CB)
1E70048: 4E FA 39 8F
1E7004C: F4 AB 30 16
1E70050: 6D 79 23 80   Neck
1E70054: A2 59 C1 07   Head
1E70058: F0 83 61 17
1E7005C: 01 F4 0D 06
1E70060: 70 88 98 58
1E70064: DD 96 8B 05
1E70068: 09 B6 98 B8
1E7006C: DA 0A 83 EB
1E70070: 80 3A B9 89
1E70074: 6C F3 75 B6   LeftHand
1E70078: CF BA 1F 91
1E7007C: E3 DB 11 7F
1E70080: 91 12 7F 75
1E70084: FC 09 3D 86
1E70088: 2C 36 14 9B
1E7008C: BE C9 56 E5
1E70090: 44 91 D8 63
1E70094: 27 F7 B3 6B
1E70098: AA A1 57 72
1E7009C: 30 4D F9 75   RightHand
1E700A0: 72 57 44 45
1E700A4: 5E 36 4A AB
```

`0x1E70100` is a **second ordering of the same hashes** (referenced separately as
`dword_1E70100`), and the region holds further per-rig permutations (`0x1E700A8` starts another
sequence beginning `Reference, Spine, …` and ending at `RightHand`). These are canonical
name lists — *supply*, not the per-rig map.

Other static lists (all dword CRC32 arrays, all with live code xrefs):

| address | shape | consumer |
|---|---|---|
| `0x276A64C` | 6 dwords: `Reference, Head, LeftHand, RightHand, 0x58989870, 0x9B14362C` | `sub_559E90`, `dword_276A64C[i]`, `i<6`; the mirror list is `dword_276A664[j]`, `j<6` |
| `0x2987740` | dense dword array of name hashes | `sub_14E7100`: `v4 = dword_2987740[a3]; … sub_4234A0(a2, v4);` |
| `0x27B7010` | hashes interleaved with non-hash dwords (`Reference, 0xFF9DBA56, Spine, 0x72BBAC4C, …`) | **not resolved** — shape ambiguous, see §8. |
| `0x1E3EE00` | 12-byte stride `{u32 present(1/0), u32 name-hash, f32 value}`; `Neck @0x1E3EE1C`, `Head @0x1E3EE28`, `LeftHand @0x1E3EE70`, `RightHand @0x1E3EEB8`, `Reference @0x1E3EEC4`, `Hips @0x1E3F050` (≥47 entries) | `xrefs_to 0x1E3EE00` = **0**; table base is earlier — see §8 |

### 4.2 The real per-rig map — `sub_44DB80` (VA `0x44DB80`)

This is the engine's "resolve bone name hash → bone index" and it is a **binary search over a
sorted 8-byte `{u32 hash, u8 index}` array** — the same shape the external document described,
with different offsets:

```c
char __thiscall sub_44DB80(_DWORD *this, _DWORD *a2)      // a2 = crc32(HumanIK name)
{
  v2 = *(this + 74);                                       // this + 0x128  → name-map descriptor
  if ( !v2 ) return -1;
  v3 = *(_DWORD *)(v2 + 40) + 8 * *(unsigned __int16 *)(v2 + 46);   // desc+0x28 = array base
  v6 = *(_DWORD *)(v2 + 40);                                        // desc+0x2E = u16 entry count
  v7 = a2;
  v4 = sub_1C67DF0(v6, v3, &v7);                           // lower_bound over 8-byte entries
  if ( v4 == v3 || *(_DWORD **)v4 != a2 )
    return -1;                                             // 0xFF: bone not present in this rig
  else
    return *(_BYTE *)(v4 + 4);                             // entry+0x04 = u8 bone index
}
```

`sub_1C67DF0` is the comparator-free lower_bound, and it confirms the stride and the sort order:

```c
v4 = (a2 - a1) >> 3;                 // (end - begin) / 8  → 8-byte entries
if ( *(_DWORD *)(v3 + 8 * (v4 / 2)) >= *a3 )  v4 /= 2;
else                                      v3 += 8 * v5 + 8;
```

So the record is:

```
rig object  +0x128  → u32*  name-map descriptor     (0 ⇒ rig has no names)
                    descriptor+0x28  u32*  sorted entry array
                    descriptor+0x2E  u16   entry count
                    entry[i]:  +0x00 u32 crc32(HumanIK bone name), ascending
                               +0x04 u8  bone index (255 / -1 = absent)
                               +0x05..+0x07 pad
```

The last index is a **u8**, not the u16 of the 2.0 document — that caps a rig at 255 bones, which
contains every rig this project has sampled (70–233). Treat that byte width as measured here and
version-specific.

### 4.3 The engine already uses it

`xrefs_to 0x44DB80` = **54 code references** (`limit=300`, `xref_count=54`, `more=false` — not
capped). Representative call sites, all with a hard-coded HumanIK hash:

```c
// sub_450560 (0x450560)
v22 = sub_44DB80(a1, (_DWORD *)0x530EC1CB);        // crc32("Spine")
sub_758C30(v22, &v32);                             // read that bone's quaternion

// sub_4A3100 (0x4A3100) — two-limb setup
v11 = sub_44DB80(*(_DWORD **)(a1 + 8), (_DWORD *)(v37 != 0 ? -447297090 : 93034205));
...
v20 = sub_44DB80(*(_DWORD **)(a1 + 8), (_DWORD *)0x2C52CBB0);   // crc32("Reference")
*(_DWORD *)(a1 + 128) = v20;
if ( *(_DWORD *)(v10 - 248) == 255 )  *(_WORD *)(a1 + 4) &= ~0x1000u;   // 0xFF = absent
```

`sub_450450` / `sub_450490` are the public one-call wrappers — pass a name hash, get a transform:

```c
char __thiscall sub_450490(_DWORD *this, _DWORD *a2, int a3)
{
  v3 = sub_44DB80(this, a2);
  if ( v3 == 0xFF ) return 0;
  sub_758C30(v3, a3);            // quaternion into a3
  return 1;
}
char __thiscall sub_450450(...) { ... sub_75A2E0(v3, a3); ... }   // translation into a3
```

`sub_63AAA0` shows the *semantic-id* layer: a `switch (a2)` over ids 0…28 maps to a slot in
`dword_1E70040[]` (right-handed list) or `dword_1E70100[]` (the other ordering), then resolves
the hash:

```c
case 0: v3 = 0;  break;   case 1: v3 = 8;  break;   case 2: v3 = 18; break;
...
return (unsigned __int8)sub_44DB80(dword_1E70040[v3]);
```

---

## 5. Capability: is the "impossible" claim dead?

Yes for the *name lookup*. `sub_44DB80` is callable from a mod (`__thiscall`, ECX = rig object,
arg = u32 hash, returns u8 index or 0xFF), and the wrappers `sub_450450` / `sub_450490` do
hash → transform in one call. A per-rig name map therefore exists at runtime and is used by the
game's own IK and animation code.

---

## 6. Pose buffer — stride confirmed statically

`sub_758C30` (quaternion reader) and `sub_75A2E0` (translation reader), both reached from the
name-hash wrappers, take the **bone index** `a2`/`a3` returned by `sub_44DB80`:

```c
// sub_758C30(this, a2 = bone index, a3 = out)
v4 = *((_DWORD *)this + 36);        // this+0x90  mode/format
v5 = *((_DWORD **)this + 40);       // this+0xA0  node-record descriptor
v6 = v5[14];                        // descriptor+0x38  u16 indirection array

// packed path (mode == 1)
v7 = *(unsigned __int16 *)(v5[1]                                     // desc+0x04 → 12-byte node records
       + 12 * *(unsigned __int16 *)(v5[22] + 2 * (u16)(*(u16*)(v6 + 2*a2) + 2))
       + 6);                                                         // record+0x06 = u16 pose offset
v8 = *((_DWORD *)this + 41);                                         // this+0xA4 = pose buffer base
a3->m128_f32[0] = (float)*(__int16 *)(v7 + v8 + 8) * 0.000030518509; // 4 × i16 at offset+0x08
... +10, +12, +14 ... then normalise (1/32767 = 0.000030518509)

// float path (mode != 1)
v16 = *(unsigned __int16 *)(v5[1] + 2 * (v4 + 6 * (...)) + 4);       // record+0x04 = u16 pose offset
*a3 = *(__m128 *)(v16 + *((_DWORD *)this + 41) + 16);                // float4 at offset+0x10
```

and `sub_75A2E0` reads the *translation* at the same base with offset `+0`:

```c
*a4 = _mm_mul_ps(unpack(*(i16*)v8, v8[2], v8[1], 0), xmmword_1E69BE0);  // packed: 3 × i16 at +0, 1/32767
*a4 = *v12;                                                             // float: float4 at +0x00
```

**Conclusion — pose record = `{float4 T @0x00, float4 Q @0x10}` (stride 0x20) in float mode and
`{3×i16 T @0x00 (+2 pad), 4×i16 Q @0x08}` (stride 0x10) in packed mode.** That matches the live
dumps the tools already parse (player 233 × 32 B, ghost rigs 16 B) and it is now derived from the
binary, not from the dump.

One caveat that matters for copying: the pose record is addressed through a **u16 offset field in
a 12-byte node record** (`desc+0x04` → `entry+0x04` float offset, `entry+0x06` packed offset), not
by `index * 0x20`. Records are almost certainly contiguous per rig, but the code never assumes it —
a safe mod copies per bone via the offset field, and may treat the array as flat only after
checking that offsets are `base + index*0x20`.

---

## 7. Recipe (what a mod/parity tool should do)

1. Get the rig object (the one carrying `+0x90` format flags, `+0xA0` node descriptor, `+0xA4`
   pose base, `+0x128` name map). In the live chain this is the object at `SkeletonComponent+0x134`.
2. `hash = crc32(HumanIKName)` — zlib CRC-32 of the exact Autodesk name (`Head`, `LeftHand`, …).
3. `idx = sub_44DB80(rig, hash)`; `idx == 0xFF` ⇒ that rig has no such bone (never assume 0).
4. `sub_450490(rig, hash, &quat)` / `sub_450450(rig, hash, &trans)` — or read directly at
   `poseBase + nodeRecord[idx].offset + (0x10 quat | 0x00 trans)`.
5. Pair bones **by hash**, not by index: `pose_target[idx_target(hash)] = pose_src[idx_src(hash)]`.

---

## 8. UNPROVEN / limits of this pass

1. **RESOLVED 2026-11-10 (IDA disassembly, not annotation): `this` = the SkeletonComponent.** `sub_44DB80` begins
   `0044DB84 mov ecx,[ecx+128h]` / `0044DB8E mov eax,[ecx+28h]` / `0044DB91 movzx ecx,word ptr [ecx+2Eh]`, i.e. it reads
   the descriptor at `this+0x128`; `sub_45A830` (M3) writes `SkeletonComponent+0x128 = sub_457490(comp)`
   (`skeleton-attach-recipe-2026-11-10.md`), and the live `[Skel]` lines show `+0x128` non-null on player and puppet.
   Miss value = `byte_1E70038`; `__thiscall`, `retn 4`. Call-site ECX setups (54 xrefs) are mixed (`[esi+8]` x7,
   `[ebx+1A0h]` x6, ...) - consistent with callers holding the component, not with a +0x134 hop.
   *(Original text kept below.)* **Which object `sub_44DB80` receives.** The same `this` exposes `+0xA0`/`+0xA4`, which the live
   tools call hierarchy/pose on the object at `SkeletonComponent+0x134`, so the name map almost
   certainly hangs off that rig object; but this pass did not prove that `this` ≠ the component
   itself. 5-minute live check: read `[ [entity+0x60 … SkeletonComponent] +0x134 ] +0x128`, confirm
   `desc+0x2E` ≈ bone count and that a binary search for `A2 59 C1 07` returns a sane u8.
2. **The 12-byte node records were not exercised against a live descriptor.** The `desc+0x04`
   pointer and the `+0x04/+0x06` offset fields are read from decompiled code, not from a dump.
   The 7-byte array at `hier+0x48` is **not** this structure; their relationship is unknown.
3. `0x1E3EE00` (12-byte `{present, hash, f32}` table) — the consumer was not found: `xrefs_to
   0x1E3EE00` = 0, and the table base is below that address. Semantics of the float are unknown.
4. `0x27B7010` — hashes interleaved with non-hash dwords, shape unresolved.
5. Index width is **u8** here. A rig with >255 bones would be impossible in this build; no such rig
   was observed (max sampled 233), but that is a sampling limit, not a proof.
6. **MP binary not tested** (rule 4). All of the above is `AC4BFSP.exe` only.
7. Decompiler output was used for code quotes; the ABI claim (`__thiscall`, ECX = rig) is
   Hex-Rays' annotation, not a disassembly read. The two probe constants (`0x530EC1CB`,
   `0x2C52CBB0`) and the `*((_DWORD*)this+41)` indexing are load-bearing and were read from the
   decompiled bodies as shown.

### Rule 6 blocks

```
CLAIM: the runtime bone list (7-byte entries at hier+0x48) carries no name/hash.
METHOD: live dump parse + decompiled readers of that array (skeleton-map.md §3), re-read here.
COVERED: 4 rigs (233, 217, 72, 75 bones); whole file byte search for 5 HumanIK CRC32 dwords.
NAMES: 0 named-engine functions involved; conclusion does not rest on a name or xref.
VERDICT: NEGATIVE (unchanged) — but it never implied "no name map exists"; that inference is withdrawn.

CLAIM: no CRC32 bone-name table anywhere in AC4BFSP.exe.
METHOD: find_bytes, 7 patterns, dword LE, limit=1000.
COVERED: whole image, all sections; 2 positive controls hit (9, 17). Not covered: seeded/16-bit/
         big-endian hash encodings (ruled out by §2 identity proof).
NAMES: n/a (byte search).
VERDICT: REFUTED — table found (static lists §4.1, per-rig sorted map §4.2).
```

---

## 9. Corrections to `skeleton-map.md`

* §3 last paragraph ("There is no name string, no crc32 field … no bone-name table in the image")
  → **withdrawn**. It is correct only about the 7-byte entry array.
* §4 verdict "index → bone is per-archetype, not global" → still true, but **no longer blocking**:
  name hashes give a rig-independent key, so pose parity does not need index stability.
* §5 "no name/hash available … the only statically supported key is the topology" → superseded.
* §6.2/§6.5 (no decompiled reader of the 7-byte entry; role of class `Bone`) → still open, and no
  longer on the critical path.
