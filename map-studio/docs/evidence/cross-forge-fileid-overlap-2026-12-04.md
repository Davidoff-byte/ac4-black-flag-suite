# Cross-forge `file_id` overlap — what the retail install actually does

**Date:** 2026-12-04
**Tool:** `ac4map overlap <base> <other>...` — reads forge tables only, no resource data
**Mode:** read-only

## The question

`AC4-FORGE.md` says the patch forge "override[s] the same `file_id`s at load time (**UNVERIFIED load
order**)" and that asset lookup is "**patch forge first, assumed**". `DECISIONS.md` D-012 rests on
this. So: do retail forges actually collide on `file_id`, and if so, how?

## Result 1 — `DataPC_patch.forge` patches exactly one forge

`DataPC_patch.forge` has **56 entries / 56 distinct ids**. Against every other forge in the install:

| compared to | shared ids |
|---|---|
| `DataPC_extra.forge` | **46** |
| `DataPC.forge` | 0 |
| `DataPC_CaribbeanSea.forge` | 0 |
| `DataPC_extra_chr.forge` | 0 |
| every area forge (Abstergo, Charleston, Cozumel, Delirium, Havana, Hideout, Intro, Kingston, MayanTemple, Nassau, NorthCarolina, Observatory, Principe, ProvidenciaIsland, TitleScreen, ULC_Black, ULC_Mystery, ULC_Sacrifice, WhiteRoom) | 0 |
| `DataPC_dlc_cn_patch.forge` | 0 |

**Every one of those 46 collisions has the identical class hash and the identical name.**
"`GlobalMetaFile` in both: true" for every pair, and it is excluded from the counts — it is `file_id`
16 in *every* forge, a format constant, not a collision. (An earlier version of this check counted
it, which made three unrelated forges appear to collide. Fixed.)

So the patch forge is **precisely targeted**: it re-supplies 46 of `DataPC_extra.forge`'s resources
and adds 9 that `extra` does not have.

## Result 2 — the patch forge's contents confirm the prior art on real data

Its 56 entries, by class:

| class | hash | count |
|---|---|---|
| `FireData` (UI) | `0xAF43CA83` | 49 |
| `UIKit` | `0x4F55A7FB` | 2 (`Animus_V3_UIKit`, `DLC_Aveline_UIKit`) |
| `TextureMap` | `0xA2B7E917` | 1 (`hudQuickSelectorPCLayout_0_Map`) |
| `TextureMapSpec` | `0x989DC6B2` | 1 (`..._MapDesc`) |
| audio event | `0x588691C5` | 1 (`sfx_menu_option_valuechange_gauge`) |
| credits | `0x88AEAEB2` | 1 (`EnglishCredits`) |
| `GlobalMetaFile` | `0` | 1 |

Names are menus, HUD and popups: `menuMainRoot`, `menuPausePastRoot`, `menuDatabase`,
`menuProgressTracker`, `globalMaster`, `hudMaster`, `scrollbar`, `menuFleetMap`, …

`AC4-FORGE.md:231` claims the patch forges hold "only UI overrides (FireData, UIKit, TextureMap)".
**Confirmed** — and now with counts.

## Result 3 — `file_id` duplication across forges is *pervasive*, not exotic

`DataPC_CaribbeanSea.forge` (12,268 entries) as the base, against every other forge:

| other forge | shared ids | same class | size differs |
|---|---|---|---|
| `DataPC_Havana.forge` | **903** | 903 | 182 |
| `DataPC_Kingston.forge` | **1,019** | 1,019 | 217 |
| `DataPC_Nassau.forge` | 988 | 988 | 231 |
| `DataPC_Intro.forge` | 813 | 813 | 163 |
| `DataPC_Hideout.forge` | 782 | 782 | 167 |
| `DataPC_Cozumel.forge` | 711 | 711 | 118 |
| `DataPC_Principe.forge` | 640 | 640 | 98 |
| `DataPC_ProvidenciaIsland.forge` | 635 | 635 | 108 |
| `DataPC_ULC_Sacrifice.forge` | 608 | 608 | 67 |
| `DataPC_ULC_Black.forge` | 595 | 595 | 118 |
| `DataPC_Observatory.forge` | 574 | 574 | 152 |
| `DataPC_ULC_Mystery.forge` | 445 | 445 | 74 |
| `DataPC_MayanTemple.forge` | 231 | 231 | 17 |
| `DataPC_NorthCarolina.forge` | 193 | 193 | 52 |
| `DataPC_Delirium.forge` | 168 | 168 | 36 |
| `DataPC_Charleston.forge` | 116 | 116 | 15 |
| `DataPC_extra_chr.forge` | 66 | 66 | 9 |
| `DataPC_Abstergo.forge` | 33 | 33 | 3 |
| `DataPC_WhiteRoom.forge` | 24 | 24 | 5 |
| `DataPC_extra.forge` | 1 | 1 | 1 |
| `DataPC_patch.forge` | 0 | — | — |
| `DataPC.forge` | 0 | — | — |
| `DataPC_dlc_cn_patch.forge` | 0 | — | — |
| `DataPC_TitleScreen.forge` | 0 | — | — |

