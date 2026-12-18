# HUD / marker seam for the co-op peer — evidence report

Target: `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`,
base `0x400000`, x86, Scaleform (GFx) HUD.
Tree: `C:\Users\Administrator\ac4-decomp\` (128,340 `.c` files, one per function, filename = uppercase hex VA).
Census/method: whole-tree Python scan over all files (exact substring counts + one sample line per file),
single-file reads of the bodies quoted below. No game launch, no writes outside this file.

**Bottom line: FEASIBLE-VIA-SCALEFORM-MARKER-MESSAGE** (HUD marker messages `MARKER_ADD` /
`PLAYER_MARKER_ADD` dispatched by `sub_7FE9A0` onto the HUD movie), with a cheaper second route for a
*map/minimap* icon that carries explicit coordinates (`sub_14D8EA0` / `sub_14DB5A0`).
Cost class: **days** (estimated 2–5 dev-days for a minimap/map icon; the HUD-projected marker is gated on
one unproven item — how the marker's position reaches Flash — see UNPROVEN).

---

## 1. What `subsystems\02-ui-hud.md` actually records

Bucket UI/HUD, `status: unstudied - no co-op dependency found`, 138 vtables / 138 class names / 7422 slots
(4.7% of classified slots), 1167 of 25,266 functions named, 0 duplicate-name records.

Class names + addresses it lists (largest-by-slots only, **no marker class among them**):

| class | slots | vtable |
|---|---:|---|
| `CreditsMenuAICondition` | 299 | `0x1e57ec0` |
| `HudStopFightComponent` | 277 | `0x26f9d98` |
| `HudPresentBackgroundFireComponent` | 239 | `0x272ba58` |
| `TitleMenuPressStartComponent` | 177 | `0x26f4148` |
| `CraftingMenuFireComponent` | 169 | `0x26cf3b8` |
| `UIPresentDayMinigameBase` | 169 | `0x271325c` |
| `HudControlsLegend` | 155 | `0x26e61b0` |
| `UplayPassportMenuComponent` | 153 | `0x26da318` |
| `UIFx` | 148 | `0x27164e4` |
| `HudMessagesWidgetFireComponent` | 147 | `0x270aba0` |

Its "Ground truth" table is literally `_none recorded_`, and "Named so far" is `_none yet_`. So the file
gives **class names and vtable addresses only** — zero function-level marker evidence, zero hooks. The
document's only prior-art line is the external AC4 ScriptEngine HUD toggle (a separate DLL). Nothing in it
needs to be re-verified because nothing in it makes a claim about markers.

Cross-reference: `RE-CANDIDATES.md` §P2 ("HUD marker / partner tag") is the prior string→function join for
this area and is the starting point used below. It is a *candidate list*, not a body read; every address in
it is re-checked here against the decompiled body.

---

## 2. Whole-tree census for `Marker` / `Icon` / `Minimap` / `Waypoint` / `Blip`

Files (of 128,340) containing the term anywhere, case-insensitive:

| term | files |
|---|---:|
| `icon` | 63 |
| `marker` | 11 |
| `minimap` | 2 |
| `waypoint` | 0 |
| `blip` | 0 |

This is a small, bounded surface — consistent with the taskboard's "string / Scaleform survey (bounded,
expected dead end)". It is **not** a dead end: the 11 marker files contain a complete add/remove message
family.

Identifiers seen (occurrences): `removeIcon` 7, `setIcon` 6, `MapIcon_Player` 5, `removeCustomMarker` 4,
`MapIcon0x` 3, `InteractionIcon` 2, `ConflictIcon` 2, `DisplayHiddenIcons` 2, `CustomMarker` 2,
`setPlayerIcon` 2, `setIconStatus` 2, `showIconText` 2, `MapIconSaveData` 1, `placeCustomMarker` 1,
`requestIcons` 1, `requestIconsFinished` 1, `selectIcon` 1, `HighlightUnderwaterIcons` 1,
`MapIcon_Custom` 1, `MapIconCustomMarker` 1, `showAllIcons` 1, `HeroIcon` 1 (`MiniMap:HeroIcon`).

Sample hits (file = function VA, `|` line):

```
15D65B0.c | sub_986600(a2, "MINIMAP", v35);
171B6E0.c | sub_7FC6E0((_DWORD *)this, (int)L"MiniMap:HeroIcon", (_DWORD *)(this + 232));
114CC30.c | sub_7FE9A0(a2, L"MARKER_REMOVE", 2, (int)&v5);
117D1D0.c | sub_7FE9A0(a2, L"MARKER_ADD", 4, (int)v14);
1223620.c | sub_7FE9A0(a2, L"MARKER_FACTION_ADD", 3, (int)v10);
12A9770.c | sub_7FE9A0(a2, L"MARKER_ADD", 3, (int)v14);
1A550B0.c | sub_7FE9A0(a2, L"MARKER_ADD", 4, (int)v39);
14DBDB0.c | sub_801690(*(_DWORD **)(this + 4), (int)L"removeCustomMarker");
14DF800.c | L"placeCustomMarker",
17351D0.c | sub_1B8C900((int)L"removeCustomMarker", L"CustomMarker", (int)L"-1");
17497F0.c | sub_17451C0((_DWORD *)this, (int)&off_26EEA68, (char *)L"CustomMarker", (int)L"-1", v12, v13);
17499A0.c | sub_7FC6E0((_DWORD *)this, (int)L"MapIconCustomMarker", (_DWORD *)(this + 244));
14CC500.c | v5 = (wchar_t *)L"MapIcon_Player";
14DB5A0.c | v15 = (wchar_t *)L"MapIcon_Player";
14DB680.c | v4 = (wchar_t *)L"MapIcon_Player";
171B6E0.c | sub_7FC6E0((_DWORD *)this, (int)L"MiniMap:HeroIcon", (_DWORD *)(this + 232));
```

### The dispatcher

All of the above funnel into **`sub_7FE9A0(movie, name, argc, argvec)`** — a named-message invoker with a
debug name table and a hard gate on the movie object:

```c
// 0x7FE9A0  sub_7FE9A0  size=1376
void __thiscall sub_7FE9A0(_DWORD *this, const unsigned __int16 *a2, int a3, int a4)
{
  if ( *(this + 27) )
  {
    sub_ABFE50(v54, a2, a3, a4);
    if ( *(_BYTE *)(dword_2AC3FB0 + 33) )
    {
      v4 = 0;
      while ( wcscmp(a2, (&off_27BEEA8)[v4]) )
```

`*(this + 27)` is the GFx movie handle; `sub_ABFE50` marshals `argc` + the arg vector. The `wcscmp` loop
walks a name table (`off_27BEEA8`) — a debug/known-name list, useful later but not needed for the seam.

### The marker messages, as emitted

`MARKER_ADD` — **`0x117D1D0`**, symbol corpus name `HudEquipmentCyclerFireComponent::vfunc_70`
(`functions_v2.jsonl`), and `also_in` vtables `0x26a65f8` slot 20, `0x26b2070` slot 114, `0x271cca8` slot 20
→ the same implementation is shared by several HUD component classes, i.e. it is a **base-class marker
registration vfunc**, not an equipment-cycler special case:

```c
// 0x117D1D0  sub_117D1D0  size=452
  v13 = *((_DWORD *)this + 14);
  v17 = dword_2AC40EC;  v18 = 1;  v19 = 0;
  sub_724130(&v17, v13, 0x1Eu);              // build GFx Value #1 from this+56
  v4 = *(_DWORD *)this;
  v20 = dword_2AC40EC;
  v5 = *(int (__thiscall **)(char *))(v4 + 96);   // vfunc+96 -> icon/name for this component
  v21 = 1;  v22 = 0;
  v6 = v5(this);
  sub_724130(&v20, v6, 0x1Eu);               // build GFx Value #2 from icon name
  ...
  v14[0] = this + 72;                        // arg0: this component's marker id
  v14[1] = v7 + 12;                          // arg1: icon name payload
  v8 = (unsigned __int8)*((_WORD *)this + 19);
  if ( v8 == 1 || v8 == 39 || v8 == 3 || v8 == 2 || v8 == 38 || v8 == 31 || v8 == 42 || v8 == 43 || v8 == 32 )
    v15 = a1_21;
  else
    v15 = a0_23;                             // two icon-name literals, unresolved (see UNPROVEN)
  ...
  sub_7FE9A0(a2, L"MARKER_ADD", 4, (int)v14);
  if ( a3 )
  {
    v10 = *(int (__thiscall **)(char *))(*(_DWORD *)this + 96);
    *(this + 68) |= 1u;                      // this+0x44 bit0 = "marker shown" flag
    *((_DWORD *)this + 12) = v10(this);
```

`MARKER_REMOVE` — **`0x114CC30`** (`HudEquipmentCyclerFireComponent::vfunc_73`, `also_in` six vtables —
0x26a25f8, 0x26a2720, 0x26a65f8, 0x26a8908, 0x26b2070, 0x271cca8), the symmetric counterpart:

```c
// 0x114CC30  sub_114CC30  size=150
  sub_7FA170((_DWORD *)(this + 60));
  v4 = (unsigned __int8)*(_WORD *)(this + 38);
  v5 = this + 72;
  if ( v4 == 1 || v4 == 39 || v4 == 3 || v4 == 2 || v4 == 38 || v4 == 31 || v4 == 42 || v4 == 43 || v4 == 32 )
    v6 = a1_21;
  else
    v6 = a0_23;
  sub_7FE9A0(a2, L"MARKER_REMOVE", 2, (int)&v5);
  if ( a3 )
    *(_BYTE *)(this + 68) &= ~1u;
```

`MARKER_FACTION_ADD` — **`0x1223620`**, 3 args (id, faction name from `this+128`), and it is the only
in-tree caller of `0x117D1D0`:

```c
// 0x1223620  sub_1223620  size=363
  v4 = sub_169E8B0((unsigned __int8)*(_WORD *)(this + 38));
  if ( v4 )
  {
    ... sub_724130(&v11, v4, 0x1Eu);
    sub_724130(&v14, *(_DWORD *)(this + 128), 0x1Eu);
    v10[0] = this + 72;   v10[1] = v5 + 12;   v10[2] = v6 + 12;
    sub_7FE9A0(a2, L"MARKER_FACTION_ADD", 3, (int)v10);
  }
  else
  {
    sub_117D1D0((char *)this, a2, a3);
```

`PLAYER_MARKER_ADD` — **`0x1223790`**, and this is the interesting one: the second argument is a **target
entity's marker id**, taken from a pointer at `this+0x74`:

```c
// 0x1223790  sub_1223790  size=268
  sub_FA0450(&v9, -1, 0x1Eu);            // Value(-1) as the default target
  v4 = *((_DWORD *)this + 29);           // this+0x74 : "target" pointer
  v5 = v11;
  if ( v4 ) { v6 = v4 + 72; }             // -> target entity's marker id
  else { ... v6 = v5 + 12; }              // -> the -1 Value
  v12[0] = this + 72;                     // arg0: own marker id
  v12[1] = v6;                            // arg1: target entity's marker id (or -1)
  sub_7FE9A0(a2, (const unsigned __int16 *)&off_26A37A8, 2, (int)v12);
  if ( a3 )
  {
    v7 = *(int (__thiscall **)(char *))(*(_DWORD *)this + 96);
    *(this + 68) |= 1u;
    *((_DWORD *)this + 12) = v7(this);
```

(The message name is a pointer `&off_26A37A8`, which is why a literal-string scan does **not** show
`PLAYER_MARKER_ADD` anywhere in the tree — see UNPROVEN #1.)

### The positioned map-icon path (second route, with coordinates)

`0x14DB5A0` builds the marker id — `MapIcon_Player` for the local player, else `<64-bit id>_<byte>` — then
calls `0x14D8EA0` with the icon descriptor `&off_26CBC10` **and explicit x/y**:

```c
// 0x14DB5A0  sub_14DB5A0  size=218
  v11 = sub_10194B0(v16, this + 28, &v18);
  sub_10314B0(v11, v17);
  v12 = *(int **)a2;
  v13 = v17[0] - *(float *)(this + 40);
  v14 = v17[1] - *(float *)(this + 44);
  v15 = (wchar_t *)L"MapIcon_Player";
  if ( v12 != &dword_4DD5F8C )
  {
    v15 = sub_A2A930((wchar_t *)L"0x%016llx_%u", v12[3], v12[4], *(unsigned __int8 *)(a2 + 4));
    ...
  }
  sub_14D8EA0(*(_DWORD **)(this + 4), (int)&off_26CBC10, (char *)v15, a3, v13, v14, a4, a7, a9, a8, a6, a10);
```

`0x14D8EA0` packs **12 arguments** into a vector and invokes a movie method through `sub_801560`:

```c
// 0x14D8EA0  sub_14D8EA0  size=1222
  if ( *(this + 7) )
  {
    ... 11 × (initialise a container with &off_1E530EC, sub_5A6650(&v22, Src) etc.)
    sub_5A6650((int)&v22, Src);            // icon name string
    sub_1084FF0(&a5, (int)&v37);           // x
    sub_1084FF0(&a6, (int)&v45);           // y
    ...
    sub_801560((int)v55, (wchar_t *)aCa_3, (char *)0xC, (char (__thiscall *)(int))v53);
```

and the per-frame user of that path, **`0x14DB680`**, pulls the local player's marker id, removes the old
icon if the id changed, and re-adds at the current position:

```c
// 0x14DB680  sub_14DB680  size=753
  v3 = sub_139FBD0(&v32.m128_i8[8]);
  v4 = (wchar_t *)L"MapIcon_Player";
  if ( *(int **)v3 != &dword_4DD5F8C )
    v4 = sub_A2A930((wchar_t *)L"0x%016llx_%u", *(_DWORD *)(*(_DWORD *)v3 + 12), *(_DWORD *)(*(_DWORD *)v3 + 16), v3[4]);
  sub_59E9C0(*(const WCHAR ***)(a1 + 4), (int)L"removeIcon", v4);
  ...
        sub_14DB5A0(a1, (int)v22, v28, v29, &v31.m128_f32[1], v30, 8, 100, 7, 1);
```

Removal is per element kind — `removeZone` / `removeMapElement` / `removeIcon` — keyed by the same id
string:

```c
// 0x14CC500  sub_14CC500  size=208
  if ( *(_DWORD *)(a2 + 20) == 1 )      { ... sub_59E9C0(*(this + 1), (int)L"removeZone", v5); }
  else if ( *(_DWORD *)(a2 + 20) == 2 ) { ... sub_59E9C0(*(this + 1), (int)L"removeMapElement", v4); }
  else                                  { ... sub_59E9C0(*(this + 1), (int)L"removeIcon", v4); }
```

### Flash → C++ registration (custom markers)

`0x14DF800` registers callbacks on the movie by name via `(**(this+4) + 76)(movie, name, fn)` — proving a
two-way binding exists:

```c
// 0x14DF800  sub_14DF800  size=948
  (*(void (__thiscall **)(_DWORD, const wchar_t *, int))(**(_DWORD **)(this + 4) + 76))(
    *(_DWORD *)(this + 4), L"placeCustomMarker", v3);
  ...
    L"removeCustomMarker", v5);
  ...
    L"requestIcons", v7);
  ...
    L"requestLegend", v9);
  ...   &off_26CC058, v11);
    L"setMapTiling", v13);
  ...   &off_26CC028, v15);
    L"unloadTile", v17);
    L"setTilingFactor", v19);
    L"MapTileId", v21);
  ...   &off_26CBFC4, v23);
    L"selectIcon", v25);
  ...   &off_26CBF94, v27);
