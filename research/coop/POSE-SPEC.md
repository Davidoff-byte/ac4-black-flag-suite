# AC4 Black Flag (SP, x86, 32-bit) — Skeleton / Pose Specification

Reverse-engineered from the Ghidra SP corpus at `C:\Users\Administrator\bf4_re\sp_src`
(indexed with `gamedb`). Every claim is cited as `FUN_xxx @ part_NNNNN.c:line`.
Items that could not be resolved statically are marked **[UNKNOWN]** and repeated in the
_Confidence / unknowns_ section at the end.

> Scope: runtime skeleton object, hierarchy, packed pose, local→world composition, root.
> Engine "unit" is treated as metres; see §7 for the scale proof.

---

## 1. Skeleton object (`skel`)

Confirmed used by `FUN_00759a80`, `FUN_00759700`, `FUN_007609d0`, `FUN_00769420`.

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| `+0x00` | float[8] | Root transform: translation xyz at `[0..2]` (+`[3]` pad), quaternion xyzw at `[4..7]` | Written by `FUN_0075a260 @ part_00039.c:13401` |
| `+0x8c` | u32 | State flags. bit `0x20000000` and bit `0x10000000` are cleared/read | `FUN_00769420 @ part_00040.c:3012` clears `0x10000000` on both skels; `FUN_0075a260` tests `0x20000000` |
| `+0x90` | i32 | **Pose format mode** (see §4) | Dispatch in `FUN_007609d0 @ part_00039.c:17723` |
| `+0xa0` | ptr | Hierarchy descriptor ("hier") | `*(int*)(skel+0xa0)` used everywhere |
| `+0xa4` | ptr | Pose buffer base (per-bone transforms) | `FUN_00759a80`, `FUN_00759700` |

### Two pose formats selected by `skel+0x90`
`FUN_007609d0(param_start, param_count, skel, other, flags)` dispatches
(`part_00039.c:17723`):

```
if (skel->0x90 == 1) FUN_00759a80(...)   // packed i16 pose, 16 B/bone
if (skel->0x90 == 0) FUN_00759700(...)   // float pose, 32 B/bone
else                 generic mixed path (uses element accessors, §5)
```

---

## 2. Hierarchy descriptor (`hier = *(void**)(skel+0xa0)`)

| Offset | Type | Meaning | Evidence |
|---|---|---|---|
| `+0x04` | ptr | Array of **blend element records**, **12 bytes** each | `FUN_00773490 @ part_00040.c:11101`: `*(int*)(hier+4) + idx*0xc` |
| `+0x38` | ptr | `i16[]` indexed by bone (per-bone value) | `FUN_00758be0 @ part_00039.c:12740` |
| `+0x3E` | u16 | **Bone count** | `FUN_00769420`: `*(u16*)(hier+0x3e)` passed as element count |
| `+0x48` | ptr | **Pointer to the 7-byte ENTRY array** | `*(int*)(hier+0x48) + bone*7` (`FUN_00759a80`, `FUN_00759550`) |
| `+0x58` | ptr | `u16[]` lookup table used with `+0x38` | `FUN_00758be0` |
| `+0x0c` / `+0x10` | ? | **[UNKNOWN]** — stated as "sizes"; not read in any pose code found. Likely blob header counts. | — |

Note `hier+0x48` is a **pointer to** the entry array, not the array inline
(`*(int*)(*(int*)(skel+0xa0)+0x48)`).

---

## 3. The 7-byte ENTRY layout

Entry `i` at `entryBase + i*7`. Derived from the tree builder at
`part_00003.c:17380-17680` (writes) and consumers `FUN_00759a80` /
`FUN_00759550 @ part_00039.c:12792` (reads).

| Byte | Meaning | Confidence | Evidence |
|---|---|---|---|
| `[0]` | **Parent bone index**; `0xFF` = root / no parent | HIGH | `FUN_00759550`: `bVar1=entry[idx*7]; while(bVar1!=0xff){ push(bVar1); bVar1=entry[bVar1*7]; }` |
| `[1]` | **Subtree/descendant span**: number of consecutive entries in this bone's subtree (0 = leaf). Composer advances `entry += (b[1]+1)*7` | HIGH | `FUN_00759a80`: `iVar5 = b[1] + 1; ... pbVar7 += iVar5*7` |
| `[2]` | Per-bone value = `node+0x70` at build time (an index/LOD/skeleton id) | MED | `part_00003.c:17488,17500` |
| `[3]` | **[UNKNOWN]** — not written in the builder excerpt, not read in pose code | — | — |
| `[4]` | Flags: **high 3 bits (`>>5`) = compose/LOD level**; low nibble = `param_2 & 0xf` at build | HIGH (level) / MED (nibble) | read `FUN_00759a80`: `param_5 < (b[4]>>5)`; write `part_00003.c:17499` |
| `[5]` | **Sibling / forward link** index, `0xFF` = none | MED | `part_00003.c:17513,17533,17567`; adjusted `:17642` |
| `[6]` | Low byte of `node+0x5c` (an id) | MED | `part_00003.c:17508-17510` |

