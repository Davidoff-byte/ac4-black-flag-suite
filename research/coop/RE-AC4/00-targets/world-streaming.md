# world-streaming.md — world / entity streaming

**Question:** how does the engine decide what exists, what is loaded, and when things unload — because
a remotely-driven puppet must survive (and be unloaded) exactly when the host's copy does.

**Answer so far:** the streaming entry point is a single unload dispatcher `FUN_00803e50`
(`"UNLOAD_RESOURCE"` / `"UnloadResource"`) with ~40 distinct resource-type callees, plus a tile-level
`unloadTile` in two places (`0x14DF800`, `0x1C41480`). `World::GetCurrentWorld` has **no string
evidence**. `LoadingManager` has **no string evidence** either.

## Key evidence (verbatim)

```
FUN_00803E50  part_00046.c:17588  "UNLOAD_RESOURCE" / "UnloadResource"
FUN_00804CC0  part_00046.c:18209  "unload"
FUN_014DF800  part_00171.c:9102   "unloadTile"
FUN_01C41480  part_00251.c:2300   "unloadTile"
FUN_00663590  part_00028.c:5839   "Ai::SpawningManagerUpdate"
```

`FUN_00803e50`'s callee set is a resource-type fan-out — every one of these is a distinct asset class
being torn down (3D, anim, audio, physics, nav, …):

```
FUN_00406A40  FUN_00407440  FUN_00407A00  FUN_00408490  FUN_00420E40  FUN_0043F220
FUN_004D1590  FUN_00605BE0  FUN_00649FE0  FUN_00694910  FUN_006E5470  FUN_00790620
FUN_007EFB50  FUN_007F2870  FUN_007F28B0  FUN_007F35E0  FUN_007F3670  FUN_007F4B20
```

The object database itself is SQL-backed. `FUN_00a36e40` etc. embed real queries:

```
"SELECT DISTINCT ContainerID FROM ObjectDirTAB WHERE ObjectID IN (SELECT ObjectID FROM CrossRefTAB WHERE Target…"
"SELECT DISTINCT ContainerID FROM ObjectDirTAB WHERE ObjectID IN (SELECT TargetObject FROM CrossRefTAB Where Ob…"
"SELECT COUNT(*) FROM (SELECT DISTINCT od2.ContainerID FROM ObjectDirTAB as od INNER JOIN CrossRefTAB x ON od.O…"
```

`ObjectDirTAB.ContainerID` is the streaming container for an object — i.e. **object → container is a
database relation**, which is exactly the relevance primitive a co-op layer would need.

## Candidates

