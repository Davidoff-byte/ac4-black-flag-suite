# P3b — Ah Tabai spawn 2.5 m in front of the player (2026-10-10)

Output: **`D:\bf4_mod\DataPC_Havana_modP3b.forge`** — **783,379,423 B**
Built from the pristine forge only (`…\DataPC_Havana.forge.pristine`, unchanged,
768,344,064 B). The live `DataPC_Havana.forge` was **not** touched (its mtime is
still 15:15:02, the earlier P3 deploy). Game **not** run.

Builder: `bf-coop/tools/make_hv_spawn_p3b.py` (derived from `make_hv_spawn.py`).
Independent verifier: `bf-coop/tools/verify_p3b.py` (result: **ALL CHECKS PASS**).

## 1. The heading math (game convention, not guessed)

Player Havana load transform from the running-game log:

```
pos  = (104.5, -74.2, 2.2)        # player feet
quat = (0, 0, 0.287, 0.958)       # (x, y, z, w)
```

The game's own convention is used (`bf-coop/tools/anim_act_test.py` reads a live
player exactly this way):

```
th  = 2 * atan2(qz, qw) = 2*atan2(0.287, 0.958) = 0.58215 rad = 33.35459°
fwd = (sin th, cos th)  = (0.549819, 0.835284)     # unit forward in world XY
```

Front position (2.5 m ahead, on the dock surface z=3.6, **not** the player's 2.2):

```
front = player_xy + 2.5 * fwd = (105.87455, -72.11179, 3.600)
```

*(Mirror-sign candidate, in case the yaw sign convention were flipped:
`fwd=(-0.5498, 0.8353)` → `(103.1255, -72.1118, 3.6)`. Not used; the repo tool is
authoritative.)*

Orientation — the record is turned so Ah Tabai **faces the player**. Basis
convention from `bf-coop/tools/sprint_drive2.py::face()` (row0=`(dy,-dx)`,
row1=`(dx,dy)`; the entity's local **+Y** is its forward). `parse_basis("yaw:D")`
sets `row1 = (-sin D, cos D)`; requiring `row1 = -fwd` gives:

```
D = atan2(fwd.x, -fwd.y) = 146.6454°
row0 = (-0.835284, +0.549819)     row1 = (-0.549819, -0.835284)
verify: basis row1 · (-fwd) = 1.000000   (exactly facing the player)
```

## 2. PRIMARY — new character record (brand-new-key technique, as P3)

Host cell `Cell01364_DataBlock` (Havana free-roam city cell, GridCellDataBlock
`0xAC2BBF68`). Record cloned from pristine `HAV_Load_FirstMate_AdeWale_001`
(`DataBlock_FirstMate_AdeWale`); **579 B** record, appended to the cell stream.

| field | before (template) | after (new record) |
|---|---|---|
| resource name | `HAV_Load_FirstMate_AdeWale_001` | `HAV_Spawn_Assassin_AhTabai_001` (30 ch = template nameLen) |
| record id (payload+0x1) | `0x96BDE4917` | **`0x0BF4D0002`** (fresh; P3 used …0001) |
| classHash | `0x0984415E` (Entity) | `0x0984415E` |
| 4×4 translation (payload+0x3E) | ship-local (0, 0.42, −2.57) | **(105.8745, −72.1118, 3.6000)** w=1.0 |
| 4×4 basis (payload+0x0E…) | template | yaw:146.6454 → faces player |
| DynamicReference primary (payload+0x126+6) | `0x048915F8FF` (Adéwalé) | **`0x062EA6444C` (Ah Tabai)** |
| DynamicReference dup (payload+0x126+15) | `0x048915F8FF` | `0x062EA6444C` |
| meta entry | — | `rid=0xBF4D0002 size=579 flags=1` (16 B) |
| meta count | 869 | **870** |
| membership (res[0] payload) | — | spliced `[1][0xBF4D0002][0x0]` at payload0+0x12A9 |
| membership count (payload+0x0D) | 476 | **477** |
| res[0] len / meta[0].sz | — | +10 each |

Resolution: `0x062EA6444C` → `DataPC_extra_chr\CHR_U_AhTabai\CHR_U_AhTabai.EntityBuilder`.

## 3. LABELLED FALLBACKS (in the SAME forge, in case the engine ignores new records)

* **CONTROL-A** (existing, same cell, free-roam): relocate the existing in-world
  Entity **`CIT_WaitForPlayerArrival_Havana`** — trans `(46.7743, −44.0192, 3.6120)`
  → `(105.8745, −72.1118, 3.6000)` (payload+0x3E), id `0x9AEF5B376`.
  NB: this record carries **no** character DynamicReference (the only `CHAR_SIG` in
  `Cell01364_DataBlock` belongs to the ship `NAV_UNI_SCH_AFleet_TheRevenge_001`), so
  it **cannot** be rebound to Ah Tabai — it is a *positional* control only.
* **CONTROL-B** (character record, relocated **and rebound**): in
  `DataBlock_FirstMate_AdeWale`, **`HAV_Load_FirstMate_AdeWale_001`** — trans
  `(0, 0.4224, −2.5669)` → `(105.8745, −72.1118, 3.6000)`; DynamicReference
  primary+dup `0x048915F8FF` → **`0x062EA6444C`** (Ah Tabai). Caveat: that record is
  scene/ship-bound, so it may only appear when its scene loads — the true free-roam
  bet is the new record.

Both controls sit at the **same** in-front position (per spec); if the loader honours
everything they will overlap. Repack appends both edited cell containers at EOF and
repoints the two TOC entries:
`Cell01364_DataBlock` @0x2DCC0000 (15,034,836 B), `DataBlock_FirstMate_AdeWale`
@0x2EB169D4 (523 B).

## 4. Verification (`verify_p3b.py` — fresh re-parse, independent of the builder)

```
1. integrity      pristine/P3b Cell01364        res 869 / 870, meta 1:1, sizes_ok=YES
                  pristine/P3b DataBlock_FirstMate_AdeWale  res 2 / 2, sizes_ok=YES
2. new record     HAV_Spawn_Assassin_AhTabai_001  id=0xBF4D0002  trans=(105.8745,-72.1118,3.6000)
                  eb=0x62EA6444C dup=0x62EA6444C  basis row1·(-fwd)=+1.000000 (faces player)
3. membership     memberCount=477 last=0xBF4D0002 (present)
4. control-A      CIT_WaitForPlayerArrival_Havana trans=(105.8745,-72.1118,3.6000)
5. control-B      HAV_Load_FirstMate_AdeWale_001 trans=(105.8745,-72.1118,3.6000) eb=dup=0x62EA6444C
6. pristine       Cell01364 has no HAV_Spawn_Assassin_AhTabai_001 (869 res); control-A still (46.7743,-44.0192,3.6120)
7. only 2 cells   4484 entries both forges; non-edited entries differing = 0
8. sizes          pristine 768,344,064 (unchanged); P3b 783,379,423
==== RESULT: ALL CHECKS PASS ====
```

## 5. Deploy / look-in-game (NOT tested)

Copy `DataPC_Havana_modP3b.forge` → `DataPC_Havana.forge` (back up first) and load a
Havana save. The player loads at ≈(104.5, −74.2) facing ≈(0.55, 0.84); **Ah Tabai**
should stand 2.5 m directly ahead at **(105.87, −72.11, 3.6)** facing the player.
If nothing appears, the appended new record was ignored — then a moved
`CIT_WaitForPlayerArrival_Havana` (CONTROL-A) and/or the rebound FirstMate
(CONTROL-B) are the diagnostic.
