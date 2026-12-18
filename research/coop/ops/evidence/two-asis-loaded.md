# Two ASIs were loaded in every live session (found 2026-11-10)

## What happened

While diffing live memory, `memdiff` listed the modules of the running game and one of them was not ours:

```
## module=AC.BlackFlag.PatchFix.asi  region=0x5617D000
## module=AC4Coop.asi              region=0x53FF0000
```

`AC4Coop.asi` is the current build. `AC.BlackFlag.PatchFix.asi` is **an older build of this same project**,
loaded from `plugins\` by `DINPUT8.dll` (the ASI loader), and it was **live in the same process**:

```
plugins\AC.BlackFlag.PatchFix.asi      1,686,016 B   mtime 2026-10-17
plugins\AC.BlackFlag.PatchFix.log      last write 2026-11-10 13:56:08   <- active in that session
AC4Coop.asi                              342,528 B   pin 297c862 / F39070B0
```

String check, so the identity is not a guess:

| string | old ASI | current ASI |
|---|---|---|
| `AC4Coop` | no | **yes** |
| `[ShipSync]` | no | **yes** |
| `[GhostProxy]` | no | **yes** |
| `[Net]` | no | **yes** |
| `PatchFix` | **yes** | no |

The repo's own `dist/archive/` holds four `AC.BlackFlag.PatchFix*.asi` builds, so this is the project's
earlier name, not a third-party mod. The `plugins\` folder also holds ~90 timestamped backups and a dozen
crash dumps from that era.

## Why it matters

Both mods hook the same engine. Every live observation this project has made — including the 2026-11-09 solo
run whose `[Sync] scope`, `[HostileOnly]` and ghost behaviour fed the register — was taken with **two
independent hook sets in the process**. Anything that behaved oddly and could not be explained by the code
could be this. The specific candidates:

- `hostile=0` in the neutral scene vs `850/850` later (both were measured with two mods loaded);
- the ghost's player-icon thrashing that `D1` attributed to a cloned marker component;
- `enemies=` reading zero in every capture;
- hull values that did not match the derived formula.

The 2026-11-09 run's own `[Build]` line proves our ASI was the one writing the log — but it does **not** prove
the other mod was inert. Both were mapped.

## Fix applied

Renamed the old build out of the loader's path:

```
plugins\AC.BlackFlag.PatchFix.asi  ->  plugins\AC.BlackFlag.PatchFix.asi.OFF-20261110-<time>
```

Reversible (rename back). After a restart:

- newest log is `phase1_log_7176.txt`, first line `[Build] asi=f39070b0852d… commit=297c862 tree=clean`;
- the old mod's log **stopped at 13:56:08**, ten seconds before the relaunch at 13:56:26, so it is no longer
  running.

## What this invalidates, and what it does not

- **Does not invalidate** any static conclusion (decompilation, addresses, wire format). Those never loaded
  the game.
- **Does invalidate the cleanliness of** every live measurement, including the numbers that closed `HO-4`.
  Those numbers may still be right — but they were not measured in a controlled process, so they are now
  `[UNPROVEN-CONTAMINATED]` rather than evidence.

## Consequence for the two-machine run

A second mod hooking the same functions is exactly the kind of thing that produces "it works on my machine".
Before any two-machine run, each install must be checked for stray ASIs:

```
Get-ChildItem "<game>" -Recurse -Include *.asi | Select-Object FullName, Length, LastWriteTime
```

Only `AC4Coop.asi` with the current pin should be present. This is now a precondition in the preflight.