**In every single collision, across every pair: the class hash matches and the name matches.** There
is not one case of the same `file_id` meaning two different things. That is a strong consistency
result — `file_id` is a global resource identity, and it is stable across forges.

## Result 4 — what is shared is global, per-level-agnostic content

Sampling the CaribbeanSea ↔ Havana intersections by name:

`GEN_Sky_Skydome`, `GEN_Sky_TopClouds`, `GEN_Sky_Stars`, `GEN_ClearSky_Skydome_01`,
`GEN_ClearSky_TopClouds_01`, `Ocean_HighFreqWaves_N_`, `Ocean_Ramp_FoamBlend_Map`/`_MapDesc`,
`GEN_Ocean_FoamRGB_MapDesc`, `GEN_Ramp_DepthBlend_NA_MapDesc`, `Ocean_WindPockets_Mask_MapDesc`,
`GEN_FoamStamping_MapDesc`, `GEN_Displacement_DiffuseMapDesc`, `GEN_TargetingStamping_MapDesc`,
`GEN_Lantern_Wall_Flare_01_Map`, `GEN_LightFlare_01_Map`, `GEN_CeilingLamp_LenternFlame_01A_Cycle_LOD0`,
`GFX_OutofBound`, `GFX_DirtyLens_01_Map_PC_Durango_Orbis`, `GEN_BeachSandDirty_SpecularMap_...`,
`GFX_CIN_BRG_Jackdaw_Cabin_Candle_001_A_Flame_LOD0`.

These are **sky, ocean, weather, lens effects, lanterns, flares and beach materials** — the assets
every level needs. The reading is that global assets are **embedded into each area forge** rather
than referenced from a shared one, so opening Havana does not require `DataPC_CaribbeanSea`.

That is a locality decision by the packer, and it means **duplicate `file_id`s are the normal case**,
not an exception the engine tolerates.

## Result 5 — the same resource is legitimately stored at *different sizes*

182 of the 903 CaribbeanSea↔Havana collisions differ in stored size. Most deltas are tiny:

| name | CaribbeanSea | Havana | Δ |
|---|---|---|---|
| `GEN_LightFlare_01_Map` | 2,414 | 2,418 | +4 |
| `GFX_CIN_BRG_Jackdaw_Cabin_Candle_001_A_Flame_LOD0` | 1,117 | 1,070 | −47 |

Four bytes, forty-seven bytes — not different art, but different **compression block layout**. The
same logical resource, packed slightly differently in two forges.

**This has a direct consequence for the write path:** a resource's stored size is **not canonical**.
A repack oracle therefore **must not** be "the stored bytes match the original" — it must compare
decoded content (or accept layout differences). `docs/ROADMAP.md` phase 3's byte-comparison is still
the right gate for a *no-change* repack, but this shows the *engine* does not require byte-identical
storage for the same resource.

## What this settles, and what it does not

**Settled (VERIFIED-BINARY):**

1. Cross-forge `file_id` duplication is a **shipped, pervasive** condition — up to 1,019 shared ids
   between two retail forges.
2. The collision is always **name-consistent and class-consistent** — `file_id` is a stable global
   resource identity.
3. `DataPC_patch.forge` is a **targeted overlay of `DataPC_extra.forge`** (46 collisions, 0 with
   anything else), with contents limited to UI/audio — exactly as the prior art claimed.
4. The engine **already resolves the same `file_id` from two different forges with different stored
   bytes.** Whichever copy it picks, the game ships and works.

**Not settled:**

- **Which copy wins.** This test proves the *condition* an override needs, and that the engine
  already faces it, but not the precedence rule. That is now the single crucial unknown for D-012,
  and it is a much narrower question than "is there an override mechanism".
- Whether a **third-party** forge participates at all, or only the signed retail ones.
- Whether a patch targeted at a **world** forge (`DataPC_CaribbeanSea`) behaves like the one targeted
  at `DataPC_extra` — the only observed patch targets `extra`.