```

`0x17497F0` shows the custom-marker data being pushed into the icon object — with **normalised offsets**,
which matters for reuse:

```c
// 0x17497F0  sub_17497F0  size=422
  v7 = a3[1] - *(float *)(this + 92);
  v8 = *a3 - *(float *)(this + 88);
  v9 = (float)(v8 * v8) + (float)(v7 * v7);
  if ( v9 > (float)(v6 * v6) ) { ... clamp to radius ... }
  ...
  if ( *(int **)(this + 156) == &dword_4DD5F8C )
    sub_17451C0((_DWORD *)this, (int)&off_26EEA68, (char *)L"CustomMarker", (int)L"-1", v12, v13);
  else
    sub_17451C0((_DWORD *)this, (int)&off_26EEA68, (char *)L"-1", (int)v14, v12, v15);
```

---

## 3. Which seam is cheapest

Three candidates were asked for: (a) entity-side "show marker on me" flag/component, (b) UI-side
add-marker API, (c) Scaleform variable/message write.

**(c) is the actual mechanism, and (a)/(b) are two ways into it.** There is no `bShowMarker` bool and no
generic `AddMarker(entity, icon, pos)` C++ API in the tree. What exists is:

- the *emission* side: HUD component vfuncs 70/73 (+ the faction and player variants) that format two GFx
  Values and call `sub_7FE9A0(movie, L"MARKER_ADD", n, args)` — every one of them requires a **live HUD
  component object** (`this`), because the id it sends is `this+72` and the icon comes from its `vfunc+96`.
  There is no way to synthesise a marker without such an object, or without calling `sub_7FE9A0` directly;
- the *reception* side: a GFx movie handle at `manager+4` (used by `0x14D8EA0`, `0x14CC500`, `0x14DF800`)
  or the handle in `this+27` (checked by `sub_7FE9A0`). Same object family: `sub_7FE9A0`'s `*(this+27)` is
  the movie field of the message-bus object, `manager+4` the movie of the map manager.

Therefore:

- **Cheapest real route = call `sub_7FE9A0` (or `sub_801560`) on the HUD movie with `MARKER_ADD` and a
  synthetic id.** Cost driver: obtaining the movie/message-bus pointer, then keeping the marker alive.
- **Cheaper *still*, if a map/minimap icon is enough: reuse `0x14DB5A0` → `0x14D8EA0`.** That path already
  takes a position (`a5` float pair), a heading (`a6`), a priority set (`8, 100, 7, 1`) and an icon
  descriptor (`&off_26CBC10`), and the id format is a plain `<64-bit>_<byte>` string — so a peer icon is a
  pure call-site job with no entity required. `0x14DB680` is a working template of exactly this call.
- **Not cheapest: the entity-side component route (a).** `MARKER_ADD` carries **no position at all** — only
  (id, icon). Whoever consumes it must resolve the id to a world position itself, and there is no evidence
  in the tree that the SP marker registry can resolve an id that belongs to no live entity (the peer is not
  a local entity). That is the one unproven dependency, see below.

### Why not (c)-as-in-"Scaleform variable write"

A raw variable write (setting a Flash property on the HUD clip) would need the marker's properties to be
data-driven; what the binary shows is **method invocation on named AS3 functions**, not property assignment.
The `setTilingFactor` / `MapTileId` registrations in `0x14DF800` are the only property-shaped names and they
are map-tiling, not markers. So the honest seam name is **GFx named-message invocation**, not variable write.

---

## 4. Verdict

**FEASIBLE-VIA-SCALEFORM-MARKER-MESSAGE.**

- Message surface: `MARKER_ADD` (0x117D1D0 / 0x12A9770 / 0x1A550B0), `MARKER_REMOVE` (0x114CC30),
  `MARKER_FACTION_ADD` (0x1223620), `PLAYER_MARKER_ADD` (0x1223790), all dispatched through `0x7FE9A0`.
- Positioned variant: `0x14D8EA0` (12 args, x/y/heading) via `0x14DB5A0` / `0x14DB680`, removal via
  `0x14CC500`, plus Flash→C++ callbacks registered in `0x14DF800` (`placeCustomMarker`, `requestIcons`, …).
- Position plumbing for the *HUD* (screen-projected) marker is **not** proven — see UNPROVEN #2. That single
  unknown is what separates "minimap icon in a day" from "HUD partner tag in a week".

**Cost estimate class: days.** Split:
- mimic `0x14DB680`'s call into `0x14DB5A0`/`0x14D8EA0` for a map/minimap icon at a netcode-driven
  position: ~1–2 days including locating the manager pointer by signature and proving one icon renders;
- a distinct peer icon id (synthetic `<64-bit>_<byte>`), lifetime management and per-tick update: +1–2 days;
- HUD marker (`MARKER_ADD`) instead of map icon: +unknown, blocked on UNPROVEN #2/#3.

A D3D/screen-space overlay remains the fallback that needs none of this, and RE-CANDIDATES §P2 already
frames the choice that way; nothing found here contradicts it.

---

## 5. UNPROVEN (explicitly not established)

1. **Literal string values of `a0_23`, `a1_21`, `aCa_3`, `aZo_2`, `Default`, and the method-name object
   `&off_26A37A8`.** The per-function decomp tree emits them as extern globals without their text, so the
   exact words `MARKER_ADD`-family requests and `sub_801560`'s method name are **not readable from the
   tree**. `PLAYER_MARKER_ADD` never appears as a literal anywhere in the tree (0 hits) — the name comes
   from `RE-CANDIDATES.md:8`, i.e. a prior string-corpus join, and from `0x1223790`'s structure (pointer to
   a name object). Probe: read the .rdata bytes at those globals in the IDB (or `pe_probe.py` on the named
   data VA) and print the wide string.
2. **How the `MARKER_ADD` consumer learns the marker's world position.** The payload is only (id, icon).
   Hypothesis (unverified): the HUD marker manager resolves `id` against its own registry of live components,
   whose `vfunc+96` / `this+48` fields supply transform data — supported by `0x117D1D0` storing
   `vfunc+96` into `this+48` and by `this+68 |= 1`, but not proven. If resolution requires a live component,
   a synthetic peer marker cannot use this path. Probe: find the HUD marker manager's tick, xref the movie
   object at manager+4, and look for a `getMarker*` callback registered the way `0x14DF800` registers
   `placeCustomMarker`.
3. **Whether `0x14D8EA0`'s target movie is the pause/world map, the minimap, or both.** `0x14DB680` runs a
   local-player icon through it, and `0x1697920` also builds `MapIcon_Player`; the `MINIMAP` string at
   `0x15D65B0` and the `MiniMap:*` clip lookups at `0x171B6E0` (`MiniMap:HeroIcon`, `MiniMap:Map`,
   `MiniMap:NorthArrow`, `MiniMap:Instance`, `MiniMap:WindDirection`) are a *separate* movie. Whether an
   icon added through `0x14D8EA0` appears on the minimap has not been verified.
4. **`0x12A9770` and `0x1A550B0` bodies were not read** (91 and 322 lines respectively; both emit
   `MARKER_ADD` with different argc — 3 vs 4). Their argument layouts are unknown; the 4-arg one
   (0x117D1D0) is assumed representative, that assumption is untested.
5. **`vfunc+96` semantics** (assumed "returns the component's marker icon/name") — implied by both
   `0x117D1D0` and `0x1223790` storing its result into `this+48`/`this+12`, but the function behind slot 96
   was not decompiled.
6. **Entity id source**: `v12[3], v12[4]` (dwords at entity+0x0C/+0x10) plus a byte at wrapper+4 format the
   id via `"0x%016llx_%u"`; that this is a stable network/entity id and unique across peers is **not**
   proven here.

**Method caveat, recorded on purpose:** a first caller sweep for `sub_117D1D0` returned 0 hits because the
pattern included a trailing `)`. The real call site is `1223620.c: sub_117D1D0((char *)this, a2, a3);`.
Any "no callers" claim from a single symbol grep in this corpus should be re-run with a looser pattern —
the tree adds no cross-reference index.

## 6. Suggested next probe (when this becomes a task)

1. `idb_open` the binary; read the wide strings behind the globals of `0x117D1D0.c` (`a0_23`, `a1_21`) and
   `0x801560` (`aCa_3`) — cheap, answers UNPROVEN #1 and #5 at once.
2. xref `0x14DB680` and `0x14D8EA0`'s movie (`manager+4`) to identify the manager class; then breakpoint
   `sub_801560` once with the game running and confirm which movie clip receives the 12-arg call.
3. Only then decide minimap icon (route b) vs HUD marker (route c).
