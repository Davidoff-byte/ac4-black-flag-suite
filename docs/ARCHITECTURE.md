# Architecture

How the pieces fit together. Each part has its own deeper document, linked below.

## Two ways to change the game

```
        your own game copy (never modified)
          |                          |
   AC4BFSP.exe (code)         DataPC_*.forge (data)
          |                          |
   .asi plugins                Rust tools read forges
   hook functions              and write a new, separate
   in memory                   DataPC_<Mod>.forge
          |                          |
   ASI loader (dinput8.dll)    Community Patches, ModPackages
   or the ZZ_AC4Mods bridge    loads it from Mods\<Name>\
          \________________________/
                 test copy of the game
```

- **Plugins** are 32-bit DLLs renamed to `.asi`. They find fixed addresses in the executable (image base `0x400000`, no
  ASLR), check that the bytes there are the expected ones, and then place a detour.
- **Forge mods** are data packages. The tools never edit the game's own forges. They write a new one that overrides
  single entries.

## Parts

| Part | Kind | How it works | Read next |
|---|---|---|---|
| `map-studio/` | Rust and plugin | `ac4map` (library: forge layout, entities, terrain, missions), `ac4map-cli`, `ac4map-studio` (local web app on 127.0.0.1), and `AC4MapCreator.asi` (in-game editor) | [ARCHITECTURE](../map-studio/docs/ARCHITECTURE.md), [FORMATS](../map-studio/docs/FORMATS.md), [CLAIMS](../map-studio/docs/CLAIMS.md) |
| `coop/` | plugin, own repo | v2 is the current code. `v2/core` has the tick, net and config; `v2/sync` has one file per synced thing; `v2/sdk` is the only layer that touches the engine (branch `feat/coop-sdk`) | `docs/v2/ARCHITECTURE.md` and, on `feat/coop-sdk`, `docs/v2/sdk/README.md` in that repo |
| `living-caribbean/` | plugin | One Director core with four features on top (below) | [README](../living-caribbean/README.md), [ARCHITECTURE](../living-caribbean/ARCHITECTURE.md) |
| `outfit-studio/` | Rust and web | Reads outfits from forges, edits in 3D, exports a forge mod | [README](../outfit-studio/README.md) |
| `graphics/`, `combat/` | plugins | Each builds alone, or together as `AC4Main.asi` through `main-bundle/` | [SWITCHES](../graphics/SWITCHES.md), [HOOKS](../combat/HOOKS.md) |
| `healing/`, `rope-dart/`, `weapons/`, `hotswap/`, `blunderbuss/` | plugins | One feature each | the notes in each folder |
| `community-patches-bridge/` | DLL | Loads our plugins inside Community Patches and gives them pages in its Insert window | [KAMZIK-COMPAT](../community-patches-bridge/KAMZIK-COMPAT-2026-12-13.md) |
| `tools/domino-forge/` | Python | Reads mission scripts ("Domino") from forges and builds patch packs | [patchpack README](../tools/domino-forge/patchpack/README.md) |
| `tools/code-re/` | Python | Batch decompile, index and query of your own executable | [RE-GUIDE](RE-GUIDE.md) |

## Living Caribbean

```
 game tick and engine events
            |
        hooks.cpp
            |
   Director core: features.cpp, state.cpp ---- sidecar JSON (never the game save)
     |            |            |          |
  manhunt      nemesis     contracts    empire
     \____________|____________|__________/
                  |
   display.cpp (ImGui overlay)   native*.cpp (CORE-V5: the game's own menu, sea hunters, LB)
```

- Features raise events for each other. A failed manhunt can create a nemesis captain, and an empire region changes how
  fast heat drops and what contracts pay.
- The four features only read the game. They pick people who are already nearby and keep their own ledger. They do not
  spawn anyone, force a fight, or change money or factions.
- `native.cpp`, `native_naval.cpp` and `native_hunt.cpp` connect to the game's own systems. They are off by default and
  **have not run in the game yet**.
- Its `ARCHITECTURE.md` was written before the first build. Use it for the design and the address list, and use
  [STATUS-AND-ROADMAP.md](STATUS-AND-ROADMAP.md) for what is true now.

## Rules the code follows

1. **One exact build.** On any other executable a plugin logs the mismatch and installs nothing.
2. **Check the bytes before you hook.** If they are not the expected ones, that feature stays off.
3. **New behaviour is off by default** until a live test passes.
4. **Engine calls happen on the game thread,** queued from the tick, never from a UI or network thread.
5. **Hooks chain.** Several plugins share `0x016FAACD` (the player update). Keep the previous hook and call it.
6. **Hold references, not raw pointers,** across ticks. Entities are freed at any time.
7. **Never write into the game's own forges or saves.**

## Shared code to know about

- Dear ImGui is vendored in `graphics/third_party/`, `map-studio/asi/third_party/` and
  `living-caribbean/src/overlay/imgui/`. Healing, rope dart and hot-swap build against the graphics copy.
- `weapons/src/aw_*` and `blunderbuss/src/aw_*` come from the same base. A fix in one is often needed in the other.
- `ac4mods_host.h` (the bridge interface) is copied into each plugin that uses it. Keep the copies identical.
- Map Studio includes the forge writer from `outfit-studio/src/forgeout.rs`, so changes there affect both.
