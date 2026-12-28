# Guard combat execution + navigation (guard side) - static map, 2026-11-14

AC4BFSP.exe md5 2058342866688f780c8b34526a65bc35, image base 0x400000. Database `D:\ac4ida\a3\AC4BFSP.exe.i64`
(opened with DBFL_KILL, nothing saved). Jobs and raw outputs: `D:\ac4ida\a3\jobs\j01..j40.*`, `c01..c15.*`
(`j*` = `D:\ac4ida\ida_batch.py`, `c*` = `D:\ac4ida\a3\custom.py`). Everything below is static (decompile / disasm /
xrefs / bytes). Nothing here was probed live. "VERIFIED" = read in the idb; it never means "confirmed live".

## 1. Function table

### 1a. CSrvNavigation (vtable 0x026F4B70, = AIComponent+0x94)
| VA | role | in / out | verified |
|---|---|---|---|
| `sub_17BF190` | ctor: writes vtable 0x026F4B70; ctx object constructed in place at svc+0x130 by `sub_FFCB80` | | decompile j03 |
| `sub_1792E10` | reset: `svc+0x84 = svc+0x130` (ctx pointer), svc+0x5C = 3 | | decompile j07 |
| slot 8 `sub_1792F10` | Init/activate: svc+0x88 = `sub_7026A0(svc+0x20)`, svc+0x7C = entity (= that+8), ctx->vt+36(1, svc+0x88) = `sub_FFCBB0`, ctx->vt+40(world), ctx->vt+48 | | decompile j05 |
| slot 9 `sub_1785CC0` | per-tick: ctx->vt+52 (`0x620060`, force-defined c01: runs state vt+96 when ctx+0x24==1), ctx->vt+56 (`sub_61F070`: state vt+100) | | decompile j05, c01 |
| slot 16 `sub_1780610` | SetOrder(order, a3, a4 skipIfSame, out): `o = vt+352` (slot 88) -> `sub_624360(ctx, o, ...)`; skip when a4 && ctx+0x20 == o | order id | decompile j01 |
| slot 88 `sub_1780770` | `sub_649410(svc+0x7C entity, order)`: identity except Human-type remaps (0/6/18->20, 1->21, else 19; or 0/6->18) | | decompile j01 |
| slot 30 `sub_17B81E0` / slot 31 `sub_17B81F0` | return ctx+0x14 (state object) / ctx+0x20 (current order id) | | vtscan j04 |
| slot 48 `sub_17935D0` | re-apply the mover goal descriptor (mover+0x790) via `sub_1785ED0` | | decompile j05 |
| slot 49 `sub_1793650` | MoveTo(position ...) -> builds descriptor -> `sub_1785ED0` | | decompile j19 |
| slot 50 `sub_1793790` (0x026F4C38) | MoveToEntity(handle*, ...): returns 5 if handle null; builds type-3 descriptor via `sub_516D10` -> `sub_1785ED0` | | decompile j19, xrefs j33 |
| slot 51 `sub_1785FF0` | thunk -> `sub_1785ED0` (raw SetGoal) | | decompile j33 |
| `sub_1785ED0` | **SetGoal(desc, speed, stop, a5, order)**: `if (!desc || !sub_512160(desc)) return 7` (call 0x01785EE4); else order==-1 ? `sub_61F180` (state vt+116 apply desc) : `sub_624410(ctx, desc, order)` (create state for order, then apply desc) | returns 0 ok / 7 invalid goal | decompile j18 |
| slot 56 `sub_17A7EC0`, 57, 60 `sub_17B85C0` | gait / speed setters used by callers (vt+224/228/240) | | vtscan j04 (bodies not read) |

### 1b. Navigation context (ctx, vtable 0x0268AFA8, svc+0x130, pointer at svc+0x84)
| VA | role | verified |
|---|---|---|
| `sub_624240` | base ctor: ctx+4 = mover (0xB80 bytes, `sub_4E2400`), ctx+8 = path object (0xBC0, `sub_797EB0`), ctx+0xC = driver (`dword_2AC1E88`->vt+96), **ctx+0x20 = -2** | decompile j09 |
| slot 8 `sub_100C8E0` | **state factory: order id -> new state object** (table in section 3) | decompile j10 |
| slot 9 `sub_FFCBB0` | init: ctx+0x20 = `sub_649410(entity,0)` (or keep if >-1), then `sub_628EA0` -> `sub_6242F0(ctx, ctx+0x20)` | decompile j10 |
| `sub_624360` | order change: if state(ctx+0x14)+0xC != order -> `sub_6242F0`; carries the old goal descriptor across when valid (`sub_512160`) | decompile j01 |
| `sub_6242F0` | create state (factory), state+0x14/+0x18 = ctx+4/+8, state+0x1C = ctx+0xC, -> `sub_6220E0` | decompile j01 |
| `sub_6220E0` | install state: ctx+0x14 = state, driver(ctx+0xC)+0xC0 = state, enter (state vt+92), **ctx+0x20 = state+0xC** | decompile j02 |
| `sub_6B2230` (driver vtable 0x01E60968 slot 2) | `if (driver+0xC0) return state->vt[0](...)`: the only caller found of state slot 0 (the per-order move-vector function) | c11 (slot-0 scan via +0xC0), j16, j17 |

