# Renderer debug switches — evidence (2026-12-13, AC4BFSP.exe 1.08)

## Where they live
`settings = *(*(renderer+0x2860)+0x1C8)`; `sub_8A26A0` (thiscall, `this` = renderer) reads it every call
[decompiled: `*(_DWORD *)(*(_DWORD *)(this + 10336) + 456)`]. Prologue `55 8B EC 51 56 8B F1 57`, two callers
(`sub_860E10`, `sub_8A3C10`). AC4Gfx hooks the first 5 bytes.

## How the byte offsets were fixed
1. The engine's reflection table for this class is at VA `0x27D0C40..0x27D13E0` (pointer list at file 0x23CD510),
   32-byte records `{flags, crc32(name), type crc, type, ...}`. Names resolved with the AC4Tweaker dictionary
   (`known.py 0x<crc>`), every one a unique hit.
2. Records in order (bools unless noted): NoShadows, CastShadowUsingBackface, CloudShadows, ShadowMapSize (int),
   NoPostEffects, NoTransparency, NoSkyDome, NoInterface, NoFog, NoLayers, NoCharacters, NoDynamicMeshes,
   NoLargeMeshes, NoSpawnedObjects, NoBulks, NoReflections, NoWorldLightMap, NoWorldAO, NoWeatherExposed, NoSSAO,
   NoDynamicLights, NoAmbientCube, NoAmbientSunBounce, ExtendCharacterBV (type 0x1D, accessor, no storage),
   ReflectionCullDistanceScale/MinSize/MaxDistance (float), SpecularEnable, DrawClutter, DrawDecals,
   DisplayTerrain, DisplayOcean (0x1D), DisableEarthCurvature, ...
3. Packing those with natural sizes from 0x69 reproduces AC4Tweaker's independent offsets at 12 anchors:
   NoShadows 0x69, CloudShadows 0x6B, NoPostEffects 0x70, NoTransparency 0x71, NoSkyDome 0x72, NoFog 0x74,
   NoLayers 0x75, NoAmbientSunBounce 0x82, floats 0x84/0x88/0x8C, DrawClutter 0x91, DrawDecals 0x92,
   DisableEarthCurvature 0x94.

| off | switch | off | switch |
|---|---|---|---|
| 0x69 | NoShadows | 0x7B | NoReflections |
| 0x6A | CastShadowUsingBackface | 0x7C | NoWorldLightMap |
| 0x6B | CloudShadows | 0x7D | NoWorldAO |
| 0x70 | NoPostEffects | 0x7E | NoWeatherExposed |
| 0x71 | NoTransparency | 0x7F | NoSSAO |
| 0x72 | NoSkyDome | 0x80 | NoDynamicLights |
| 0x73 | NoInterface | 0x81 | NoAmbientCube |
| 0x74 | NoFog | 0x82 | NoAmbientSunBounce |
| 0x75 | NoLayers | 0x90 | SpecularEnable |

**Correction to AC4TWEAKER.md:** its labels NoWorldLightmap +0x7B, NoWorldAO +0x7C, NoSSAO +0x7E are one
slot off in that band. By the table they are NoReflections +0x7B, NoWorldLightMap +0x7C, NoWeatherExposed +0x7E
(NoWorldAO +0x7D, NoSSAO +0x7F). Supporting code read: `sub_8A3C40` skips a reflection-plane pass when +0x7B is set.

## 2026-12-14: which side is off by one at 0x7B-0x7E (vs Kamzik123's Community Patches Graphics.cpp)
CP labels 0x7B NoWorldLightmap, 0x7C NoWorldAO, 0x7E NoSSAO (and a NoScreenSpaceReflections at 0xC5). Ours stand:
- METHOD: (a) the class's reflection records, read from the exe file (.data, 32-byte records, crc32 of the name at +4):
  27D0F80 NoBulks, 27D0FA0 NoReflections, 27D0FC0 NoWorldLightMap, 27D0FE0 NoWorldAO, 27D1000 NoWeatherExposed,
  27D1020 NoSSAO, 27D1040 NoDynamicLights - the order the byte packing from 0x69 gives (the +0x12 word steps by 4
  per record, so it is an ordinal, not a byte offset). (b) code: every `mov r,[x+1C8h]` in .text followed within 6
  instructions by a `[r+0x69..0x97]` byte read (capstone sweep): 4 sites, 0x70 at 8ABEDA, 0x7B at 8A3C77, 0x7D at
  8DA1DD, 0x91 at 90BEEB. sub_8A3C40 (8A3C77) returns at once when +0x7B is set; otherwise it builds a mirrored
  camera matrix from a plane and scales by settings +0x84 (ReflectionCullDistanceScale) and +0x88 (ReflectionMinSize)
  - the planar-reflection pass. Both sides agree +0x84/+0x88 are the reflection floats.
- COVERED: AC4BFSP.exe 1.08 (TimeDateStamp 0x64A813D4) only; reads through a cached settings pointer are not covered
  by (b). NAMES: crc32 of each name, unique hit in the exe.
- VERDICT: +0x7B = NoReflections (code + table). +0x7C NoWorldLightMap / +0x7E NoWeatherExposed by table order only;
  no code read of +0x7C/+0x7E/+0x7F found by sweep (b). Kamzik's three labels are one slot off; his code is not edited.
- AC4Gfx with Graphics.dll loaded: the 16 bytes CP writes every frame are left to CP (shown read-only in the F8
  panel with CP's label and what it really sets); ours keep 0x7D 0x7F 0x80 0x81 0x90.

## Still [U] — settle in the first live session
- What each switch looks like on screen (krys, Ctrl+F1..F12).
- That `sub_8A26A0` runs once per frame: AC4Gfx.log prints `hook rate N calls/s` for the first 6 s;
  PASS if N is close to the frame rate.
- The fields before 0x69 (AOMode, RenderMode, LightingMode, FillMode, HDRLighting): offsets not fixed yet.
  `LightingMode`/`RenderMode` look like engine debug views (lighting only, albedo, normals); next target.
