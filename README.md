# AC4 Black Flag Suite

A map creator, co-op, and a set of gameplay mods for **Assassin's Creed IV Black Flag** (PC, retail
`AC4BFSP.exe` 1.08, Steam), all built on our own reverse engineering of the AnvilNext ("Scimitar")
engine.

> **Work in progress.** There are no game files, decompiler dumps or extracted assets here.
> Every tool reads *your own* copy of the game.

## Start here

| | |
|---|---|
| [Getting started](docs/GETTING-STARTED.md) | what to install, how to build, how to run it safely |
| [Status and roadmap](docs/STATUS-AND-ROADMAP.md) | what works, what is untested, what to do next, first tasks |
| [Architecture](docs/ARCHITECTURE.md) | how the parts fit together |
| [Reverse-engineering guide](docs/RE-GUIDE.md) | where the findings and names are, how to make your own database |
| [Contributing](CONTRIBUTING.md) | workflow, rules, and what must never be committed |
| [Release checklist](docs/RELEASE-CHECKLIST.md) | what was checked before each public push, and what is still open |

## What is in here

| Folder | What it is | State |
|---|---|---|
| [`map-studio/`](map-studio/) | **Map creator.** An in-game editor (`AC4MapCreator.asi`: fly camera, brushes, object/people/ship/quest tabs, terrain, caves, weather, sharing) plus Map Studio, a local web app that reads every map, places and moves objects, and builds the result as a data-only mod forge. Own maps from an empty sea, travel boats between maps, quests with goals and rewards. | Proven in game, under active development |
| [`coop/`](coop/) | **Co-op** (git submodule → `Davidoff-byte/AC4Coop`, branch `rewrite/v2`). Two players in the single-player game: puppet avatars, host-authoritative NPC/enemy sync, ships, shared world state. | Working between two copies on one PC. The SDK it was waiting for is built and needs merging |
| [`living-caribbean/`](living-caribbean/) | **Living Caribbean**: heat and hunters, captains who remember you, generated contracts, regions to free, roaming pirate fleets, up to 15 ships in your fleet, and world places (taverns, boards, docks) that open its pages. Source is release N30; notes in `work/phase7/`. | N30 is the newest release; the world-places step is not yet run in game |
| [`outfit-studio/`](outfit-studio/) | **Outfit editor.** 3D view of Edward's outfits; recolour, remove and mix pieces, and add new outfit slots to the shop. | Recolour/remove/new slots proven in game; adding pieces with a new skeleton crashes (exporter refuses it) |
| [`blunderbuss/`](blunderbuss/) | **Freedom Cry blunderbuss in Black Flag**: selector slot, icon, name, firing, animations, on-back model. Data packs plus a lab plugin. | Released to the main install |
| [`healing/`](healing/) | **Healing** through rum (drink animation, bottle in hand), campfires, taverns and the ship's wheel, with a flask HUD. | Working in its test copy |
| [`rope-dart/`](rope-dart/) | **Rope dart swing**: aim, fire, and swing on a rope that anchors where you aimed, in cities too. Beam mode parked. | Swing proven in game |
| [`weapons/`](weapons/) | **Weapons**: infinite throwing knives and rope darts; machete / tomahawk / bow research. | Working |
| [`combat/`](combat/) | **Combat**: lethality, no natural regen, counter-break animation, presets, a live panel. | Working, part of `AC4Main.asi` |
| [`graphics/`](graphics/) | **Graphics**: a reworked lighting system (sun, shadows, one-bounce light, torches and lamps, baked lamps with live shadows; 55 shaders replaced), volumetric clouds and sky (Ctrl+U), ACES tonemap, overlay. Source is the build accepted for the main install; read `SUNLIGHT.md` and `SKY.md`. | Lighting and clouds in the main install. Generated PBR materials and skin (`SURFACES.md`) and better bounce light are still in progress and not in this copy |
| [`stealth/`](stealth/) | **Stealth**: `CrouchPad` (right stick press crouches on foot), the builders for the no-tail-fail pack (tailing and eavesdropping missions no longer fail for range or sight) and for halved crouched sight range. Packs are built from your own game files; none are included. | Built and installed; not yet checked in game |
| [`wait/`](wait/) | **Wait**: a pause-menu page that moves the clock forward, like a wait feature. Menu builder plus the small `Wait` Community Patches module. | Built in a test copy; not yet run in game |
| [`first-person/`](first-person/) | **First person**: notes from rewriting the Community Patches first-person module (body, aiming, combat view). The code is a change to that module, which has no licence, so only the findings are here. | Notes only |
| [`hotswap/`](hotswap/) | **Hot-swap panel**: swap outfits, weapons, tools, ship parts and characters live. | Working |
| [`main-bundle/`](main-bundle/) | `AC4Main.asi` glue (graphics + combat in one plugin), the sync/build/deploy scripts and the presets. | Working |
| [`community-patches-bridge/`](community-patches-bridge/) | `ZZ_AC4Mods.dll`: lets all of the above load beside Kamzik123's [AC4BF Community Patches](https://github.com/Kamzik123/AC4BFCommunityPatches). | Working |
| [`research/`](research/) | The reverse-engineering record: co-op RE notes and evidence (`research/coop/`), a static write-up of Assassin's Creed (2008) movement on the same engine lineage (`research/movement/`), the engine map with 972 claims (`research/code-re/`), mission script work (`research/extraction/`). | Reference |
| [`tools/`](tools/) | `domino-forge/`: read and patch mission scripts. `code-re/`: decompile and index your own executable. `export_workspace.py`: the owner's export script. | Working |

## Building

In short: `cargo build --release` for the Rust tools, which need `BF-RW` cloned beside this repo, and a `build.bat` or
`build.cmd` per plugin with the Visual Studio 2022 Build Tools (x86). The full steps are in
[Getting started](docs/GETTING-STARTED.md).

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
