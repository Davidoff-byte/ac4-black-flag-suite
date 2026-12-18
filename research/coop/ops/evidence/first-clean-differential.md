# First clean differential (2026-11-10) — memdiff on a single-mod process

Preconditions, all verified before the measurement:

- only one ASI loaded: `AC4Coop.asi` 342,528 B, pin `297c862` / `F39070B0`
  (the Oct-17 `AC.BlackFlag.PatchFix.asi` was found in the same process earlier that day and disabled —
  see `two-asis-loaded.md`);
- `[Build] asi=f39070b0852d… commit=297c862 tree=clean` is the first line of the session log;
- module writable sections only: 286 regions, 99,564,105 bytes, 0 holes.

## Result 1 — `HO-4` reproduces on a controlled process

```
candidates=1122  inRadius=1114  hostile=102  unknown=0
candidates=1090  inRadius=1071  hostile=70   unknown=0
candidates=1065  inRadius=1050  hostile=65   unknown=0
candidates=968   inRadius=968   hostile=88   unknown=0
candidates=330   inRadius=330   hostile=30   unknown=0
```

`hostile` varies **30–102** across scenes with `unknown=0` throughout. So on a single-mod process:
`0x17114C0` returns `HOST_YES` for real bodies, both factions resolve for every candidate, and the counter is
scene-dependent. The earlier contaminated run (0 → 850/850) is consistent in kind.

**`HO-4` moves from `[UNPROVEN-CONTAMINATED]` to `[OBSERVED, controlled]`.** The argument-order question
remains open — an inverted pair would also read 0 in a neutral scene.

Also confirms in a live binary: `recs(sent=29 recv=?)` — the rename from `ents(sent=` landed.

## Result 2 — the drive needed `scanmode`

The first `hold 0x57` did nothing; AC4 is DirectInput. With `um win drive … "scanmode on" "hold 0x57 2000"`
the character moved, confirmed by the frame (dock edge, "hang E" prompt) rather than by the diff. **Any future
scripted movement in this game must set `scanmode on`** — otherwise a differential is measuring an idle scene
while claiming to measure movement, which is a false negative waiting to happen.

## Result 3 — the player position is not in the module's data

Diffing pre-walk → post-walk (901 changed words, 4856 bytes) produced no three-component vector with deltas
consistent with a 2-second walk. The large float changes are:

| address | change | reading |
|---|---|---|
| `0x02ACEAE0` / `0x02ACEAE4` | 1904 → 128, 1071 → 128 | sizes/dimensions, not a position |
| `0x028DF380` | 16068.2 → 16251.9 | a monotonic scalar (distance/score-like) |
| `0x542A77xx` (region 0x54200000) | a cluster moving to/from ~94–123 | bounding volumes or frustum planes, not translation |

**Conclusion: the player entity and its transform live on the heap, not in the image's writable section.** The
next pass must use `memdiff snap --heap` (private committed regions), which the tool supports and which is
expensive but is the only way to reach the object itself.

## What this pass did *not* do

- No `--heap` capture, so no entity pointer and no boarding mask.
- No hull-damage watch (`GcLShip+0xD0` during a hit) — that needs a ship and combat, and the character was on
  foot at a dock.
- The address→module attribution in the report is approximate for anonymous regions: `0x542A77xx` was labelled
  `AC4Coop.asi` but sits ~2.7 MB past that module's base, so it is a heap block near it. Treat
  `module=` as a hint for non-image regions (rule 5).