**Why D-012 is stronger for this.** The override premise no longer requires inventing a mechanism or
relying on an assumption. It requires only that the engine's existing duplicate-resolution picks our
copy — and the condition it resolves is demonstrably present in the shipping game, thousands of times
over.

## Evidence block

```
METHOD:    `ac4map overlap`, which loads only forge tables (header, FileSet chain, index/info
           records) — no datafile or resource bytes are read. Compared every forge's distinct
           entry file_id set pairwise, excluding file_id 16 (GlobalMetaFile), which is present in
           every forge and is a format constant rather than a collision. Class hashes recomputed
           with crc32 to label the patch forge's contents.
COVERED:   27 *.forge files in the retail install; patch vs all 26 others; CaribbeanSea vs all 26
           others. 12,268 + 7,208 + 4,484 + … distinct ids compared.
NAMES:     DataPC_patch, DataPC_extra, DataPC_CaribbeanSea, DataPC_Havana, DataPC_Kingston,
           GlobalMetaFile, EnglishCredits, menuOverlay, menuDatabase, menuMainRoot,
           GEN_Sky_Skydome, Ocean_HighFreqWaves_N_, GFX_DirtyLens_01_Map_PC_Durango_Orbis.
VERDICT:   Cross-forge file_id duplication is pervasive and shipped (max 1,019 shared ids), always
           name- and class-consistent. DataPC_patch.forge is a targeted, UI-only overlay of
           DataPC_extra.forge. The engine demonstrably resolves the same id from two forges with
           different stored sizes. Which copy wins remains UNPROVEN — and is now the only thing
           standing between D-012 and a decision.
```

## Reproducing

```powershell
$g = "D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag"
cargo run --release -p ac4map-cli -- overlap "$g\DataPC_patch.forge" "$g\DataPC_extra.forge"
cargo run --release -p ac4map-cli -- overlap "$g\DataPC_CaribbeanSea.forge" "$g\DataPC_Havana.forge"
cargo run --release -p ac4map-cli -- entries "$g\DataPC_patch.forge" --grep menu
cargo run --release -p ac4map-cli -- diff "$g\DataPC_patch.forge" "$g\DataPC_extra.forge" --limit 46 --examples 1
cargo run --release -p ac4map-cli -- diff "$g\DataPC_CaribbeanSea.forge" "$g\DataPC_Havana.forge" --compare 150
```

---

# Round 2 — are the duplicates *equivalent*, or genuinely different?

`overlap` shows the same `file_id` exists in two forges. It cannot say whether the two copies hold
the same content. `ac4map diff` decodes both and compares resource by resource.

## R2.0 — self-correction: the first comparison was too lenient

The first version of `DatafileDiff` judged two copies "same content" if every **matched** resource
was identical, ignoring resources present in one bundle but not the other. The candle case below
(1 resource in one forge against 11 in the other) was reported as *SAME CONTENT*.

That is exactly the failure mode the project rules warn about — a checker lenient enough to pass
something it should fail. `identical_content()` now also requires `only_in_a == 0 && only_in_b == 0`.
**Every number below is from the strict version**, and the lenient version's figures are discarded:

| comparison | lenient ("same content") | strict (identical) |
|---|---|---|
| CaribbeanSea ↔ Havana, 150 sampled | 139 / 150 | **114 / 150** |

The strict figure is 24% different, not 7%. The correction matters: the earlier number would have
supported "duplicates are mostly equivalent", which is **not** what the data says.

## R2.1 — cross-forge duplicates differ often, and not only in bytes

CaribbeanSea ↔ Havana, 150 of the 903 shared ids sampled: **114 identical, 36 different.**

The differences come in two kinds, both observed:

**Kind 1 — same resources, different bytes, same length.**
`GEN_LightFlare_01_Map` (`0xA2B7E917`, TextureMap): stored 2,414 B vs 2,418 B, but the decoded
resource is **5,605 B in both** and differs at **offset 56**.

**Kind 2 — a different *dependency bundle*, not a different resource.**
`GFX_CIN_BRG_Jackdaw_Cabin_Candle_001_A_Flame_LOD0`: decoded **3 resources on one side, 2 on the
other**; one shared resource differs at offset 423.

And a third, from the same run: `SHP_BRG_Jackdaw_Cabin_Candle_001_A_LOD0` is **1 resource in
CaribbeanSea and 11 in Havana**, with the single matched resource byte-identical. So "the same
`file_id`" does **not** imply the same dependency closure.

**This is the substantive answer:** cross-forge duplicates are **not** reliably equivalent. Some are
byte-identical (`GEN_Sky_Skydome`: 8 resources, all identical), but a quarter of the sample are not,
and the difference can be in content *or* in what is bundled with it.

