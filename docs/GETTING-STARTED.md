# Getting started

This takes you from a fresh clone to a plugin running in a test copy of the game. Windows 10/11, PowerShell.

## 1. What you need

| Need | For | Notes |
|---|---|---|
| Your own copy of Assassin's Creed IV Black Flag for PC, 1.08 | everything | We never share game files. Check the build below. |
| Git | everything | |
| Visual Studio 2022 Build Tools, "Desktop development with C++", toolset v143 | plugins (`.asi`) | The game is 32-bit, so every plugin is x86. The build scripts expect the default Build Tools path. |
| Rust (stable) | Map Studio, Outfit Studio, forge scanners | |
| Read access to `rdev-rna/BF-RW` | the Rust tools | Private repo of another author. Ask the project owner. Without it the Rust tools do not build; the plugins do. |
| Python 3.14, run as `py -3.14` | tools and checkers | Mostly the standard library only. |
| An ASI loader (`dinput8.dll`, x86) | running plugins | Ultimate ASI Loader, or [AC4BF Community Patches](https://github.com/Kamzik123/AC4BFCommunityPatches), which our bridge plugs into. |
| IDA with Hex-Rays (optional) | reverse engineering | See [RE-GUIDE.md](RE-GUIDE.md). |
| JPEXS FFDec (optional) | the Living Caribbean pause-menu page | |

**Check the game build first.** Every address in this project is for this one file:

```powershell
Get-Item "<game>\AC4BFSP.exe" | Select-Object Length      # 45056040
(Get-FileHash "<game>\AC4BFSP.exe" -Algorithm SHA256).Hash.ToLower()
# bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150
```

If it differs, stop: the addresses do not apply. Some older notes call this build "1.05". That label is wrong, it is
the same file.

## 2. Clone

`BF-RW` has to sit **beside** this repo, with that exact folder name:

```powershell
git clone --recurse-submodules https://github.com/Davidoff-byte/ac4-black-flag-suite.git
git clone https://github.com/rdev-rna/BF-RW.git BF-RW
```

```
work\
  ac4-black-flag-suite\
  BF-RW\crates\bf_assets
```

Co-op lives in its own repo, linked here as the `coop/` submodule. Its newest code is on other branches: see
[STATUS-AND-ROADMAP.md](STATUS-AND-ROADMAP.md#co-op).

## 3. Make a test copy of the game

Never test in your Steam folder. The install scripts (`*/tools/make_*_install.ps1`) build a separate game folder where
the big files are hard links, so a copy costs almost no disk space. Both folders must be on the same drive.

```powershell
.\combat\tools\make_combat_install.ps1 -Src "<your game folder>" -Dst "D:\AC4-TEST\game"
```

Read a script's `param(...)` block before you run it, and pass your own paths. The defaults are the owner's.

- **Hard links share their content with the original.** Never edit a linked file in place. Replace it (delete, then copy).
- **Save folder.** The scripts copy a save folder called `save3dmgames` from the game folder, because that is where the
  owner's copy keeps its saves. Yours may be elsewhere. Change that line in the script to your own save path.
- Back up your saves before every live run. `living-caribbean/tools/save-backup.py` makes and checks a backup.

## 4. Build

**Rust tools**

```powershell
cd map-studio;    cargo build --release; cargo test
cd ..\outfit-studio; cargo build --release; cargo test
```

The scanners build the same way: `blunderbuss\dump`, `healing\tools\wscan`, `weapons\tools\wscan`.

**Plugins**

| Plugin | Command | Output |
|---|---|---|
| Map creator | `map-studio\asi\build.bat` | `map-studio\asi\out\AC4MapCreator.asi` |
| Outfits | `outfit-studio\asi\build.bat` | `outfit-studio\asi\out\AC4Outfits.asi` |
| Living Caribbean | `living-caribbean\src\AC4LivingCaribbean\build.cmd` | `living-caribbean\build\AC4LivingCaribbean.asi` |
| Combat | `combat\build.bat nodeploy` | `combat\out\AC4Combat.asi` |
| Graphics | `graphics\build.bat nodeploy` | `graphics\out\AC4Gfx.asi` |
| Healing | `healing\build.bat` | `healing\out\AC4Healing.asi` |
| Rope dart | `rope-dart\build.cmd` | `rope-dart\build\AC4Rope.asi` |
| Weapons | `weapons\build.cmd` | `weapons\build\AC4Weapons.asi` |
| Hot-swap | `hotswap\build.cmd` | `hotswap\out\AC4Hotswap.asi` |
| Blunderbuss | `blunderbuss\build_release.cmd` (lab: `build.cmd`) | `blunderbuss\build\AC4Blunderbuss.asi` |
| Community Patches bridge | set `CPREPO` to a built checkout of Community Patches, then `community-patches-bridge\loader\build.bat` | `out\ZZ_AC4Mods.dll` |
| Co-op | `v2/AC4Coop2.vcxproj`, Win32, `Release` or `DevTools` | `bin/v2/<Config>/AC4Coop.asi` |

Without `nodeploy`, the combat and graphics scripts also copy the result to the owner's test folders (`D:\AC4-COMBAT`,
`D:\AC4-GFX`).

`main-bundle` combines graphics and combat into `AC4Main.asi`. Its `tools\sync.ps1` is written around the owner's
folder layout, so treat it as a reference until its paths are configurable.

### What has been checked in this tree

| Check | Result |
|---|---|
| `cargo check` on all five Rust projects, with BF-RW beside the repo (Linux, 2026-12-21) | pass |
| `cargo test` in `map-studio` and `outfit-studio` (same machine) | 54 pass, 0 fail, 2 ignored |
| Every source file named in a plugin build script exists | pass |
| **C++ plugins compiled from this tree** | **not done.** They were built in the owner's original folders. Three scripts (healing, rope dart, hot-swap) had their ImGui path changed for this repo, so expect small path fixes. |

## 5. Run

1. Put `dinput8.dll` in the test copy, next to `AC4BFSP.exe`.
2. Copy the `.asi` and its `.ini` into `<test copy>\plugins\`.
3. Start `AC4BFSP.exe` in the test copy directly, **offline, single player**.
4. Read the plugin's log, next to the plugin. It says which hooks went in. On a wrong game build a plugin should install
   nothing.

Map Studio: `map-studio\target\release\ac4map-studio.exe --game "<game>" --target "<test copy>"`. The workflow is in
[map-studio/docs/GUIDE.md](../map-studio/docs/GUIDE.md).
Outfit Studio: `outfit-studio\target\release\ac4outfit.exe`, then http://127.0.0.1:8747/.

Forge mods (`Mods\<Name>\DataPC_<Name>.forge`) need Community Patches, because its ModPackages module loads them.

## 6. Settings that replace the owner's paths

| Variable | Used by | Meaning |
|---|---|---|
| `AC4MAP_GAME_DIR`, `AC4MAP_WORK`, `AC4MAP_PROJECT` | Map Studio | game folder, scratch folder, project root |
| `AC4MAP_AC4_RE`, `AC4MAP_IDB_SP`, `AC4MAP_HASHES` | Map Studio | RE folder, IDA database, name dictionary |
| `BF_GAME_DIR`, `BF_HASHES`, `AC4OS_INSTALL` | Outfit Studio | game folder, name dictionary, install target |
| `CPREPO` | bridge | built Community Patches checkout |
| `AC4_GAME_DIR`, `AC4_KNOWN_EXE` | co-op tools | game folder, reference exe |

`Hashes.hl` is the name dictionary that ships with AC4Tweaker. It is another author's file, so it is not included.

Many scripts still contain the owner's folders (`D:\AC4-*`, `D:\Work`, `C:\Users\Administrator`). List them with:

```powershell
git grep -lE "D:\\\\|C:\\\\Users|C:/Users" -- "*.py" "*.ps1" "*.bat" "*.cmd" "*.rs" "*.cpp" "*.h" "*.ini"
```

Making these configurable is a good first task. The exception is the frozen files in `living-caribbean/`
(see [CONTRIBUTING.md](../CONTRIBUTING.md#frozen-files)).

## 7. Tests without the game

| Area | Command |
|---|---|
| Map Studio, Outfit Studio | `cargo test` |
| Main bundle presets and panel | `main-bundle\tools\test\run_tests.cmd` |
| Graphics | `graphics\tools\build_test_lighting.bat`, `build_test_overlay.bat` |
| Living Caribbean features | `living-caribbean\work\phase3\verify\build_selftest_features.cmd`, then `run_selftest_features.cmd` |
| Domino patch packs | `py -3.14 tools\domino-forge\patchpack\verify_patchpack.py` (needs game data, see its README) |
| Co-op | `v2/tests/AC4Coop2Tests.vcxproj` and the gates listed in [CONTRIBUTING.md](../CONTRIBUTING.md#co-op-repo) |
