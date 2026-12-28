# N30 - the mod's menus in the game world: research before the first build (2026-12-26)

Binary: AC4BFSP.exe (base 0x400000). AC4BFMP.exe not checked. Nothing was built, no game was started, no file outside `n30-world\` changed.
Tags: LIVE = seen in an earlier run, STATIC = read in code or forge data here, OPEN = not known yet.

## 1. Short answer
- The game has its own way to open a menu page from free play; many game functions use it. We can use the same one. STATIC.
- It needs new code in our DLL (one call and a spot table) and a small change in our page file. **No new hook.** See section 5: krys's OK is needed first.
- B on our page can return straight to the game: the menu keeps a page history, and an empty history means "exit". STATIC.
- Spots: Great Inagua 4 + manor, Havana 2, Kingston 2, Nassau 1, all 11 forts and Matanzas have an ordinary object near the landing place. STATIC, not walked.

## 2. How the game opens a page (STATIC)
| step | address |
|---|---|
| make the request (0x1C bytes) | cdecl `0x00FA2180()`; ctor `0x00FF7100`, vtable `0x0268A294` |
| fields | +8 host class id, +0xC open mode (-1 = leave), +0x10 page class id, +0x14 text arguments |
| post it | `t = 0x006E5470(); thiscall 0x00649FE0(request, t)` |
| receiver | `0x01B9C2B0`, registered in the function ending 0x01B9FACC: finds the host, needs host+8 == 8 (idle), then host slot 25 opens |
| pause host | class id `0xE4348BF9`, vtable `0x026948A8`, open `0x010ABCC0`, pauses through `0x01B90FE0` |
| host loads its page | `0x0133FE20`: calls menuMaster `load(page name)` |
| close | host slot 26 (vtable +104, `0x00804CC0`), then `0x01134B70` -> `0x01B91250` -> unpause `0x01028020` |
| pause allowed? | `0x01007EE0()` (false in missions' locked states, loading, open menus) |

- Example without a page id: `0x00FA5B40` (fleet map: host 0x34771A5A only). So "host only" is a form the game uses. For the pause host it is read in code, not seen.
- Names from the hash dictionary: the request is `ShowUIMenuEvent` (0xEE591554, matches the class info of vtable 0x0268A294). The second one, receiver `0x01B913D0` (+8 = 0 open / 1 close, +0xC = 0 pause), is `UIPauseMenuEvent` (0xF146C4AA, vtable 0x01E56F9C); no direct caller of its constructor `0x005F2B40` found, so we do not use it.
- Trap: `0x00FA5880` / `0x00FA58B0` look like its open and close calls but post `MissionStateDistanceUIEvent` (0x94772C5C). Do not use.
- OPEN: which thread the receiver runs on, and how many frames pass before the page shows.

## 3. Design
**First choice, no hook.** Our tick posts {host 0xE4348BF9, no page}. The game opens its pause menu as always. Our own root page script (already in the page file) asks the DLL "ALC_DIRECT"; if yes it loads `menuLivingCaribbean` at once, the same call its menu row makes today (LIVE from the row). Our page then clears the page history on B, so `MenuManager.stepBack()` takes the `exit()` branch and the game closes the pause menu itself.
- Start tab: g_lastTab / ALC_STATE as today; board = contracts, chart = sea chart, table = captains, fort or port = places.
- The root page may show for a moment; it is made invisible in that case. OPEN until seen.
- Rows in the pause menu: unchanged.

**Second choice, one hook** at `0x0133FE20` (bytes 55 8B EC 83 EC 14 56 8B F1 57): load our page in place of the root. Only if the first fails.

**Safety net (A2).** No `alc_ui_open` within 3 s of our request: the old choice window (`0x00FC4500`, LIVE) opens once, with a journal line. If the pause menu did open without our page, it stays a normal pause menu that B closes.

**Fail signs to check in the run:** page open on the asked tab; after B the player moves within 1 s and [MenuManager+0xBF8] == 0x04DD5F8C (nothing open); 10 times in a row; START and B both; pause menu afterwards normal.

## 4. Spots (positions STATIC from the forges; "reachable" is OPEN until walked)
Rule: object not found at run time = no prompt.

| world | object, id | x, y, z | page |
|---|---|---|---|
| Great Inagua 6B39FBC72 | as today: 96BDEE9FB / 828F876C5 / 820E91D84 / 86CFB5D24 | LIVE | contracts / sea chart / captains / dock works |
| Great Inagua, manor | HID_MAN_TargetMap_002 BAEDC67FD | 203.1, 66.8, 26.4 | sea chart |
| Havana 29816CCA1, tavern | GEN_TablePub_01A_012 785BD1CFF | -65.6, -80.6, 8.4 | contracts |
| Havana, docking point | GEN_WoodenCrates_01A_056 82B281FBE | 104.0, -82.5, 2.2 | sea chart |
| Kingston 60B309406, Port Royal | GEN_HarborMaster_Stand_001 B685CFD22 | -125.2, -333.5, 4.3 | contracts |
| Kingston, landing | CIT_MarketTable_3m_01A_003 7024E997A | 147.8, -10.7, 0.4 | sea chart |
| Nassau 5F1963B0A, tavern | GEN_TablePub_01A_010 98DA7DDE6 | -122.3, 35.6, 15.0 | contracts, sea chart on its other tab |
| Sea world 373CA8CEE, Salt Key Bank tavern | GEN_TablePub_02A_046 80CE20C7A | -40.7, 2110.9, 20.9 | captains |
| Grand Cayman tavern | GEN_TablePub_02A_049 7B05B7035 | -1727.0, -2863.5, 1.2 | contracts |
| Arroyos tavern | GEN_TablePub_02A_050 7B1A3A595 | -5038.7, 1066.8, 4.2 | contracts |
| Dry Tortuga | CAR_F_BarrelLarge_01A_034 B9EC714A6 | -4023.7, 4088.8, 1.9 | places |
| Eleuthera | GEN_WoodenCrates_01A_011 A5CC98AE0 | 3700.8, 4651.2, 1.8 | places |
| Conttoyor | GEN_Cargo_01A_053 A7C2EBB8A | -6506.6, 777.3, 2.7 | places |
| Castillo de Jagua | GEN_BarrelStack_01A_054 B321E51C0 | -2365.9, 980.5, 3.6 | places |
| Gibara | GEN_Cargo_Packaged_06_012 B5ADD24B0 | 2575.5, 357.0, 1.7 | places |
| Cabo de Cruz | GEN_Sacksstack_01A_023 B9EC715AD | 1099.8, -1813.7, 9.4 | places |
| Punta Guarico | GEN_Cargo_Packaged_06_006 A8B4E943E | 4516.0, -1648.9, 1.1 | places |
| Chinchorro | GEN_CratessShipping_01A_027 B9EC71233 | -6152.7, -2365.9, 2.3 | places |
| Charlotte | GEN_Cargo_Packaged_06_012 B7267758E | -492.2, -3729.9, 1.8 | places |
| Navassa | GEN_WoodenCrates_01A_009 8768928E1 | 3730.6, -4609.1, 6.8 | places |
| Serranilla | GEN_Cargo_01A_051 A7C2EBB70 | -2500.4, -5894.9, 3.5 | places |
| Matanzas | GEN_RopeCrate_01A_082 C1DC834D0 | -2749.7, 2437.8, 1.9 | places |

- Forts: only when the fort is the player's (our war's own list) and calm; else no prompt.
- Cat Island and New Bone: taken out after the second look; every object near the boat stands 1 to 15 m from a guard post, patrol or guarded zone.
- Tortuga: nothing suitable within 45 m of the boat landing. Its one table (832CE76D1) has guards 3 m away. Left out for now.
- Kingston tavern: the tables are inside, in a part loaded on its own (z 59.9). Not used.
- Jackdaw's cabin: left out for now. No cabin object of hers with a usable place was found. METHOD entity names; COVERED DataPC_CaribbeanSea and DataPC_Hideout only; NAMES cabin, quarters, Jack+table/map/desk. The cabin moves with the ship, so its objects have no fixed place anyway. UNPROVEN, not a final no.

## 5. Data alone?
Not for this feature.
- The game's data can hold ready-made "show menu" events (class names ending in MenuEventSeed: hideout, fight club, tutorial, decision, ...). All eight found belong to one fixed game menu each; none takes a page name. METHOD class list (known.py "MenuEventSeed"); COVERED SP class map, names only; NAMES MenuEventSeed, PageEventSeed. So "no data event opens any page" is UNPROVEN, but no usable one was found.
- What the page shows (contracts, captains, the war) comes from our DLL anyway, and the prompt must stay away in fights and missions.
- As data stay: the page and its script (page file, built on the player's PC from a delta), all objects, all pictures.
- New code: (1) the call that asks the game to open the menu, (2) the spot table for more places, (3) the 3 s safety net, (4) copies of papers, books and maps at the Great Inagua spots, made at run time by the function already used (`CopyObject`).

## 6. Better objects for Great Inagua
- Sources: HID_TreasurePaper_01A (e.g. BA2070465), HID_TreasureBook_01A/B/C (e.g. BA207048B), HID_MAN_CaptainTable_01A_004 941F91F0B, all in Cell00565 about 100 m from the village; HID_MAN_TargetMap_002/003 in Cells 00598/00566.
- HID_POA_31_Map_World sits in the collectables' own block; not used.
- Plan: a table with papers and a book at the contract board; papers and a book on the sea chart's table. A wall map only if it can be seen to hang on something.
- OPEN: whether Cell00565 is loaded while the player is in the village. If not: no copy, the present object stays. Loading a foreign cell by hand works in the map editor (LIVE) but can freeze the game when a step is wrong; not planned.

## 7. Files
`n30-world\`: mmx.py, words.py, spots.py, place.py, sea.py, csv\ (positions from the forges), mm\ (the game's menuMaster, research only). csv\ and mm\ are game data: never in a release.

## 8. Added after the first report (still no mod code)
- Posting is safe from another thread: `0x00649FE0` -> `0x004545A0` puts the event in a list under a lock. STATIC. The receiver's own thread is still OPEN.
- Our menu row and the changed root script would both sit in `MenuPausePastRoot`. In the map editor's merged pause menu that script is replaced, so our lines would be missing there: then the request must run out and the fallback take over.
- Small objects in the village's own cell (00594, loaded with the tavern): HID_All_CandlesSet_DYN_02a 96A37478D, HID_Bottle_01A_001 A50047EFB, HID_Bottle_02A_001 A50047ED7, GEN_Bottle_Group_01A_015 A50047F2A. Near the dock: HID_HarbourMaster_Props_L2_001 BF3C2A651 (Cell01364). No paper, book or map there (names searched: hideout.csv, ordinary cells within 80 m, word list in village.py). So without Cell00565 the board becomes: pub table 8207A49D0 with candles and a bottle.

## 9. Rules for the build (from the coordinator's list)
1. Open only in calm free play, two seconds free, by LB at a lit spot; original bytes checked first.
2. The page request is used once, ends after 3 s, and is cleared on load, death, world change and any failed try.
3. B: from a spot back to the game, from the pause menu back to the pause menu.
4. Fallback: close the pause menu, wait until nothing is open, then the choice window. Two failures in a session = choice window only.
5. Root script lines changed are written down here, for the merged pause menu.
6. Fort spots only for a fort the war gives to the player, with nobody hostile; page opens on that fort's row.
7. Objects: section 6, then section 8.

## 10. Test card, written before any build
Outside the game (a small state test of the request logic, plus the script check on the page file):
| id | check | PASS |
|---|---|---|
| T1 | request made, root asks | "yes" exactly once, second ask "no" |
| T2 | request made, asked after 3.0 s | "no" |
| T3 | request, then load / death / world change, then ask | "no" each time |
| T4 | ordinary pause, 1000 times, no request | never "yes" |
| T5 | no page in 3 s, menu open | order: close, nothing open, choice window; one window |
| T6 | two failures | third LB goes to the choice window, no menu request |
| T7 | changed root script against the present one | only the listed lines differ |

In the game:
| id | check | PASS |
|---|---|---|
| R1 | LB at each Great Inagua spot | right tab open, picture |
| R2 | B | player moves within 1 s, nothing open, HUD and sound back; LB works again, 10 times |
| R3 | START after R2, and after a forced failure | ordinary pause menu, never our page |
| R4 | our page from the pause menu, B | back to the pause menu |
| R5 | fallback forced | one choice window, game not left paused |
| R6 | cities, one tavern, one own fort | spot reached on foot, prompt, right page and row |
| R7 | same fort not owned, or a fight | no prompt |
| R8 | saves and settings | equal to before |

## 11. Second look at the spots (entity positions only, spotcheck.txt, alt.py, hav.py)
What was checked: distance to guard posts, patrols, guarded zones and carriers' paths; people of the game standing at the same height; doors; objects within 2 m.
What was NOT checked: real walkable ground and collision. No tool here reads them. "A person of the game stands beside it" is a hint, not a proof. Every spot stays OPEN until walked.
- People of the game within 7 m at the same height: manor (its own interaction point), both Havana spots, both Kingston spots, Nassau, the three sea taverns, and the forts Eleuthera, Conttoyor, Castillo, Cabo de Cruz, Chinchorro, Navassa. Dry Tortuga 12 m, Punta Guarico none near. Gibara and Charlotte: only a cargo object matched, so no hint. The new Serranilla and Matanzas objects were chosen after this check and not put through it.
- Guards in the ordinary cells, nearest: Kingston landing 45 m; taverns only hired-guard points; forts 39 m or more, except carriers: Castillo 10 m, Serranilla 10 m. Matanzas 27 m. In a fort's hostile layer guards stand 33 m or more away.
- Havana docks: a carrier's path passes 2 m from the crates. The prompt may be fine, standing there may block him. Look at it in the run.
- Doors: none within 9 m of any spot. Castillo's war-room door is 16 m away, Cabo de Cruz's gate 17 m, Matanzas's first object had one at 14 m.
- Nassau's table also has a mission's own switch within 2 m (SQ07_M20): the calm test must keep the prompt away there.

## 12. What loads with what
| place | cell | small objects in ordinary cells |
|---|---|---|
| village tables | 00594 | candles 96A37478D, bottles A50047EFB / A50047ED7 / A50047F2A |
| papers, books | 00565 (one paper in 00597) | about 100 m from the village tables |
| wall maps | 00566, 00598 | manor only |
| Havana tavern | 00429 | bottle ADBB0B421, glass ADBB0B420 |
| Havana docks, both Kingston spots | 00435, 00172, 00500 | none within 40 m |
| Nassau tavern | 00556 | bottles 9847AAD78 |
| Salt Key Bank / Grand Cayman / Arroyos | 10303 / 05298 / 09240 | bottles BC21920C2 / 87B8667DD / 8D7CB2A5B |
| forts | own cell each | only Gibara has bottles (B5ADD259E) within 40 m |
Cells are data. Which cells are in memory at a moment is not in the data: OPEN, one look in the first run.

## 13. Exact design of the four pieces (nothing written yet)
1. **Menu call**, game tick only. Gate: the choice window's own test, two seconds free, `0x01007EE0()` true, `[[0x04DE4D34]+0xBF8] == 0x04DD5F8C`. Then `r = 0x00FA2180()`, `[r+8] = 0xE4348BF9`, +0xC stays -1, +0x10 = 0, `0x00649FE0(ecx = r, 0x006E5470())`.
2. **One-time request** {tab, place, time}. The root script's question ALC_DIRECT is answered "yes" once within 3.0 s and clears it. Cleared as well on load, death, world change, failure.
3. **Fallback.** Root with our lines: it clears the history and calls `MenuManager.exit()` (as B does today). Root without our lines: scene = object behind `[MenuManager+0xBF8]`, host = `[scene+0x108]`; only if its vtable is 0x026948A8, call slot 26, the call the game's own receiver makes. Then wait for `+0xBF8 == 0x04DD5F8C`, then the choice window. STATIC, the riskiest part; without a clean close: no choice window, the ordinary pause menu stays and B closes it.
4. **Spot table and copies.** {world, object, x, y, z, page, fort or -1}. Looks for an object only within 30 m, one per 1.5 s, as now. Copies through `CopyObject`, only if the source is found.

Bytes to compare before use (first 12, this exe):
| what | address | bytes |
|---|---|---|
| make request | 0x00FA2180 | 56 57 B9 CC 1F AC 02 E8 64 66 DB FF |
| request ctor | 0x00FF7100 | 56 8B F1 E8 88 90 5F FF 6A 00 8D 4E |
| queue owner | 0x006E5470 | A1 94 26 AC 02 85 C0 75 4E A1 E0 5E |
| post | 0x00649FE0 | 55 8B EC 8B 45 08 50 51 8B 0D C4 EA |
| post, inner | 0x004545A0 | 55 8B EC 51 53 56 8B F1 8D 5E 08 8B |
| receiver | 0x01B9C2B0 | 55 8B EC 51 53 56 57 8B 7D 08 8B 47 |
| open/close receiver | 0x01B913D0 | 55 8B EC 8B 45 08 8B 50 0C 8B 40 08 |
| pause open | 0x010ABCC0 | 33 C0 38 05 E0 07 AC 02 0F 95 C0 40 |
| pause close | 0x01134B70 | 56 57 8B F9 8B 77 28 85 F6 74 26 8B |
| close, inner | 0x01B91250 | 55 8B EC A1 34 4D DE 04 8B 80 0C 04 |
| host loads page | 0x0133FE20 | 55 8B EC 83 EC 14 56 8B F1 57 C6 46 |
| pause allowed | 0x01007EE0 | 55 8B EC 83 EC 0C 56 8B 35 34 4D DE |
| choice window | 0x00FC4500 | 55 8B EC 56 E8 17 E7 FD FF 8B F0 8B |
| prompt | 0x00FA4DC0 | 55 8B EC 8B 0D 88 37 DE 04 6A 12 E8 |
| prompt away | 0x00FA4E00 | 55 8B EC 8B 0D 88 37 DE 04 6A 12 E8 |
| copy object | 0x00527BA0 | 55 8B EC 56 6A 01 6A 00 8B F1 E8 F1 |

## 14. Order of the short runs (cards R1 to R8 of section 10)
1. Great Inagua, all spots, R1 R2 R4, pictures; also: is Cell00565 loaded in the village?
2. Great Inagua, R3 and R5 with a forced failure, load and death in between.
3. Havana and Kingston. 4. Nassau. 5. One sea tavern. 6. One own fort and one not owned, R7.
R8 after every run. Wrong page, stuck pause or lost control = stop, no further run before the cause is known.

## 15. What is built (2026-12-26, on N29r; approved by krys 04:39:41Z). Not run in the game yet
New files in `src\AC4LivingCaribbean`: `world_menu.h` (the rules, no game address), `world_spots.h` (21 objects, things on the tables), `native_world_menu.cpp/.h` (the calls), `native_world_points.inl` (worker, part of native_war.cpp), `native_world_things.inl` (game tick, part of native_fx.cpp).
Small edits in 11 existing files: all in `apply.py`; `apply.sh <source folder>` makes them again on a later source and stops if a place has changed. `WorldMenus=0` in the ini turns all of it off. No hook was added.

**Closing, better than planned.** Section 13 had the DLL calling the menu host from outside. Instead the game's own `UIPauseMenuEvent` is sent (+8 = 1 close, +0xC = 0): its receiver `0x01B913D0` checks that the open menu is the pause menu and calls the same slot 26 ("unload", what START does), on the game's own thread. Constructor `0x005F2B40` cdecl(memory). The event is made in memory of ours that is never given back (twice in a session at most), because the game empties its event memory every frame (`0x0043A360`) and our worker does not run in step with it. The open event is made on the game tick as the game's callers do. STATIC.

**Lines a merged pause menu root needs** (`MenuPausePastRoot.as`; without them the small window takes over):
```
function alcDirect() { ac3.lib.menu.MenuManager.loadPage("menuLivingCaribbean"); }
// first lines of preShow():
if(ac3.lib.core.Scimitar.getString("ALC_DIRECT") == "1")
{
   this._mc._alpha = 0;
   setTimeout(mx.utils.Delegate.create(this,this.alcDirect),100);
}
```
Our page (`LivingCaribbean5.as`, in preShow): if ALC_FROM is "1" it empties the page history before and right after it is registered, so B ends in `MenuManager.exit()`. The B line itself is unchanged.

Checks outside the game: `wt.cmd` (T1 to T6), `mutants.py` (9 rules broken on purpose, 9 noticed), `ui\t7.sh` + `ui\t7.py` (T7), contract and boarding checks of N29r run on the new source.
Not measured: the height of the table top (`kTop` 0.95 m in world_spots.h) for papers, books and bottles. The candles' place is the game's own. Set it in the first run.
A fort's small window is the sea chart's "choose a target", because there is no small window for places.

## 16. Run N30-W1 (2026-12-26 05:09 to 05:14Z, test DLL e82bf83c, N29r base, Great Inagua, one launch)
PASS: board (contracts), board again, captains, manor (sea chart): our page each time, right tab, about 1.7 s after LB is held long enough. No normal pause page in the pictures (one every 0.2 s): dark, blue background, then our page. One B = back in the game, player moves, HUD back, the game's own sound level drops to 0 and comes back. Ordinary pause before and after the failure: root asked, answer no, normal pause page. No fault of ours logged.
FAIL 1, fallback: page refused on purpose, the menu closed by itself at 3 s (the new close event works), but no small window. Free play came back 9 ms after the half second, and the window was refused. Fixed: SETTLE waits for free play (up to 5 s). The outside check had not known this delay; it does now, and mutant 0 breaks it.
FAIL 2, things on tables: none laid, none of the sources is in the loaded world. Changed to sources seen loaded (N29-HP1).
FAIL 3, manor: no prompt over the map, object BAEDC67FD is not in the loaded world. LB works there. OPEN: the next run lists what is.
NOT REACHED: the old sea chart spot. The test put the player past the edge of the deck, into the water. Test place corrected.
SEEN: "Nothing to show yet" stands in our page for one picture before the rows come.
Measured: table tops 1.000 m (chart) and 0.800 m (captains) above the foot, the editor's ray, layers 0 to 5 and 11 alike.
After the run: 0 differences in the test copy, saves and settings (hashes; big forges by size and time).

## 17. After W1 (no run yet with this build)
Manor: own object, then one search per look for a captain's table 9384A2AB2, candlestick 97F2E0397, box 8F91DA006, candles B6277C606, carpet 97E58F645, last the nearest fixed visible thing within 2.5 m. The journal says which one was used (`world_prompt`, stand_in). Whether one is loaded: OPEN.
"Nothing to show yet": the page now asks ALC_EMPTY; the mod says 1 only when that page's rows were made since it opened and there are none, or after 1.5 s. Until then the panel is empty.
Chart table test place 73.4, 84.9, 3.3: N29-GI6 stood on foot at 73.3, 84.6, 3.2 with the prompt lit and LB opening.
Runs: `run\w3.sh` with WALK=w2.py (island), WALK=w3.py PLACES=cities, WALK=w3.py PLACES=sea. Travel between cities has never been tried; the list of entries holds 46 besides sea and island, their names and locks are written down by the run.

## 18. On N29s: runs N30-W2 to N30-W6 (2026-12-26, five launches, the whole allowance)
Base: source-N29s (list b8df2976...), 11 files with 33 changed or added lines (`apply.py`), 6 own files. Runs W2 (0438f3fe), W3 and W4 (84118069), W5 (84118069), W6 (8b98f06a). The final build n30s4 differs from W6 only by five spots switched off; it has NOT been started in a game.
| spot | prompt | page | one B back, walks | picture | in N30 |
|---|---|---|---|---|---|
| Great Inagua contract board (twice) | yes | contracts | yes | W2.png | on |
| Great Inagua chart table | yes | sea chart | yes | W2.png | on |
| Great Inagua captains' table | yes | captains | yes | W2.png | on |
| Manor | no in W2, yes in W4 (stand-in B6277C60B) | sea chart | yes | W4.png | on |
| Havana contracts, Havana sea chart, Nassau contracts | yes | right | yes | W3.png | on |
| Kingston sea chart, Kingston contracts | not reached in W3, yes in W4 | right | yes | W4.png | on |
| Salt Key Bank captains | yes | captains | yes | W4.png | on |
| Grand Cayman, Arroyos contracts | yes | contracts | yes | W5.png | on |
| Forts Castillo de Jagua, Cabo de Cruz, Charlotte, Serranilla | yes | places, own row | yes | W5.png | on |
| Fort Dry Tortuga | yours yes; not yours and lost again: none, LB does nothing | places, row 0 | yes | W6.png | on (object moved from the barrel to rope crate B9EC71413) |
| Forts Gibara, Eleuthera | W5: not yours (test script), desynchronized; W6 yes | places, own row | yes | W6.png | on |
| Forts Conttoyor (W5, W6), Punta Guarico (W5, W6) | lit about a second, then gone: loading screen, player elsewhere | none | - | W5.png, W6.png | OFF, cause not looked into |
| Fort Navassa, Matanzas | W5: not yours (test script, nothing expected); W6: not reached | none | - | W5.png | OFF |
| Fort Chinchorro | not reached in W5 and W6 (no ground beside it) | none | - | W5.png | OFF |
Fallback (W2): page refused on purpose, menu closed by itself after 3 s, small window after 5.2 s, closes, walks again. Ordinary pause before and after stays ordinary.
Things on tables: switched off (kLayThings), bottles hung in the air and the candle stood on the rail.
W5's test commands for fort ownership came 0.3 s apart and about half were lost (6 of 11 taken): a fault of the test script, not of the mod. W6: 1.2 s apart, 11 of 11.
No faults in any of the five journals. State before and after equal in W3 to W6; in W2 the comparison wrote no files, checked afterwards by hand against W1: equal.
First start of the final outside checks used a wrong folder, so nothing compiled and the old harness ran. Thrown away (chk/final_n30-badpath.txt); the script now stops when a build fails. Final result: chk/final_n30.txt.

## 19. Run N30-MAIN1 (2026-12-26 08:33 to 08:39Z, one launch, release DLL 833f3e32 with the merged pause menu fb251721 in AC4-MAIN's layout)
Layout: AC4-MAIN's Community Patches (28 modules), plug-ins, Mods, MapCreator and loader files as real copies, release-N30 over them. Different from AC4-MAIN: the test pilot AC4Coop.asi, ray tracing off (its own program would trip the guard), 1280x720, hidden, muted, another game save. The progress was a copy of krys's.
PASS pause menu: living caribbean, map editor, map creator, back to caribbean all listed; living caribbean opens in 0.41 s, one B = back in the pause menu; the next ordinary pause is ordinary (root_asked direct 0, so the added line runs in the merged menu); map editor: "Map Editor chosen", "opens here", editor camera. Nothing saved, maps unchanged. Page forge made on this start and used at once.
PASS progress: 30 captains loaded, 20 kept, fleets-30.txt equal to krys's fleets.txt.
NOT REACHED, Great Inagua board and captains: the test pilot's game-side half could not start, because Community Patches' Cheats.dll already holds the code spot it needs (0x016FAACD). So no travel, no jump to the island. Not a fault of N30. The object -> big page way through the MERGED menu is therefore still unseen; its added lines are the same text as in the menu of runs W2 to W6.
NOT SEEN, leaving the editor: START from the test pad did not close it (cause not looked into), so "walks" and "pause" after it say nothing.
"walks 0.00 m" in this run says nothing: the pilot had no position.
Going back: STEPS.txt done literally on copies (run/steps_check.py): files and progress as before. N30's progress read by N29s's and N30's simulator: output and files identical; both end with the same 1 failed check, which expects a 30 captain file to be converted, and this one already has 20.

## 20. Run N30-MAIN2 (2026-12-26 08:43Z, one launch, FAIL: ended about 5 s after its start, nothing tested)
Set: as N30-MAIN1, without Cheats.dll and ALSO without AC4Hotswap.asi (my own addition: it jumps from the same spot 0x016FAACD, so the pilot could have been refused again). Both are back in sets/n30main.
FAIL: our game crashed. Windows event 11:43:04 local: process 21416, AC4Rope.asi + 0x440D4, code 0xC0000409. The code there is fast fail 2 (stack cookie check failed) = AC4Rope found its own stack overwritten. Which function, and what wrote there: NOT KNOWN (no dump). AC4Rope.asi is the same file as in AC4-MAIN (acac72b9), and it ran in N30-MAIN1 with Cheats and Hotswap present.
At 08:43:08 the guard saw a second process named AC4BFSP, 26876, and closed ours. What it was is NOT KNOWN: no file in the other AC4 copies was written then and Steam logged no start; it was gone when looked for. Could be the copy Windows makes for a crash report: unverified.
Restore: 1868 lines equal, saves same, lock gone.
Still open: object -> big page through the merged menu (fb251721) unseen in a game.

### Correction to 20: the crash of N30-MAIN2 is explained, and it was my test set
Rope's rope_hud.cpp looks in dxgi.dll for a table whose entry 8 points into AC4Main.asi and takes it for the picture call (Present). Without AC4Hotswap.asi it searches AC4Main's own entries, and it found dxgi+0x1234. chk/rope/vt.exe on this PC: that is entry 10 of the factory table, CreateSwapChain (Present is dxgi+0x20E4, used in N30-MAIN1). AC4Main puts its own function there about 1 s earlier. The two calls take a different number of arguments, so the stack goes wrong: the reported stack check failure. With AC4Hotswap.asi present Rope never searches AC4Main's entries (rope_hud.cpp: hs && k == 2). So: only without Hotswap, not N30, and the same would be expected with N29s (by the code, not run).

## 21. Run N30-MAIN3 (2026-12-26 08:54 to 08:58Z, one launch, release DLL 833f3e32 + merged menu fb251721, krys's exact mods incl. Cheats and Hotswap)
Test tool: out/pilot/shared2.asi f8237cd2 (own copy of the source in pilot/): shares the spot 0x016FAACD (outside check chk/rope/chain.cpp 9 of 9; a mutant that skips the other mod fails 6 of 9) and answers the map editor's own controller 1 calls.
PASS start: no crash, Rope chained as usual.
PASS contract board: big page (contracts) after 1.02 s, root_asked direct 1, B closes page and pause menu, walks.
PASS captains' table: big page (captains, 20) after 1.03 s, the same.
PASS ordinary pause after that: direct 0, ordinary, B closes it.
PASS map editor entry reaches the editor; it closed by itself: "not the sea map - closed" (the editor's own rule on Great Inagua).
NOT TESTED: START in the editor (it was closed already). In N30-MAIN1 START could not work: the test pad is controller 4, the editor asks for controller 1.
No faults, state 1868 lines equal, saves same, maps same, lock gone.

## 22. Installed in D:\AC4-MAIN (2026-12-26 15:09 local, krys: "Install it" 12:08:04Z)
run/install_main.py, STEPS.txt part A. Four files swapped, nothing else changed (5538 files compared), game not started. Backup: D:\AC4-MAIN\backup\20261226-150856-pre-LC-N30 (BACK-TO-N29s.txt in it).