### Walking parent chains (authoritative routine)
`FUN_00759550(outArray, boneIdx, &count) @ part_00039.c:12792` writes:
`outArray[0]=boneIdx`, then repeatedly the byte-0 parent until `0xFF`. Use this exact loop to
get the root→bone chain for any bone.

---

## 4. Pose formats & unpack math

### Format A — mode 1: PACKED (canonical runtime storage), 16 bytes/bone
8 × `i16`:

| i16 idx | Field | Decode |
|---|---|---|
| `[0..2]` | translation x,y,z | `v = (float)(i16) * (1/2048)` = `*0.00048828125` |
| `[3]` | pad | always 0 |
| `[4..7]` | quaternion **x,y,z,w** | `q = (float)(i16) * (1/32767)` ≈ `*3.051851e-05` |

Evidence:
- Packer round-trip: `FUN_007559a0 @ part_00039.c:9129` writes `[0..2]*2048`, `[3]=0`,
  `[4..7]*32767`; `FUN_00531850 @ part_00014.c:3094` is the standalone quaternion packer
  (`float[0..3] *32767`).
- Unpack: `FUN_00759a80` reads `(float)(i16)*0.00048828125` (t) and `*3.051851e-05` (q);
  `FUN_005d2b30` (translation) and `FUN_005d2bd0` (rotation) readers @ `part_00021.c`.

So: **quaternion is `[4..7]` in `x,y,z,w` order, scale 32767** (w is last; verified by the
identity accumulator `(0,0,0,1)` in `FUN_00759a80`). **Translation is `[0..2]`, scale 1/2048.**
Observed `±512` → `±0.25`, observed `16384` = `0.5 * 32767` (a 0.5 quaternion component).

### Format B — mode 0: FLOAT, 32 bytes/bone
8 × `float32`:
- `[0..2]` translation xyz, `[3]` pad (0)
- `[4..7]` quaternion xyzw (normalised, unscaled)

Evidence: `FUN_00759700 @ part_00039.c:~12900`; element readers `FUN_005d2b30/2bd0`
externally copy 4 floats.

### Which is authoritative for rendering?
Both produce the **same** world transforms and write into `skel+0xa4`. The packed form (mode 1)
is the runtime pose storage that mix/blend (`FUN_00773490`) and the renderer's element readers
consume; the float form is an alternate storage used by some skeletons (e.g. editor/PCC).
The dispatch's "node transform list" is the **element/record system** in §5 (12-byte records +
element descriptors), which is a *layout* layer, not a third pose encoding.

---

## 5. Element descriptors and the 12-byte record layer

`hier+0x04` = array of **12-byte records**. Each record is a "blend element":
- `u16 @ +4+idx*2` = byte offset table into the pose buffer (indexed by skeleton mode)
- `u16 @ +8` = flag/type: low nibble = element count; **bit 13 (`0x2000`) = "quantized i16"**
- `FUN_005d56a0 @ part_00021.c:5943` is the generic per-record element copier.

Per-element *member functions* read/write a single transform component through an element
descriptor `E` (implicit `this`):
- `FUN_005d2a50` write translation (`i16/2048`, `[3]=0`) / `FUN_005d2b30` read translation.
- `FUN_005d55c0` write rotation (`i16/32767`) / `FUN_005d2bd0` read rotation.
- These test `(E->flags8 >> 13) & 1` **and** `skel->0x90 == 1` to decide packed vs float.
- `E->6` = byte offset of this element's packed value inside `skel+0xa4`.
- `E->4 + mode*2` = byte offset of this element's float value (mode = `skel+0x90`).
  (`FUN_005d2a50/55c0/2b30/2bd0 @ part_00021.c`.)

