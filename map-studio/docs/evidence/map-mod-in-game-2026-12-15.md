# Map mod in game, 2026-12-15

Copy `D:\AC4-MAP\game` (exe sha256 bc11ad79..., 1.05), Community Patches ModPackages 0.2.0, Havana `Cell00435_DataBlock`.
Oracle: engine rays straight down (pilot.py `ray`, layer 11) at the same points in every run, plus a game-only frame.

| Run | Mod forge holds | Seen | Solid |
|---|---|---|---|
| control | nothing | dock normal | floor 2.24-2.40 |
| MapNullRaw | retail cell, byte-identical | static models gone, crowd present | as control |
| MapNullReser | same, re-serialised | - | as control |
| MapProofFloat | stack moved z +3 | - | stack top 5.37 -> 8.37 |
| MapProofStairs | 15 copies, cell only | models gone | copies not solid |
| stairs, companion list emptied | cell only | crash in the LoadingThread at 0xA29403 (read 0) | - |
| MapStairsEmbed | 15 copies + 48 companions | dock and 15 crates visible | copies not solid |
| MapStairsSolid | same, merged flag cleared | visible | 3.20 / 4.00 / 4.80 / 5.60 / 6.40 = design |

MapStairsSolid: a player stood on the top column (z 6.40). Retail crate 038 moved from (101.79,-82.42) to (97.0,-76.5) with the
flag still 1: no ray hit at the new spot. Clearing the flag on moved props is built (MapStairsMove), not run.

## Companions (prefetch block)

`u16 nf, nf x {u16 k, k x {u8, u64}}, u16 n, n x {u64 id, u8, u16 k, u16[k] filter indices}`; parses to the last byte on Cell00435 (46
entries: LOD meshes, textures, crowd animation and object packs). `sub_A21DE0` returns 0 without a request when the passed big
file has no entry for the id (`sub_A353D0` gives size 0). That the companions are asked for with the cell's own source is
inferred from that plus the runs above, not traced call by call.

## Merged collision

`MultiMeshShape` (0x9A503477) inside an unnamed entity: `u32 n, n x {u8, u64 entity}, u32 n, n x {01 00 u64 MeshShape}`, then a
baked code block. Flag = byte 19 after the `GameplaySurfaceNavType` hash (0x1C4B22AA). Survey (`examples/flagcheck.rs`) of
Havana, Kingston and CaribbeanSea cells: value 1 never occurs on an entity outside such a list; props that occur both listed and
unlisted differ only there. Listed entities can also have 0.

## Map made in Map Studio, and copies from other cells (later the same day)

Test copy `D:\AC4-MAP`, target Cell00435 (Havana dock). `MapDockTest` was made, saved and installed through the app: a stone stair
from Cell00232 turned 150 degrees, one crate moved and turned, two barrel props removed.

- Solidity, rays against the app's own 3D view (±0.15 m): stair 21/21, moved crate 7/7, old crate spot 9/9, removed barrels 9/9, untouched deck 3/3.
- First run: the stair was solid but not drawn.

| copy | source cell | i32 before bounds | drawn |
|---|---|---|---|
| GEN_RopeCrate, GEN_BenchPub, GEN_TablePub_02A, CIT_Medium_Bush | 233, 236, 236, 234 | -1 | yes |
| CIT_Stair_6m, CIT_Stair_3m, GEN_Rock_Small_02 | 232, 329, 170 | 106, 201, 102 | no |
| HAV_Port_WallPilar_01A | 238 | 126 | not seen |

- The value sits 16 bytes before the entity's `BoundingVolume` hash and is Entity+0x6C at runtime (read live: crate -1, dock 0x1A7, stair 0x6A, rock 0x66).
- With it set to -1 on copied and moved props, the 6 m stair, 3 m stair and rock are drawn; the final `MapDockTest` run passes both checks. Picture: `app-map-in-game-2026-12-15.jpg`.
- UNVERIFIED: that the index is a baked visibility group; nothing in the binary was traced. Indexed objects: Havana 6,016 of 20,105, Kingston 6,859 of 23,888, Caribbean Sea 34,127 of 70,858 (`examples/visidx.rs`).
- Companion lists are ascending by id in all 3,878 retail lists with two or more entries (`examples/sorted.rs`); the builder now keeps that order. The stair stayed invisible with the order fixed alone; whether order matters to the engine was not isolated.
- Ruled out on the way: missing models or textures, Havana_Fakes far materials, models loaded only by the mod.
- Not tested: pillar after the fix, same-cell copies of indexed props, other maps, save and reload, guards.
