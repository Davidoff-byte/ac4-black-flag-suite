# AC4MAP — usage guide

An offline map editor for **Assassin's Creed IV Black Flag** (PC, the 2013 retail game).
It reads the game's `.forge` archives, lets you move placed objects on a visual map, and writes a new
`.forge` you can drop into the install.

Nothing here runs inside the game. It is a tool you run, then copy the result into the game.

---

## Requirements

- The retail game installed — `AC4BFSP.exe`, 45,056,040 bytes. Confirmed working against
  `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag`.
- Rust (built and tested on cargo 1.99.0).
- The BF-RW project present at `C:\Users\Administrator\Documents\BF-RW` — its `bf_assets` crate is
  the reader this tool builds on (`docs/DECISIONS.md` D-013). If you move it, fix the one path in
  the root `Cargo.toml`.

Paths are overridable with environment variables (`AC4MAP_GAME_DIR`, `AC4MAP_WORK`, …). Run
`ac4map paths` to see what resolved.

## Build

```powershell
cargo build --release
```

## The workflow

### 1. Look at the map

```powershell
ac4map view "<game>\DataPC_Havana.forge" work\havana-editor.html
```

That writes a **single self-contained HTML file** — no server, no network, nothing leaves your
machine. Open it in a browser. You get a top-down map (X right, Y up, 50 m grid) with every placed
object drawn as a dot.

- **Drag a dot** to move that object.
- **Click** to select; the selected object's name and position are shown.
- **Wheel** to zoom, **fit** to frame everything.
- **nudge** raises the selection by 1 m in Z.
- **reset** discards all pending moves.

Every move you make is listed in the sidebar, and the **edit list** at the bottom updates live.

### 2. Export the edit list

Press **download** (saves `ac4map-edits.json`) or **copy**, and save the text to a file. It looks
like this:

```json
{
  "forge": "DataPC_Havana.forge",
  "moves": [
    { "datafile": "Havana", "resource_id": "0x000000064E12AA74",
      "name": "HAV_Portal_CaribbeanSea_to_Havana_Arrival",
      "x": -100.0, "y": 50.0, "z": 2.5 }
  ]
}
```

You can also write this file by hand, or generate it with a script — the HTML editor is a
convenience, not a requirement.

### 3. Apply it

```powershell
ac4map apply "<game>\DataPC_Havana.forge" work\edits.json work\havana-edited.forge
```

You get a report: how many moves applied, which datafiles were rewritten, how the size changed, and
whether the container oracles pass on the result.

### 4. Deploy

**Back up the original first.** The tool refuses to write into the game directory on purpose
(`docs/DECISIONS.md` D-003), so deploying is a deliberate, manual copy:

```powershell
$g = "D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag"
# once, before any modding — keep this
Copy-Item "$g\DataPC_Havana.forge" "$g\DataPC_Havana.forge.pristine"

# deploy
Copy-Item work\havana-edited.forge "$g\DataPC_Havana.forge" -Force
```

To revert, copy `.pristine` back. Verify the file is untouched with
`Get-FileHash "$g\DataPC_Havana.forge" -Algorithm SHA256`.

---

## Command reference

| command | what it does |
|---|---|
| `ac4map view <forge> <html>` | interactive top-down editor, exported as one HTML file |
| `ac4map apply <forge> <json> <out>` | apply moves and write a repacked forge |
| `ac4map entities <forge>` | list entities and their positions; `--datafile`, `--grep`, `--all`, `--stats` |
| `ac4map export <forge> <csv>` | dump every entity's name, id and position |
| `ac4map move <src> <out> NAME` | move one entity directly; `--to X,Y,Z` or `--delta DX,DY,DZ` |
| `ac4map verify <path>...` | run the container oracles over forges |
| `ac4map verify-repack <src> <out>` | repack with no changes and prove the result matches |
| `ac4map repack <src> <out>` | rebuild a forge unchanged |
| `ac4map entries <forge>` | list a forge's datafiles; `--grep`, `--limit` |
| `ac4map overlap <a> <b>` | which `file_id`s two forges share |
| `ac4map diff <a> <b>` | decode the same `file_id` twice and compare |
| `ac4map paths [--check]` | resolved paths, and which are missing |
| `ac4map oracles [phase]` | the phase gates and their PASS conditions |

Add `--help` to any command.

## Which forge holds what

| forge | contents |
|---|---|
| `DataPC_CaribbeanSea` | the open world: 70,948 Entities, terrain chunks, the ocean, the World |
| `DataPC_Havana`, `_Kingston`, `_Nassau`, and the other area forges | the individual city/island levels, 4,000–5,600 datafiles each |
| `DataPC_extra_chr` | characters and ships |
| `DataPC_extra` | UI, menus, fonts |
| `DataPC_patch` | UI overrides of `DataPC_extra` |
| `DataPC` | globals, animation banks, localisation |

