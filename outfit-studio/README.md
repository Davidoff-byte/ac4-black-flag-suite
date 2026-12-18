# AC4 Outfit Studio

Visual outfit editor for Assassin's Creed IV Black Flag (Edward's 33 outfits). It reads the
game's own forge files, shows the outfit in 3D, and exports a mod forge that Kamzik's Community
Patches (ModPackages) loads.

## Run

```
cargo build --release
target\release\ac4outfit.exe            # opens http://127.0.0.1:8747/ in the browser
```

Env: `BF_GAME_DIR` (game data, default the Steam install), `AC4OS_INSTALL` (Community Patches
game folder for **Install**, default `D:\AC4-MAIN\game`), `AC4OS_NO_BROWSER=1`,
`AC4OS_WEB_DIR=<web>` (serve the UI from disk while editing it).

## What it does

- **View**: drag to rotate, wheel to zoom, right-drag to pan. "Show hood-down / alternates"
  shows inactive variants.
- **Select**: click a part; its material opens on the right (every piece that uses the
  material changes with it).
- **Colour**: "+ Colour change" adds a layer. *Whole material* shifts the whole diffuse texture
  to the colour on the wheel; *Only a colour* changes texels near a colour you pick on the model
  (Match / Soft edge). Up to 4 layers, applied in order. Shading and detail are kept (HSV shift,
  `src/recolor.rs`; the viewer shader mirrors it).
- **Material values**: every numeric parameter in the material (Hair Color, Skin Color, Eye
  Iris Color, wetness, detail-normal strength, …). Hair/Skin colour preview live; the rest only
  show in game.
- **Shine**: scales the specular map (channel meaning not mapped yet — check in game).
- **Pieces**: untick to remove; "Add a piece" takes parts from any other outfit (e.g. Templar
  armour + default hood). Needed skeleton addons come along.
- **Export** writes `out/Mods/<Name>/DataPC_<Name>.forge` (one overridden outfit datafile) and
  re-reads it through the game-data reader with a check list. **Install** copies it to
  `<AC4OS_INSTALL>\Mods\<Name>` (refused while AC4BFSP.exe runs; an existing copy is backed up
  to `out/backups`).

CLI: `ac4outfit export <project.json>` runs the same export (see `examples/templar-hood.json`).

## Status

Verified: export round trip (the mod forge recomposes with the edits; 7/7 checks on the
red-Templar + default-hood example). **Not yet verified in game**: that the engine accepts the
new object ids (`0x0000_AC40_xxxx_xxxx`) for imported pieces and the overridden outfit datafile.
