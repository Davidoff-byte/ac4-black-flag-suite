# Generated PBR and skin scattering (2026-12-28, test copy D:\AC4-GFX only)

- `src/matpatch.h` adds a fifth output (surface type, roughness, metal, cavity) and brightness-based relief to the game's material shaders, in bytecode.
- `src/materials.cpp` recognises the diffuse picture by an FNV-1a hash of its 16-pixel mip (`src/materials_table.h`, 932 pictures, made by `tools/gen_materials.py` from `out/mat/scan.tsv`; scanner `tools/matscan`) and keeps the surface buffer (PS slot t28, constants b12). Blended draws are left out.
- `sunlight.hlsl`: `GetSurf`, `Ggx`, `EnvMirror`, `SkinLight`. Type 0 (nothing known, or PBR = 0) gives the old lighting.
- Sliders in [Sunlight]: PBR, SurfaceDetail, Skin, SkinRadius (cm).

## Checked offline
- `test_matpatch`: 758 of 758 shaders patched and accepted by Direct3D; the game's four outputs identical with relief 0. Relief reaches the normal in 236 of 260 shaders that can have it (windows and cube-map shaders do not).
- `test_materials`: recognition, blended draws, frames without surfaces, Ctrl+Y; 0.13 us of processor time per draw (WARP).
- `oracle_sunlight s`: T12 shadow edge on skin within 0.032 of Burley's profile (cut at 1 cm, averaged over the 2x2 block the shader averages); T13 no light crosses between skin and cloth; T14 white metal returns 96 to 107 % of sunlight and 100 % of skylight. One-bounce fit against `out/dfg.py`: within 8 %.
- Relief direction: brightness follows the artists' normal maps on stone (4 pairs, x +0.37, y -0.44) and wood (10 pairs, 9 agree); weakly on plaster and dirt; not on cloth, so cloth, leather and sails get no relief.

## Not checked
- Nothing seen in game yet. The log line `[mat] pictures recognised` and `[mat] on three lines of the picture` show whether recognition works there.
- Roughness and metal per material are chosen values, not data from the game. 391 uses (atlases, props, windows) have no rule and stay Unknown.
- Light through ears is not included.

## Cost (RTX 3060 Ti, 1920x1080, `oracle_gpu g`, game closed)
Sun pass with bounce 3.0 ms before, 3.05 ms with materials, 3.3 to 3.4 ms if skin fills the whole screen. The extra work inside the material shaders themselves is not measured. At 2880x1620 there are 2.25 times as many pixels.

# Traced bounce light and ambient occlusion (SSGI + SSAO, 2026-12-28, test copy only)
`src/ssgi.cpp` runs `src/shaders/gi.hlsl` once per frame before the first deferred sun draw: light each surface gives off, 2 slices x 2 sides x 8 steps with 32 occlusion sectors, up to 24 frames of history, three small blurs, all at half resolution. `sunlight.hlsl` `LiveGi` reads it (t29/t30). It falls back to the old bounce if the camera constants (G[20..24]) do not match the draw. Sliders: LiveGI (0 = old bounce), MoreBounces, LiveAO, LiveAOReach.
- `oracle_sunlight i`: T15 sun bounce against ray tracing: correlation 0.983, 0.91 of the light (old: 0.970, 0.81), pixel noise 0.0002 (old 0.0102); torch bounce 0.968, 0.87. T16 occlusion 0.93. T17 several bounces settle. T18 camera walking: off by 2 % of the bounce. The scene does not move in any test: smearing behind moving people is unchecked.
- Whole sun pass at 2880x1620, RTX 3060 Ti: 4.0 ms, old bounce with 12 taps 9.6 ms. At 1920x1080: 1.2 ms against 3.0 ms.
- Still only light from things on screen. Not seen in game.
