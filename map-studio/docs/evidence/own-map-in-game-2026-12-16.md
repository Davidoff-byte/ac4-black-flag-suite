# A map of its own, and boats to and from it (2026-12-16)

Test copy `D:\AC4-MAP`, hidden runs. Builder `newmap.rs`, `travel.rs`, `text.rs`, `modmap.rs`. Test map "FirstIsland" (Cozumel's sky, sea and ground).

## World
- The world is registered in the slot of "AI_Integration" (0x608B0FF8), a name in the game's world list without any file behind it. `examples/overrides.rs` over all
  40 retail forges (97,399 entries): the island's 1,051 files share no id with the game, only the GlobalMetaFile every forge has.
  METHOD id comparison. COVERED every .forge under the install. VERDICT the island replaces nothing of the game on disk.
- The upper half of a 64-bit id must stay below 64: the game packs it in 6 bits when it reloads a place. With larger ids the second visit to a map crashed.
- One own map can be installed at a time (one free slot). The app refuses a second one.

## Boats
- Retail: the rowboats in Kingston run script 0xD3CF03F90. Its argument is a WorldTransitionPortal, its world a constant (0x60B309406). `ActionTeleportPlayer`
  (execute 0x1B08C80) stores both and changes world if needed. Every other id of the boat lies in places each town has (`examples/boatneeds.rs`).
- Ours: that boat and script with another portal, world and menu texts, own ids, and the FOVCondition and map icon world of a boat of the map it stands in.
  Kingston's FOVCondition is 0.0 (button only when facing the boat), the other towns' -1.0.
- `FastTravelEntry` (0x9FF4770F, DataPC.forge file 0x800): from the end, world -35, arrival entity -26, portal -17. 116 entries.

## Texts
- `LocalizationPackage` (0x6E3C9C6F): format in the head of `text.rs`, from the reader 0x46BC30. `examples/texts.rs` reads retail lines word for word
  (547234 "travel to Kingston?", 547232 "cross the harbour", 282010 "accept", 386482 "cancel"; Freedom Cry's package 40056300 "blunderbuss").
- 0x6B1270 asks every loaded package in turn. A copy of Freedom Cry's LocalizationDLCAddon (0x9BD3190AE) as a part of our content pack, naming our package for
  every language, adds lines. Seen in game in English: "take the boat / travel to First Island?". Other languages NOT TESTED.

## Files shared between maps
- A map's forge that replaces a shared file breaks other maps, even with the same bytes: with two Havana maps in, Tulum's cliff was grey; with no maps it was right.
  WHY: not known. Cure: every carried file of one object gets an id of its own. Tulum right afterwards.
- Doing that to files of several objects too (crowd actions, carried things) crashed on leaving Havana after any change to Cell00435 (4 of 4 runs; a call into an object that was already gone,
  0x78DF32, loading thread). New ids for the objects inside did not help. Left under the game's id: no crash (2 of 2).
  NOT TESTED: whether those few files, still replaced, show anywhere else.

## Runs on the final build
- PASS Boat Test (Havana) + First Island + Quest App installed together, both boats placed in the editor: Havana, boat, island, boat, Havana, Tulum, Nassau in one session.
- PASS Quest App: skull, log, rum, then the light at the well, 1,200 R paid once (6,333 to 7,533).
- PASS (before the last change to the file rule) nine arrival points in one session: Havana, Nassau, Kingston, Providencia, Cozumel (Tulum), Intro, Observatory, Principe, Hideout.
- NOT TESTED: the boat at sea or during a mission, other languages, guards and animals on an own map, a save on a map that is then removed.