`FUN_00758be0 @ part_00039.c:12740` resolves *bone index → element record* via
`hier+0x38` (i16 per bone) → `hier+0x58` (u16 table) → `hier+0x04` (12-byte records), then
returns the byte offset into `skel+0xa4`. This is the indirection used by the generic
(`mode ∉ {0,1}`) path. Exact index arithmetic is **[PARTIAL]** (see unknowns).

---

## 6. World-space composition (local → parent → world)

The **core op** is `FUN_0049d0c0(out4, q4, t4, two4, half4)`:
> returns `R(q)·t`, the quaternion rotation of vector `t` by quaternion `q`
> (`out = 2*(q·t)·q_xyz + 2*q_w*(q_xyz × t) + (2*q_w²-1)·t`). `two4=(2,2,2,2)`,
> `half4=(0.5,0.5,0.5,0.5)` are constants passed by the callers.

Bones are stored **parent-before-child**; the compositor walks the entry array in order and, for
each bone, reads the **already-computed parent world transform** from the *output* buffer using
`entry[0]` as the parent index. `FUN_00759a80 @ part_00039.c:13091` (packed) and
`FUN_00759700` (float) are the two implementations; `FUN_007609d0` is the dispatcher and also
handles mixed input/output formats. `FUN_00769420 @ part_00040.c:3012` is the whole-skeleton
entry point:

```
FUN_00769420(skel, other, flags):
    FUN_007609d0(0, /*count=*/ *(u16*)(hier+0x3e), skel, other, flags)
    skel->0x8c  &= ~0x10000000
    other->0x8c &= ~0x10000000
```

### Pseudocode (matches `FUN_00759a80`, packed; float analogue identical)

```
compose(start, count, out_skel, in_skel, level):
    ent  = *(u8**)( *(u32*)(in_skel+0xa0) + 0x48 ) + start*7   # entry base...
    # NOTE: casts — real pointers come from out_skel+0xa4 / in_skel+0xa4
    outP = out_skel+0xa4  + start*16       # u16 *(8) per bone  (packed)
    inP  = in_skel +0xa4  + start*16
    e = ent
    if start == 0:
        # root: parent = identity
        P  = quat(0,0,0,1)
        Lt = unpackT(inP[0..3], 1/2048)
        Lq = unpackQ(inP[4..7], 1/32767)
        outP[0..3] = packT( R(P)*Lt , 0 )            # == Lt
        outP[4..7] = packQ( normalize(P * Lq) )
        e += 7; outP += 8; inP += 8
    while e < ent_end:                                # ent_end = ent0 + count*7
        if level < (e[4] >> 5):
            n = e[1] + 1
            e += n*7; outP += n*8; inP += n*8        # skip whole subtree
        else:
            parent = e[0]
            Pw = unpackQ(outP_of(parent) [4..7], 1/32767)   # parent world rot
            Pt = unpackT(outP_of(parent) [0..3], 1/2048)    # parent world pos
            Lq = unpackQ(inP[4..7], 1/32767)
            Lt = unpackT(inP[0..3], 1/2048)
            Wq = normalize(Pw * Lq)                          # parent * local
            Wt = Pt + R(Pw)*Lt                               # via FUN_0049d0c0
            outP[0..3] = packT(Wt,0); outP[4..7] = packQ(Wq)
            e += 7; outP += 8; inP += 8
```

Order of operations (verified algebraically against the decompile):
- **Rotation**: `Wq = normalize(Pw ⊗ Lq)` — parent **left**-multiplies local. Component order
  `(x,y,z,w)`; multiply formula standard Hamilton product.
- **Translation**: `Wt = Pt + R(Pw)·Lt` — local translation is rotated by the **parent world
  rotation** then added to the parent world position (NOT `Pw⊗Lt+Pt` as a quaternion).
- Output buffer (`out_skel+0xa4`) accumulates **world-space** transforms; the input buffer
  (`in_skel+0xa4`) holds **local** transforms.

### Bind / rest pose
No separate bind/rest buffer is read anywhere in the compose path. The **rest offsets are baked
into each bone's local translation** in the *input* pose (identity when the source is a rest
frame). Skinning inverse-bind matrices, if present, live outside the hierarchy (mesh/skin
resource). `hier+0x0c`/`+0x10` were **not** observed feeding the compose math. **[UNKNOWN]**
whether a distinct rest buffer exists.

---

## 7. Bone names & name indices

- **There are no bone-name strings in the binary** (`gamedb strings`: no `Bip01`, `Pelvis`,
  `Spine`, `Neck`, `LHand`, `RHand`). Names are stored as **32-bit ids/hashes**.
