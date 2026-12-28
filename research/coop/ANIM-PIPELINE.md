# AC4 Black Flag (SP, x86 32-bit) — Animation / Pose Pipeline

Static analysis over the Ghidra SP corpus `C:\Users\Administrator\bf4_re\sp_src`.
Builds on `POSE-SPEC.md` (skeleton object, hierarchy, packed/float formats, local→world compose).
Every claim cites `FUN_xxx @ part_NNNNN.c:line`. Confidence tags: **HIGH / MED / LOW / UNKNOWN**.
Read-only: no game process was touched.

---

## 0. TL;DR

* `FUN_0042b970` / `FUN_0042b8b0` are **NOT** the per-frame composer. They are the **frame-bound
  active-pose publisher** (`b970`: rotate which of the 3 world buffers `+0x138` points at) and a
  **lazy pose-format reconcile + compose** (`b8b0`). **HIGH**.
* The actual local→world compose for a character is `FUN_00769420(+0x138, +0x134, level)` called
  from the c14 anim-object update methods. **HIGH**.
* `+0x134` = **LOCAL pose input** (what the anim graph writes), `+0x138` = **ACTIVE WORLD output**,
  `+0x13c/+0x140/+0x144` = a 3-deep world-output pool that `+0x138` rotates over. **HIGH**.
* Skinning read = `FUN_0075d700` extracts `+0x138`'s world pose (`skel+0xa4`) into a per-bone
  transform array, consumed by the `FUN_00c9xxxx` renderer (`part_00085.c`). **MED-HIGH**.
* **Safest per-frame pose-override injection:** detour `FUN_00769420` entry and rewrite the
  **input** skeleton `+0x134` (`skel+0xa4`, honouring `skel+0x90` packed/float) before calling the
  original; or, for a render-guaranteed override, detour `FUN_0075d700` and rewrite the **world**
  buffer just as the renderer reads it. **MED-HIGH**.

---

## 1. The c14 "walk child" object and its six pointer slots

Class vtable = `0x01E41E58` (`*in_ECX = &PTR_FUN_01e41e58` at `FUN_004498f0 @
part_00003.c:17012`, and again `part_00003.c:20012`). The slot cluster is initialised by
`FUN_0044feb0 @ part_00003.c:22107` (lines `22119`–`22175`) and torn down by
`part_00002.c:13449`–`13485`.

| Offset | Type | Meaning | Conf | Evidence |
|---|---|---|---|---|
| `+0x120` | byte | "compose blocked" latch (checked `== '\0'` before composing) | MED | `FUN_0043ace0 @ part_00003.c:6994` |
| `+0x124` | ptr | anim resource handle used to derive the root xform resource | MED | `part_00003.c:22153`; `part_00002.c:8062`, `13665`, `14274` |
| `+0x128` | ptr | **hierarchy / animation resource** passed to skel init | HIGH | `FUN_0044feb0 @ 22128,22138,22148`; `FUN_00769200 @ part_00002.c:8058` |
| `+0x130` | skel ptr | extra skeleton built by `FUN_0044dbf0` (`FUN_0076df20`, 0xc0 B obj), level-bound `FUN_0076fca0(+0x130,5,0xffff)` | MED | `FUN_0044feb0 @ 22118-22131`; `FUN_0044dbf0 @ part_00003.c:20408`; `FUN_0076fca0 @ part_00040.c:8464` |
| `+0x134` | skel ptr | **LOCAL pose input** (source of compose) | HIGH | `FUN_00769420(+0x138,+0x134,…)` @ `part_00002.c:8070`, `part_00003.c:7007`, `22162` |
| `+0x138` | skel ptr | **ACTIVE WORLD pose output** (destination of compose) | HIGH | same cites; rotated by `b970` |
| `+0x13c` | skel ptr | world-pool buffer P1 (alias of `+0x138` at init) | HIGH | `FUN_0044feb0 @ 22151`; `b970 @ part_00002.c:8095` |
| `+0x140` | skel ptr | world-pool buffer P2 | HIGH | `FUN_0044feb0 @ 22152`; `b970 @ 8097,8106,8109` |
| `+0x144` | skel ptr | world-pool buffer P3 | HIGH | `FUN_0044feb0 @ 22173`; `b970 @ 8102,8113,8117` |
| `+0x148` | ptr | separate obj from `FUN_006a9f20(+8,+0x128)` | LOW | `FUN_0044feb0 @ 22179-22183` |
| `+0x2c4` | i32 | last-frame id vs `FUN_0045c1b0()` (b970 gate) | HIGH | `b970 @ part_00002.c:8091,8093,8129` |
| `+0x335` | byte | bit `0x20`=compose-pending, `0x40`=param-compose-pending | HIGH | `FUN_0043ace0 @ 6991,6996,7009,7011` |
| `+0x88` | u16 | compose level = `>>3 & 7` | HIGH | `FUN_0043ace0 @ 7008`; `part_00003.c:7036` |

