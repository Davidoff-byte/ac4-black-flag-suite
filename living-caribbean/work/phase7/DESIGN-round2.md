# DESIGN round 2 (from the project's coordinator, 2026-12-22T14:16:54Z; saved as received)

Go ahead with your short hidden settling test first (no game running, card and freeze as always). Where it disproves something below, use the fallback and tell me.

STAGE 1, UI (krys's priority: "it must look or be part of the game itself, easily navigated and clear to read")
Rule: menus and messages are made of the game's own pages, lists, fonts, icons and button prompts. ImGui stays only as a fallback behind an ini flag, and for name tags if 0x00FA4DC0 does not work on ships.
Pause menu "living caribbean" gets five entries, not eleven, each its own page with live text through the getString hook at 0x00807140 (check the longest answer; send long lists row by row):
- sea chart: the game's sea map art and world map icons with the player, captains, waters and holders, sieges. Details of the selected mark beside it, A marks it. If menuFleetMap's art cannot load there, use our land grid drawn as shapes inside the page.
- captains: list left (name, ship, strength), panel right (trait, fleet, price, grudge, history, last seen). A = hunt, or call off the hunt.
- the empire (stage 3; do not show it before it works).
- contracts: on offer and in progress. A accept, X refuse or abandon.
- word at sea: last ten events, newest first.
B always goes back one step; prompts in the game's action bar; the last page and row are remembered; keyboard works too. One idea to a line, no bare numbers, long names shortened with "...". An empty page says how to fill it. At sea: arrivals, sieges and results in the message box (0x00FBF550), the hunt as an objective line (0x00FAC1C0) that is always removed again, the existing marker. One message at a time, none during missions. If a page or the hook fails, the pause menu must still open and close normally.

REVISION 2 OF STAGE 2 (krys, 2026-12-22T14:50:15Z: "the normal base game options should be spare, and a new option is Kill Captain"). It replaces the first text below:
- The game's own options keep their names and rewards, and all of them spare the captain: a quarter of the bounty, the captain comes back.
- One new option, "Kill Captain": gone for good, the full bounty. It passes on the game's own option with the least extra effect (repair, else wanted, else fleet).
- Send to fleet: strength -2 minus escorts sunk, never stronger; at 0 the crew deserts as before.
- Only on a pirate captain's flagship. Anything unexpected leaves the game's menu as it was. Spared twice: 1 in 3 swears loyalty.

AS BUILT, STAGE 3 (2026-12-22), where it differs from the text below:
- A guard fleet appears only at a place krys picked on the page ("take these waters"), or at krys's own place under siege. Sailing past a place starts no fight.
- Tribute per played minute: fort 2, port 4, plus wealth (the first numbers gave 5,900 R/h, twice the target).
- Chance to hold a siege: 30 + (garrison - 8 x strength) x 3/2, 5 to 95 %. Men in the garrison matter more than in the first formula.
- "Convoys": a navy captain's ship beaten within 4 km of a crown place costs it 15 men. No convoys of our own sail.
- Ranks: tribute; men a quarter cheaper; hunters lost twice as fast in own waters; 10 more minutes of warning; half as much tribute again.
- Not built: a friendly ship joining a fight, crown patrols of our own, fort hostility, carrying over the old four ports (they are other places).
- Simulation (2,000 games each, assumed win chance 95 - 4 x strength %, at least 45 %): active player 8.1 places after 10 h, 12.0 after 20 h, all 15 at a median of 27 h
  (19 % never within 40 h), 2,760 R/h in hours 10 to 20, 1.9 sieges an hour. A player who takes places but never defends keeps 6 to 7 of 15, more than the third aimed for.

STAGE 2, BOARDING. In the game's own choice menu (builder 0x018708F0, answer 0x01875B70), only when the boarded ship is a captain's flagship:
- "execute the captain": gone for good, full bounty
- "send to fleet": ship is yours, captain finished, full bounty
- "spare, repair the Jackdaw": a quarter of the bounty, comes back
- "spare, lower wanted level": same, wanted level lower
Each description gives the captain's name, what happens and the reales, computed from fleet::Payout and the real rules, not typed in. Execute must pass on a valid choice of the game's own; say in the text which reward comes with it. If a fourth row does not fit or cannot be passed on safely, ask spare or execute in a second menu of the same kind. If anything is unexpected leave the game's menu untouched. All other boardings stay as they are. Add Outcome EXECUTED to fleet_rules.h with tests. A captain beaten and spared twice has a 1 in 3 chance to swear loyalty and stop attacking (governs one of your waters from stage 3).

STAGE 3, THE WATERS (forts and empire). Never write the game's fort or mission state. What changes hands is control of the waters around the 11 forts and 4 ports, in our own save (version it, .tmp swap, load old files, carry over the old port owners). Use the game's own place names from its text. Holders: Spain, Britain, a named captain, or the player.
- Take: the holder's fleet lies off the place, strength 2 + garrison/10, or the captain's own if stronger; it appears when the player is within 1.5 km, through the existing fleet code. Sink or board its flagship.
- Weaken: the holder's convoys sail between its places; taking one pays and costs that garrison 15.
- Keep: sieges by captains and crowns with 20 to 35 played minutes of warning. Break it by beating the fleet there, else chance to hold = clamp(50 + (garrison - 8*strength)*3/4, 5, 95) %. Held: garrison -2*strength, 30 min quiet. Lost: the attacker holds it with garrison 15 + 4*strength, 25 min quiet. Broken by the player: +10 garrison, 40 min quiet. At most 1 siege on the player, 2 from 8 places.
- Tribute per played minute: fort 4, port 6, plus 2 x wealth (1 to 5); stops at 60 minutes' worth, none during a siege. Garrison +10 costs 150 + 5 x garrison.
- Captains take places from crowns and each other, gain 1 strength when they take one, lose 1 when they lose one. A finished captain's places go to the nearest crown with garrison 20.
- Felt at sea: own waters: wanted fades faster, surprise attacks half as often, a friendly ship may join a fight; captain's waters: that captain comes; crown waters: its patrols come.
- Five ranks by share held (any, 25, 45, 70, 100 %), each with one plain benefit. 100 % brings one crown armada of strength 12, then play goes on.
- The current port comes from the player's position, not a key.
Keep the rules in a pure header (empire_rules.h) with a host simulation. My first simulation was far too easy: a player taking a place every 40 minutes held all 15 and drew 6,000 R/h. Tune until an active player holds about half after 10 h and all by 25 to 30 h, one who never defends keeps about a third, and tribute per hour is about two captain bounties. Report the final numbers.
Fort hostility 0x01B9B3E0 is optional, only if a live test shows it safe, never on Punta Guarico.
The empire page: rank, tribute waiting, sieges first with time left, then the places with holder and garrison. A = send men, X = collect tribute.

TESTING AND REPORTS. Earlier rules all hold: krys's play first, hidden, pinned saves backed up, frozen cards, no loosened checkers, nothing in the normal install. For each stage: a card, pictures of every page and message, and a check of your own that the text is readable at 1280x720 and 1920x1080. Report after the settling test and after each stage with pictures' paths, checker lines, asi and page hashes, and what is untested. Then the regression on the final build and the 30-minute run with the full ini. Keep the last fully tested build ready to open at any time in case krys asks to play. Update the N20g installer method (page.delta) for the new pages at the end.