### 1c. Order-2 / order-17 movement (state vtables 0x0269D608 / 0x026C3708)
| VA | role | verified |
|---|---|---|
| `sub_11A0AA0` | order-2 state ctor (0xD0 bytes), state+0xC = 2 | j11 |
| `sub_1427BE0` | order-17 state ctor (derives from order 2), state+0xC = 17 | j11 |
| `sub_11A35A0` (slot 23) | enter: clears steering vectors +0x60/+0x70, driver+0xB8 callback = `sub_64A680` | j13 |
| `sub_11A0B50` (via slot 27) | exit: reads target AIComp+0x24 comp 17; svc vt+224(3,1) | j13 |
| **`sub_11DA9F0` (slot 0)** | **order-2 move vector**: out `*(OWORD*)a4`; guard = state+0x48; FM = world+0x8DC; target = `sub_15E5020(fm, guard)` (call 0x011DAA4F) | j13 (decompile; "bad sp" warning) |
| `sub_14582C0` (slot 0 of 0x026C3708, force-defined c01) | order-17 move vector: crowd-separation inside group fm+0x8C8, else -> `sub_11DA9F0` | c01 |
| `sub_659C90` (base slot 28) | state update: runs only if AIComp+0xBC bit 3, or order 16/6, else hands to path object | j14 |

### 1d. Order-7 (state vtable 0x026B3810)
| VA | role | verified |
|---|---|---|
| `sub_134A530` | ctor (0x60 bytes), state+0xC = 7 | j11 |
| `sub_134A560` (slot 0) | move vector = path-follow result `sub_79AAE0(path object state+0x18)` | j17 |
| `sub_136CD30` (slot 32) / `sub_13638C0` | when the path is done and the goal is an entity (desc+0x24): gait by distance (36/64/144 m^2 thresholds) via svc vt+224 | j17, j18 |
| `sub_1363810` (slot 18) | compares goal entity z with path end | j17 |

### 1e. Who issues orders / goals (guard side)
| VA | order / goal | verified |
|---|---|---|
| `sub_13F22E0(entity)` | order 2, or 17 when fm+0x8C8 group contains the guard and not fd+0x3A0/0x3A1 (call `svc->vt+64(2|17,0,0,0)`) | j01 |
| `sub_156CB00` (fighter record) -> `sub_13F22E0` at 0x0156CD7C | when record+0x2C == 1 && record+0x284 == 0 | grepdecomp j26 |
| `sub_161BD30` -> 0x0161BDEE; `sub_FE1950` -> 0x00FE19BB; `sub_1B036B0` -> 0x01B03775; `sub_1BE16C0` -> 0x01BE170B; `sub_14B6CC0` -> 0x014B6F7C | other order-2 issuers | xrefs j26 |
| `sub_1920680` | order 7 (svc vt+64), then posts `dword_4E23154` | j20 |
| `sub_19438E0` (thunk `sub_1947160`, vtable slot 0x027078C8) | order 7 (or 0 when owner+0x102 set) + speed vt+240 | j20, j35 |
| **`sub_1942A60`** (force-defined c15; statechart action, no code xref) | per tick with a target handle at owner+0xC0: `if (sub_1928500(owner)) sub_1934260(owner)` | c15 |
| **`sub_1928500`** | gate for the move-to-target goal (section 5, C1) | j37 |
| **`sub_1934260`** | builds the goal: if `sub_5220D0(target)+0xE0` == 0 -> type-3 entity descriptor `sub_516D10(desc, target+200 handle, owner+0x60 offset)`, else type-1 position (`sub_507580`); then `svc->vt+204` (slot 51 -> `sub_1785ED0`) with **order 7** | j34, j37 |

### 1f. Fight behaviour class, vtable 0x026CB008 (26 slots; secondary vtable 0x026CAFFC at +0x18)
| VA | role | verified |
|---|---|---|
| `sub_14AF480` | ctor (0x2F0 bytes). +0x250/+0x251/+0x252 written 1/0/0 (`mov [esi+250h],cl` cl=1; `mov [esi+251h],ax` ax=0 from `xor eax,eax` at 0x014AF777) | disasm j21 |
| `sub_14B6BE0` (from `sub_14BC790`, slot 0) | copy/clone ctor | j22 |
| slot 24 `sub_40EA40` | bind: +8 = component (`sub_5220D0(entity)`), +0xC = component+8 (entity), +0x10 = component+0x24, +0x14 = svc->vt+112 | j24 |
| slot 16 `sub_14B6CC0` | enter: +0x2AC = `sub_133EFB0(entity)`, +0x2A8 = decision tree `sub_546F90(profile)`, **+0x250 = 1**, `sub_13F22E0(entity)` (order 2) | j01 |
| slot 25 `sub_14C3FC0` | update (gates in section 4) | j01, disasm j31 |
| `sub_14B71A0` | attack/action selection (section 4) | j30 |
| `sub_1758550` | statechart action of the 0x188 container: when the owner has fighter data, **behaviour+0x252 = 1** (0x01758588) | j32 |

