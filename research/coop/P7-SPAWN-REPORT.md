# P7 — ProgressionCharacterSelector decoded; dock spawner → Ah Tabai — 2026-10-10

Built from the **pristine** forge only (`…\DataPC_Havana.forge.pristine`, 768,344,064 B,
mtime 2026-10-04 — **untouched**). The **live** `DataPC_Havana.forge` was **not written**
(its mtime is still 17:04:43 and its size 770,228,311 = the earlier P6). The game was
**not** run.

| file | size (B) | sel id | DR (belt-and-braces) |
|---|---:|---|---|
| `D:\bf4_mod\DataPC_Havana_modP7.forge`  | **770,228,384** | Ah Tabai `0x062EA6444C` | Ah Tabai |
| `D:\bf4_mod\DataPC_Havana_modP7b.forge` | **770,228,389** | Duncan Walpole `0x0751BAB7D4` | Duncan |

Tool: `bf-coop\tools\make_hv_spawnp7.py` (builder + verifier).
Decode probes: `_p7_decode.py`, `_p7_scan.py`, `_p7_brute.py`, `_p7_dump3.py`,
`_p7_filleddr.py`, `_p7_verify.py`.

---

## 1. `ProgressionCharacterSelector` — decoded layout

`crc32("ProgressionCharacterSelector") = 0x9F1F876B` (verified alongside
`SpawningSpecification=0xFC668456`, `SpawnNPCParams=0x94D05600`,
`DynamicReference=0x9F1640AF`, `ProgressionCharacter=0x6266BD5F`).

From the AC4BFSP decompile (`C:\Users\Administrator\bf4_re\sp_src`):

* **Class registration** `FUN_01ba4bb0` (`part_00243.c:12957`):
  ```
  FUN_00a51370("ProgressionCharacterSelector", 0, 0x9f1f876b, desc)
  FUN_00a4f9f0(0x6266bd5f, obj, PTR_PTR_02a9d6c8)   // member: a ProgressionCharacter
  FUN_00a53540()
  ```
  → the class has exactly **one** member: a reference to a `ProgressionCharacter`.

* **Deserializer** (FastLoadSerializer callback) `FUN_01bb1620` (`part_00244.c:5861`):
  ```
  if (stream_avail < 9) FUN_009f0990();          // needs 9 bytes
  FUN_009f55c0(0x6266bd5f, obj+0, PTR_PTR_02a9d6c8);
  ```

* **Reference reader** `FUN_009f55c0` (`part_00065.c:2101`) — reads from the cursor:
  ```
  [u8 flag][u64 id]                 // 9 bytes, cursor += 9
  flag == 0  ->  *field = find-or-create(id)   // FUN_00a0bde0(id_lo, id_hi, 0)
  flag != 0  ->  FUN_00a4b6b0(...)             // other path
  ```
  i.e. **flag 0 = "a file-id reference is present"**, and `id = 0` = the empty object.
  (Same reader is used by `DynamicReference` for its packed duplicate: `00 <u64 dup>`.)

* **Serialized object form** (validated on the live stream): each nested object is
  `[u64 ownId][u32 classHash][payload]`, ownIds sequential from the record id. For the
  five P6 hosts the selector object is e.g. dock host `Cell00435/GEN_ObjectCarrier_Crate_Generic_001`
  → `ownId 0x0A293DA858`, `classHash @payload+0x20D`, payload 15 B:
  ```
  00 | 00 00 00 00 00 00 00 00 | 03 03 00 00 00 00
  flag   id  (empty -> no char)     small trailing flags
  ```

**Which bytes hold the id:** the selector's single candidate id is the **8 bytes at
`classHash + 5 … + 12`** (payload byte 1..8 of the 9-byte ref); the flag byte is at
`classHash + 4`.

**What the pristine data actually holds.** A read-only sweep of the whole pristine forge
(`_p7_scan.py`, `_p7_filleddr.py`):

* **2536 selector occurrences over all 1573 Havana spawner hosts — the id is ZERO in 100 %
  of them** (flag = 0, id = 0). The selector's `ProgressionCharacter` reference is
  serialized **empty** everywhere; there is no per-spawner character stored in it.
* All **213** *filled* character `DynamicReference`s in Havana live in **mission**
  datablocks (`DataBlock_SQ02M*`, `Cell00560/561/562/592 SQ02_M40_*`); **none** in an
  ambient cell. The `CHR_G_M_Assassin 0x7815F7672` read in the P6 live log therefore came
  from a `SQ02_M40` mission domino that loads with Havana — **not** from the dock spawner.
* `atkbf list ProgressionCharacter` → **0 files**: a ProgressionCharacter is a runtime type,
  not a forge resource (the guard archetypes, e.g. `HAV_Guard_Progression_*`, are DataLayers).

So the selector is an *eligibility/override* slot, and in vanilla Havana it is always
"empty" → the engine falls back to the host's archetype default.

---

## 2. The edit

