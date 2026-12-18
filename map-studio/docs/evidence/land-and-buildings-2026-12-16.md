# Own land: shape, paint, walkable ground, buildings (2026-12-16)

Test copy `D:\AC4-MAP`, hidden runs, map `MapGround` (own map cut from Cozumel), arrival by `travel goref 2D8BE2F001`.

- **Solid ground.** MeshShape (0xB22B3E61) `COZ_Terrain_000_LargeMesh_0` in Cell00340, 2 m squares. Seen: TerrainChunkMesh (0xE1C72FA2) tiles of 32, 64
  and 128 m. `ground::reshape` rewrites both; raise, lower, flatten, cut and add work in game.
- **Paint.** Ground material 0x85C817C3: four layers and a mask texture, byte order BYTE[layer] = [3,0,1,2]. Eight kinds. The far look (LowResMask) keeps the old colours.
- **Walkable ground.** Record class 0x0B4CE0E0. Format read from all 101 Cozumel records (198 meshes, 120,059 triangles): body, meshes (type 0 people, 1 water,
  2 animals), points, triangles (counter-clockwise), neighbours, kinds (0, 0x10, 0x20), groups, links over the cell's sides 1 south, 3 west, 5 east, 7 north
  (0xFFE3 next cell, 0xFFE2 the ground drops, 0xFFE4 wall or level), MOPP. `walkland.rs` writes new ones. Offline oracle `work/ter/navsem2.py` (rules taken from
  the retail records): 102 records, 204 meshes, 68,448 triangles, 0 broken. In game: six of six asked points on a flat island walkable.
- **Buildings.** Havana and Kingston are built from parts. `stamps.rs` groups them: 258 buildings. Materials sit in `<Map>_Fakes` and the biggest cell; they come along.
- **Crash found and fixed.** 0x867519 (LODSelectorInstance without its LODSelector). `embedded_ids` read the LODSelector id 0xB6B27FF8F one byte off as 0xB6B27FF
  followed by a chance class hash and renumbered it. Bytes of ids that lead elsewhere are now skipped (unit test `ids_that_lead_elsewhere_are_not_read_one_byte_off`).
- **Town run `he`:** nine Havana buildings, 136 parts. No crash. Rays hit the church wall at x = 101.42, a house at y = -3.41, another at (60, -51.92); 8 ledges to grab at
  the house at (97, 0); no walkable ground at (102,-28), (84,1), (100,0), (61,-58), walkable next to them. `town-on-own-map-2026-12-16.jpg`.

METHOD: formats from bytes of the retail records and decompiles in AC4BFSP.exe.i64; game runs with the pilot's `nav`, `ray`, `edges` and frames.
COVERED: Cozumel ground; nine Havana buildings in game. NOT: Kingston buildings in game, guards walking around a building, insides of buildings as walkable floors (roofs and floors have none).
NAMES: MeshShape, TerrainChunkMesh, NavMesh, NavMeshTriangle, ExternalATGRef, LODSelector.
VERDICT: VERIFIED-LIVE for what is covered.