## 2. Data structures (offsets verified at the cited functions)
- **CSrvNavigation** (svc): +0x4 array / **+0xA u16 count** (walked by `sub_9FDE20`, called from the dtor when +0xA != 0);
  +0x5C, +0x68..+0x74 four owned objects; +0x78 u16 flags (0x400); +0x7C entity; +0x80; **+0x84 ctx ptr (= svc+0x130)**;
  +0x88 owner object (`sub_7026A0`); +0x8C flag byte; +0xF0/+0xF4 = -1 reset in slot 16; +0x3C4 float (slot 55 `sub_1786000`).
- **ctx** (vtable 0x0268AFA8): +4 mover, +8 path object, +0xC driver (driver+0xB8 callback, **driver+0xC0 = current state**),
  +0x10 owner (svc+0x88), **+0x14 current state object**, +0x18 previous state, +0x1C, **+0x20 current order id (init -2)**,
  +0x24 byte "active".
- **state object** (base ctor `sub_64AFC0`, base vtable 0x01E5BBD8): +4 secondary vtable 0x026BA258, +8 owner, **+0xC order id**,
  +0x10 svc pointer (cached), +0x14 mover, +0x18 path object, +0x1C driver, +0x48 entity, +0x4C, +0x50 flags.
  Order-2 extras: +0x60 smoothed move vector, +0x70 last raw vector, +0x80/+0x9C timers, +0x98 byte, +0xC0 float,
  +0xC4 byte, +0xC5 byte "in engage range" (= `sub_10D4AA0`).
- **mover** (ctx+4, `sub_4E2400`): +0x720 move-request block, +0x75C array / +0x762 u16 count of move requests,
  **+0x790 goal descriptor**.
- **goal descriptor** (validated by `sub_512160`): +0 type (0 none, 1/2 position at +0x10 must be finite, 3 entity),
  +0x10 vec4, +0x24 entity-handle pointer (type 3), +0x30 offset. Type 3 valid only if
  `e = handle; e && *(e+0xE8) && *(*(e+0xE8)+0x1C) && *(*(e+0xE8)+0x94) && *(u16*)(*(*(e+0xE8)+0x94)+0xA) != 0`
  (disasm j37: 0x0051219D `[ecx+0E8h]`, 0x005121A7 `cmp [ecx+1Ch],0`, 0x005121AD `[ecx+94h]`, **0x005121B7 `cmp word ptr [ecx+0Ah],0`**).
- **Fight behaviour 0x026CB008**: +0xC entity, +0x10 component+0x24 (agent; vt+72(17) = "comp17", vt+72(104)),
  +0x40 own pos, +0x50 target pos, +0x60 delta, +0x27C dist^2, +0x280 horizontal dist^2 (`sub_14BC8D0`);
  +0x250 entered flag, +0x251 timer flag, **+0x252 armed flag**, +0x264 fd+? value (`sub_15D0790`), +0x278 fighter data,
  **+0x298 target handle**, **+0x2A4 target agent (target component+0x24, or 0)**, +0x2A8 decision tree, +0x2AC (`sub_133EFB0`).
- Target position everywhere in this layer: `sub_413460`/inline: `e+8 ? *(sub_6BC3A0(e+8)) : e+0x10`, row 3 (+0x30) ->
  i.e. world matrix of the transform node at e+8 (+0x40 -> matrix +0x10), else e+0x40.

## 3. Order id -> state class (factory `sub_100C8E0`, VERIFIED j10/j11)
| id | ctor | size | id | ctor | size |
|---|---|---|---|---|---|
| 0 | `sub_18E6720` (vt 0x027021F0) | 0x58 | 11 | `sub_1395040` | 0x88 |
| 1 | `sub_1324260` | 0x170 | 12 | `sub_15C45C0` | 0xC0 |
| **2** | **`sub_11A0AA0` (vt 0x0269D608)** | 0xD0 | 13 | `sub_1423C20` | 0xA0 |
| 3 | `sub_11A0A80` (vt 0x0269D588) | 0x58 | 14 | `sub_FC9BD0` | 0x60 |
| 4 | `sub_1A3B640` | 0x2A0 | 15 | `sub_191BD70` | 0x80 |
| 5 | `sub_1481040` | 0x2D0 | 16 | `sub_169B4A0` | 0x58 |
| 6 | `sub_1BFEAE0` | 0x60 | **17** | **`sub_1427BE0` (vt 0x026C3708)** | 0xD0 |
| **7** | **`sub_134A530` (vt 0x026B3810)** | 0x60 | 18 | `sub_1394F80` | 0x58 |
| 8 | `sub_16A16E0` | 0xB0 | 19 | `sub_1A1DE20` | 0x60 |
| **9** | **`sub_1B6EE90` (vt 0x027201F8)** | 0x60 | 20 | `sub_18A4740` | 0xB0 |
| 10 | `sub_14E4190` | 0x60 | 21 | `sub_18A8010` | 0xC0 |

