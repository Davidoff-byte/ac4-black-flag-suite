# Sea floor shelf, de-duplicated tiles, own paint sheets, and the pale sea sheet (2026-12-17)

All on the editor map MapCreatorMap (own map from Cozumel, flood -10), D:\AC4-MAP test copy.

## Duplicate new tiles (fixed)
`tiles::grow` counted a spot as taken only when its tile mesh was a file of its own; tiles whose mesh lives in a
cell (`COZ_Terrain_000_LOD0_Chunk_0002/3/4/5/8/27/28/31/32/33...`) were missed and got a copy on top
(`..._Chunk_0040_new_5_-2` at (176,-48) next to `Chunk_0041`). Now every LOD0 entity position is taken; only tiles
with a mesh file are copied. 117 -> 87 new tiles. VERIFIED (build log, tilecheck LIST).

## Sea floor shelf (added)
`GroundEdits::shelf`: flat at the flood level 14 m out from land, then 0.6 m down per metre to -45 (chamfer distance).
tilecheck: (208,-16) now -45..-21, (176,16) -21..-4. 41 lib tests pass. In game: no visible change to the pale sheet.

## Own paint sheet per 64 m square (fixed)
`examples/sqmats.rs`: Cozumel's 33 squares each have one material (VERIFIED, file). New tiles in a square with no
old tiles used the template square's material and mask, so paint on one showed on the other (in game: rock dab
turned far new islands dark). Now each such square gets its own material file and mask file (15 sheets, +5 MB).
What the game needed, each found by a crash or a grey result in game:
- a material is looked up as a FILE of its id (crash log: "Last loaded file: 0x2D20B3D042"), so the copy is a
  file of its own (type 85C817C3) listing its textures;
- the copy must also sit in the tile's mesh file (own file alone: plain grey);
- the mesh names its material twice (+0x2345 and +0x2389 of a 9120-byte tile); both must change;
- do NOT renumber "embedded" ids in a material: `embedded_ids` took a count at +0x81 for an id and broke it.
In game: far island textured with its moss paint; a rock dab on it shows there only; main island unchanged.
VERIFIED-LIVE (evidence/own_paint_sheets.png).
Far look: those islands were dark from far away. Cell00340's `ProxyTextures` (0x8DEEB8AD) has a small picture per
texture keyed by the low 32 bits of its id (mask 0x2B20B30100 -> key 0x20B30100). Copying the original mask's entry
under the new key (count 205 -> 220) made them look right from far away. VERIFIED-LIVE (evidence/far_look.png).
Open: the far picture is not repainted.

## Pale (teal) sheet in the sea (NOT solved)
At (180,60), (200,-30) the water reads teal (RGB ~32,93,88) over ground 21-45 m deep; probe (collision) finds no
ground above -30 there. Ruled out in game, each by a build that changed it and a picture that did not change:
1. World `FloorHeightData` (crc 0x3A6403C4, 64 BC1-like blocks): all set to the open-sea block.
2. `OceanGlobalTopology_Cozumel` 32x32 bytes at +0xA9: rewritten from the new ground (semantics unverified; reverted).
3. `COZ_Reflector_Culling` (ReflectorCullingZone): hidden.
4. RegionLayouts "Ocean Shallow Water" / "Ocean Foam Mask": 46 B each, no painted data (SND_Amb is 65 KB) - empty.
5. Ground paint: rock painted at (200,10) r60 and (200,-30) r45.
6. Ground depth: shelf to -45.
7. Baked light: `Cozumel_WLMSettings` -> WorldLightMapDirect/Indirect (128x128x4) and WorldAO (128x128x2) all set to
   their corner pixel (open sea). Build log: 3 made even. Picture unchanged (evidence/isl11_a.png). Reverted.
8. Depth: sea floor to -150 instead of -45 (top_i.png vs top_h.png): unchanged.
Shape (top view 650 m, top_h.png): the sheet is the OLD Cozumel island's outline in blocky steps, east of the new
island; the white foam boxes are a separate thing. So some per-area data baked from the old island is still loaded.
9. `OceanGlobalTopology_Cozumel` grid all 0 (a build switch, since removed): top view unchanged (top_t0.png). Its 32x32
   grid has a diagonal band of 255 like the old island, but the game's picture does not follow it.
Not checked yet: Cozumel_NavalMeshStruct, and a blank map with no island as a control.
Changes 1-2 were removed again (no effect, unverified meaning).
METHOD: build + in-game frames (top view 650 m, 40 m point samples). COVERED: MapCreatorMap forge only, SP exe.
VERDICT: UNPROVEN cause.
