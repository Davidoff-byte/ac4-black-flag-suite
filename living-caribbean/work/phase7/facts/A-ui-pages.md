# A(1), A(2) - the game's pages: building them, filling them, live data into them

Static work, 2026-12-22, AC4BFSP.exe sha256 bc11ad79...5150 (base 0x400000). MP exe not checked.
Tags: LIVE = seen in the game / STATIC = code read, not run by us / UNKNOWN.
UI movies were exported with work\phase6\ui\build_ui2.py's reader and decompiled with FFDec 26.5.0 into scratch.

## 1. How our page is built and loaded (LIVE, release N20g)
- `work\phase6\ui\build_ui2.py --game <install> --out <dir> --page MenuPausePastOptions-v3.as`. FFDec exports the retail
  menuPausePastOptions movie, our ActionScript 2 replaces one class, FFDec compiles it back.
- New record 0x3EA0C1C001 "menuLivingCaribbean"; row 0x3EA0C1C002 (class 0x7722E363) in menuMaster's page table (82 -> 83);
  menu entry through createLoadPageItem("living caribbean","menuLivingCaribbean",9). Loaded by Community Patches ModPackages.
- More pages = more records + rows by the same script. The friend installer rebuilds the forge from the player's own files
  (page.delta + build_page.ps1), so new pages can ship the same way.

## 2. What a page can create at runtime (STATIC: the game's own scripts do it)
- Lists: `_builder.createMenu`, `createSenderItem(label, message)`, `ScrollList`, `FocusItem`, `StaticView`, `item.locked` (LIVE for the first two).
- Clips and text: createEmptyMovieClip, attachMovie(symbol), createTextField, TextFormat, lineStyle/moveTo/lineTo, beginFill
  (lib/design/text/TextTicker.as, lib/util/types/Tfs.as, src/menu/common/controls/ControlView.as:218-226).
- Another layout: `ac3.lib.util.Load.feu(name, parentClip, scope, callback)` loads any "<name>.feu" movie into our page.
- Picture: `Load.texture("0x...", clip)` = loadClip("TEXTURE_0x<id>"); the choice popup passes 64-bit ids as "0x%llx".
- Fonts: "Abstergo Sans" with embedFonts = true (ControlView.as:218-226); layouts carry "Abstergo Sans static" and
  "EagleSans Regular". The small font in menuPausePastOptionsLayout is 449 bytes, so it holds few letters; use a layout's own text
  fields or "Abstergo Sans". Which glyphs a runtime field gets in our page: UNKNOWN until seen.
- Text fields take htmlText, so colour, size and line breaks inside one field work.

## 3. Ready-made pages and art worth borrowing
| Movie | What it has | Note |
|---|---|---|
| menuFleetMap + Layout (96,967 B) | the game's own sea map: destinations, routes, ship icons moving along them, left list, message box, faction and difficulty | closest to a sea chart; art imported from shared movie 0x84be2814e |
| menuFleetHub, menuFleetManagement | ship cards, life bars, slots, repair/upgrade popups | captains or fleet cards |
| menuProgressTrackerLayout (171,881 B) | category list + detail panel, completion marks, map icons | forts/ports ledger |
| menuShopLayout (169,263 B) | list + description + price + picture | bounty and contract board |
| menuDecisionPopup + Layout | title, text, choices, each choice with its own description | the boarding choice, see B |
| 0x148b94b7a, symbol "allMapIcons" | every world-map icon in one clip; mapIcons holds boarding and Fort among others | imported by shop, tracker and popup layouts |
Whether the fleet movies load outside the fleet menu (they expect data from the online fleet code): UNKNOWN. Their layouts are plain art.

## 4. Live data INTO a page

**Pull (page asks, mod answers): the recommended route. STATIC, not run.**
- Page: `ac3.lib.core.Scimitar.getString(name, [params])` = fscommand2("Get", name, params..., "acVar"), then reads _root.acVar at once.
- Engine side, three neighbouring slots of the page host's vtable: 0x00803E50 Send (hooked by us, LIVE), **0x00807140 Get**, 0x007FA2C0 Set.
- Get: `int* __thiscall (this, int* out, int a3, uint16 count, wchar_t** args, IResult* r)`, `ret 14h`, prologue `55 8B EC 83 EC 18`.
  Answer: `r->vtable[1](r, const wchar_t* text)`; `*out = 0`; return out. Model to copy: the "MultiEnabled" case in 0x012ABA40,
  the pause host's own override, which passes every other name on to 0x00807140 (as 0x012AFC90 does to our LIVE 0x00803E50).
- So: detour 0x00807140, answer names that start with "ALC_", pass the rest on. A page can ask again on a timer (setInterval).
- UNKNOWN: longest answer accepted; which thread it runs on (Send's is the reference). Split answers by index to stay short.

**Push (mod calls the page). STATIC, not run.**
- `0x007FE9A0` thiscall(menuContext, L"Call...", argc, argv), `ret 0Ch`; component form `0x00801560`. argv[0] object path, argv[1] method,
  rest text. The choice page is filled this way ("setDecisionMenu", "addChoice", "addDescription").
- Or an event: `_global.ExtendedEvents.Call` -> onEvent(object, func, args), sent from 0x00B3EDC0; page side Scimitar.addListener.
- Push needs the page's object path and context; pull needs neither.

## 5. One short run would settle
1. Get detour: does an "ALC_" question from our page come back with text, and how long may it be?
2. A runtime text field in "Abstergo Sans": all letters drawn?
3. Load.feu("menuFleetMapLayout") inside our page: does the sea map art appear?
4. attachMovie on allMapIcons: which frame is Fort?