Meaning (from the bodies read): 2 = fight positioning around the FM target (`sub_11DA9F0`); 17 = 2 plus group crowd
separation; 7 = path-follow to the mover goal (entity goal: gait by distance). Order 9 and the others: **bodies not read**
(names UNVERIFIED). The current order is `*(*(svc+0x84)+0x20)` and equals `*(*(*(svc+0x84)+0x14)+0xC)` after
`sub_6220E0`; -2 = no state ever installed (ctx ctor value, VERIFIED `sub_624240`).

## 4. Control flow, guard side

**A. Order 2 (fight).** `sub_13F22E0` -> svc slot 16 -> `sub_624360` -> `sub_6242F0` creates the order-2 state -> `sub_6220E0`
(ctx+0x14, driver+0xC0, ctx+0x20 = 2). Per tick the driver (`sub_6B2230`) calls state slot 0 = `sub_11DA9F0`:
1. target `T = sub_15E5020(fm, guard)` = `sub_15DABC0(fm, *(guard AIComp+0x98))`: fd+0x40 target record, accepted only if
   its group (+0x10) is in fm+0x30C/+0x312; entity = handle +0x14. If fm+0x9B8 == guard, T = fm target (`sub_15DA790`).
2. `targetPos` = T transform (section 2). World+0x928 set -> crowd steering (`sub_176D4F0`, `sub_1770A40`) and return.
3. Fight slot `S = sub_15C59B0(guard)` (fighter-data slot via `sub_154D670`: anchor handle +0x10, local offset +0x20,
   world-transformed when +0x30 set). `useSlot` (v168) when slot set and (no T, or |targetPos-S| > `sub_15C5AC0` radius, or
   T != `sub_15D0A60(guard)` entity).
4. `+0xC5 = sub_10D4AA0(guard, dist)`.
5. Zero-movement exits (out = 0): `sub_13FC6C0` (at slot) ; `sub_15D05A0(guard)==2 && !useSlot` (0x011DB30B) ;
   `sub_13DB520(guard)` comp17 state 14 (0x011DB334) ; guard agent null / comp17 null / comp17 state 39 ;
   **`sub_52C2E0(target agent, 1) == 13`** (0x011DB3C8) ; zone check `sub_71A380` (0x011DB423/0x011DB432) ;
   `sub_15C5BC0` keep-distance band ; `sub_15C6500` attack-range query false.
6. Else steer: `sub_79AB90` (seek point), `sub_79A960`, or the main circle/approach `sub_10DF3C0(..., guard, T, ...)`,
   smoothed into state+0x60.

**B. Order 7 (approach).** The order-7 state only follows the mover goal (+0x790). The goal toward the target is written by
the reaction action `sub_1942A60` -> `sub_1928500` gate -> `sub_1934260` -> svc slot 51 -> `sub_1785ED0(desc, ..., 7)`.
`sub_1920680` / `sub_19438E0` only set the order, not a goal (VERIFIED j20).

**C. Fight behaviour 0x026CB008.** Created by `sub_14AF480` only in: `sub_176FB90` (default member +0x5C of the 0x188
container `sub_176FE10`, vtable 0x026F0A60), `sub_FD8670` (script path `sub_FE2400` <- `sub_1241900`/`sub_17D2C20`:
for each entity of a list, `sub_1620140(entity, GetPlayer)` then builds container + behaviour), `sub_10365D0`,
`sub_13B8010` (xrefs j22). Containers are also built by `sub_1342F70`, `sub_1498590`. Ownership: container+0x5C
(`sub_17647E0`), container -> `sub_13B7320` set -> `sub_73C380` on the entity. So it **is** per-entity when a setup path
runs, not a shared pool. Whether ordinary patrol soldiers get one: **UNVERIFIED** (the four creators were not traced to
the soldier spawn). Live count 0-3 fits "only some setup paths create it" but does not prove it.
Update `sub_14C3FC0` gates (disasm j31): FM present -> fd present -> **target `sub_15DABC0` non-null** -> comp17 ->
`sub_14A95D0` timer (+0x251) not pending -> `sub_14B70B0` (+0x250 first-tick reaction) false ->
**`cmp byte [esi+252h],0` (0x014C40BE)** -> `sub_14A9580(target)` -> **`cmp dword [esi+2A4h],0` (0x014C40D2)** ->
comp17->vt+424(+0x298 target handle) -> if (+0x2AC==0 || `sub_10AE320`) && !fd+0x3A2 && !fd+0x3A4:
`sub_14A96E0`, `sub_14B7630`, `sub_14BCB10`, `sub_14B71A0`.
+0x252 is written only by the ctor (0) and `sub_1758550` (1) - method: `bandrefs` over every instruction with an o_displ
operand 0x250/0x251/0x252 in functions 0x14A0000-0x14E0000 (1321 functions) + full-image `dispsweep` of 0x252 (10 hits,
writes/lea families). NOT covered: writes through computed pointers, memcpy, undefined code.