Init reads (`FUN_0044feb0`): `+0x134 = FUN_0076df20(hier,0,fmt)`, `+0x138 = FUN_0076df20(...)`,
`+0x140 = FUN_0076df20(...)`, `+0x13c = +0x138`, then `FUN_00769420(+0x138,+0x134,5)` and two
`FUN_0076df80(C/+0x144, +0x138, 5, 0xffff)` copies. So all three pool skeletons are pose-capable
copies of the same hierarchy (`+0x128`); they have **no distinct rest/bind semantics** — they are
a publish pool.

**Slot map answer (Q2):**
* (a) local pose input the anim system writes → **`+0x134`**
* (b) world pose output → **`+0x138`** (the *active* member of the `+0x13c/+0x140/+0x144` pool)
* (c) rest/bind skeleton → **none of the six** (no separate rest buffer found; rest offsets are baked
  into the LOCAL translations, matching POSE-SPEC §6). `+0x130` is a level-5 reference skeleton, not
  a rest buffer. **[UNKNOWN]** whether `+0x130` doubles as bind/rest.
* (d) scratch/blend → the two non-active members of `+0x13c/+0x140/+0x144`.

---

## 2. Q1 — `FUN_0042b970` and `FUN_0042b8b0`

### 2.1 `FUN_0042b970` @ `part_00002.c:8079` — frame-bound active-buffer publisher

```c
undefined4 FUN_0042b970(void) {
  FUN_00d587f0();
  iVar5 = FUN_0045c1b0();                       // frame/anim clock id
  if (*(int *)(in_ECX + 0x2c4) == iVar5) goto LAB_0042ba98;   // already published this frame
  ...
     iVar6 = *(int *)(in_ECX + 0x13c);          // P1
     if (*(int *)(in_ECX + 0x138) == iVar6) {   // active==P1 -> next=P2
       *(in_ECX + 0x138) = *(in_ECX + 0x140);
       skel_old(+0x8c) |= 0x40000000;           // mark old full
       skel_new(+0x8c) &= 0xbfffffff;           // clear "current" on new
       skel(+0x144,+0x8c) |= 0x40000000;
     } else if (active != P2) { active = P1 ... } // else branch rotates to P3
  ...
  *(bool *)(*(in_ECX + 0x138) + 0x9c) = (*(byte *)(in_ECX + 0x88) & 0x38) != 0;
  *(in_ECX + 0x2c4) = iVar5;                    // stamp frame
LAB_0042ba98:
  cVar4 = FUN_0042b8b0();
  ...
}
```

So it **rotates the active world-pose pointer** `+0x138` over the pool `+0x13c/+0x140/+0x144`
(triple-buffer publish), toggles flag bit `0x40000000` on each skeleton's `+0x8c` (current/in-use),
pushes the active skeleton into an attachment slot when `*(*(+8)+0xb0) != 0`
(`part_00002.c:8120-8125`), and is **gated to once per frame** by `+0x2c4` vs `FUN_0045c1b0()`.
It does **not** itself do the full local→world compose; it ends by calling `FUN_0042b8b0`.

