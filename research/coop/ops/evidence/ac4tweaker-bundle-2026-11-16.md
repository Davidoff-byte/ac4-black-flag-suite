# AC4Tweaker 2.3 RE bundle — what it actually is (verified 2026-11-16)

**Source:** `AC4Tweaker_RE.zip`, 12,928,757 B, sha256 `245b19c9…075b91`, shared by rdev-rna / BF-RW.
**Local copy:** `D:\AC4-RE\ac4tweaker\` (kept **out** of git — third-party data file, see §6).
**Verified against:** `AC4BFSP.exe` md5 `2058342866688f780c8b34526a65bc35`, 45,056,040 B — the same
binary this project targets.

---

## 1. The claim, and what is actually in it

The bundle was described as *"a tool that names every single function in the game"*. **That is not what
it does, and the bundle's own README says so.**

| file | what it really is |
|---|---|
| `ida/apply_tweaker_names_AC4BFSP_1.08.py` | applies **41** names (`Tweaker_*`) at 41 fixed addresses |
| `hashes/Hashes.hl` | crc32 → name dictionary, **820,037 entries** — classes, property ids, bone names, material parameters, tags (**not** functions) |
| `ida/AC4Tweaker.asi.i64` | IDA db of the **ASI mod** (~51 functions), not of the game |
| `AC4TWEAKER.md` (37 KB) | the actual RE write-up: per-feature ASI VA + game VAs/globals/vtables, with proofs |
| `related/*.md`, `related/messenger/req*.md` | BF-RW research notes the write-up references |
| `scripts/*.py` | throwaway capstone/pefile helpers, hard-coded local paths |

So: **41 named functions + an 820k name dictionary.** The dictionary is the valuable part, and for this
project it is more useful than a function namer would have been — property ids have been the opaque
numbers we could not name.

## 2. Verification performed (not taken on trust)

```
declared count  820,037
parsed entries  820,037
file consumed   22,947,626 of 22,947,626 bytes   EXACT
unique hashes   820,037
crc32 check     3000/3000 sampled entries satisfy hash == zlib.crc32(name)
our class map   5,626 / 5,627 class ids present (100.0%)
                5,625 names agree with ours
```
Bone names confirmed present and matching `ac4-bone-name-map.md` exactly:
`Head 0x07C159A2`, `Hips 0xDED10611`, `LeftHand 0xB675F36C`, `Reference 0x2C52CBB0`.

## 3. A real caveat: crc32 collides, and the dictionary keeps one name per hash

```
crc32("UIPresentDayVoiceover")         = 0xE503E276
crc32("pccrowdassassinationactive")    = 0xE503E276    <-- same hash
```
The dictionary returns `pccrowdassassinationactive`; our class map says `UIPresentDayVoiceover`, which
came from the **name pointer inside the class-info** — the authoritative source.

**Rule:** for a class id, the class-info name pointer wins. The dictionary is a hint for ids we have no
other name for (property ids, bone hashes, material params). With 820k names, ~78 collision pairs are
expected, so this is a property of the method, not a defect in the file.

Also note the count is inflated by case variants — the same logical name appears as
`AdditionalHullDamage_Percentile`, `additionalhulldamage_percentile` and
`ADDITIONALHULLDAMAGE_PERCENTILE`. Three entries, one name.

## 4. Cross-checks against our own findings

Confirmed independently (all `[VERIFIED]` in their write-up, matching ours):
- `World = 0x54D4D0`; components `entity+0x60`, count **u16 at +0x66** — identical to ours.
- Player `0x70E810(world)` — identical.
- `0x5200C0(entity, classinfo)` = component getter. **This is the function our own units gate already
  lists as a callee with no unit** (`NO SIZE CHECK 005200C0`) — now it has a name and a signature.
- Class-info: descriptor count **u16 at +0x54**, size at `+0x18`.
- Class registry by crc: `0xA33F00(*0x4DD9920, crc)`.

New to us, and useful:
- **Entity handles**: `World+0x80` array, count `+0x84`; handle = `{obj, soft rc, hard rc, u64 id}`.
  This is the handle layer the project has been approximating.
- **Bone world matrices**: count `0x426310`, by index `0x42B810`, handle `0x4234A0`, world matrix
  `0x4A1C90` — *"call on the game thread only"*. Relevant to F3 pose parity: we no longer need to
  re-derive how to read a bone's world transform.
- Camera mgr `*0x2ABE514`, copy `0x410070` (+0x10 pos, +0x20 quat, +0xC8 FOV, +0x44/+0x48 near/far).
- Time scale `*(i32*)0x4DD3E80` (10000 = 1.0x); frame cap `[0x25A5524]`, read in `0xA04700`.

## 5. What this changes for the project

1. **`known.py` can now resolve hashes.** `py -3.14 ops/tools/known.py 0xE503E276` → name;
   `known.py hull` → `hull`, `AddMastDamageToHullDamage`, `AdditionalHullDamage_Percentile`, …
   This is the capability that turns "a struct full of offsets" into named fields.
2. **41 functions can be named in our IDB** by running their script (it targets exactly this exe).
   Includes `Entity_GetComponentByClass`, `Entity_FindComponentSlot`, `World_FindManagerByClass`,
   `SkelComp_GetBoneCount/GetBoneByIndex`, `BoneHandle_GetWorldMatrix`, `ClassRegistry_FindByCrc`.
3. **A second, independent source for the class/entity model** — which is exactly the kind of
   cross-check rule 7 asks for.

## 6. Handling / licence

`Hashes.hl` ships with **AC4Tweaker**, the owner's own ASI mod, and is not ours to redistribute.
It is therefore kept at `D:\AC4-RE\ac4tweaker\` and **not committed**. `known.py` looks for it at that
path, at `ref/ac4tweaker/hashes/Hashes.hl`, or wherever `AC4_HASHES` points. If the bundle is used in a
release, credit AC4Tweaker and rdev-rna/BF-RW; do not ship the 23 MB data file.

## 7. Not established

- Whether the dictionary's property-id coverage reaches the specific structures this project cares about
  (ship attributes, perception, boarding). Sample lookups work; coverage is unmeasured.
- The `AC4TWEAKER.md` interpretations are marked UNVERIFIED by their author; treat the offsets as leads
  with a second source (our own IDB) before acting on them.
- The 41 names are the ASI author's inference from behaviour. Names are labels; addresses are the facts.
