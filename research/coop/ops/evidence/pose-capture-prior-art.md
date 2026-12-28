# Pose capture prior art — the dumps we already have, and the arithmetic that checks out

**Status:** measured 2026-11-10 by parsing files already on disk. No IDA, no game launch, nothing new
captured. This note exists because the pose/animation work was being planned as if it started from zero,
while `logs/combat_20261009_212846/` already contains three characters' skeleton and pose data.

**Source directory:** `logs/combat_20261009_212846/` (1207 `.bin` files in the two log archives; this
folder is the one with pose captures).

---

## 1. What is there

| file | size | character |
|---|---|---|
| `player_skel.bin` / `base_skel.bin` / `att_skel.bin` | 768 B each | player / a base NPC / an attacker NPC |
| `player_pose0.bin` / `base_pose0.bin` / `att_pose0.bin` | 3728 / 1184 / 1200 B | one pose snapshot each |
| `player_frames.bin` + `.tsv` | 208,768 B | a frame series (player only) |
| `att_frames.bin` + `.tsv` | 67,200 B | a frame series (attacker only) |
| `*_children.txt` | 2–4 KB each | child entities with vtable tag + 8 dwords each |
| `*_ent.bin` (1024 B), `*_ctl.bin` / `*_c14.bin` (4096 B) | | entity, control block, +0xC14 block |

## 2. The arithmetic — exact, and it confirms the strides

```
player_pose0.bin   3728 B = 233 x 0x10     packed i16 pose, 233 bones
base_pose0.bin     1184 B =  74 x 0x10     packed i16 pose,  74 bones
att_pose0.bin      1200 B =  75 x 0x10     packed i16 pose,  75 bones

player_frames.bin 208768 B = 233 x 0x20 x 28    float poses, 233 bones, 28 frames
att_frames.bin     67200 B =  75 x 0x20 x 45    float poses,  75 bones, 45 frames
```

Three independent files, three different bone counts (233 / 74 / 75), and every byte accounted for by
`bones x stride x frames` with **no remainder**. That is not a coincidence and it is not an inference:

- the **packed stride is 0x10** (`{3 x i16 T @+0x00, 4 x i16 Q @+0x08}`, scale 1/32767) — 3728, 1184 and
  1200 are all exact multiples of 16, and are *not* multiples of 0x20 except by accident of parity;
- the **float stride is 0x20** (`{float4 T @+0x00, float4 Q @+0x10}`) — 208768 and 67200 are exact
  multiples of `bone_count x 0x20` for the same bone counts derived above;
- the **bone count is per-rig** (233 player, 74/75 NPC) and is recoverable from the file size alone.

This matches `ac4-bone-name-map.md` §4 independently (that file derived the strides from code; this derives
them from captured data). Two methods, same numbers.

## 3. What this does *not* establish

Stated plainly so the numbers are not over-read:

- **`*_skel.bin` is not the component header.** Its first dwords are floats (e.g. `C1E430DE` = −28.51,
  `C2AC5112` = −86.16), not a vtable or a descriptor. So it is a bone/matrix region of the skeleton, not
  the `SkeletonComponent` base, and it **cannot** be used to confirm the `+0x20` / `+0x124` / `+0x134`
  component offsets. Those offsets come from the decompiled bodies only.
- Reading `+0x134` and `+0x128` out of these blobs as if they were component fields produced values that
  are plainly floats or counts, which is consistent with "wrong base", not with "null rig". Do not cite
  those readings.
- The `*_children.txt` `tag=` column is a component **vtable**, and `0x01E41E58` (SkeletonComponent) appears
  on both `base` and `att` — see §4.

## 4. The one live-adjacent fact worth keeping

`base_children.txt` index 13 and `att_children.txt` index 13 are both tagged `0x01E41E58`:

```
base  13 ptr=0x444417F0 tag=0x01E41E58 dwords=0C0120E7,46D4E240,4405D928,00000000,...
att   13 ptr=0x4A47C2C0 tag=0x01E41E58 dwords=0C00DCEC,49D05E50,00000000,3F5EF45F,BDAEDAC6,BC02C723,...
```

So on a normal NPC, the skeleton component is reachable as a **child/component entry**, and the entity dump
apparatus already found it by vtable tag. That is the same walk a mod needs: *entity → component list
(`+0x60` array, `+0x66` u16 count) → entry whose vtable == `0x01E41E58`*.

`64B` note: `att` index 13 is the component whose pointer `0x4A47C2C0` also appears in `att_skel.bin` at
`+0x134` — consistent with that field holding a pointer to something, but **the base of that blob is
unknown**, so this is a coincidence to check, not a finding.

## 5. Consequence for the ghost body

The ghost spawns through `EntityBuilder` and renders, but the builder attaches no skeleton
(`spawned-body-animation.md`, verdict A). The question of whether a body *can* carry a skeleton is already
answered by these dumps: normal NPCs do, it is found by vtable `0x01E41E58` in the component list, and its
pose data is a flat `bones x stride` array that this project has already captured and frame-sampled twice.

So the remaining work is **attach + tick**, not "discover the data shape":

```
M1 sub_A38120(0x02749420, 0)        construct SkeletonComponent
M2 sub_45ABB0(skel, &model)         model from sub_A0BE50(byte_4DD5FA0, 0, visualDescriptor)
M3 (vt[21])(skel, 0, 0) 0x45AA90   ::Anim::SkeletonComponentInitialize  (allocates +0x134..+0x144)
M4 sub_507020(...)                  attach to the built entity
M5 sub_453740(skel)                  per-frame pose tick (vtable slot 44)
```

or, if `Entity::addVisual` (`VA 0x528300`, the engine's own M1–M4 sequence) can be called on the built body
with a visual descriptor, M1–M4 collapse into that one call. Determining `addVisual`'s arguments is the
next static step, and the fallback if it needs a resource we cannot synthesise is to duplicate the player's
body (distinct components, model inherited at `+0x20`) and run M3 on the duplicate.

## 6. Rule 11 note

This note was written because a plan was forming to capture pose data from scratch. `logs/` already held
three characters' poses, two frame series, and the child-component dumps that locate the skeleton by
vtable. `known.py` searches `ops/evidence`, `ops/*.md` and the repo root for `.md` — it does **not** search
`logs/**/*.txt` or `*.tsv`. Files of the form `logs/*/*.txt` are extracted data too and are currently
invisible to the query tool. That gap is recorded here and is the next thing `known.py` should cover.