**D. Attack selection** (`sub_14B71A0`): decision tree +0x2A8 ->vt+56(ctx +0x80, entity) -> node ->vt+60(inputs +0x284..
+0x294 from `sub_14C3F40`: dist^2 +0x27C etc., fd value +0x264) -> action; up to 4 redirects (vt+32). Then:
**if `(target+0x9C & 7) == 1` and tuning(+0x834)+0x804 and action->vt+40** -> token path (`sub_14A9AC0(fm, action, ...)` /
`sub_14A98F0`, fm+0x10 = 1, `sub_15D0600(target)`); else `sub_14A98F0(action)` (or `sub_1C140C0(6)` substitute).
Attack-range for order 2 comes from `sub_15C6500` -> `sub_153D340` (fighter data) and `sub_10D4AA0` (engage test,
reads `sub_15C66C0(T)`, `sub_15C6680`, `sub_13F2530(guard,T)`; exits via `sub_15FD330`).

## 5. Where a puppet target can differ from the player target
| # | code point | condition read on the TARGET | effect when it fails | status |
|---|---|---|---|---|
| C1 | `sub_1928500`, call `sub_F717B0(T)` at **0x019285B8** | `*(u16*)(*(*(T+0xE8)+0x94)+0xA) != 0` | returns 0: `sub_1934260` never builds the move-to-target goal; order-7 state has no goal | code VERIFIED; value for puppet UNVERIFIED |
| C2 | `sub_512160` case 3 (0x005121A7 / **0x005121B7**), reached from `sub_1785ED0` (0x01785EE4) | `*(*(T+0xE8)+0x1C) != 0` and svc+0xA != 0 (as C1) | SetGoal returns 7, writes nothing (no goal, no order change) | code VERIFIED; values UNVERIFIED |
| C3 | `sub_1928500` start | `sub_5220D0(T)+0x24` comp 29 ->vt+16 / vt+20 true | svc vt+68(1), no goal | code VERIFIED; comp-29 meaning UNVERIFIED |
| C4 | `sub_1934260` | `sub_5220D0(T)+0xE0` vec zero -> entity goal (needs C2); non-zero -> position goal | chooses which validity applies | VERIFIED |
| C5 | `sub_14A9580` (0x014A9598/0x014A95B5) -> 0x014C40D2 | `sub_133FAA0(T)`: `*(T+0xE8)+0x1C` ->vt+52 (for vt 0x026D3CD8 = `sub_753330`: `*(*(obj+0x98)) || *(obj+0x8C)`); else +0x2A4 = `sub_5220D0(T)+0x24` | +0x2A4 == 0: whole fight body skipped (no attack, no comp17 target) | code VERIFIED; values UNVERIFIED |
| C6 | `sub_14C3FC0` / `sub_11DA9F0` / `sub_13F22E0` | `sub_15DABC0(fm, fd)`: target record group present in fm+0x30C list, handle +0x14 live | no target -> no fight update, order-2 vector uses slot only | VERIFIED |
| C7 | `sub_11DA9F0` at **0x011DB3C8** | `sub_52C2E0(sub_5220D0(T)+0x24, 1) == 13` | out vector 0 (guard stands) | code VERIFIED; meaning of 13 UNVERIFIED |
| C8 | `sub_11DA9F0` at 0x011DB423/0x011DB432 | `sub_71A380(zone, T)` false while guard inside zone and no slot | out vector 0 | VERIFIED code; zone = fd+0x224 handle (`sub_15D0AB0`) |
| C9 | target position reads (`sub_413460`, `sub_11DA9F0`, `sub_14BC8D0`, `sub_516D10`, `sub_154D670` slot anchor) | `T+8` non-null -> transform node world matrix (`sub_6BC3A0`: node+0x40 -> +0x10, row 3), else T+0x40 | stale target position if the replay writes a different copy | code VERIFIED; replay write site not checked here |
| C10 | `sub_14B71A0` | `(T+0x9C & 7) == 1` selects the token attack path | different attack scheduling, not "no movement" | VERIFIED |
| C11 | `sub_10D4AA0` | `sub_15C66C0(T)`, `sub_13F2530(guard,T)`, slot distance to T | `sub_15FD330(guard)` | code VERIFIED; helper bodies not read |

## 6. Top 3 candidates and the cheapest live check (read-only)
1. **C1/C2 - the puppet's own nav service is inactive** (brief: puppet nav ctx order -2 = `sub_1792F10` never ran for it).
   The reaction behaviour refuses to issue (`sub_1928500` at 0x019285B8) and SetGoal rejects (`sub_512160` at 0x005121B7)
   an entity goal on a target whose nav svc u16 +0xA is 0, so an order-7 guard gets no destination.
   Read for PLAYER and PUPPET: `u16 [[[E+0xE8]+0x94]+0xA]` and `[[E+0xE8]+0x1C]`. Prediction (UNVERIFIED):
   player non-zero, puppet 0. Also read the guard's goal type `[[[[G+0xE8]+0x94]+0x84]+4]+0x790` (0 = no goal).