**Task 2 choice (by code semantics, not guesswork):** fill the selector's single candidate
id with the target character's `.EntityBuilder` u64. That is exactly the slot the
deserializer reads, and `flag == 0` already selects the `find-or-create(id)` path, so it is
a **same-length, in-place 8-byte write**; the flag byte is untouched. Belt-and-braces: also
fill the `SpawnNPCParams → DynamicReference` (P6's edit) so both the selector and the DR
name the character.

| cell / record | selector classHash | id bytes (before → after) | char DR |
|---|---|---|---|
| 00435 / `GEN_ObjectCarrier_Crate_Generic_001` (id `0xA293DA84A`) | +0x20D | id @+0x212 `00×8` → `4c 44 a6 2e 06 00 00 00` | +0x105 `af40169f 03 00×18` → filled |
| 00435 / `GEN_CWL_SOC_ACGA_Sailor_smoking_pipe_standing_001` | +0x21B | id @+0x220 `00×8` → same | +0x113 |
| 00435 / `GEN_CWL_SOC_ACGA_man_fishing_standing_009` | +0x23B | id @+0x240 `00×8` → same | +0x113 |
| 00434 / `GEN_ObjectCarrier_Crate_Generic_001` | +0x20D | id @+0x212 `00×8` → same | +0x105 |
| 00434 / `GEN_ObjectCarrier_Barrel_005` | +0x20D | id @+0x212 `00×8` → same | +0x105 |

Ah Tabai LE = `4c 44 a6 2e 06 00 00 00` (`0x062EA6444C` → `…\CHR_U_AhTabai.EntityBuilder`).
Duncan LE = `d4 b7 ba 51 07 00 00 00` (`0x0751BAB7D4` → `…\CHR_U_Duncan_Walpole.EntityBuilder`).
The filled DR core is `af40169f 0103 <u64> 00 <u64>` (primary at +6, dup at +15).

Membership lists untouched; record/container sizes unchanged; repack = append-at-EOF +
TOC-repoint (Adler-32 init 0).

---

## 3. Verification (self-check + independent re-parse)

```
== bind == 0x62EA6444C -> DataPC_extra_chr\CHR_U_AhTabai\CHR_U_AhTabai.EntityBuilder
[Cell00434_DataBlock] resources=303 memberCount=95  blob 736019 B
[Cell00435_DataBlock] resources=212 memberCount=44  blob 1148301 B
== wrote D:\bf4_mod\DataPC_Havana_modP7.forge size=770228384 ==
  Cell00434 blob-match=True  SEL id=0x62EA6444C DR 0x62EA6444C/0x62EA6444C OK (x2)
  Cell00435 blob-match=True  SEL id=0x62EA6444C DR 0x62EA6444C/0x62EA6444C OK (x3)
  pristine untouched size=768344064
RESULT: ALL CHECKS PASS
```

Independent TOC diff vs pristine (by entry index):

```
pristine entries=4484
P7  entries=4484  changed=2 -> idx2585 Cell00434_DataBlock 1e2933f9 -> 2dcc0000 ; idx2590 Cell00435_DataBlock 1e362b01 -> 2dd73b13
P7b entries=4484  changed=2 -> idx2585 Cell00434_DataBlock 1e2933f9 -> 2dcc0000 ; idx2590 Cell00435_DataBlock 1e362b01 -> 2dd73b1a
```

Exactly the two edited cells were appended+repointed; every other entry is byte-for-byte
at its pristine offset/size. The builder also asserts that **only** the selector id bytes
(8) and the DR core (23) change per record — no other byte moved.

---

## 4. How / when it appears in game (NOT tested — game not run)

Back up the live forge, copy `DataPC_Havana_modP7.forge` over `DataPC_Havana.forge`, load a
Havana save. The three `Cell00435` and two `Cell00434` ambient dock stations sit within
~2–6 m of the player's Havana load point (104.5, −74.2, 2.2) and exist during ordinary
free roam — no mission/event. If the spawner honours the selector/DR character, Ah Tabai
spawns **at each host**; `P7b` is the identical experiment with Duncan Walpole.

### Honest caveat (read this)

* The selector's member type is `ProgressionCharacter`, and **no `ProgressionCharacter`
  resource exists in the 664,387-entry file list** (`atkbf list ProgressionCharacter` → 0).
  This edit therefore stores an **EntityBuilder id** in a ProgressionCharacter slot. The
  reader `FUN_009f55c0` does **not** type-check the id (it calls `find-or-create(id_lo,id_hi,0)`),
  so it loads — but if the selector's *consumer* casts the object to a ProgressionCharacter
  the reference may be ignored. This is the strongest **data** lever available and must be
  confirmed in game.
* The P6 precedence (a filled `SpawnNPCParams` DR alone did not yield Ah Tabai) is why the
  selector edit is added; P7 keeps both so the two routes are covered in one file.
* The "generic Assassin" seen at load in P6 was a `SQ02_M40` mission domino, not the dock
  host — so the P6 null result may also mean the dock spawner never fired. If P7 shows no
  Ah Tabai, the next cheap step is a Frida `FUN_009f55c0` hook during a dock load to confirm
  the selector now hands `0x062EA6444C` to the spawner (its `id!=0` will be visible as the
  first non-zero selector read).
