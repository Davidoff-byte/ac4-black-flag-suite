# AC4 Black Flag — lighting pipeline survey and plan (2026-12-13)

Binary: `AC4BFSP.exe` 45,056,040 B (Steam 1.08, image base 0x400000). Static only, no live run.
IDB: a private copy at `D:\AC4-RE\ida-gfx\AC4BFSP.exe.i64` so the co-op thread's `D:\AC4-RE\ida\` IDB is untouched.
MP binary (`AC4BFMP.exe`) was **not** surveyed: everything below is a claim about SP only.

Tags: **[V]** verified in this pass (bytes or decompile read). **[T]** taken from `D:\AC4-RE\ac4tweaker\AC4TWEAKER.md`
and spot-checked. **[U]** unverified, a lead to test.

## 1. Headline findings

1. **Every shader is inside the exe.** [V] 942 DXBC blobs, 7,393,832 B, file offsets 0x1A39EA0..0x2188198.
   PS 4.0 353, PS 4.1 400, PS 5.0 23, VS 4.0 93, VS 4.1 7, VS 5.0 12, CS 5.0 40, HS 4, DS 5, GS 5.
   All carry RDEF reflection (cbuffer + variable names). Inventory: `data/shaders.json`, tool `tools/dxbc_inventory.py`.
   Consequence: shaders are created from bytecode pointers in `.rdata`, so a bytecode-hash swap at
   `ID3D11Device::Create*Shader` (the 3DMigoto method) can replace any of them. 3DMigoto is already used on
   this game (Nexus #23 tested on 1.06/1.08; #555 "Clean Light" adds SSGI + AgX).
2. **One shared global constant layout, cbuffer `$Globals` at b0.** [V] 682 of 942 shaders compile the same
   first ~2 KB, at identical offsets. The lighting inputs are all there:

   | off | var | off | var |
   |---:|---|---:|---|
   | 0 | g_AmbientCube (3×float4) | 560 | g_WeatherInfo |
   | 48/64/80 | g_LayeredSkyUserColor/3/4 | 576 | g_FogWeatherParams |
   | 112 | g_HorizonTextureBlend | 592 | g_FogParams |
   | **128** | **g_SunColor** | 672..704 | g_LightShaftColor / Fade / Fade2 |
   | **144** | **g_SunDirection** | 960 | g_FogColor |
   | 192 | g_SkySpritePosition | 976 | g_FogSunBackColor |
   | 1024 | g_OmniLights (128 B) | 1344 | g_ShadowedDirect (44 B) |
   | 1152 | g_DirectLights (64 B) | 1392 | g_ProjWorldToLight |
   | 1216 | g_SpotLights (128 B) | 1520/1536/1552 | g_LightingIrradianceCoeffsR/G/B (SH ambient) |

   Offsets ≥ 2048 are per-pass (deferred lights, world lightmap, world AO, post params).
   No runtime name strings exist outside the DXBC blobs [V] (regex over 110,374 strings), so the CPU writes this
   buffer by fixed offset. Consequence: one hook on that buffer's upload changes sun, ambient, fog and light
   colours for the **whole** frame with no shader recompile.
3. **It is a hybrid light pre-pass renderer.** [V by reflection]
   - 194 "deferred light accumulation" PS (`g_DeferredOmni/Direct/SpotLight`, reads `g_Albedo_NG`, `g_Normals_NG`,
     depth, writes into `g_LightingAccumulation_NG`).
   - 362 forward-lit material PS: sun + ambient cube + SH irradiance + baked **world lightmap** (direct + indirect
     samplers, `g_WorldLightMapParameters1..3`) + **world AO** + cloud shadows + shadow mask, then read the
     accumulation buffer (`g_TextureLightingAccumulationDX11_MSAA`, 153 shaders).
   - So the lighting *model* is duplicated across ~360 material permutations. Changing BRDF/GI math means a
     shared include patched into hundreds of shaders. Changing lighting *inputs* means one buffer.
4. **The look is set in a final composite, not a filmic tonemapper.** [V] 5 PS hold `g_PreLutScale`,
   `g_PreLutOffset`, three 1D colour-balance LUT textures (`ColorBalanceR/G/B`), `g_ColourControl` (4×4) and the
   Animus "Assassin filter" desaturate/tint. Bloom: 4 PS (`g_BloomParams`, `g_BloomTint`). A chromatic shift
   pass: 2 PS (`g_RedShift/GreenShift/BlueShift`). Whether the scene buffer is HDR before `PreLut` is **[U]**
   (render-target formats are runtime-only).
5. **NVIDIA GameWorks DLLs ship with the game** [V file list]: `GFSDK_ShadowLib` (shadows), `GFSDK_SSAO`
   (HBAO+), `GFSDK_GodraysLib`, `GFSDK_PSM` (particle shadows), `GFSDK_GSA`, `GFSDK_MultiRes`. These are separate
   DLLs, so their parameter structs are reachable at the DLL boundary.

## 2. CPU side already mapped (reuse)

- **Graphic settings object** = `*(*(renderer+0x2860)+0x1C8)`, applied in `sub_8A26A0` [V decompile]:
  distances at +0x170..+0x18C are multiplied by the LOD factor at `renderer+0x34C`. Feature flags in that object [T]:
  NoShadows +0x69, CloudShadows +0x6B, NoPostFX +0x70, NoSkybox +0x72, NoFog +0x74, NoLayers +0x75,
  NoReflections/NoWorldLightmap +0x7B (shared, [U] which), NoWorldAO +0x7C, NoSSAO +0x7E,
  NoAmbientSunBounce +0x82, NoEarthCurvature +0x94, AmbientOcclusion +0x97, NoSSR +0xC5.
  This is a full debug-view switchboard: lightmap off, world AO off, ambient bounce off, one at a time.
- **WorldFog → fog constants** `sub_932B30` [V prologue matches T]: WorldFog (class 0xACF73D89, 0xF0 B) fields
  +0x58/+0x5C near/far, +0x60 distance multiplier, +0x64/+0x68 split height/falloff, +0x6C sun tint,
  +0x70 mist, +0xAC/+0xBC sun back/front tint, +0x8C volumetric density, +0x90 density scalar, underwater block.
- **Engine light classes** (class map): `SunLight` 0x140 B (vt 0x2594B68), `DirectionalLight` 0x120, `OmniLight`
  0x130, `SpotLight` 0x140, `LightInstance` 0xE0, `LayeredSky`, `WorldLightMapArea/Object/DynamicSettings`,
  `ProbeLightArea`, `VolumetricFogSettings` 0x70, `LightShaftFade`, `WeatherPreset`, and 20
  `ShadeConstant*` classes (SunColor, SunDirection, FogColor, FogBackColor, WeatherInfo, TimeOfDay, LayeredSky
  colours...) that are the CPU producers of the `$Globals` slots above. [V names; producer role U]
- **Data** [T, AC4-LIGHTING.md]: weather = datafiles in `DataPC_CaribbeanSea.forge` (`WorldAmbiance`, `LayeredSky`
  with sun intensity 1.5 / ambient cube / ambient sun bounce 0.2, and `PropertyControllerData` time-of-day curves,
  not decoded). Hash dictionary contains AutoExposure*, LocalToneMapping*, FilmicToneMapping names, but they are
  not proven to exist in AC4's own reflection [U].
- **Existing graphics code**: `AC.PatchFix` graphics.cpp (FPS cap, LOD, DoF, motion blur, FOV, supersample via
  swapchain hook, Present hook). It is disabled in `plugins\` (`.asi.OFF-20261110`).

## 3. Constraint: do not contaminate co-op runs

The co-op preflight requires that `AC4Coop.asi` is the only hook set in the process
(`bf-coop/ops/evidence/two-asis-loaded.md`). A graphics ASI or a `d3d11.dll` proxy in the shared install would
break that. **Proposal:** a separate graphics install folder (exe + DLLs copied, forges hard-linked, same volume
so ~0 extra disk) with its own loader. The co-op install stays exactly as it is.

## 4. Plan (layers, deepest last)

Oracle for every step: krys's live A/B in a fixed scene, plus a per-frame log of the values written
(PASS = the logged value changes and the scene changes in that one way; FAIL otherwise). Visual quality itself
is krys's judgement.

| step | what | how | depth |
|---|---|---|---|
| G0 | Graphics test install + loader | hard-linked copy, Ultimate ASI Loader, new `AC4Gfx.asi`, ini hot-reload | setup |
| G1 | Debug switchboard | expose the settings flags above (lightmap/AO/SSAO/fog/bounce/shadows) as hotkeys → see what each lighting term contributes | CPU |
| G2 | `$Globals` interceptor | find the CPU writer of b0 (or hook Map/UpdateSubresource for that buffer), log + override sun colour/dir, ambient cube, SH, fog colours, light shaft colour; live sliders | CPU |
| G3 | Data layer | hook the producers (`ShadeConstantSun*`, `LayeredSky`, `WorldFog`, `WeatherPreset`, time-of-day curves) so overrides follow time of day and weather instead of fighting them | CPU/data |
| G4 | Shader layer | 3DMigoto in the graphics install: dump the 942 shaders, decompile the final composite (5 PS) first → replace with a real HDR tonemapper (AgX/ACES) + grading; then the deferred light PS (194) and the shared lighting include of the material PS (BRDF, sun shadow softness, ambient/SH) | GPU |
| G5 | New lighting features | SSGI / better AO (HBAO+ params at the GFSDK boundary), contact shadows, shadow cascade resolution/distance, volumetric fog quality, sun shafts | GPU+CPU |

Recommended order: G0 → G1 → G4 (final composite only) → G2 → G3 → rest of G4/G5. G1 and the composite swap
give the most visible change for the least risk; G2/G3 are the true engine-level control.

## 5. Open, runtime-only facts (test one at a time, with a control)

1. Render-target formats (is the lit scene R11G11B10/R16F before `PreLut`?).
2. Which CPU function fills b0 `$Globals` and when (once per frame vs per draw for the entity block 480..544).
3. Which of NoReflections/NoWorldLightmap owns +0x7B.
4. Whether 3DMigoto and the Ultimate ASI Loader coexist in one install on this build.

## 6. Progress log
- 2026-12-13 G1 live (krys): hook runs 60 calls/s at 60 fps (PASS: once per frame). Switch toggles logged.
- 2026-12-13 G4a: composite replacement. Hooks D3D11CreateDevice via IAT slot 0x1E3A600, then the real device/context
  vtables (CreatePixelShader 15, CreateDeferredContext 27, PSSetShader 9, DrawIndexed 12, Draw 13).
  Oracle `tools/oracle_composite.cpp` (WARP): original DXBC 0x1EBD978/0x1EBEEF8 vs composite.hlsl Mode 0,
  128×128 random inputs, Assassin filter on/off: max|diff| = 0.000000 (PASS, tolerance 1e-5). Mutation check:
  threshold 0.5→0.6 FAIL(2), ×1.001 brightness FAIL(4), so the oracle can fail.
  Still runtime-only: FrameBuffer/RT formats (logged on the first composite draw), which variant is bound in play.