2. **C5 - target agent / dead test in the fight behaviour.** Read `[[E+0xE8]+0x24]` (component+0x24; only consistent
   with, not proven equal to, `sub_5220D0(E)+0x24`) and, for E's `[[E+0xE8]+0x1C]` object X: `byte [[X+0x98]]` and
   `byte [X+0x8C]` (the `sub_753330` inputs; only valid if X's vtable is 0x026D3CD8). Any non-zero byte or a null +0x24
   for the puppet zeroes +0x2A4.
3. **C7 - target layer-1 state 13 makes `sub_11DA9F0` output zero** (only matters once a guard is in order 2).
   Live read needs a virtual call (`*(agent+0x4C)`->vt+36 then +4); cheapest proxy: read the guard's order-2 state
   vectors `[state+0x60]`/`[state+0x70]` (state = `[[[G+0xE8]+0x94]+0x84]+0x14`, order `[...+0x20]` == 2): both zero
   every tick while T = puppet = this gate (or another zero exit in section 4A step 5).

## Negatives / open
- "No other caller of state slot 0": METHOD custom `slotcallers` (call reg / call [reg] whose pointer was loaded from
  `[x]`, with a `[y+0xC0]` or `[y+0x14]` load within 8 instructions), COVERED all functions, NAMES: none other than
  `sub_6B2230` for +0xC0. Status UNPROVEN beyond that pattern.
- svc slot 48-51 callers: the scan (+0x94 within 30 instructions) returned unrelated vtables; the real caller list is
  UNPROVEN. Only `sub_1934260` (slot 51, order 7) is VERIFIED.
- Identity of `sub_5220D0(E)` (component type `off_2752DE0`, cache at E+0xE3) as the AIComponent: UNVERIFIED (offsets
  +8 entity / +0x24 agent match AIComponent use in `sub_6F5FF0` / `sub_40EA40`).
- Owner class of `sub_1942A60` / `sub_1928500` / `sub_1934260` (has +0x5C nav svc, +0xC0 target handle, +0xC8 self):
  UNVERIFIED. The statechart that runs it belongs to the reaction/Human-context topic.

## ROOT CAUSE, live (owner session, run 26404, build d3c1095, 2026-11-14 ~22:05, read-only)
Same class CSrvNavigation (vt 0x026F4B70) on both bodies. Player 325DC3B0 vs puppet 43681390 (held 1.8 m from a guard):

| field | PLAYER | PUPPET |
|---|---|---|
| u16 +0xA (array count; C1 0x019285B8 and C2 0x005121B7 need != 0) | 2 | **0** |
| +0x88 | 440F56B0 (its own AIComponent) | **0** |
| +0x100 | 0x0001D917 | **0xFFFFFFFF** |
| +0x104 | 3F152354 | **0** |
| +0x10C..+0x114 | (76.0, -74.0, 1.78) = entity position | **(0.0, 49.07, 0.0)**; the real position is (54.3, -74.3, 2.94) |
| order *(*(svc+0x84)+0x20) | 0 | **-2** (never installed) |

- The puppet's nav service was never initialised: its behaviour component is disabled by the mod (`DisablePuppetAI` /
  HybridLoco off-ground, phase1.cpp).
- This feeds every reachability test on the target:
  - C1/C2 here;
  - the CLConflict rule `sub_129B510` (statechart.md): path query `sub_129B940` and nav fields +0x88/+0x100/+0x10C.
- Result: guards get status 2 (CLInterceptEntity, order 7, no goal) instead of status 1 (CLFight, order 2). That is the
  "paralysed" guards.

## Populating CSrvNavigation +0x4/+0xA (follow-up after run 26404)
Live input (coordinator, run 26404): player svc +0xA = 2, order 0, +0x88 = own AIComponent, +0x100 = frame-like value,
+0x104 = pointer, +0x10C = entity position. Puppet svc: +0xA = 0, order -2, +0x88 = 0, +0x100 = -1, +0x104 = 0,
+0x10C stale. Everything below is static (jobs j41-j47, c16-c19). "VERIFIED" means read in the idb only.

### What +0x4/+0xA is (VERIFIED)
- CSrvNavigation is itself a **statechart instance** of the engine in 0x9F0000-0xA10000. svc+0x4 is the array of active
  state instances and **+0xA is its u16 count** (array header {ptr +0, u16 count +6} at svc+4; `sub_A04CC0` removes and
  decrements `*(u16*)(arr+6)`). Other fields: svc+0xC graph, svc+0x20 root context (+0x3C interlocked busy counter,
  +0x4C event/transition queue), svc+0x24 hosting state in the parent, svc+0x28 parent instance, svc+0x2C hosting-state
  descriptor, svc+0x30 child-instance slot table, svc+0x3A slot byte, svc+0x40 active-state bitset, svc+0x50 current
  descriptor during enter, svc+0x54 per-instance buffer (read in `sub_A01750`, `sub_A02340`, `sub_A011D0`, `sub_9FDE20`).