### 2.2 `FUN_0042b8b0` @ `part_00002.c:8049` — lazy pose-format reconcile + compose

```c
undefined4 FUN_0042b8b0(void) {
  if (*(int *)(*(int *)(in_ECX + 0x138) + 0x90) !=      // active OUT format ...
      *(int *)(*(int *)(in_ECX + 0x134) + 0x90)) {      // ... != LOCAL source format
    FUN_00769200(*(in_ECX + 0x128), 0, *(*(in_ECX + 0x134) + 0x90));  // re-bind OUT at src format
    skel_138(+0x8c) &= 0xf7ffffff;                      // clear 0x08000000
    ... build root xform local_30 (FUN_0075a260) ...
    FUN_00769420(*(in_ECX + 0x138), *(in_ECX + 0x134), 5);   // compose LOCAL -> WORLD
    return 1;
  }
  return 0;
}
```

It only composes when the two skeletons' **pose formats differ** (`skel+0x90`, see POSE-SPEC §4),
migrating the output to the source format then running the whole-skeleton composer
`FUN_00769420 @ part_00040.c:3012` at level 5. Otherwise it is a no-op.

### 2.3 Who calls them (per frame?)

| Caller | Site | Role |
|---|---|---|
| `FUN_00431e90(char)` | calls `b970` @ `part_00002.c:13664` | character update; then copies root xform into `+0xd0..+0xf0` (`13672-13677`) |
| `FUN_00432930(void)` | calls `b970` @ `part_00002.c:14281`, then `FUN_00769150(+0x138,5)` @ `14283` | per-frame compose path |
| `FUN_0043ace0(char,void*)` | calls `b970` @ `part_00003.c:7005`, then `FUN_00769420(+0x138,+0x134, lvl)` @ `7007` | main "compose if pending" |
| `b970` itself | calls `b8b0` @ `part_00002.c:8131` | format reconcile |

`FUN_00453740 @ part_00004.c:388` → `FUN_00431e90(0)` (`395`) is the character tick.
`FUN_0043ae80 @ part_00003.c:7054` → `FUN_00432930` (`7060`).
`FUN_0043ace0` has ~30 call sites incl. the renderer (`FUN_0063a880 @ part_00026.c:2714`) and
gameplay (`part_00007.c:2257…`, `part_00008.c`).

**Answer:** they operate on the c14 cluster; `b970` **swaps/publishes** the active skeleton pointer
and `b8b0` **composes on format change**. Both run per frame (frame-gated), but they are the
publish/format layer, not the primary composer.

---

## 3. Q2 — per-frame update chain for one character

```
[anim graph evaluates]                         writes LOCAL pose -> c14+0x134  (skel+0xa4),
                                               sets c14+0x335 bit 0x20
        |
FUN_00453740 (entity tick)  @ part_00004.c:388
   -> FUN_00431e90(0)       @ part_00002.c:13643
        -> FUN_0042b970     @ 13664   (rotate active +0x138 / publish)
        -> (root xform copy +0xd0..+0xf0 @ 13672)
        |
FUN_0043ace0(1,0) @ part_00003.c:6984   [gate: +0x335 & 0x20]
   -> FUN_0075a260(local_30)   @ 7004/7006   (root transform, POSE-SPEC §8)
   -> FUN_0042b970()           @ 7005        (-> possibly FUN_0042b8b0 -> FUN_00769420)
   -> FUN_00769420(+0x138, +0x134, (+0x88>>3)&7)  @ 7007   <<< LOCAL -> WORLD COMPOSE
   -> clear c14+0x335 bit 0x20 @ 7009
        |
FUN_00432930 @ part_00002.c:14266  (alt path via FUN_0043ae80)
   -> FUN_0042b970()           @ 14281
   -> FUN_00769150(+0x138, 5)  @ 14283      (in-place / alternate compose entry)
        |
[renderer] FUN_0063a880 @ part_00026.c:2699
   -> FUN_0043ace0(1,0)        @ 2714   (ensure world composed)
   -> FUN_0075d700(array, +0x138) @ 2728   <<< reads WORLD pose
   -> FUN_00c9xxxx(...)        @ 2733/2738/2742/2749  <<< skin/render buffers
   -> FUN_0075d860(+0x138, array) @ 2752
   -> FUN_00769400 / FUN_00769420 @ 2754/2757 (re-compose variants)
```