To edit a city, point at its forge (Havana is a good first target — it is a self-contained level).

## What is verified, and what is not

The tool prints its own checks on every run. Behind those:

- A **no-change repack is byte-identical to the original**, confirmed by SHA256 on
  `DataPC_TitleScreen`, `DataPC_patch`, `DataPC_extra_chr` (1.5 GB), `DataPC_Havana` and
  `DataPC_Kingston`. If we can reproduce a retail forge exactly, the container model is right.
- An **edited forge** is content-compared against the original: every entry matches by id, class,
  name and stored bytes except the datafile you edited. A three-object edit reports exactly
  `1 byte diff, 1 size diff`.
- The **container oracles pass on the output** — every datafile ends exactly at its recorded size,
  and every block's Adler-32 matches.

**Not yet verified:** that the game loads the modified forge. The static evidence is strong (we
reproduce retail byte-for-byte), but the final check is launching the game and looking at the moved
object. Do it with a backup in place.

## Limitations, honestly

- **Object transforms only.** You can move existing placed objects. Adding new objects, deleting
  them, or editing other component fields is not implemented.
- **Terrain is not editable.** Reshaping islands needs the terrain codec, which is a separate piece
  of work (`docs/ROADMAP.md` phase 7).
- **AI navigation will not follow you.** Navmesh is authored data, not derived from collision
  (`CLAIMS.md` C31), so moving an object does not regenerate walkability. Player movement uses
  authored collision and is unaffected.
- **Some objects are generated at load** from BuildTable rows rather than being fixed placements
  (`CLAIMS.md` C9); moving those in a datafile will not stick. The editor lists authored placements.
- **The viewport is top-down 2D.** No 3D preview yet; Z is editable but not rendered.

## Map mods: add or move objects through the Mods folder (2026-12-15)

`ac4map build-mod <forge> <edits.json> <name> <out root>` writes `Mods/<name>/DataPC_<name>.forge` holding only the changed
cells, for Community Patches' ModPackages. The retail forge is not copied. Edits: `moves` as above, plus `adds`:
`{ "datafile", "source_id", "x", "y", "z" }`, a copy of an existing object in the same cell. Examples: `proof/*.json`.

`ac4map sibling-check <forge> <datafile>` compares props that retail placed twice. Bytes it reports as unexplained are outside
the ids, the matrix and the trailing bounds; for `GEN_WoodenCrates_01A_*` (4 bytes) they have not been identified.

In game (2026-12-15, `docs/evidence/map-mod-in-game-2026-12-15.md`): 15 added crates are visible and solid. By default the mod
carries the cell's companion files (models, textures, crowd animations) because the engine looks for them only in the forge the
cell came from; without them the place is solid but invisible. Those are Ubisoft files: share the edit list, not the mod.
Copied and moved props get their own collision instead of the cell's baked merged shape.

**Not verified:** collision of a far-moved prop with that rule, guards/crowd around added props, other cells and maps.

## Map Studio: what can be placed (2026-12-16)

