# Guards and animals on a map of its own (2026-12-16)

Hidden runs in `D:\AC4-MAP` (tags ka, la, ma, na, pb, sb). Map "FirstIsland", built and installed through Map Studio. Builder `newmap.rs`, `guests.rs`, `modmap.rs`.

## The crowd layer
- A world has a layer "Crowd" (RegionLayout 0x17FB5AA8). Its pieces are CrowdDutyRegion records (0x5B8B9990) inside the place files. `newmap.rs` dropped them with
  everything else; every spawn request then stayed in state 1 (request+0x20). With them kept (and 0xF02FBD93, the sound layer's) the Havana soldier appears and walks.
  METHOD live request state and character list, with and without the records. COVERED one island. VERDICT PROVEN.

## Who is loaded
- A world's `Loader_*` records (TagRules 0x02071BC3) name the character templates it keeps in memory and list them as companions (layout in `guests.rs`).
  Cozumel's, Havana's and Kingston's `Loader_Character_GamePlay_Enemy_Spanish` / `_British` name the same templates (`examples/loaders.rs`), so soldiers need nothing.
- Animals: Cozumel lists monkeys, crocodile, jaguar only. A Havana cat spawner placed in Tulum gave a person. `guests.rs` adds the other world's animals under new ids;
  afterwards cat, dog, chicken, goat, pig, parrot, cow, deer and hare are loaded (live template list).
- Guard posts name files of their own map (`examples/spawnfam.rs`: every GuardPost family, no patrol, blocking guard or animal) and are refused.

## Seen in the game
Spanish soldier (Havana), two British soldiers (Kingston, also in a fight), dog, cat, chicken, pig (Havana), cow (Kingston). Pictures `island-life-*-2026-12-16.png`.
Not seen: goat, the "stays in a pen" animals, agile / brute / gunner / super soldiers, anything on the open-sea map.

## Where an animal stays away
- Spots 3 to 9 m from the landing point: cat, dog and chicken waited there in three landings and after walking off and back; the same three appeared at 15 m and more.
- (56,-10), 21.6 m from the landing point: the pig waited, and so did the chicken after the two were swapped, while the pig appeared at the chicken's old spot.
  METHOD swap of two spawners. COVERED that spot. VERDICT the spot, not the animal. Cause UNPROVEN (there is crowd ground within 1.4 m, allowed flag set).