| # | Address | Name | File:line | Why | Conf |
|---|---|---|---|---|---|
| 1 | `0x00803E50` | FUN_00803e50 | part_00046.c:17588 | `"UNLOAD_RESOURCE"`/`"UnloadResource"` — the unload dispatcher; ~40 type-specific callees | 3 |
| 2 | `0x00804CC0` | FUN_00804cc0 | part_00046.c:18209 | `"unload"` string, same block as the dispatcher | 3 |
| 3 | `0x014DF800` | FUN_014df800 | part_00171.c:9102 | `"unloadTile"` — tile granularity unload (world streaming unit) | 3 |
| 4 | `0x01C41480` | FUN_01c41480 | part_00251.c:2300 | Second `"unloadTile"` — the other world/LOD system | 3 |
| 5 | `0x00A36E40` | FUN_00a36e40 | part_00067.c:13777 | Embedded SQL: object → `ContainerID` (the relevance relation) | 3 |
| 6 | `0x00A36F70` | FUN_00a36f70 | part_00067.c:13843 | Same relation, via `TargetObject` cross-reference | 3 |
| 7 | `0x00A37090` | FUN_00a37090 | part_00067.c:13900 | Container membership counts | 2 |
| 8 | `0x00A37700` | FUN_00a37700 | part_00067.c:14191 | `ObjectDirTAB ⋈ CrossRefTAB ON c.TargetObject = ot.ObjectID` | 3 |
| 9 | `0x00407A00` | FUN_00407a00 | part_00000.c:3744 | 791 callers; unload callee — hot core helper reached by every teardown | 2 |
| 10 | `0x00406A40` | FUN_00406a40 | part_00000.c:2892 | 585 callers; unload callee | 2 |
| 11 | `0x00407440` | FUN_00407440 | — (unverified) | Unload-type callee | 1 |
| 12 | `0x00408490` | FUN_00408490 | — (unverified) | Unload-type callee | 1 |
| 13 | `0x00420E40` | FUN_00420e40 | — (unverified) | Unload-type callee | 1 |
| 14 | `0x0043F220` | FUN_0043f220 | — (unverified) | Unload-type callee (save/resource block) | 1 |
| 15 | `0x004D1590` | FUN_004d1590 | — (unverified) | Unload-type callee | 1 |
| 16 | `0x00605BE0` | FUN_00605be0 | — (unverified) | Unload-type callee | 1 |
| 17 | `0x00649FE0` | FUN_00649fe0 | part_00026.c:14644 | 799 callers; anim-resource release (also in anim-action.md) | 2 |
| 18 | `0x00694910` | FUN_00694910 | — (unverified) | Unload-type callee | 1 |
| 19 | `0x006E5470` | FUN_006e5470 | — (unverified) | Unload-type callee | 1 |
| 20 | `0x00790620` | FUN_00790620 | — (unverified) | Unload-type callee | 1 |
| 21 | `0x007EFB50` | FUN_007efb50 | — (unverified) | Unload-type callee | 1 |
| 22 | `0x007F2870` | FUN_007f2870 | — (unverified) | Unload-type callee | 1 |
| 23 | `0x007F28B0` | FUN_007f28b0 | — (unverified) | Unload-type callee | 1 |
| 24 | `0x007F35E0` | FUN_007f35e0 | — (unverified) | Unload-type callee | 1 |
| 25 | `0x007F3670` | FUN_007f3670 | — (unverified) | Unload-type callee | 1 |
| 26 | `0x007F4B20` | FUN_007f4b20 | — (unverified) | Unload-type callee | 1 |
| 27 | `0x00663590` | FUN_00663590 | part_00028.c:5839 | `Ai::SpawningManagerUpdate` — spawn/despawn counterpart of unload | 3 |
| 28 | `0x0072A160` | FUN_0072a160 | part_00037.c:5970 | Enumerates entities per trigger zone by index — zone→entity list, a relevance view | 3 |
| 29 | `0x015D3DB0` | FUN_015d3db0 | part_00181.c:11104 | `"SceneSpawnerID=0x%08llX"` — scene spawner identity | 2 |
| 30 | `0x016001B0` | FUN_016001b0 | part_00183.c:17920 | `"SceneSpawnerID_0x%llX_InEntityID_0x%08llX"` — spawner↔entity pairing | 3 |
| 31 | `0x008AD750` | FUN_008ad750 | part_00052.c:9804 | `"::Graphic::GraphicWorld::Entity::Components"` — render-side entity lifetime | 3 |
| 32 | `0x008AF3E0` | FUN_008af3e0 | part_00052.c:11193 | `"::Graphic::GraphicWorld::Entity"` | 3 |

## Queries used

```powershell
gamedb sql -r . --json --sql "SELECT substr(s.text,1,58) t,f.name fn,f.start_line ln,p.path \
  FROM strings s JOIN functions f ON f.file_id=s.file_id AND s.line BETWEEN f.start_line AND f.end_line \
  JOIN files p ON p.id=s.file_id \
  WHERE s.text LIKE '%Streaming%' OR s.text LIKE '%LoadingManager%' OR s.text LIKE '%World::%' OR s.text LIKE '%Chunk%' LIMIT 30"
-- -> only video/HTTP streaming strings + GraphicWorld::Entity; NO LoadingManager, NO World::GetCurrentWorld

gamedb sql -r . --json --sql "SELECT sd.name src,sd2.name dst FROM edges e \
  JOIN symbols sd ON sd.id=e.src_id JOIN symbols sd2 ON sd2.id=e.dst_id \
  WHERE sd.name IN ('FUN_00803e50','FUN_00804cc0','FUN_014df800','FUN_01c41480') ORDER BY c DESC LIMIT 18"

gamedb sql -r . --json --sql "SELECT substr(s.text,1,55) t,f.name fn,f.start_line ln,p.path \
  FROM strings s JOIN functions f ON f.file_id=s.file_id AND s.line BETWEEN f.start_line AND f.end_line \
  JOIN files p ON p.id=s.file_id WHERE s.text LIKE '%Zone%' OR s.text LIKE '%StreamingTile%' OR s.text LIKE '%Cell%' LIMIT 12"
-- -> "No NavMesh Triangles in the Zone!" FUN_010fa3e0 ; "No Guidances in the Zone!" FUN_013831d0
```

## Evidence gaps

- **`LoadingManager`: no evidence found.** No string, no named function.
- **`World::GetCurrentWorld`: no evidence found.** Only `::Graphic::GraphicWorld::Entity` exists.
- Streaming granularity is expressed as *tile* (`unloadTile`) and *container* (`ObjectDirTAB.ContainerID`),
  not "chunk".
- Confidence for rows 11–26 is deliberately low: they are known callees of the unload dispatcher, i.e.
  the right block, but their individual identity is unproven.