- **Elements** are state instances created by the state descriptor's factory `(*(desc+0x4C))(desc, ctx, ...)` inside
  `sub_A01750`. element+4 = its descriptor (+0x38/+0x3A depth range, +0x3E child slot base, +0x42 bit index,
  +0x4A child slot count). The concrete vtables of the svc's states were NOT enumerated (UNVERIFIED). Cheapest check:
  read `[[svc+4]+0]` and `[[svc+4]+4]` on the player live, then their vtables.
- **Push**: `sub_A01750(ctx, desc)` (EnterState) -> `sub_9F9E50(ctx, inst)` at **0x00A01792**. That is a sorted insert
  (`sub_9F4490` by depth, then `sub_40DE20` array insert, which bumps the count) plus setting bit desc+0x42 in ctx+0x40.
  `sub_9F9E50` has exactly 1 code xref (j42). `sub_A01750` callers:
  - `sub_A011D0` (0x00A01246): statechart start, enters the root state `*(*(ctx+0xC)+4)`;
  - `sub_A01BA0` (0x00A01DCC, 0x00A02119): transitions into sub-states.
- **Pop**:
  - `sub_9FED90` exits one state (`sub_9F4490` + `sub_A04CC0`, clears the bit);
  - `sub_9FDE20` stops the chart and pops all states. It is called by `sub_A023E0` / `sub_A02560` / `sub_A02740`
    (child removal), and by the svc dtor `sub_17B7FF0` when +0xA != 0.
- Encoding families covered for "+0xA writers":
  - every instruction with an o_displ operand of 0xA in all functions 0x9F0000-0xA10000 (`bandrefs` c16, 745
    functions). These are only reads and compares, plus a byte write `mov [esi+0Ah],dl` in `sub_A03120` to a
    different structure (not checked);
  - the generic array helpers reached from `sub_9F9E50` / `sub_A04CC0`, which write through `arr+6`.
  NOT covered: other generic array helpers used on svc+4 from outside the band, memcpy, undefined code. So "only the
  statechart engine changes +0xA" is UNPROVEN, although no other writer was found.

### When the pushes happen (code VERIFIED; the puppet's actual parent is UNVERIFIED)
- `sub_A011D0(inst)` (`__thiscall`, ecx = instance) runs in this order:
  1. increments the root's busy counter;
  2. **calls inst->vt+32**, which is svc slot 8 `sub_1792F10` (call at 0x00A01239);
  3. calls `sub_A01750(inst, rootDesc)`, the push that makes +0xA >= 1;
  4. calls `sub_A01BA0` to enter the default sub-state;
  5. decrements the busy counter, and if `inst == *(inst+0x20)` drains the queue (`sub_A00E30`).
- `sub_A011D0` on a child is reached only from two places:
  - the parent entering the hosting state (in `sub_A01750`, for each child slot desc+0x3E .. +desc+0x4A:
    `child+0x24 = state; sub_A011D0(child)`);
  - child registration via `sub_A02340` / `sub_A02450`, when the parent already has the hosting state active.
- So the svc's +0xA becomes non-zero only when its **parent statechart is running and is in the hosting state**. If
  the puppet's parent is its disabled behaviour component, that parent never enters the state, so slot 8 and the root
  push never run. That the parent is the behaviour component is UNVERIFIED. Cheapest live check: read `svc+0x28`
  (parent instance and its vtable) and `svc+0x2C` (hosting descriptor) on the player and on the puppet.

### What sets +0x88, +0x100/+0x104, +0x10C..+0x114 (VERIFIED, band scan c17 over 0x1770000-0x17C0000)
| field | writer(s) in CSrvNavigation methods | when |
|---|---|---|
| +0x88 | `sub_1792E10` (reset to 0, 0x01792EE5); `sub_1792F10` slot 8 (0x01792F63) = `sub_7026A0(*(svc+0x20))` | only at statechart start (slot 8) |
| +0x10C/+0x110/+0x114 (position) | slot 45 `sub_179CDF0` (0x0179CE86..0x0179CEA0): taken from the object at `svc+0x80`->+0x104 (vt+16), otherwise from the entity (svc+0x7C) transform | on every call of slot 45 |
| +0x100 (frame stamp `sub_45C1D0`) / +0x104 (nav-mesh poly) | `sub_1793290` (0x017932E4 / 0x017932DE), called only from `sub_179CDF0`. +0x100 is reset to -1 in `sub_1792E10`/`sub_1792F10`. +0x104 is also refreshed lazily by slot 25 `sub_1793480` (0x0179359A) when the stamp is stale | on every call of slot 45 |
| +0x118..+0x120 | last position used by `sub_179CDF0` (it re-queries after a move of more than 0.2 m); reset to 10000.0 by `sub_1793290` | |

Other band hits at the same offsets are in functions not shown to be CSrvNavigation methods (other classes).

Callers of slot 45 (`call [reg+0B4h]`):
- `sub_1792F10` (init, 0x0179321D);
- **`sub_659A80`**, base slot 26 of the nav state. The state update `sub_659C90` calls it every tick via vt+104. It
  needs `*(AIComp+0x1C)`;