Run the app (`work/restart-studio.sh`, then http://127.0.0.1:8748). Seen in the game: props, guards, powder kegs, pigeons, treasure
chests, cats and dogs, townspeople, warships, abandoned ships and fishing boats. Details and open questions:
`docs/evidence/life-and-ships-in-game-2026-12-16.md`.

- Ships: gunboat, schooner, brig, frigate, man o' war, British or Spanish. They take the place of passing traffic.
- People and animals need the green ground; each person of a group needs some within 0.6 m. Avoid shallow water and spots where the
  game already has a group: some or all of yours may stay away there (cause not known).

## Map Studio: quest items and goals (2026-12-16)

"Quest items" places pickups of your own: the golden light or an object (21 objects in Havana, 12 in Kingston, 11 on the Caribbean Sea). Per item: the
message the game shows (from a fixed list; own names are not shown), the goal it belongs to, and the goal's reward in reales, paid once when every item is
owned. One item of a goal can be the drop-off: it appears only once the rest is owned. Needs the Freedom Cry files in the game folder.

- A save remembers items by number. A found item stays found, also in a changed version of the map; delete it and place a new one to start over.
- Tested in the game in Havana only. Details: `docs/evidence/quest-item-in-game-2026-12-16.md`.

## Map Studio: travel boats (2026-12-16)

"Travel boats" places a rowboat that takes Edward to a map of your own or to one of seven places of the game. It floats when put on water. The menu in the game
reads "take the boat / travel to <name>?", with the name you type. One map of your own fits in the game at a time. In the game: stand next to the boat and press
the button. Keep it clear of the Jackdaw's mooring. Details: `docs/evidence/own-map-in-game-2026-12-16.md`.

## Map Studio: guards and animals on your own map (2026-12-16)

On "New map: bare island" the Guards and Animals lists also offer Havana's Spanish soldiers, Kingston's British soldiers and both cities' animals.
Keep animals about 15 m or more from where Edward arrives. If one never shows up, move it: some spots don't work and the app can't tell yet.
Guard posts, townspeople and props of the cities can't be used there yet. Details: `docs/evidence/life-on-own-maps-2026-12-16.md`.

## Map Studio: land and buildings on your own map (2026-12-16)

Start from "New map: flat island" or "New map: bare island". "Shape the land" has brushes to raise, lower, smooth, flatten, paint, add and cut ground.
Everything not too steep and not too deep can be walked on. "Buildings" puts a whole building down in one click; "Take apart" frees its parts. "Props" also
lists what stands in Havana and Kingston. Nobody can walk on floors and roofs yet except Edward.

## Map Studio: sharing (2026-12-16)

"Share" saves the map as `<name>.ac4map`, a few KB: names, places and ids of what you changed, no game files. Own maps its boats lead to are in the same file.
"Add a map…" reads such a file. A different map of yours with the same name stays; the new one gets a number and its boats follow (`share.rs`).
Never send the built forge from `Mods`: it holds Ubisoft's files. Check 2026-12-16: the island shared into an empty second copy of the app built 1,051 files,
0 different from the original's (`examples/samemap.rs`; build time stamps in the forge's list differ). Not tried on another PC.

`make-portable.sh` builds `dist/Map Studio`, which runs outside this project (`setup.rs`: finds the game through Steam's library list, the Ubisoft folder or
"game folder.txt"; writes next to itself; installs into the game it found). Checked 2026-12-16 from an empty folder without any of this PC's settings: found the
game, built the two shared maps, 0 files different. Not tried on another PC, nor with the Ubisoft version.

## Map creator inside the game (2026-12-17)

Needs `AC4MapCreator.asi` in `plugins` and the `MapCreator` folder (names.txt, life.txt, ac4map.exe) in the game folder. Open it from the pause
menu ("map creator"). Controls (pad): left stick fly, right stick look, triggers up/down, LB fast; d-pad up/down picks the tab, left/right the item;
A place, B undo, X/Y turn, RB + triggers raise/lower, BACK play here (Edward goes to the cursor), left stick click saves the map.

- Objects and Plants: copies of what stands near the camera, with pictures taken in the game.
- People: soldiers (posts and patrols), townsfolk, animals, birds, powder kegs. Ships: ten warships; they sail out when you come near by sea.
- Quests: quest items (golden light or one of 11 objects). All items of a map are one goal: owning all of them pays 500 reales.
- Weather: time of day (or keep the clock still) and five weathers, sunny to storm. A saved map keeps them.
- Save: about 13 s; the map is `Mods\MapCreatorMap` from the next start. It holds Ubisoft files: share `MapCreator\placed.txt`, not the forge.
- Terrain: land pieces (islets, cliffs, coasts, beaches). Paint: ground covers (ground plates, sand, floors, seabed). The sea map has no height field to brush. Ships are all stored in one sea area (one area stopped the game loading, cause unknown).
Details: `docs/evidence/in-game-editor-2026-12-17.md`.

## Keeping your work safe (2026-12-22)

In the game:
- Every save keeps a copy of the map: `MapCreator\backup\creator` or `\editor`, the newest 12. The Weather tab offers the newest six as "Go back to: <date>".
  Press A twice: it is loaded, saved (a few minutes) and the game restarts with it. The map you had is kept in `MapCreator\backup\<date>` first.
- A map file opens only in the app it was made in: a Map Creator map in the Map Creator, a Map Editor one in the Map Editor.
- If the game closes in the middle of a save, the installed map stays as it was. Save again.
- The Map Editor works on the open sea map only. In another world (Havana, say) it closes with a line that says so.
- Time, weather, fog, air and the play area belong to the world they were saved in, and stop when you leave it.
- "Play area edge" is on the Map Editor's Weather tab (Terrain tab in the Map Creator). Corners can be set on the water too.

In Map Studio:
- Changes you haven't saved are kept in the browser every 20 s and offered when the page opens again.
- The game has room for one map of your own. If the in-game Map Creator's map is in it, "Put in game" asks first and sets that map aside
  (`DataPC_MapCreatorMap.forge.off`). "Take out" brings it back. The other map only goes once the new one is built.
