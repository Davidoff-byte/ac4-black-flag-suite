# P2b retarget + P3 true-data-spawn — report (2026-10-10)

Tooling: `bf-coop/tools/make_hv_spawn.py` (new: adds a brand-new character Entity
record + membership + meta), `bf-coop/tools/make_hv_place.py` (existing, retarget),
`bf-coop/tools/verify_p3.py` (independent verifier). Inputs are always the pristine
forge (`…\DataPC_Havana.forge.pristine`); the live `DataPC_Havana.forge` was NOT touched.

## (A) ASSASSIN `.EntityBuilder` id table (resolved via `atkbf list` / `atkbf resolve64`)

| character | `.EntityBuilder` id (u64) | resolved path |
|---|---|---|
| Adéwalé | `0x048915F8FF` | `DataPC_extra_chr\CHR_U_Adewale\CHR_U_Adewale.EntityBuilder` |
| Ah Tabai | `0x062EA6444C` | `DataPC_extra_chr\CHR_U_AhTabai\CHR_U_AhTabai.EntityBuilder` |
| James Kidd / Mary Read | `0x048915F963` | `DataPC_extra_chr\CHR_U_Mary_Read(JamesKidd)\CHR_U_Mary_Read(JamesKidd).EntityBuilder` |
| Mary Read (plain) | `0x0751BAB7D0` | `DataPC_extra_chr\CHR_U_Mary_Read\CHR_U_Mary_Read.EntityBuilder` |
| Mary Read (prisoner) | `0x08E443A9C2` | `…CHR_U_Mary_Read_Prisoner.EntityBuilder` |
| Duncan Walpole | `0x0751BAB7D4` | `DataPC_extra_chr\CHR_U_Duncan_Walpole\CHR_U_Duncan_Walpole.EntityBuilder` |
| Duncan Walpole (naked) | `0x08A32995C6` | `…CHR_U_DuncanWalpole_Naked.EntityBuilder` |
| Anne Bonny | `0x048915F995` | `DataPC_extra_chr\CHR_U_Anne_Bonny\CHR_U_Anne_Bonny.EntityBuilder` |
| Anne Bonny (quartermaster) | `0x083F1052A1` | `…CHR_U_Anne_Bonny_Quatermaster.EntityBuilder` |
| Blackbeard | `0x02C0A3D226` | `DataPC_extra_chr\CHR_U_BlackBeard.EntityBuilder` |
| Edward (default) | `0x02C0A3FCE0` | `DataPC_extra_chr\CHR_P_EdwardKenway_Default.EntityBuilder` |
| Edward (standard) | `0x099A958CF0` | `DataPC_extra_chr\CHR_U_EdwardKenwayStandard.EntityBuilder` |
| generic assassin | `0x07815F7672` | `DataPC_extra_chr\CHR_G_M_Assassin.EntityBuilder` (used by SQ02_M40 mission cells 560/561/562/592) |

## (B1) P2b retarget — `D:\bf4_mod\DataPC_Havana_modP2b.forge` (768,344,581 B)

Cell `DataBlock_FirstMate_AdeWale` (2 records), record `HAV_Load_FirstMate_AdeWale_001`,
Entity classHash `0x0984415E`, payload@cell+0x7A, `CHAR_SIG` at payload+0x126:

| field | before | after |
|---|---|---|
| DynamicReference primary payload+0x12C | `0x48915F8FF` (Adéwalé) | `0x062EA6444C` (Ah Tabai) |
| DynamicReference dup payload+0x135 | `0x48915F8FF` | `0x062EA6444C` |

Container 517→517 B (same-length u64 write), TOC repointed, appended @0x2DCC0000.
Verify: re-read eb=0x62EA6444C dup=0x62EA6444C; resolves to `CHR_U_AhTabai.EntityBuilder`.

## (B2) P3 TRUE data spawn — `D:\bf4_mod\DataPC_Havana_modP3.forge` (783,378,861 B)

Host cell `Cell01364_DataBlock` (main Havana free-roam city cell, GridCellDataBlock
`0xAC2BBF68`). A **brand-new** Entity record was appended to the cell stream:

| field | value |
|---|---|
| new resource name | `HAV_Spawn_Assassin_Walpole_001` (30 chars = template nameLen, size-preserving) |
| new fresh key (id) | `0x0BF4D0001` (unused; not a file-list hash, not a live/member key) |
| classHash | `0x0984415E` (Entity) |
| 4×4 translation (payload+0x3E) | `(105.000, -74.000, 3.600)` (basis identity) |
| DynamicReference primary/dup | `0x0751BAB7D4` = `CHR_U_Duncan_Walpole.EntityBuilder` |
| meta entry | appended (`rid=0xBF4D0001 size=579 flags=1`), meta count 869→870 |
| membership (res[0] payload) | spliced `[1][0xBF4D0001][0x0]` at payload0+0x12A9, **memberCount 476→477** |
| res[0] len / meta[0].sz | +10 each |

Clone source = pristine `HAV_Load_FirstMate_AdeWale_001` (the only free-roam Havana
character record shape with a valid DynamicReference). Verify dump: 870 resources /
870 meta (sizes 1:1), new record id=0xBF4D0001 trans=(105,-74,3.6) w=1.0 eb=dup=0x751BAB7D4,
memberCount=477 last=0xBF4D0001; pristine `Cell01364_DataBlock` has no such record (869);
P3's `DataBlock_FirstMate_AdeWale` binding untouched (0x48915F8FF).

### Where to look in-game (NOT tested — game not run)
- **P2b:** deploy as `DataPC_Havana.forge`, load a Havana save; wherever
  `HAV_Load_FirstMate_AdeWale_001` renders at Havana world-load the actor shows **Ah Tabai**.
- **P3:** deploy as `DataPC_Havana.forge`, load a Havana save; a **new Duncan Walpole**
  character is placed in the Havana harbour area at city coords **(105, −74, 3.6)** —
  ~9 m west of `GEN_DockingPoint_001` at (114.4, −73.7, 3.5), i.e. the area around a typical
  Havana save (~(100,−74)). It has a fresh key, so the engine find-or-creates it on cell load.

## Structural findings (new)
1. A GridCellDataBlock payload carries an **authoritative memberCount u32 at payload+0x0D**
   (Cell01364: 476 = entries; DataBlock_FirstMate_AdeWale: 1, while a naive marker run
   over-counts to 2 because a *global-ref list* follows the membership list). The existing
   `make_hv_place.py --add-membership` ignores this count → it can splice at the wrong offset;
   `make_hv_spawn.py` uses `base + count*stride` and bumps the count.
2. A stream record's u32 at record+0x4 is the **payload length**, not the record size;
   the container meta `size` field is the full record size (12 + nameLen + headerLen + payloadLen).
3. FirstMate character records are **ship-local** (translations ~(0, ±0.42, −2.57)), so that
   cell cannot host a world-coordinate street spawn — P3 therefore hosts in `Cell01364_DataBlock`.
