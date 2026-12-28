# Warships on a map of its own (2026-12-16)

AC4BFSP.exe only (static); live on the D:\AC4-MAP test copy, map MapGround (Cozumel world slot AI_Integration 0x608B0FF8).

## 1. Why ships did not appear (static + live)
METHOD: decompile ship picker `sub_199D1F0` -> `sub_198ED70` -> spot check `sub_1C1EBD0`; live triangle reads (`work/tris.py`), radius change test.
COVERED: AC4BFSP.exe. NAMES: RegionLayout 0x17FB5AA8, RegionCellTriangle 0xFB33E0F7.
VERDICT: a ship spot must lie in a live triangle of the world's RegionType 1 (crowd) layout. Cozumel's "Crowd" layout 0x744B68AAB has the old island's shape. Fix `newmap.rs::everywhere`: one triangle pair covering +-1024 m, UserData block 0x3CAEDBA5 required (crash 0x19544EF if null). Patrol ships also need DelayVirtualPatrolActivation = 1 (Formation byte -9). Raising the loading radius 95->500 changed nothing (live). VERIFIED-LIVE.

## 2. Why ships crossed the land
METHOD: dumped both retail `NavalMeshStruct` records (Caribbean 12,814 triangles; Cozumel 2), class layouts via cidump (NavalMeshStruct/Triangle/Point/QuadTreeCell); offline checks: 33,249/33,249 cell->triangle boxes match x-fastest order; all triangles counterclockwise; neighbour k = edge (p_k, p_k+1).
COVERED: AC4BFSP.exe, both retail charts. NAMES: NavalManager +0x194 NavalMeshStruct.
VERDICT: Cozumel's chart is one square with no land. `chart.rs` writes a 64x64 grid of 32 m squares over +-1024 m, leaving out squares within 30 m of ground above -5 m. Live (track5, 200 s): 0 of ~120 ship positions on land squares, against 30+ of ~60 before (track4). VERIFIED-LIVE.
Pitfall found: a map with sea guests has two world files; the first `WORLD` entry is the copied CaribbeanSea world, not ours. Pick by id 0x608B0FF8.

## 3. The Jackdaw was moored inland
`GEN_DockingPoint_Cozumel` 0xAE80D9EE5 at (211,48) lay inside the new island. `chart::mooring` moves it to the nearest water deep for 45 m around (live: Jackdaw at (-67,-141), on water). VERIFIED-LIVE.

## 4. Old island's invisible walls
`COZ_OOB_01/02` (OutOfBoundsComponent, settings `OutOfBoundsSettings_Permanent`) stood in the root place: "area not available" at (212,-21). Dropped in `stays()`. Live: Edward swam to (203.6,-24.9). VERIFIED-LIVE.
Removing `COZ_Cozumel_POI` as well: ships did not appear and travel back to the map did nothing (2 tries, position stayed in Havana). With the POI kept (plants10): ships appear, Havana->map travel lands at (68,-28,3.5). Differential of one build; the POI must stay. VERIFIED-LIVE (cause inside the POI not identified: UNPROVEN).

## 5. Plants
Plant brush (app): 482 objects on MapGround; in game the forest stands, Edward stopped against a trunk (solid). No crash with ~480 extra props. VERIFIED-LIVE.

## Open
- One ship vanished once when Edward walked off, came back after travel (ships4). Cause UNPROVEN. Lead from krys: ships run always-on scripts; Edward's own entity can carry one.

## 6. Ships vanish when Edward moves (PAUSED 2026-12-16 17:16Z, for the rope thread)

- Reproduced: standing still, ships stay 160+ s; a 30 m walk, all ships and their spawn requests gone within ~11 s.
- IDA (AC4BFSP.exe): crowd triangle activation sub_1C4B7A0 runs only when the player moved. It keeps the
  active area (sum of runtime tri +24 area x region+32 factor, sub_1C465A0/sub_13C4010) under pi*R^2 (sub_1C12860)
  and drops the worst-scored triangles (sub_1C408F0/sub_1C42A90; score = r^2*set+100 + set+104*d^2, sub_1C004E0).
  Ship despawn picker sub_198F080 removes far/unseen ships whose spot fails sub_198EFB0 -> sub_1C1EBD0 (tri flag +34 bit0).
- Live: our `everywhere` cell had region 0x259d2830 factor 1.0; the island's cells have region null.
- Try 1 (plants11): cell check radius off 37 = 4*REACH. FAIL (ships gone after walk; one earlier run looked partial).
- Try 2 (plants12, CURRENT CODE): cell region ref (off 58) = 0. FAIL: ships gone after a 30 m walk, triangle live 0.
  So the null region did not stop the drop. Next: read sub_1C4A2E0 activation gate (sub_65FA90) and the score
  (huge triangle, centroid (341,341)); try many smaller triangles near the course instead of two huge ones.
- Both tries are UNVERIFIED as harmful or useful; revert try 2 if the next idea does not need it.

## 7. FIXED 2026-12-17: the sea cell's crowd cost

METHOD: live watch of the crowd manager (vt 0x2729308; +248 player tri, +252 cost, +264/+270 active, +256/+262
pending; work/crowdwatch.py, crowdmgr.py) during a 30 m walk, then a live poke, then a data change.
- plants13 (cost from data): after travel cost 8388608 (= our triangle's area x settings+32 factor 1.0), budget
  pi*20^2 = 1257 (settings +84 = 20, sub_1C12860). First step (2 m): cost 0, active 0, pending 0, both runtimes freed.
  Player tri stayed ours (0xfc6d19c8 = our cell's tri table), so sub_1C402B0 is not the cause; the over-budget
  branch of sub_1C4B7A0 -> sub_1C42A90(1,...) is.
- Poke (same run, re-travel): settings object +32 = 0.0 and manager +252 = 0 -> walk -> active 2, cost 0; ships stay.
- Data: the 42 copied CROWD_SETTINGS bytes, offset 34 (f32 1.0) -> runtime settings +32. Set to 0.0 in `everywhere`.
- plants14 VERIFIED-LIVE: after travel cost 0.0, active 2. Edward walked 30 m out and back four times and again at
  150 s: frigate and schooner present for 218 s; gunboat present to 156 s, gone by 172 s (it was at (-114,465)).
COVERED: AC4BFSP.exe only. Tries 1 (cell radius off 37) and 2 (null region ref off 58) reverted.
OPEN: the gunboat loss at ~170 s is a different rule (not examined); ships drift up to 500 m from their drawn course.