- **`sub_196ED20`**, a teleport helper: `sub_1329970` sets the transform, then it calls `svc->vt+180`, then posts AI
  events. It also needs `*(AIComp+0x1C)`.

Method: `slotcallers` for slot 45 in 0x1770000-0x17C0000 (any receiver), plus the full image with a `[x+94h]` load
within 12 instructions (c18, c19). So each tick these fields are refreshed by the **running nav state** (the order
state's update), which means only while the svc statechart is started. No separate nav-system tick over registered
agents was found (UNPROVEN beyond the scanned pattern).

### Smallest engine-faithful calls (static reading; none tried live)
1. **Location only** (+0x10C, +0x100, +0x104), with no statechart and no movement:
   - Call `svc->vt[45]` = `sub_179CDF0`: `__thiscall`, ecx = svc, no stack args, returns void.
   - When: on the game thread, right after the replay writes the puppet transform. This is what `sub_196ED20` does
     after a teleport.
   - Precondition in both engine callers: `*(AIComp+0x1C) != 0`. This holds for the puppet per run 26404.
   - It reads `svc+0x7C` (entity) and `svc+0x80`, both written by slot 8. If both are 0, `sub_179CDF0` returns early
     without writing anything.
   - The puppet's `svc+0x7C` / `svc+0x80` values are UNVERIFIED. Read them first.
   - This call does **not** set +0x88 or +0xA.
2. **+0x88 and +0xA** (what gates C1/C2 need): `sub_A011D0(svc)`, `__thiscall`, ecx = svc, no args. This is the
   engine's own statechart start.
   - What it does:
     - runs slot 8 `sub_1792F10`, which sets +0x7C/+0x80/+0x88;
     - slot 8 starts the child charts at svc+0x68..+0x74 and calls slot 45;
     - slot 8 installs nav order `sub_649410(entity,0)` through ctx vt+36. For a player-class Human that is 0, per
       `sub_649410`;
     - pushes the root state, so +0xA >= 1.
   - Preconditions (UNVERIFIED): `svc+0xC` (graph) and `svc+0x20` (root context, with the +0x3C counter and +0x4C
     queue) must be valid on the puppet. Compare them live against the player first.
   - Thread: the engine uses an interlocked busy counter and a deferred queue, and normally starts children from the
     parent's enter. Call it from the game thread in the same frame phase as the AI update; which phase that is, is
     UNVERIFIED.
   - Movement: the body of order 0's state (`sub_18E6720`, vtable 0x027021F0) was not read, so "it will not move the
     puppet" is UNVERIFIED. The replay overwrites the puppet's position anyway.
   - Clean undo: the engine's stop path is `sub_9FDE20(svc)`, which pops all states. The svc dtor already calls it
     when +0xA != 0.
3. Not engine-faithful: writing +0xA by hand. `sub_17B85E0` (svc slot 15) and other readers also test the bitset at
   svc+0x40, so a faked count would leave the instance inconsistent.

## FIX VERIFIED LIVE: `[Coop] PuppetNavService` (commit ad64de1, asi 11ec98de, run 23952, 2026-11-14 ~22:15)
- **Before (flag 0):** puppet svc +0xA = 0, +0x88 = 0, +0x100 = -1, +0x10C = (0, nan, nan), order -2.
- **Flag set to 1 live:** `[PupNav] started svc=44686EA0: +0xA=7 +0x88=45251880 +0x7C=446D3E40 (the puppet)
  +0x80=44738190 order=0`. Afterwards +0x100 = 0x2297, +0x10C = (54.3, -74.3, 2.94) = the real position. The puppet did
  not move on its own; the game is stable.
- **Gunshot (seq 1, 40 receivers):** three guards went order 0 → 7 → **2** (5.8-7.1 s) with status **1**. They walked
  from x = 35-37 to the puppet at (54.3, -74.3) and **circle it at 1.5-3.1 m** (20 s of samples).
- Negative control: run 26404 (same build family, flag absent). Guards stayed at status 2 / order 7 and never moved,
  including with the puppet held 2 m away.
- **Remaining gate: attack tokens.** +0x370 = 0 on all three guards throughout. `sub_161ED30` grants tokens only when
  the target's combat sub-object C17 (`*(AIC+0x24)` vt+72(17)) reports a fight-stance state at vt+1200 (fightmanager.md
  line 108). The puppet's C17 state was not read yet.

## CORRECTION 2026-11-15: guards DO strike the puppet (run 22156, build 351378b)
The "remaining gate: attack tokens" line above was read from REC+0x370 only. +0x370 is a reaction token (granted only
while the TARGET attacks or counters; decision-tree.md section 1), so 0 is expected while the puppet idles. Live with
PuppetNavService=1, `ops/tools/ftask.py` shows guards entering FightStage 7 (NormalAttack) against the puppet 6-7 times
per 20 s, the same rate as against the player in a positive control (5 per 20 s). Receipt:
ref/AC4Coop-lobby/docs/evidence/f7-strikes-2026-11-15.md.
