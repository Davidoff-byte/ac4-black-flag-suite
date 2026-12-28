# Volumetric clouds (2026-12-28) - test copy only, not yet run in the game
- The sky dome is a normal material, `MSC_Sky_01` (368E53C18, CaribbeanSea forge), shared by the dome and the thin TopClouds mesh. `tools/sky_dump.py` extracts it. 5 pixel shaders matter: 36/39/40/42 (4 targets) and 43 (1 target). 45 (ambient cube) and the stars, sun and moon sprites are left alone.
- `src/clouds.cpp` recognises them by DXBC checksum. `src/shaders/clouds.hlsl` marches a 2048x2048 hemisphere map, 1/32 of it per frame, just before the dome is drawn, using the constants bound for that draw. The dome shader keeps the game's colour ramp and storm blend.
- Ctrl+U toggles it, sliders are in the panel under "Sky", ini section `[Sky]`.
- Tests: `out/oracle_sky.exe 123` (Mode 0 equals the original bytecode, difference 0; map checks), `gp` = GPU cost and preview, `out/test_clouds.exe` (swap, state restore, toggle). GPU 1.6 ms per frame, measured while AC4-MAIN was running.
- Assumed until seen in game: colour ramp row 0 = zenith, the dome is drawn on the immediate context with DrawIndexed, sun sprite order against the clouds. `[sky]` lines in AC4Gfx.log answer these.
- AC4-MAIN: `D:\AC4-MAIN\tools\sync.ps1` copies this source, so its next run needs `gfx\clouds.cpp` on the compile line and WOULD ship the clouds. krys has not asked for that yet.
## Rest of the list (krys, 2026-12-28)
- Shadows: real virtual shadow maps need the engine's geometry submission. Community Patches already traces sun shadows per pixel with DXR (RayTracing.ini ShadowMode, 0 in MAIN) and streams the scene to its x64 worker.
- Lumen-style: extend that worker with bounce rays. Hit colours are missing there (only alpha textures are sent).
- Game has SSAO (GFSDK_SSAO) and SSR (Community Patches runs it at full resolution). Our Bounce is a one-bounce SSGI. Skin blur (SSSSS) needs a way to know which pixels are skin: not looked for yet.
## Test copy now runs Community Patches (2026-12-28)
Proxy dinput8.dll plus 9 modules and their settings copied from AC4-MAIN; RayTracing ShadowMode=1 (ray traced sun shadows, replaces our PASS_A alpha). The old Ultimate ASI Loader is in `D:\AC4-GFX\backup-pre-cp-20261228`; undo = put its dinput8.dll back and remove `game\CommunityPatches`. The panel is then in Insert > AC4 Mods > Graphics, not F10. Not run yet.
## First run (2026-12-28 03:59, krys: no clouds, islands flicker when the camera moves)
- No clouds: Direct3D rewrote vtable entries 12/13 of the immediate context after we hooked them (read from the running game: d3d11's own functions there, entry 9 still ours). The game's view draws the sky with variant 43 only (one target), which the first version did not march for. Fixed: hook at the game's own draw call 0x87730F (6 bytes, checked first), march for any variant with a viewport of 600+ px. Offline tests pass for 39, 40, 43; not seen in game.
- Flicker: cause NOT proven. Sunlight rework was off (Ctrl+Y at 04:00:31) for most of that run. Suspect: ray traced shadows with SameFrame falling back to older traces (8 ms limit) while AC4-MAIN also ran and the GPU was at 99%. ShadowMode set to 0 in the test copy to separate the two.
## Second version (2026-12-28; krys saw the first in game: "too unrealistic, like goop, and they don't move")
- Shape: lumps cut out at three scales (down to about 20 m), adaptive steps (long in clear air, 14-90 m inside), light samples from 20 m, map 3072x3072.
- Motion: a map is one moment (64 frames). The dome shows the last two finished maps moved by wind + eye and fades between them. Eye comes from a staging copy of the game's constants. Default wind 30 m/s, clouds also change shape.
- `[sky] game:` log lines give storm, tint and sun values of the running game. Tests S4 (moved map against marched map) and "clouds drift smoothly" cover the motion.
- krys 2026-12-28: no island flicker in the run with ShadowMode=0 and only one game open. Still to separate: ray traced shadows or two games at once (asked krys to switch "Ray traced" on with one game open).
## Third version (2026-12-28; krys: "the clouds kinda dulled the sky's colours, look at caribbean skies")
- Cause: the blue is not in the colour ramp (pale grey at midday) but in the painted sky t0, added at strength 0.98. Versions 1 and 2 dropped t0 because of its painted clouds. CS_GRAD now filters the painted clouds out of day/storm/sunrise/sunset (128x64 each) and the dome runs the game's own maths on that. Oracle S5: mean colour within 0.01 of the game's at midday and sunset. The ramp's v=0 is the HORIZON, not the zenith as assumed before. The sky textures have 1 mip.
- Clouds: base 900 m, top 1900 m above, size 3000 m, bright white with light undersides, thin high clouds (HighClouds slider), 128-frame map, per-cloud distance map so the drift has no double edges. 1.9 ms per frame with the game running.
- Trade cumulus figures: bases about 700 m, most under 1 km deep (nuijens BarbadosCloud qj2307, romps.pdf).
## Asked 2026-12-28 (through the coordinator): "Add generated PBR"
- Reading: roughness, metalness and normal detail generated from the game's textures, used in our lighting. After bounce light and screen-space effects.
- Wind default 30 -> 10 (krys: too fast; the lower cloud base had also made 30 look 1.7x faster than before). Test copy ini has [Sky] Wind=10, reloaded live.
