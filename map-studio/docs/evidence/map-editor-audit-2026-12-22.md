# Audit of the in-game editor and Map Studio, 2026-12-22

METHOD: read `asi/*.cpp`, `asi/editor_view.h`, `crates/ac4map-studio` in full. COVERED: those files. NOT COVERED: the builder library
(`crates/ac4map`: modmap, ground, paint, newmap) was only skimmed. The faults below come from reading the code; none was reproduced before the fix.

| Fault | Fix |
|---|---|
| A long map or file name in a message ended the game (`vsprintf_s`) | messages are cut to fit |
| A crash or full disk while writing left half a map file | written beside the old one, then swapped; failures are shown and tried again |
| A save read the lists while they were being edited | it works from a copy taken when it starts |
| A game closed during a save could install half a map, and a failed save threw the last good one away | built in `build\new`, swapped in when whole; the builder ends with the game; the next start says the save was cut off |
| A Map Editor save with only time, fog or a play area was thrown away at the next start | those files are installed without a forge |
| Undoing or deleting saved work gave wrong "already in the map" counts: pieces missing or doubled | counts follow every removal and undo |
| Redone and undeleted pieces were invisible | a live copy is made again |
| Undo steps that did nothing | no step is kept for a refused action |
| Travelling to another world kept the old world's lists and dead pointers | `ResetSession`: all lists load again for the new world |
| World +0x20 was taken for the world id; it is the arrival point (forge search 2026-12-22: 0xD01347272 = CAR_Naval_FastTravel_Havanna) | the world is told by the fast travel entries' target handles, else by its objects |
| Maps with ground did not open in Map Studio: 19 kinds of ground, the page knew 8 | the page takes what the server sends; lent kinds get their picture from the lending map |
| The Map Editor wrote to the sea map's project in any world | it opens on the sea map only |
| Saved time, weather, fog and play area went to whichever world came first; the Map Editor's never | each belongs to its world and is let go on leaving |
| A Map Editor file opened in the Map Creator removed the own map | refused with a message |
| `own.txt` from a stranger's file reached the command line unchecked | names are checked (letters, digits, `_`) |
| The Library showed holes at its edges | whole rows are sent |
| Pictures moved to the wrong item after a new set | keyed by the item, not its place |
| Clock could read an hour early at :59.5; two hints named the wrong buttons | corrected |
| Map Studio removed the other own map before the new one was built | build first, then swap |
| Map Studio did not notice the in-game Map Creator's map in the same place | asks, sets it aside, brings it back |
| A map that failed halfway through opening could be saved over the whole one | the page goes back to a blank map |
| No protection for unsaved changes in Map Studio | draft every 20 s |

New: a backup at every save, offered on the Weather tab.
