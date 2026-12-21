# Targeted names — 2026-12-21

Read-only pass on a temp copy of `AC4BFSP.exe.i64` (closed without saving) plus the game's forge tables.
No IDB writes, the Qwen naming run was not touched. Names and confidence per row: `TARGETED-NAMES-2026-12-21.tsv`
(35 rows, tab-separated, columns address, name, confidence, evidence).
Confidence: high = behaviour read in code and consistent with callers; medium = behaviour read, callers not all checked; low = shape only.
All claims cover **AC4BFSP.exe only**; AC4BFMP.exe was not checked in this pass.

## a) Naval boarding outcome (Free / Seize / Sink)

- **Executor** `sub_12FEB00` (only caller `sub_1302B30`): reads the token string at `ctx+16`;
  "Free" → `sub_12F6820`, "Seize" → `sub_12FEA00`, otherwise `sub_56A210(ctx+16,"Sink")` → `sub_12F66E0`.
  Then `sub_12D16F0` (telemetry "NAVAL_SINK" with ship type `ctx[242]`) and `sub_12F68A0`.
- Each branch posts a 16-byte message (vt `0x26C5A5C`, class name unresolved) via `sub_649FE0`:
  `+8` = 18 Free / 19 Seize / 20 Sink, `+12` = target ship handle (`ctx+212`).
- **Best detection point: `sub_12EE300(ctx, flag)`** builds a NavalOrderEvent (224 bytes, ctor `sub_1932A50`):
  `+48` own ship (`ctx+208`), `+168` target ship (`ctx+212`), `+152` outcome mask from `sub_12CA530`
  (1 Free, 2 Seize, 4 Sink, 8, 9 default), `+204` flag, plus the token string. Called from `sub_12FEB00`
  (flag 1) and from the skip path of `sub_1302B30`. One hook there sees every outcome with both ships.
- Sink also builds a ShipInfoEvent (`sub_1082810`, type 55, tier clamped to ≤2 at +3520).
- Token writer: `sub_1B89900` writes the chosen option name into the UI object (`this+224`, default "Sink").
  **The copy from the UI into `ctx+16` is not located (UNPROVEN)**. `sub_130CA30` builds the option list but
  does not write `ctx+16`.

## b) Notoriety hunter ships

- `sub_13CE110` (aligned frame; Hex-Rays fails, read in asm; `define_func` on 0x13CE110 / 0x13D2620 in the temp copy only).
  Manager = `[ecx+0Ch]`, settings = `[mgr+10Ch]`, wanted level = `[mgr+0BCh]`.
  Entry = `[[settings+0A0h] + level*4 - 4]`; list at entry+8, count u16 at entry+0Eh.
  For each element: 0x60 spawn request (`sub_501D70`), 0x98 **SpawnShipParams** (`sub_197B9A0`, vt `0x270A538`),
  `sub_12FBD20(params, *elem+4)` copies a list of 4-byte entries into `SpawnShipParams+0x30`,
  `sub_4FEE80(req,5,params)`, `sub_569560(req, mgr+5Ch, …)`.
- **The ship archetype is not a constant in code**: it comes from the notoriety settings data, one list per
  wanted level, copied into `SpawnShipParams+0x30`. What each 4-byte entry is (ship builder ref/handle) is UNPROVEN;
  next step is to read those entries live at level 1..4 or find the settings object in the forge.
- Not decompiled in this pass: `sub_127F100`, `sub_1148EE0`, `sub_569560` chain internals, `sub_79DA40`,
  `sub_156EAE0`, `sub_187DB70`, `sub_1300410`, `sub_FCDB00`, `sub_10A9420`, `sub_1801550`, the save trio,
  `sub_12FD2E0`, `sub_11AA850`, `sub_10A93C0`, `sub_1A1D0E0`. No names given for them.

## c) Pause-menu command route

- `sub_AFF2B0` = Flash getURL dispatcher ("Print:", "PrintAsBitmap:", "FSCommand:", "script").
- `sub_AED1C0` = Scaleform built-in fscommand handler ("launch", "embedded:") — **not** the game route.
- Game commands (`fscommand2("Send", id)` from `MenuBuilder.createSenderItem`) arrive at the menu handler base
  `sub_803E50` (thiscall, `args[0]` = command id, retn 14h; 13 xrefs incl. 10 vtables) — proven live by ac4map.

## d) Input — LB

- `sub_A28A50` (XInput poll, vtable data near `0x25A548C`): cur bytes 464..479, prev 448..463.
  **Byte 475 (pad+0x1DB) = `wButtons & 0x100` = LB**; 474 = LT>30; 476 = RT>30; 477 = RB.
  Floats: LT 808, LB 812, RT 816, RB 820.
- `sub_A38E50(pad, i)` = pressed edge (`!prev[448+i] && cur[464+i]`); `sub_A38ED0` = released.
- `sub_801E20` fires "FirePadButtonPressed/Released" for i<16 using name table `off_27BEE60`:
  **LB = index 11 ("ShoulderLeft2")**, LT = index 10 ("ShoulderLeft1"). The earlier "LB = 10" lead is wrong.
- `sub_A0C590..sub_A0C720` are one-instruction forwarders to vtable slots 31/36/41/46/51/56 of the object at
  `this+0x760`; that object's class is not resolved, so **none of them is settled as "the LB getter"**.
  Use byte pad+0x1DB / `sub_A38E50(pad,11)` instead.
- `sub_A065D0` = active-pad detection (no button read). `sub_A09170` = input manager singleton create
  (`dword_4DD5EDC`, vt `0x25A52B0`). `sub_65E700` = constructor (vt `0x1E5C4F8`). Keyboard mapping not checked.

## e) Tulum assassins

- `ac4map entries` on the retail `DataPC_extra_chr.forge` (read-only):
  - **`CHR_G_M_Assassin` — EntityBuilder (`0x971A842E`), file_id `0x00000007815F7672`**, 835,231 bytes
  - **`CHR_G_F_Assassin` — EntityBuilder, file_id `0x00000007815F7677`**, 554,847 bytes
  - textures `CHR_U_Assassins_DiffuseMap/NormalMap` (`0x7727CBA8A` / `0x7727CBA93`)
  - The male builder's strings include `CHR_G_Male_Assassins_Body/Skirt/Hood_Up/Hood_Down`, `CHR_G_M_Assassin_VisualBody`
    and the voice tag `Cozumel_Assassin_Civilian_GreetingThePlayer` — these are the Tulum assassins.
- Who uses them (byte search in `D:\bf4_extract`, ids as u64 LE): the `Cozumel` world file and 7 Hideout cells
  (`Cell00498/00535/00564/00594/00596/01161/01364_DataBlock`) list them in their dependency tables.
  Searched: Cozumel, Hideout, extra, DataPC, CaribbeanSea, Havana, Nassau, Kingston extracts. The entity that places them
  is not identified (UNPROVEN).
- The 2026-10-07 live-captured "Tulum" template ids `0x462A56BC` / `0x4718F87C` (bf-coop MODLOG) are 32-bit
  template ids, a different namespace from these file_ids.
- Spawning a chosen character: known engine paths (from FACTS / earlier work) are
  `EntityBuilder__BuildEntityWithSelector` `0x5FAC00`, `SpawningRequest__Spawn` `0x79B8D0`, and the map-studio route
  (place an NPC whose builder is in a world `Loader_*` list; `guests.rs` adds templates). Because Cozumel's world already
  depends on both builders, spawning them in Tulum needs no loader change; elsewhere they must be added to a loader.
  Not tested live in this pass.
