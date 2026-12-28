# B - the choice after a boarding, and where spare or kill is decided

Static work, 2026-12-22, AC4BFSP.exe sha256 bc11ad79...5150. MP exe: earlier note says the boarding strings are absent there.

## 1. How the game builds the choice
1. `0x0130CF80` -> `0x0130CA30` thiscall(X): X+0x0C = boarding context ctx. Walks the template list of choices, checks each choice's
   token, keeps the allowed ones in ctx+0x2A0 (count u16 at ctx+0x2A6). A choice = 16 bytes {records*, .., count u16 at +6, name id at +8/+0xC};
   a record = 72 bytes, +8 type, token text at +0xC.
   "Free" needs a wanted level; "Sink" bit 4 and ctx+641 clear; "Seize" bit 2, ctx+643 clear and room in the fleet.
2. The popup class with vtable 0x026FA068 shows a list of the same shape: +0x88 choices, +0x8E count.
   - slot 29 `0x018708F0`: calls the page's setDecisionMenu, setCancelButton, addChoice (name by id), addDescription, setLegendPicture,
     setIntro, setBottomMessage. All arrive in Flash as plain text.
   - slot 30 `0x01875D70`: registers "selectChoice" -> `0x01875B70` thiscall(this, int index), `ret 4`, prologue `55 8B EC 51 53 57`.
     It makes an event, writes the index at +8, copies the chosen entry when 0 <= index < count, posts it, closes the page.
3. Page: menuDecisionPopup (class MenuDecisionPopup). Confirm sends selectChoice(currentIndex); cancel sends -1.
4. The token lands at [X+0x10]; `0x012FEB00` carries it out and `0x012EE300` posts the outcome (our hook, LIVE).
- STATIC: all of the above. NOT PROVEN: that the boarding choice is this popup and not another; the shared 72-byte record and the
  page's fleet / wanted / repair description types (1, 2, 3) say so, a run has not. Writer of [X+0x10]: not found.

## 2. Can a choice be added or relabelled?
- **Relabel or add explaining text: yes by design, STATIC.** After 0x018708F0 returns, or inside the Flash call 0x00801560, swap or add
  text for our boarding only. Description type 0 = plain text, type 4 = title + value + text + picture. No game text file is changed.
- **A new choice: feasible, STATIC.** Call the page's addChoice("...") + addDescription(index, 0, text) after 0x018708F0. The page then
  sends an index equal to the game's own count. Hook 0x01875B70: note "our choice", pass on the index of the game's own choice that
  should follow. The game's list is never touched. Index passed on unchanged would post an event with no entry: do not do that.
- Three to four rows fit the layout? UNKNOWN, needs a look in game.
- Suggested order for safety: relabel + describe first, new row second.

## 3. What our code does today
- Hook: `src\AC4LivingCaribbean\native_naval.cpp` OutcomeHook (0x012EE300) reads the token. Labels: GameLabel() same file.
- `native_fleet.cpp` Fleet_OnBoarding (about line 712) and the end of the encounter:

| Player picks | Token | Pirate captain today | Navy captain today |
|---|---|---|---|
| send to fleet | Seize | finished; the ship sails in the player's fleet | finished |
| repair the Jackdaw | Sink | **spared**: quarter of the bounty, holds a grudge, comes back | 50% chance to come back |
| lower wanted level | Free | **spared**, the same | 50% chance to come back |
| (sinks the flagship instead) | none | dead, full bounty | dead |

- **There is no kill choice at a boarding.** krys chose "repair the Jackdaw" and got "boarded: spared" (KRYS-1). The word in the game says
  nothing about the captain, so the outcome cannot be guessed from the menu. That is the unclear part krys means.
- 0x012EE300 runs after the choice, so our spare or kill must be known by then: either from the menu (section 2) or asked right after.
