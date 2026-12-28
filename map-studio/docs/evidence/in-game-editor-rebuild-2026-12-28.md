# The rebuilt in-game editor: what was seen in the game (2026-12-28)

Two test rounds in the test copy (30 fps cap), virtual pad and the plug-in's own commands. Logs and pictures stay on the PC (game art).

| What | Seen |
|---|---|
| My maps from the pause menu | opens on the own map, at sea and in Havana |
| New small island | made at once from its template, 89 s to open with the restart |
| Caribbean to the own map / back | 26 s / 34 to 36 s, no restart |
| Save | 53 s |
| Arrival after raising ground there | was under the island; now follows the ground (3.50 -> 9.80) |
| Cliff and other materials without a specular texture | showed a quarter of themselves; the stand-in must be grey, not black (the ground shader weighs layers by specular green ^ 1.5) |
| Texture views | the game binds the ground's pictures without gamma |
| Fifth material in a 64 m square | refused with a message; the first four stay, live and saved |
| Copy, rename, delete, bring back, delete while standing on it | work |
| Townspeople, a dog, time, weather | alive after a save |
| Piece C6C712226 (Kingston mast) | the map never finishes loading, 3 of 3: its collision shape 867BB7B51 is in none of the files that come along; read of an empty reference at 005C7ADF. Such pieces: `crates/ac4map/data/noshape_*.txt` |
| Ship 45 m from the shore | written, never seen: its 48 m square of the sailing chart is not deep |

| A map that never finishes loading | marked after 91 s; the next start loads another map in its place, or a new small island if there is none (with no own map at all, a save game on an own map does not load) |
| Main menu for over two minutes | nothing marked |
| Big island, sea without the old shallows, frigate far out, warning near the shore | as meant (main game) |
| Far ground tile mirrored in the air from 95 m | fixed in `ground.rs` (1e7590b), seen whole in the test copy, also after a save |

Not tried: "Older versions" with the last build (worked with the one before), a friend's map file opened, a start of the main game after the last builder went in.