Compose dispatch is `FUN_007609d0(start,count,out,in,level) @ part_00039.c:17723`, reached via
`FUN_00769420 @ part_00040.c:3012` (`out=param_1, in=param_2`), `FUN_00769150 @ part_00040.c:2830`
(in-place) and `FUN_00769400 @ part_00040.c:3002` (→ `FUN_00761300`). `FUN_0076df80 @
part_00040.c:6840` is the pose **copy** used to seed the pool buffers.

---

## 4. Q3 — who reads the world pose for skinning / GPU bone data

`FUN_0075d700(dst_array, skel) @ part_00039.c:15681` reads `skel+0xa4` bone-by-bone (mode-aware,
`skel+0x90`) and writes **8 floats/bone** (`t.xyz, pad, q.xyzw`) into `dst_array`:

```c
uVar4 = *(ushort *)(*(skel+0xa0) + 0x3e);        // bone count
... psVar5 = (short*)( entryoffset + *(skel+0xa4)); // packed mode 1
    *param_1 = psVar5[0]*0.00048828125; ...      // translation
    param_1[4..7] = psVar5[4..7]*3.051851e-05;   // quaternion
... param_1 += 8;                                // per-bone array
```

`FUN_0075d860(skel, src_array) @ part_00039.c:15750` is the inverse (inject array → `skel+0xa4`,
sets `skel+0x8c |= 0x10000000`).

The consumer of that array in the render path is the middleware block `part_00085.c`:
`FUN_00c9e7d4 @ part_00085.c:39727` writes per-bone translation+rotation into the skin object
(`*(param_1+0x18c8+iVar9*4)*0x60 + 0x70 + param_2`, stride `0x60`) — i.e. the **rendering
per-bone transform / constant buffer**. `FUN_00c9e123 @ 39253` and `FUN_00c9d79b @ 38590` are
sibling submitters.

**Call chain (Q3):**
`game/animation tick → FUN_0063a880 (character render/skin update) → FUN_0043ace0 (world compose) →
FUN_0075d700 (extract world pose from c14+0x138) → FUN_00c9e7d4 / FUN_00c9e123 (build per-bone
render transforms) → GPU`.
Confidence **MED-HIGH**: the data direction (skel+0xa4 → per-bone array → renderer buffers) is
HIGH; the precise 0xc9 roles are inferred from their stores, not from named symbols (corpus has no
symbols).

---

## 5. Q4 — per-frame order and recommended injection point

### Order (one character, one frame)
1. **Anim graph writes LOCAL pose** into `c14+0x134` (`skel+0xa4`), raises `c14+0x335 |= 0x20`.
2. `FUN_0042b970` rotates/publishes the **active world slot** `c14+0x138` over
   `+0x13c/+0x140/+0x144` and (on format change) `FUN_0042b8b0` composes.
3. `FUN_00769420(+0x138, +0x134, level)` **reads LOCAL, writes WORLD**.
4. `FUN_0063a880` → `FUN_0075d700(+0x138)` **reads WORLD** → `FUN_00c9xxxx` builds render
   transforms → GPU; `FUN_0075d860` may write back.

