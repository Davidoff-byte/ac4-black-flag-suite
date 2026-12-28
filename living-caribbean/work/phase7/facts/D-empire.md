# D - empire and forts: planned against built (2026-12-22)

## Planned
- PROJECT.md:7, 18: living faction control map; forts, colonies and convoys change hands; relations, notoriety, spawns, shops, fleet and economy react;
  UI panel; persistent campaign. Success = territory graph + changes from live actions + at least two visible reactions.
- PLAN.md:139-145: tasks and cards O5-1 (graph loads and saves), O5-2 (a live action flips ownership and survives a restart), O5-3 (a reaction seen in game).
- ARCHITECTURE.md:83-84, 135-137, 154-162: state in our own file, effects through proven engine calls, no retail file writes.

## Built (src\AC4LivingCaribbean\feature_empire.cpp, 337 lines; O5-v4 PASS)
- Four fixed ports: Havana, Nassau, Kingston, Charlestown. No forts, no convoys, no neighbours, no map positions.
- "Current port" is picked by hand with a key; it does not follow where the player is.
- Influence +40 per contract, +25 per hunter killed; at 100 (default) the port flips from navy to brotherhood. It never flips back.
- Two effects, both inside our own rules: wanted heat fades faster, contracts pay more. Nothing changes in the world.
- Shown as one line per port under "ports".

## Gap
| Planned | Now |
|---|---|
| Forts | none |
| Convoys | none |
| Ownership from live actions | only contracts and hunters, credited to the port picked by hand |
| Enemy acts back | none |
| World reacts (ships, spawns) | none; the roaming fleets (LIVE) could be tied to territory |
| Map | none; the sea chart is separate |

## Already proven and usable for it
- Fleets with chosen ship models and sides, hunts, markers, wanted up/down, player position, ship list with position and hull (LIVE, N19/N20/N21).
- Money reward is paid today by contracts and bounties. Fort facts: see C-forts.md.
