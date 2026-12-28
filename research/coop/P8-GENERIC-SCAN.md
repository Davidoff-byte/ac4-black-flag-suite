# P8 — every pristine-Havana reference to the generic Assassin `0x7815F7672`

Read-only scan of `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\DataPC_Havana.forge.pristine` (never written).
Pattern: little-endian `72 76 5f 81 07 00 00 00`.

## RAW pass (forge file bytes)

Raw hits: **6**

| file offset | enclosing DataBlock entry |
|---:|---|
| 0x22E8DB16 | Cell00560_DataBlock |
| 0x22F5C7D7 | Cell00561_DataBlock |
| 0x234A0DDF | Cell00562_DataBlock |
| 0x2358C0D6 | Cell00592_DataBlock |
| 0x25F1E8AD | DataBlock_SQ02M40_The_Sage_Body |
| 0x26624504 | DataBlock_SQ12M30_Kill_El_Tiburon_Body |

## STREAM pass (decompressed container `files`)

Stream hits: **83** across **7** DataBlock entries.

| DataBlock entry | stream off | record | class | id | ctx | spawner? |
|---|---:|---|---|---|---|---|
| Havana | 0x1B109 | Loader_Havana_Extras | 0x02071BC3 | 0x79DD73898 | BARE | - |
| Cell00560_DataBlock | 0x52C1B | SQ02_M40_ninja_domino_004 | 0x0984415E | 0x889252464 | DR-primary | npc,dr |
| Cell00560_DataBlock | 0x52C24 | SQ02_M40_ninja_domino_004 | 0x0984415E | 0x889252464 | DR-dup | npc,dr |
| Cell00561_DataBlock | 0x360BB | SQ02_M40_ninja_domino_002 | 0x0984415E | 0x88925104C | DR-primary | npc,dr |
| Cell00561_DataBlock | 0x360C4 | SQ02_M40_ninja_domino_002 | 0x0984415E | 0x88925104C | DR-dup | npc,dr |
| Cell00562_DataBlock | 0x393D9 | SQ02_M40_soldier_abduction_001 | 0x0984415E | 0x7FD8805CB | DR-primary | npc,dr |
| Cell00562_DataBlock | 0x393E2 | SQ02_M40_soldier_abduction_001 | 0x0984415E | 0x7FD8805CB | DR-dup | npc,dr |
| Cell00562_DataBlock | 0x3C3AC | SQ02_M40_ninja_domino_001 | 0x0984415E | 0x88925042A | DR-primary | npc,dr |
| Cell00562_DataBlock | 0x3C3B5 | SQ02_M40_ninja_domino_001 | 0x0984415E | 0x88925042A | DR-dup | npc,dr |
| Cell00592_DataBlock | 0x735A6 | SQ02_M40_ninja_domino_003 | 0x0984415E | 0x889251BCE | DR-primary | npc,dr |
| Cell00592_DataBlock | 0x735AF | SQ02_M40_ninja_domino_003 | 0x0984415E | 0x889251BCE | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x2C09 | SQ02_M040_SC040_Domino_SageEscape | 0x0984415E | 0x79840259D | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x2C12 | SQ02_M040_SC040_Domino_SageEscape | 0x0984415E | 0x79840259D | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x2D25 | SQ02_M040_SC040_Domino_SageEscape | 0x0984415E | 0x79840259D | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x2D2E | SQ02_M040_SC040_Domino_SageEscape | 0x0984415E | 0x79840259D | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x2E41 | SQ02_M040_SC040_Domino_SageEscape | 0x0984415E | 0x79840259D | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x2E4A | SQ02_M040_SC040_Domino_SageEscape | 0x0984415E | 0x79840259D | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x2F5D | SQ02_M040_SC040_Domino_SageEscape | 0x0984415E | 0x79840259D | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x2F66 | SQ02_M040_SC040_Domino_SageEscape | 0x0984415E | 0x79840259D | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x8BE4 | SQ02_M40_assassin_ambush_001 | 0x0984415E | 0x7FA89918F | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x8BED | SQ02_M40_assassin_ambush_001 | 0x0984415E | 0x7FA89918F | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x9670 | SQ02_M40_assassin_ambush_002 | 0x0984415E | 0x8344E5F58 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x9679 | SQ02_M40_assassin_ambush_002 | 0x0984415E | 0x8344E5F58 | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x9A37 | SQ02_M40_assassin_ambush_003 | 0x0984415E | 0x8344E699A | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x9A40 | SQ02_M40_assassin_ambush_003 | 0x0984415E | 0x8344E699A | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x9DFE | SQ02_M40_assassin_ambush_004 | 0x0984415E | 0x8344E73E7 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x9E07 | SQ02_M40_assassin_ambush_004 | 0x0984415E | 0x8344E73E7 | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0xA1C5 | SQ02_M40_assassin_ambush_005 | 0x0984415E | 0x8344E74D1 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0xA1CE | SQ02_M40_assassin_ambush_005 | 0x0984415E | 0x8344E74D1 | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0xA58C | SQ02_M40_assassin_ambush_006 | 0x0984415E | 0x8344E75B7 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0xA595 | SQ02_M40_assassin_ambush_006 | 0x0984415E | 0x8344E75B7 | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0xA97A | SQ02_M40_assassin_ambush_007_jumper | 0x0984415E | 0x8344E7CDB | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0xA983 | SQ02_M40_assassin_ambush_007_jumper | 0x0984415E | 0x8344E7CDB | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0xD3E8 | SQ02_M40_Coord_Ambush_infinite | 0x0984415E | 0x8350258B2 | DR-primary | spec,npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0xD3F1 | SQ02_M40_Coord_Ambush_infinite | 0x0984415E | 0x8350258B2 | DR-dup | spec,npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0xD4F0 | SQ02_M40_Coord_Ambush_infinite | 0x0984415E | 0x8350258B2 | DR-primary | spec,npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0xD4F9 | SQ02_M40_Coord_Ambush_infinite | 0x0984415E | 0x8350258B2 | DR-dup | spec,npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x14E6D | SQ02_M40_tiburon_ambushers_001 | 0x0984415E | 0xA14AADD78 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x14E76 | SQ02_M40_tiburon_ambushers_001 | 0x0984415E | 0xA14AADD78 | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x15882 | SQ02_M40_woodes_ambushers_001 | 0x0984415E | 0xA2D3AD435 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x1588B | SQ02_M40_woodes_ambushers_001 | 0x0984415E | 0xA2D3AD435 | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x15CE9 | SQ02_M40_ducasse_ambushers_001 | 0x0984415E | 0xA2D3AD54A | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x15CF2 | SQ02_M40_ducasse_ambushers_001 | 0x0984415E | 0xA2D3AD54A | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x16150 | SQ02_M40_tiburon_ambushers_002 | 0x0984415E | 0xA2DA8D3A5 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x16159 | SQ02_M40_tiburon_ambushers_002 | 0x0984415E | 0xA2DA8D3A5 | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x165B7 | SQ02_M40_tiburon_ambushers_003 | 0x0984415E | 0xA2DA8D3A9 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x165C0 | SQ02_M40_tiburon_ambushers_003 | 0x0984415E | 0xA2DA8D3A9 | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x16A0E | SQ02_M40_tiburon_ambushers_004 | 0x0984415E | 0xA2DA8D3AD | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x16A17 | SQ02_M40_tiburon_ambushers_004 | 0x0984415E | 0xA2DA8D3AD | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x16E74 | SQ02_M40_woodes_ambushers_002 | 0x0984415E | 0xA2E9184F9 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x16E7D | SQ02_M40_woodes_ambushers_002 | 0x0984415E | 0xA2E9184F9 | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x172DA | SQ02_M40_woodes_ambushers_003 | 0x0984415E | 0xA2E9184FD | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x172E3 | SQ02_M40_woodes_ambushers_003 | 0x0984415E | 0xA2E9184FD | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x17730 | SQ02_M40_woodes_ambushers_004 | 0x0984415E | 0xA2E918501 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x17739 | SQ02_M40_woodes_ambushers_004 | 0x0984415E | 0xA2E918501 | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x17B97 | SQ02_M40_ducasse_ambushers_002 | 0x0984415E | 0xA2E918552 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x17BA0 | SQ02_M40_ducasse_ambushers_002 | 0x0984415E | 0xA2E918552 | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x17FFE | SQ02_M40_ducasse_ambushers_003 | 0x0984415E | 0xA2E918556 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x18007 | SQ02_M40_ducasse_ambushers_003 | 0x0984415E | 0xA2E918556 | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x18455 | SQ02_M40_ducasse_ambushers_004 | 0x0984415E | 0xA2E91855A | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x1845E | SQ02_M40_ducasse_ambushers_004 | 0x0984415E | 0xA2E91855A | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x18D0A | SQ02_M40_shooting_ambushers_001 | 0x0984415E | 0xC4297CAC0 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x18D13 | SQ02_M40_shooting_ambushers_001 | 0x0984415E | 0xC4297CAC0 | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x1928F | SQ02_M40_shooting_ambushers_002 | 0x0984415E | 0xC438A9E97 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x19298 | SQ02_M40_shooting_ambushers_002 | 0x0984415E | 0xC438A9E97 | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x196F7 | SQ02_M40_shooting_ambushers_003 | 0x0984415E | 0xC438AA025 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x19700 | SQ02_M40_shooting_ambushers_003 | 0x0984415E | 0xC438AA025 | DR-dup | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x1A35E | SQ02_M40_player_agile_attak | 0x0984415E | 0xDC3C427A3 | DR-primary | npc,dr |
| DataBlock_SQ02M40_The_Sage_Body | 0x1A367 | SQ02_M40_player_agile_attak | 0x0984415E | 0xDC3C427A3 | DR-dup | npc,dr |
| DataBlock_SQ12M30_Kill_El_Tiburon_Body | 0x40202 | SQ12_M30_SC070_Animate_Assassin01 | 0x0984415E | 0xBF94D7AE6 | DR-primary | spec,npc,dr |
| DataBlock_SQ12M30_Kill_El_Tiburon_Body | 0x4020B | SQ12_M30_SC070_Animate_Assassin01 | 0x0984415E | 0xBF94D7AE6 | DR-dup | spec,npc,dr |
| DataBlock_SQ12M30_Kill_El_Tiburon_Body | 0x4084C | SQ12_M30_SC070_Animate_Assassin02 | 0x0984415E | 0xBF94D7AE7 | DR-primary | spec,npc,dr |
| DataBlock_SQ12M30_Kill_El_Tiburon_Body | 0x40855 | SQ12_M30_SC070_Animate_Assassin02 | 0x0984415E | 0xBF94D7AE7 | DR-dup | spec,npc,dr |
| DataBlock_SQ12M30_Kill_El_Tiburon_Body | 0x40E96 | SQ12_M30_SC070_Animate_Assassin03 | 0x0984415E | 0xBF94D7AE8 | DR-primary | spec,npc,dr |
| DataBlock_SQ12M30_Kill_El_Tiburon_Body | 0x40E9F | SQ12_M30_SC070_Animate_Assassin03 | 0x0984415E | 0xBF94D7AE8 | DR-dup | spec,npc,dr |
| DataBlock_SQ12M30_Kill_El_Tiburon_Body | 0x93975 | SQ12_M30_Escape_Assassin_Domino | 0x0984415E | 0xD40B66CDC | DR-primary | npc,dr |
| DataBlock_SQ12M30_Kill_El_Tiburon_Body | 0x9397E | SQ12_M30_Escape_Assassin_Domino | 0x0984415E | 0xD40B66CDC | DR-dup | npc,dr |
| DataBlock_SQ12M30_Kill_El_Tiburon_Body | 0x93A91 | SQ12_M30_Escape_Assassin_Domino | 0x0984415E | 0xD40B66CDC | DR-primary | npc,dr |
| DataBlock_SQ12M30_Kill_El_Tiburon_Body | 0x93A9A | SQ12_M30_Escape_Assassin_Domino | 0x0984415E | 0xD40B66CDC | DR-dup | npc,dr |
| DataBlock_SQ12M30_Kill_El_Tiburon_Body | 0x93BAD | SQ12_M30_Escape_Assassin_Domino | 0x0984415E | 0xD40B66CDC | DR-primary | npc,dr |
| DataBlock_SQ12M30_Kill_El_Tiburon_Body | 0x93BB6 | SQ12_M30_Escape_Assassin_Domino | 0x0984415E | 0xD40B66CDC | DR-dup | npc,dr |
| DataBlock_SQ12M30_Kill_El_Tiburon_Body | 0x93CC9 | SQ12_M30_Escape_Assassin_Domino | 0x0984415E | 0xD40B66CDC | DR-primary | npc,dr |
| DataBlock_SQ12M30_Kill_El_Tiburon_Body | 0x93CD2 | SQ12_M30_Escape_Assassin_Domino | 0x0984415E | 0xD40B66CDC | DR-dup | npc,dr |

## Hits per DataBlock entry

- `DataBlock_SQ02M40_The_Sage_Body` — 58
- `DataBlock_SQ12M30_Kill_El_Tiburon_Body` — 14
- `Cell00562_DataBlock` — 4
- `Cell00560_DataBlock` — 2
- `Cell00561_DataBlock` — 2
- `Cell00592_DataBlock` — 2
- `Havana` — 1
