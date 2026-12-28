# A3 - native HUD pieces the mod could drive with its own text

Static work, 2026-12-22. Binary: AC4BFSP.exe v1.05 (sha256 bc11ad79...5150, base 0x400000). The MP exe was not checked.
Sources: re-kit decompile (read-only), `work\phase6\tools\disasm.py` on `D:\AC4-ALC\game\AC4BFSP.exe`, sibling projects.
Nothing here was called by us in the game. "VERIFIED-STATIC" = code read, not run.

Tags: VERIFIED-LIVE (seen in game, evidence named) / VERIFIED-STATIC / NOTE-ONLY (someone's note, not rechecked) / UNKNOWN.
Entry, prologue and `ret` size confirmed with disasm.py for: 6B1270, FBF550, FBC770, FAC1C0, F884B0, F97E40, FA4DC0, FA4D30,
FA0F40, FA4E60, 1407730, 1870090, 19F3DD0, 12AD960, 103DB50, 1097FE0, 18661B0, 181A6A0, 18600E0, 801560, 7FE9A0, 59E9C0,
801690, 1311470. All other addresses come from the decompile only.

## 1. Short table

| Piece | Entry to call | Own text as string? | Tag of calling it with our text |
|---|---|---|---|
| Message box (title + body + picture), class AFSComponent | `0x00FBF550` | yes | VERIFIED-STATIC |
| Objective line (mission state) | `0x00FAC1C0` | yes | VERIFIED-STATIC |
| Item / reales line ("plan x 1") | `0x00F97E40` or `0x00F884B0` | yes | VERIFIED-STATIC (the display itself VERIFIED-LIVE) |
| Text above an entity (interaction icon) | `0x00FA4DC0` | yes | VERIFIED-STATIC |
| Critical message (centre warning) | `0x00FA4E60` | id only | VERIFIED-STATIC |
| Spyglass ship panel | fill record of `0x01097FE0` | one text field | VERIFIED-STATIC, visible effect UNKNOWN |
| Ship health bar | NavalHealthBarComponent, slot 15 | no text found | VERIFIED-STATIC / name label UNKNOWN |
| Button legend | HudControlsLegend, slot 30 | yes (stored as strings) | setter UNKNOWN |
| Subtitle line | SubtitlesManager +0x90 | yes (stored as string) | setter UNKNOWN |
| World map / minimap / HUD marker | `0x018661B0` | icon, no text | VERIFIED-LIVE (co-op partner marker) |

The first four need no localisation hook. That is the main result.

## 2. Strings: how the engine wants them

- Engine text is `wchar_t*` on the engine heap. Assign: `sub_406A40` at `0x00406A40`, `void __thiscall (wchar_t** dst, const wchar_t* src)`.
  Free: `0x00407440`, `__thiscall (wchar_t** s)`.
- "copies" below = the callee copies, our buffer may be a plain static array.
- "takes ownership" = the callee frees the pointer; build it with 0x00406A40 first.

## 3. Message box (AFS message): title, body, picture

`int __cdecl sub_FBF550(const wchar_t* body, const wchar_t* title, int type, float seconds, void* link, int* handleCell, char flag, int locId)`
at `0x00FBF550`. Copies both strings.
- Game's plain call: `(body, title, 3, 5.0f, 0, &dword_4DD5F8C, 0, -1)` at 0x00FF3850, 0x00FF3A90, 0x00FF3C70.
  0x04DD5F8C is the engine's empty handle cell; the callee takes and drops its own reference. Seconds -1.0 = default of the type.
- Which is title and which body: id version 0x00FBF290 is called with body 448908 "Some cheats you activated are not available
  in this area." and title 448907 "CHEAT DISABLED" (0x016D76D0; texts read from the English package).
- Id version: `int __cdecl sub_FBF290(int bodyId, int titleId /*-1 none*/, int type, float seconds, void* link, int* cell, char flag)` at 0x00FBF290.
- Both go to `0x00FBC770` (`__cdecl`, 12 arguments), which takes a pooled 88-byte event (0x00FA11E0), expands button tags in the body
  (0x0069F4B0) and queues it. Event: +8 type, +0xC / +0x10 / +0x14 overrides, +0x18 title, +0x1C body, +0x20 seconds, +0x28 locId, +0x34 cell, +0x44 flag.
- Receiver: `0x0103DF50` (event -> 0x5C-byte record; +8 title, +0xC body, +0x14 type, +0x20 seconds). Tick: AFSComponent vtable slot 18
  = 0x0103FC20. Drawing: `0x0103DB50` sends Flash "setMessage" (title, body, picture id) and "removeMessage".
- Reasons a message is NOT shown, read in 0x0103DF50 and 0x0103DB50:
  - type 24, or event id -1, or no UiInfo (0x04DE91CC), or byte [0x04DEEDDC]+107 set;
  - the type is switched off in the type table (0x011232E0; rows of 56 bytes, 0x01123330);
  - flag 0 and the same type was shown too recently (cooldown table, 0x01007E30); flag 1 skips the cooldown;
  - byte 0x02AC07E2 set with an empty handle cell and type not 11 (meaning of the byte not read);
  - mode test 0x0056B270(.., 10) true: types 3, 4, 9, 10, 17-20, 24-26 and 36+ dropped (meaning of mode 10 not read);
  - a mission is running (0x0061EDC0 / 0x00623C70) and record +0x28 is not 2. FBF550 leaves it at the type's default; calling
    FBC770 with argument 7 = 2 sets it.
- Types used by game code: 0, 3, 4, 9, 10, 20, 23, 35. What each looks like: UNKNOWN. The icon comes from the type table.
- Data-driven poster: class ActionAFSMessage (vtable 0x026A2DA0), its run function 0x01223C50 chooses by kind: objective (FAC1C0),
  critical (FA4E60), otherwise this box (FBF550).
- **Is this the "wanted level raised" / "side activities" box? UNKNOWN (a likely match by look only).**
  Texts found: 457910 "wanted level raised"; 519261, 528237, 546118, 549080 "side activities".
  METHOD: decimal search in the decompile, 32-bit value search in the exe. COVERED: AC4BFSP.exe only.
  NAMES: 457910, 519261, 528237, 546118, 549080. No code hit, so the id comes from game data; which poster reads it is unproven.
Tag: VERIFIED-STATIC. No sibling project has shown it live.

## 4. Objective text

`int __cdecl sub_FAC1C0(int group, wchar_t** text, wchar_t** text2, int op, int status, char f1, float seconds, int** cell, char f2)`
at `0x00FAC1C0`. Copies. Returns the event number.
- Arguments 2 and 3 are pointers to string pointers; argument 8 is the address of a variable holding `&dword_4DD5F8C`.
- The game's own free-text use, for shop hints ("Select the hull armor upgrade."):
  `sub_FAC1C0(38, &s, &s, 0, 0, 0, 5.0f, &cell, 0)` at 0x015BE770 (also 0x0151DAE0, 0x015BEC70, 0x015C2750). Best template.
- op: 0 forces 4.0 s; 1 and 3 force 5.0 s; 2 keeps the given time; 4 = clear the group (event from 0x00FA1500, returns -1).
- status 0 / 1 choose the header 549746 "new objective!" / 549745 "objective completed!" (0x01870320), for group 0 or 38 only.
- Clear a group: `sub_FA4F60(int group)` `__cdecl` at 0x00FA4F60 ignores 0, 9, 38, 39, 40; for 38 use op 4.
- Receiver: MissionStateComponent, HUD slot 21 (vtable 0x0269BF88): 0x0118FC80 -> 0x0118F410 -> 0x0116E530 -> 0x01870320 / 0x01870090
  (Flash "addUpdate", "setUpdateText", "setUpdateStatus").
- Risk: this is the player's real objective list. While a real mission runs, mixing with it is untested.
Tag: VERIFIED-STATIC. ac4map's quest goals were live, but they show the item line (section 5), not this list.

## 5. Item / reales line

- `char __cdecl sub_F97E40(int count, wchar_t** text, char withCount, int iconType)` at `0x00F97E40`. Easiest entry. With the flag it
  formats "%ls x %d"; count must not be 0. Used with raw text at 0x00FF1800, 0x01964290, 0x01B04870, 0x01B1A380.
- `int __cdecl sub_F884B0(wchar_t* text, wchar_t* icon, char positive)` at `0x00F884B0`. Takes ownership of both strings.
  Needs HUD slot 18; then 0x01407730 (`ret 0Ch`) queues a PlayerInventoryUpdateIcon.
- `sub_F97CC0(int amount, int type, int subtype)` `__cdecl`: the localised version.
- F97E40 does nothing unless [[0x04DE4D34]+0xBF8] is the empty cell; the icon needs UiInfo (0x04DE91CC).
- Display VERIFIED-LIVE: "treasure map x 1", "plan x 1", "new upgrade available", stacked and fading
  (`ac4map\docs\evidence\quest-messages-2026-12-16.jpg`, `quest-item-in-game-2026-12-16.md`). Those were the game's own texts.
Tag for our own text: VERIFIED-STATIC.

## 6. Text above ships (name) and health

**Text above an entity**
- `void __cdecl sub_FA4DC0(void* entityHandle, wchar_t** text, int type, float seconds, bool flag)` at `0x00FA4DC0`. Raw string.
  entityHandle = entity + 0xC8 as the game passes it (0x01205390). 5.0 = five seconds; negative = no time limit (0x0134D3B0).
- Id versions: `0x00FA4D30` (handle, int id, type, seconds, flag), `0x00FA4CB0` (handle, LocalizedStringId*, ...).
- All go to `0x00FA0F40` (`__thiscall` on HUD slot 18, `ret 14h`), class InteractionIcon (vtable 0x026B5AB8): text +0xE0, type +0xE4, seconds +0xEC.
- Game examples: 344435 "break defense", 341557 "bribe %d", 419330 "human shield"; raw text at 0x0126A100, 0x0185D320, 0x01AA36F0.
- Every example read is a person or object prompt with a button (type picks it). On a ship at sailing distance: UNKNOWN (range, button
  picture, clash with a real prompt on the same entity).

**Health bar over ships**
- NavalHealthBarComponent, slot 15, vtable 0x026AC9C8. Percent = float at [entity+0x8F4]+0x32C, x100, through 0x011A23A0 -> "setCurrent"
  (`bf-coop\ops\evidence\naval-bar-percent-source.md`, `naval-healthbar.md`; NOTE-ONLY here).
- No text field or name call found. METHOD: read those notes, slot scan, string search. COVERED: AC4BFSP.exe.
  NAMES: setShipName, NavalHealthBar, NavalTargeting. "setShipName" is absent; NavalTargetingComponent (vtable 0x02725AA0) was NOT read.
  A native ship NAME label is therefore UNKNOWN, not ruled out.

## 7. Naval target display (spyglass panel)

- HudSpyglassComponent, slot 44, vtable 0x026D6780, tick 0x015C0E60. Data object at +0x74, "redraw" byte at +0x70.
- `int __cdecl sub_1097FE0(entity)` at `0x01097FE0` builds UIEntityInfoShipData (0x70 bytes, vtable 0x02691FC8); reached through 0x0109F040.
- Drawn by 0x015BE2C0: "setSpyglass" (text +0x28, numbers +0x30, +0x34, +0x10, +0x14), "addSecondaryInfo" (+0x2C, +0x38, +0x3C),
  "addCargoInfo" list +0x40, "addWeaponInfo" list +0x48, "addMoneyInfo" +0x50.
- The only text is +0x28 (wide string, engine heap). The builder fills it for ship class 3 only, with id 341259 "civilian"; else empty.
- Way in: hook 0x01097FE0, call the original, then 0x00406A40(result+0x28, ourText). Whether Flash shows it for warships: UNKNOWN.
Tag: VERIFIED-STATIC for the data path.

## 8. Critical message, tutorial and button prompts

- **Critical message**: `int __cdecl sub_FA4E60(LocalizedStringId* id, float seconds, char flag, int priority)` at `0x00FA4E60`. Queued.
  LocalizedStringId = {int id; byte format; padding}, 8 bytes. Receiver CriticalMessageComponent, slot 24:
  `0x019F3DD0` (`__thiscall`, id*, priority, seconds, `ret 0Ch`). About 60 callers. Id only, so own text needs section 11. VERIFIED-STATIC.
- **Tutorial hints**: the shop hints use the objective function (section 4). Longer sea tutorials exist as texts (517290, 549191, 552039);
  their box was not traced: UNKNOWN. Leads: ShowTutorialMenuEventSeed vtable 0x027215B8, TutorialMenuFireComponent vtable 0x02721A88.
- **Button legend**: HudControlsLegend, slot 30, vtable 0x026E61B0. Text per button as wide strings: +0x64 (33 entries) and +0xE8
  (20 entries), one flag byte each at +0x138. Redraw = vtable slot 32 = 0x016F9CB0. Writing fields then redrawing is possible in
  principle; the game's setter and who overwrites the fields: UNKNOWN.
- **Button pictures in text**: tags such as "[RSLeft]" are expanded by 0x006B0770 and 0x0069F4B0; the message box body gets this for free.
- **HudMessageComponent, slot 29**: do not use. Live run P5c-v1-1 found it present but hidden, nothing drawn (`work\STATUS.md:15`).

## 9. Map, minimap and HUD markers

Code to copy: `D:\AC4-SDK\v2\engine\mapicon.h/.cpp`, `v2\sync\marker.h/.cpp`. Manager = [0x04DFB174]. All `__cdecl`:
- settings: `sub_181A6A0(&outCell, int type)` at 0x0181A6A0 (type 0x29 = follow-NPC marker);
- add: `sub_18661B0(delay, Key* {cell = entity+0xC8 cell; u8 index}, settingsCell, 3, 2, 0, -1)` at 0x018661B0; consumes the settings reference;
- remove: `sub_18600E0(delay, Key*)` at 0x018600E0. Take one extra reference on the key's cell (InterlockedIncrement at cell+4).
- Follows the entity on HUD, minimap and world map with a distance ("60 m").
Tag: VERIFIED-LIVE (`D:\AC4-SDK\docs\v2\STATUS.md:56`, S-marker run 1 PASS). Icon and distance only.
- Own name on the map screen: MapIconSetAlternateNameEvent (vtable 0x026C74A0) exists, not read: UNKNOWN. Place names from an own text
  package were shown live by ac4map (section 11).
- Placed by map position without an entity: bf-coop `hud-marker-seam.md`, `marker-api.md` ("addIcon", "addCustomMarker"): NOTE-ONLY.

## 10. Subtitle line

- SubtitleComponent (vtable 0x026F0F60, tick 0x01771080) and SubtitleDLCFireComponent (slot 62, tick 0x015259A0) copy the wide string at
  SubtitlesManager+0x90 into "setSubtitleText" when it changes. Manager = [0x02AC2FD0] (getter 0x00752C00); string getter 0x00754A10,
  which passes through the lock at 0x02AC2FD4.
- Raw string, so writing it with 0x00406A40 under that lock should reach the screen: UNVERIFIED. Setter not found, and the
  manager may overwrite it: UNKNOWN. Subtitle option and voice timing were not read.

## 11. Localisation lookup and the "one hook opens all" question

- `char __thiscall sub_6B1270(LocalizationManager* this, int id, wchar_t** out, int a4)` at `0x006B1270`, `ret 0Ch`, prologue
  `55 8B EC 83 EC 14` (6 clean bytes). Manager getter 0x00695470 / global 0x02AC2200. Takes its own lock, asks each loaded package.
- Wrappers: 0x006B1F00 (adds button-tag expansion), 0x006CB050 (`__thiscall` LocalizedStringId*, wchar_t** out).
- Working hook to copy: `ac4outfit\asi\ac4outfits.cpp:34-38, 188-216` (reserved ids -> `sub_406A40(out, text); return 1`).
  Code VERIFIED-STATIC; no statement found that its text was seen on screen.
- Without a hook: own LocalizationPackage loaded as data. VERIFIED-LIVE in ac4map ("travel to First Island?", "Pirate Cove";
  `own-map-in-game-2026-12-16.md`, `map-screen-own-map-2026-12-17.md:39-48`), English only.
- **Would the hook open everything at once? No, but it opens every id-only piece**: critical message, FA4D30 / FA4CB0 prompts, FBF290,
  system boxes, and any menu text looked up by id. It is not needed for sections 3 to 6, which take strings. It does not help where
  no text field exists (health bar) or where the widget stays hidden (slot 29).
- The lookup can run on any thread (it locks), so a hook must read an immutable or locked table.
- Base-game English package: file id 0x176CE0F5 in DataPC.forge; `ac4map\target\debug\examples\texts.exe <forge> 176CE0F5 <ids or ~word>`.

## 12. Threads

- FBF550, FAC1C0, FA4E60 only build an event: the pool (0x02AC1FCC) and the queue (0x00649FE0 -> 0x004545A0) are both locked. The post side
  is therefore safe against other posters. Calling them from outside the game's own threads was not tested.
- F884B0, F97E40, FA4DC0 change HUD slot 18 directly, with no lock seen in F884B0, FA4DC0 or FA0F40: call from the game tick only.
  That the game always calls them on that thread is UNVERIFIED.
- Markers: game tick only (SDK rule).

## 13. HUD manager

[0x04DE3788]; getter 0x01311470 (`__thiscall`, slot < 64, `ret 4`). Component +8 state (2/3 shown, 6 hidden), +0x1C Flash path,
+0x28 menu context, +0x34 slot. Hide / restore whole HUD: 0x0133FD70(mgr, 14) / 0x01345150(mgr, 14), VERIFIED-LIVE (ac4map claim C92).
Others: 10 Notoriety, 12 MiniMap, 13 HealthBar, 18 floating icons, 22 MissionBriefing, 32 DateTimeLocation, 34 ItemDescription,
35 Title, 40 Money, 60 PresentFeedback.

## 14. Flash call functions met on the way (for the other part)

All VERIFIED-STATIC; `this` = HUD or menu component.
- `0x00801560` `__thiscall (this, L"Call..." command, int argc, wchar_t** argv)`, `ret 0Ch`: argv[0] object path (+0x1C), argv[1] method, rest
  arguments as text. Queues when state is 5 or [this+0x28]+187 is set, else calls the next one.
- `0x007FE9A0` `__thiscall (menuContext, command, argc, argv)`, `ret 0Ch`; movie object at context+0x6C, then 0x00ABFE50 (locks, 0x00ABF720).
- Helpers (`__thiscall`): 0x0059E9C0 (method, wstr) `ret 8`; 0x00801690 (method) `ret 4`; 0x00FB3820 (method, owned string);
  0x005AB7E0 (method, bool); 0x0117FE20 and 0x00FB2530 (method, int); 0x0072D710 (method, int, wstr); 0x01B8C900 (method, wstr, wstr);
  0x007FC6E0 (get clip handle).
- Flash to C++: callbacks registered through movie vtable +76 (example 0x014DF800); "FSCommand:" used at 0x00AFF2B0 and 0x00B37AE0.

## 15. Checks still open (one short run could settle the first four)

1. FBF550 type 3 with own title and body while sailing: does the box appear, and does it match the "wanted level raised" box?
2. FAC1C0 with group 38 while sailing, then op 4 to clear.
3. FA4DC0 on a ship entity: visible at range, and with which button picture?
4. Spyglass text +0x28 on a warship.
5. Static: NavalTargetingComponent, legend setter, subtitle setter, tutorial box, the poster of id 457910.