### Where the LOCAL buffer is consumed
The LOCAL pose (`in_skel = +0x134`) is read only inside the compose dispatcher
`FUN_007609d0 @ part_00039.c:17723` (unpack at POSE-SPEC §6), invoked by `FUN_00769420` (`step 3`),
`FUN_00769150`, `FUN_00769400`, and by `FUN_0076df80`s copy path. Nothing reads `+0x134` for
rendering directly — the renderer reads the composed WORLD `+0x138`.

### Recommendation
* **Primary (feed the engine compose — attachments/dynamics see the override):** detour
  **`FUN_00769420` at entry**; when the `in` skeleton (`param_2`) is the target `c14+0x134`, rewrite
  its pose buffer `in_skel+0xa4` (respecting `in_skel+0x90`: packed i16 16 B/bone, or float 32 B/bone
  — POSE-SPEC §4) *before* calling the original. This is after the pool rotation, so the modified
  LOCAL is composed into whichever WORLD buffer `+0x138` currently points at in the **same** frame.
  Also apply the same hook to `FUN_00769150` (`+0x138` in-place) and `FUN_00769400`/`FUN_0076df80`
  if the relevant title path uses them; or hook the single chokepoint `FUN_007609d0` to cover all.
* **Robust (guarantee the rendered frame, bypass-agnostic):** detour **`FUN_0075d700` at entry** and
  overwrite `skel+0xa4` (WORLD) for the active `c14+0x138` — this is exactly the read the renderer
  performs, so the same frame always skins the override regardless of which compose path ran. Cost:
  the engine's downstream compose (step 3 in `FUN_0063a880`, `2754/2757`) will not see it.
* **Do NOT** write `c14+0x138`'s WORLD buffer *before* `FUN_0042b970`/`FUN_00769420`: `b970` rotates
  the pointer and step 3 overwrites the buffer, discarding the edit. Write WORLD only *after* the
  last compose and *before* the `FUN_0075d700` read.

A per-frame plugin should run its write in the window **[after anim eval] → [FUN_00769420 reads
`+0x134`]** for the LOCAL route, or **[after last compose] → [FUN_0075d700 reads `+0x138`]** for the
WORLD route.

---

## 6. Unknowns / confidence

**HIGH:** six-slot cluster ownership, `+0x134`=LOCAL in / `+0x138`=ACTIVE WORLD out, 3-buffer pool
`+0x13c/+0x140/+0x144` rotated by `b970`, `b970` frame-gated, `b8b0` format-reconcile+compose,
`FUN_00769420(+0x138,+0x134,lvl)` as the character composer, `FUN_0075d700` reading `skel+0xa4`.

**MED:** `+0x130` = level-5 reference skeleton (skeleton, but role not proven); the exact 0xc9
renderer roles; `FUN_0042b300 @ part_00002.c:7744` iterating `+0x13c..+0x144`.

**UNKNOWN (needs a live dump):**
1. **No distinct rest/bind skeleton** among the six — confirm by dumping all six `+0x90/+0xa0/+0xa4`
   and their pose buffers for one skeleton; check whether `+0x130` holds a rest pose.
2. **Identity of `FUN_0044dbf0` / `+0x130`** and `FUN_006a9f20 @ +0x148`.
3. **Exact `FUN_00769150` arg list** (decompiler shows only 3 of the 5 `FUN_007609d0` params) —
   disassemble the call at `part_00002.c:14283` to recover level/other.
4. **Which compose entry the shipped title uses per case** (`FUN_00769420` vs `FUN_00769150` vs
   `FUN_00769400`) — breakpoint each and log `(out_skel,in_skel,level)`.
5. **The 0xc9 renderer's full role** (matrix palette vs constant buffer) — dump
   `*(param_1+0x18c8+…)*0x60+0x70` for a known bone.

*Live dump that resolves most:* for the player `c14`, log each frame: `+0x134/+0x138/+0x13c/+0x140/
+0x144` pointers, their `+0x90` formats, the first N bytes of `+0xa4` on each, and the caller of
`FUN_00769420`; then a call-stack trace at `FUN_0075d700`. That pins the consume order and the
LOCAL/WORLD routing directly.