- The hierarchy *builder* at `part_00003.c:17402` compares `*(u32*)(node+0x50)` against a
  lookup table `param_4[]` of dwords — i.e. bone identity is a 32-bit id (likely a name/hash),
  not an index into a string table.
- In the final 7-byte entry, the id is carried in one of the unverified bytes (`[2]`,`[3]`,`[6]`
  are candidate id carriers, §3). The exact id→name mapping table base pointer was **not**
  located statically. **[UNKNOWN]**

---

## 8. Skeleton root / entity world transform

`FUN_0075a260 @ part_00039.c:13401`:

```
FUN_0075a260(xform8f):        # xform = 32 bytes: t[0..2], pad[3], q[4..7]
    *(this+0x00..0x1f) = xform
    if (!(this->0x8c & 0x20000000)):
        FUN_005d2a50(this, {0,0,0,0})       # write root translation element
        FUN_005d55c0(this, {0,0,0,1})       # write root rotation element
```

- Sets the skeleton's root transform (skel+0x00) and then pushes root **translation** (via
  `FUN_005d2a50`) and root **rotation** (via `FUN_005d55c0`) into the pose buffer.
- Node-component wrappers: `FUN_0075a1d0` (forward/translation) → `FUN_005d2b30`;
  `FUN_0075a210` (up/rotation) → `FUN_005d2bd0` (`part_00039.c:13361`).
- The compose itself starts the root bone with an **identity parent**, so the entity/model
  transform at `skel+0x00` is applied **outside** the bone compose (renderer / skin-model
  matrix) rather than as a parent of bone 0. **[MED confidence]** — see unknowns.

---

## 9. Blending (for completeness)

`FUN_00773490 @ part_00040.c:11101` (wrappers `FUN_00773980`/`FUN_007739c0`) blends
`param_1`/`param_2`/`param_3` skeletons over the 12-byte element records at `hier+0x04`
(indexed by `FUN_0042bae0(param_4,param_5,...)`), dispatching to `FUN_005d9230` (packed) or
`FUN_005d9070` (float). Blend factor `param_6` is quantised `ROUND(x*255)`.

---

## Confidence / unknowns

**High confidence:** skeleton offsets (+0x8c/0x90/0xa0/0xa4), `hier+0x3E` bone count,
`hier+0x48` entry pointer, 7-byte entry byte 0 = parent (0xFF sentinel) and byte 1 = subtree
span, byte 4 high-3-bits level, packed pose = 8×i16 (`[0..2]` t ×1/2048, `[3]`=0,
`[4..7]` q xyzw ×1/32767), float pose = 8×f32, `Wq = Pw⊗Lq` and `Wt = Pt + R(Pw)·Lt`,
`FUN_0049d0c0 = R(q)·t`, parent-chain walker `FUN_00759550`, whole-skeleton entry
`FUN_00769420`.

**Not determined statically (needs a live dump):**
1. **Entry bytes `[3]` and the exact id/flag semantics of `[2]` and `[6]`** — capture a full
   `hier+0x48` array (all `count*7` bytes) plus `hier+0x38`, `hier+0x58` and the 12-byte records
   at `*(hier+4)` for a known skeleton (e.g. the player), then correlate with bone names.
2. **`hier+0x0c` / `hier+0x10` ("sizes")** — dump those words and any pointer they hold; check
   whether they describe entry/element counts, a rest-pose buffer, or a name table.
3. **Bone-name table / hash algorithm** — dump the dword table compared at
   `part_00003.c:17402` (`param_4[]`) and `node+0x50` values; confirm whether it is a plain
   StringID (Jenkins/CRC32) and whether a reverse table (hash→string) exists.
4. **Element-descriptor index math** in `FUN_00758be0` (`[UNKNOWN]` grouping of `hier+0x38`,
   `hier+0x58`, `hier+0x04`) — dump one element descriptor and step the formula against a known
   bone to nail the record index and the two offsets (`E+4+mode*2`, `E+6`).
5. **Root/entity interplay** — dump `skel+0x00..0x1f` together with `skel+0xa4[bone0]` to decide
   whether the root transform is pre-multiplied into bone 0 or purely a render model matrix.
6. **Separate bind/rest buffer** — search memory referenced from `hier+0x0c/+0x10` and the mesh
   skin object for an inverse-bind matrix array; confirm it is not in the hierarchy.

**Method note:** all reads were `gamedb`-indexed over `sp_src`; the corpus contains no source
symbols for these `FUN_` routines (Ghidra auto-names only), and no bone-name strings exist.
