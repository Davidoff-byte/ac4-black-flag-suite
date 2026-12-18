# AC4 Black Flag Suite

A map creator, co-op, and a set of gameplay mods for **Assassin's Creed IV Black Flag** (PC, retail
`AC4BFSP.exe` 1.08, Steam), all built on our own reverse engineering of the AnvilNext ("Scimitar")
engine.

> **Status: private work-in-progress.** See [`docs/RELEASE-CHECKLIST.md`](docs/RELEASE-CHECKLIST.md)
> for what has to happen before this goes public. No game files, no decompiled game code and no
> extracted assets are in this repository. Every tool reads *your own* copy of the game.

## What is in here

| Folder | What it is | State |
|---|---|---|
| [`map-studio/`](map-studio/) | **Map creator.** An in-game editor (`AC4MapCreator.asi`: fly camera, brushes, object/people/ship/quest tabs, terrain, caves, weather, sharing) plus Map Studio, a local web app that reads every map, places and moves objects, and builds the result as a data-only mod forge. Own maps from an empty sea, travel boats between maps, quests with goals and rewards. | Proven in game, under active development |
| [`coop/`](coop/) | **Co-op** (git submodule → `Davidoff-byte/AC4Coop`, branch `rewrite/v2`). Two players in the single-player game: puppet avatars, host-authoritative NPC/enemy sync, ships, shared world state. | Paused until the movement/spawner SDK is done |
| [`outfit-studio/`](outfit-studio/) | **Outfit editor.** 3D view of Edward's outfits; recolour, remove and mix pieces, and add new outfit slots to the shop. | Recolour/remove/new slots proven in game; adding pieces with a new skeleton crashes (exporter refuses it) |
| [`blunderbuss/`](blunderbuss/) | **Freedom Cry blunderbuss in Black Flag**: selector slot, icon, name, firing, animations, on-back model. Data packs plus a lab plugin. | Released to the main install |
| [`healing/`](healing/) | **Healing** through rum (drink animation, bottle in hand), campfires, taverns and the ship's wheel, with a flask HUD. | Working in its test copy |
| [`rope-dart/`](rope-dart/) | **Rope dart swing**: aim, fire, and swing on a rope that anchors where you aimed, in cities too. Beam mode parked. | Swing proven in game |
| [`weapons/`](weapons/) | **Weapons**: infinite throwing knives and rope darts; machete / tomahawk / bow research. | Working |
| [`combat/`](combat/) | **Combat**: lethality, no natural regen, counter-break animation, presets, a live panel. | Working, part of `AC4Main.asi` |
| [`graphics/`](graphics/) | **Graphics**: ACES tonemap, sun/ambient/fog through the engine's own shader constants, renderer debug switches, presets, overlay. | Working, part of `AC4Main.asi` |
| [`hotswap/`](hotswap/) | **Hot-swap panel**: swap outfits, weapons, tools, ship parts and characters live. | Working |
| [`main-bundle/`](main-bundle/) | `AC4Main.asi` glue (graphics + combat in one plugin), the sync/build/deploy scripts and the presets. | Working |
| [`community-patches-bridge/`](community-patches-bridge/) | `ZZ_AC4Mods.dll`: lets all of the above load beside Kamzik123's [AC4BF Community Patches](https://github.com/Kamzik123/AC4BFCommunityPatches). | Working |
| [`research/`](research/) | The reverse-engineering record: co-op RE notes and evidence (`research/coop/`), a static write-up of Assassin's Creed (2008) movement on the same engine lineage (`research/movement/`). | Reference |
| [`tools/`](tools/) | `export_workspace.py`: rebuilds this tree from the local workspaces with the safety filters. | — |

## Building

- **Rust tools** (Map Studio, Outfit Studio, forge scanners): `cargo build --release` in the folder.
  They depend on the `bf_assets` crate from BF-RW (`C:/Users/Administrator/Documents/BF-RW`, path
  dependency). See the release checklist: that dependency is not public yet.
- **Plugins** (`.asi`): each folder has a `build.bat`/`build.cmd` for MSVC 2022 (x86, the game is
  32-bit). Load them with an ASI loader or through the Community Patches bridge.

## How we work

Every engine fact in these folders carries a VA, a byte offset or a `file:line`, and a tag:
`VERIFIED-BINARY`, `VERIFIED-LIVE`, `UNVERIFIED`. Every negative claim carries METHOD / COVERED /
NAMES. The rules that came out of the mistakes are in
[`research/coop/ops/RULES-RE.md`](research/coop/ops/RULES-RE.md) and
[`research/coop/ops/LESSONS.md`](research/coop/ops/LESSONS.md); the guide for other modders lives in
[assassins-creed-modding-kit](https://github.com/Davidoff-byte/assassins-creed-modding-kit).

## Credits

- Kamzik123 — AC4BF Community Patches (the loader and module system our mods sit beside) and the
  original AC4Coop skeleton the co-op project started from (since fully rewritten, see
  `coop/CREDITS.md`).
- rdev-rna — BF-RW and its `bf_assets` forge reader.
- AnvilToolkit, AC4Tweaker and the AnvilNext modding community for format knowledge.
- Dear ImGui (MIT, vendored under `third_party/`), three.js (MIT, vendored in `outfit-studio/web/vendor/`).

Assassin's Creed is a trademark of Ubisoft. This is an unofficial fan project, not affiliated with
or endorsed by Ubisoft.