## R2.2 — what `DataPC_patch.forge` actually changes

Of the 46 ids it shares with `DataPC_extra.forge`: **32 byte-identical, 14 different.**

All 14 differences have the **same precise shape** — a `TextureMapSpec` (`0x989DC6B2`) resource of
**exactly 89 bytes**, differing at **offset 47**:

| parent datafile | differing spec |
|---|---|
| `menuProgressTrackerLayout` | `UI_Wheels_BloomOverlay_MapDesc` |
| `scrollbar` | `UI_MENU_Generic_Scrollbar_MapDesc` |
| `menuMiniGameLayout` | `UI_MENU_Slot_Bar_MapDesc` |
| `menuLeaderboardLayout` | `UI_MENU_Generic_Square_MapDesc` |
| `menuNewsCenterLayout` | `UI_MENU_Generic_Square_MapDesc` |
| `menuDecisionPopupLayout` | `UI_MENU_Generic_Vignette_MapDesc` |
| `hudPresentSurveillanceCameraLayout` | `UI_Wheels_BloomOverlay_MapDesc` |
| `menuSecretFilesLayout` | `PresTextBoxmian_02_MapDesc` |
| `menuAbstergoChallengesLayout` | `UI_MENU_Pause_Triangle_MapDesc` |
| `assetFocusLineMenu_Pc` | `UI_MENU_Slot_BarOutlineSmall_MapDesc` |
| `globalIntroLoading` | `UI_Wheels_BloomOverlay_MapDesc` |
| `menuDlcAvelineProgressTrackerLayout` | `UI_Wheels_BloomOverlay_MapDesc` |
| `sortBarLayout` | `UI_MENU_Generic_FlareFX_MapDesc` |
| `hudQuickSelectorPCLayout` | `UI_HUD_Light_MapDesc` |

(Note several parent datafiles share the same spec id — `UI_Wheels_BloomOverlay_MapDesc`
`0x148411727` appears in four of them — which is the dependency-sharing behaviour seen above.)

A `TextureMapSpec` is a texture **reference**, not texture data. So the patch does not restate the
menus; it **repoints which texture 14 UI elements use**. That is a deliberate, minimal content
change — precisely what a shipping UI patch would be.

## R2.3 — the inference this supports, and its limit

**A patch that changes content must be the copy that wins, or it would be inert.** `DataPC_patch.forge`
differs from `DataPC_extra.forge` in exactly the resources its name implies it exists to fix. The
natural reading is that the patch forge is consulted first for those ids.

**Labelled as an inference, not an observation.** This run establishes that the copies differ; it does
not observe which one the engine loads. Precedence is still `UNPROVEN` (`CLAIMS.md` C64) — but the
argument is now much stronger than the prior art's bare "assumed", because we can see *what the patch
changes*, and a patch that changed nothing observable would not exist.

**And the limit that still matters for a map editor:** every override retail has ever shipped is
**small** — an 89-byte texture spec, or a menu document. Nothing retail overrides an `Entity`,
a `GridCellDataBlock` or a terrain chunk. The mechanism's *scale* is untested in exactly the way our
use case would test it.

## R2.4 — evidence block for round 2

```
METHOD:    `ac4map diff`, which reads an entry's stored bytes with our own reader (NOT
           bf_assets::Forge::read, which consults the BF_MODS overlay — CLAIMS.md C53) and decodes
           them with bf_assets::container::read_datafile. Compared resources by id: serialized
           data() length, then bytes; a resource present in one bundle only counts as a difference.
COVERED:   150 of the 903 CaribbeanSea↔Havana shared ids; all 46 patch↔extra shared ids, with the
           differing ones enumerated.
NAMES:     GEN_LightFlare_01_Map, GEN_Sky_Skydome, GFX_CIN_BRG_Jackdaw_Cabin_Candle_001_A_Flame_LOD0,
           SHP_BRG_Jackdaw_Cabin_Candle_001_A_LOD0, UI_Wheels_BloomOverlay_MapDesc,
           UI_MENU_Generic_Square_MapDesc, 0x989DC6B2 (TextureMapSpec), 0xA2B7E917 (TextureMap).
VERDICT:   Cross-forge duplicates are NOT reliably equivalent — 24% of the sampled shared ids differ,
           in content or in dependency bundle. The patch forge changes exactly 14 texture-spec
           resources of 46 shared, all 89-byte TextureMapSpec differing at offset 47. That the patch
           is the winning copy is a strong INFERENCE, not an observation. Every retail override is
           small in scale; nothing suggests large world payloads have ever been overridden this way.
```

