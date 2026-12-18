# PS3 P1 results — rows earned so far (2026-11-08)

Oracle: `ops/PS3-P1-ORACLE.md`. Artifacts pinned there. Indexes:
`ops/evidence/ps3_structs/index.tsv` (697,771 type rows, sha256 `ed6c18a1…8872`) and
`ops/evidence/ps3_structs/index_funcs.tsv` (4,366,467 subprogram rows, sha256 `dcd5a068…8af4`).

Tags: `[PS3]` = ELF leg only · `[PC]` = PC leg only · `[MAP]` = both · `[CONFLICT]` = legs disagree.

## P1-2b — `EntityDescriptorNPCSubType` values — `[PS3]` (+ live corroboration)

**What it answers:** the `role` half of the `+0x9C` word is this enum, and the mod's fighter set
(`IsFighterRole`) is a hardcoded list of its values. The list is now checked against the ELF instead of
being carried forward.

DIE `0x2BAEC3`, `DW_TAG_enumeration_type`, `size=4`, 31 enumerators, cu 12.

```
0 All   1 Templar   2 Peasant   3 Thief   4 Courtesan   5 Mercenary   6 Target
7 CityEventBourgeois   8 CityEventPickpocketeer   9 CityEventOfficial   10 Orator
11 Horse   12 Nurse   13 TemplarAchievement   14 Male_Present_Hardsole   15 Assassin
16 Harasser   17 Pirate   18 Lite   19 Animal   20 Haytham   21 HomesteadNPC   22 Drunk
23 NavalNPC   24 CartHorse   25 Criminal   26 Dealer   27 NewspaperBoy   28 Vigilantes
29 VaneMarooned   30 ElTiburon
```

Checked against `phase1.cpp:2690-2704`:

| mod value | ELF name | verdict |
|---|---|---|
| 1, 3, 5, 6, 15, 16, 17, 23, 25, 28 | Templar, Thief, Mercenary, Target, Assassin, Harasser, Pirate, NavalNPC, Criminal, Vigilantes | **all correct, none invented** |
| excluded 2, 4, 19, 11, 24, 12 | Peasant, Courtesan, Animal, Horse, CartHorse, Nurse | correct — non-fighters |
| 6 | `Target` — a mission target, not a class | worth a note: it is a fighter by role but not a template class |

**L2 status: `[MAP]` — both legs now hold.**

| leg | evidence |
|---|---|
| L1 (ELF) | `EntityDescriptorNPCSubType`, DIE `0x2BAEC3`, cu 12: `1 Templar`, `2 Peasant`, `3 Thief`, `5 Mercenary`, … |
| L2 (PC) | `ac4-decomp\73B4B0.c` — `sub_73B4B0`: `(*this & 7) == 3 && (*(_DWORD*)this & 0x1F8) == 8` → kind 3, role 1 (Templar). `ac4-decomp\54EC00.c` — `sub_54EC00`: `(*this & 7) == 2 && (*this & 0x1F8) == 0x10` → kind 2, role 2 (Peasant). |

The masks are the proof of the packing model: `0x1F8 >> 3 = 0x3F` gives exactly the 6-bit role field at
bit 3, and `& 7` is the 3-bit kind — which is what `EntityKindRole()` in `phase1.cpp:2681` decodes. The
mod's `(kind, role)` arithmetic is therefore **confirmed against the pinned PC binary**, not inferred.

## `[CONFLICT]` — `kind` is not `EntityKind`

The PS3 enum `EntityKind` (DIE `0x2A0857A`) is `0 None, 1 Spawned, 2 Picked, 3 Player`. The PC
predicates above use `kind == 3` for a **Templar soldier** and `kind == 2` for a **Peasant**. Those
values cannot be `EntityKind`; the field is a different discriminator that happens to live in the same
dword. Recorded because the earlier note "kind is the entity class" and this enum are easy to conflate
— and because the mod's own 600-body census (all `kind==2`) already contradicted a Player reading.

**Action:** do not import `EntityKind` names into the mod. If a future change needs "is this the
player", use the player handle, not this field.

## P1-2b note — role 6 is `Target`, not a class

`6 = EntityDescriptorNPC_Target` stands in the fighter set for a mission target, not for a template
class. It is a fighter by role, but it will not identify "enemy" — hostility remains the faction/AI
handler's call (`IsEnemyOfThePlayer`), as the code comment already says.

## P1-3a — `Faction_IDEnum` property indexes — `[PS3]`

DIE `0x4871695`, `DW_TAG_enumeration_type`, `size=4`, cu 276.

| index | name | pid (hash) |
|---|---|---|
| 0 | `PINDX_FactionName` | 946887860 |
| 1 | `PINDX_Allies` | 3463767382 |
| 2 | `PINDX_Enemies` | 3082777506 |
| 3 | `PCOUNT` | — |

**What it answers:** allies and enemies are **properties 1 and 2** on the Faction object, not fields —
so the PC side should be reading them through the property getter, and `PCOUNT=3` bounds the index.
That is a concrete, falsifiable prediction for the PC leg: find the property accessor used with
immediate 1 and 2 near faction code.

**L2 status:** open. No PC match yet, so `[PS3]`.

## Negative result — `Entity` has no definition in the PS3 debug info

98 `Entity` DIEs across the index, **all** `DW_AT_declaration = 1` with zero member children; zero
rows resolved through `DW_AT_specification` to a member-bearing definition. The same holds for
`BaseEntity`, `EntityDescriptor` (as a class) and `EntityGroup`: declarations only.

Consequence, measured not guessed: **P1-2 ("which struct owns the word at +0x9C") cannot be answered
from `Entity`'s member table in this ELF.** Any earlier claim that the PS3 debug build gave Entity's
layout needs re-checking — this index says the layout is not there. The routes that remain:

1. `Entity_IDEnum` (242 values) and `CharacterController_IDEnum` (51) *are* defined; they describe
   fields, not the owner struct.
2. PC-side: the accessor pair the mod already cites (`sub_73B4B0` soldier, `sub_54EC00` civilian,
   names in `sub_1406C70`) is the real L2 evidence for the `+0x9C` packing; it needs a decompile check
   against the pinned `bc11ad79…` binary, not against the repacked exe (D-021).
3. `EntityDescriptor` fields may still exist under `EntityDescriptorObjectSubType` /
   `EntityDescriptorMainSubType`; those enums are indexed and can be dumped on demand.

This is recorded as a negative result because it removes a route that the plan assumed was open.

## `[PC]` rows — PC leg measured from `ac4-decomp` (pinned exe)

These are the PC halves waiting for a PS3 name. Each is a decompiled body, not a comment.

| target | address | what the body actually does | what it proves |
|---|---|---|---|
| `CSrvNPCHealth::SetLife` | `0x19FB4C0` (`19FB4C0.c`, size 50) | `__thiscall(__int16* this, int a2)`; writes `*(this + 46)` = **byte +0x5C**, int16; `if (a2 < 0) return sub_A014A0(dword_4E1CC40, 0);` after a `sub_1BFF520(this) < 0` guard | HP field is `+0x5C` (int16) and a negative value takes the death path — this is the "`SetLife(hp, -1)` is the kill" of D-016, now with the address and the store |
| `BuildEntityWithSelector` (vtable slot 17, `+0x44`) | `0x5FAC00` (`5FAC00.c`, size 94) | calls `sub_7A22F0(a3)`, `sub_79DD50(a3)`, `sub_A2D5A0(0,1)`; then **vtable +76** `(this, a3)` and **vtable +64** `(this, a2, a3)`; then `sub_162BEE0(a3)` → `sub_8B2B10` → `sub_7A2380(a3)` | the two slots the builder drives are `+0x4C` and `+0x40` on the same object — a shape signature for the PS3 comparison |
| crowd/free-roam spawn (vtable slot 39, `+0x9C`) | `0x5FD730` (`5FD730.c`, size 95) | gated on `*(BYTE*)dword_2AC1E68`; `v2 = sub_5FAC60(this, a2)`; returns `(*(int*)(*(_DWORD*)v2 + 8) >> 31) & **(_DWORD**)v2` (sign-bit select) | the spawn path is a thin wrapper over `sub_5FAC60` when the flag is set — the flag write is the thing to look for |

`SetLife` note: `this + 46` is arithmetic on `__int16*`, i.e. **+0x5C** bytes, not +0x2E. Recorded
because the same expression in a `_DWORD*` body would mean something else.

## L1 how-to that actually worked for functions

The PS3 DWARF has these functions as **declarations** (785,634 definitions exist overall, but none of
the P1 targets), and a declaration carries `DW_AT_MIPS_linkage_name`. Addresses come from the `.map`.
So the L1 leg is two artifacts, both pinned:

1. `index_funcs.tsv` row → DIE → `DW_AT_MIPS_linkage_name`.
2. `scimitar_final.map` → same mangled name → PS3 address + size + demangled name.

Measured rows:

| symbol | mangled (abridged) | PS3 address | size |
|---|---|---|---|
| `scimitar::Entity::SetGlobalMatrixInternal(Matrix44<float> const&, bool)` | `_ZN8scimitar6Entity23SetGlobalMatrixInternal…` | `0x006a5248` | `0x1fc` |
| `scimitar::BaseEntity::SetGlobalMatrixInternal(…)` | `_ZN8scimitar10BaseEntity23SetGlobalMatrixInternal…` | `0x00698654` | `0x6c` |
| `scimitar::EntityBuilder::BuildEntityWithSelector(Entity*&, RowSelector&)` | `_ZN8scimitar13EntityBuilder23BuildEntityWithSelector…` | `0x006aa328` | `0xd8` |
| `scimitar::EntityGroupBuilder::BuildEntityWithSelector(…)` | `_ZN8scimitar18EntityGroupBuilder23…` | `0x006aa400` | `0x38` |
| `CLConflict::…IsEnemyOfThePlayer…::OnExit()` | `_ZN8scimitar10CLConflict75CanDoConflict…6OnExitEv` | `0x01650f60` | `0x30` |
| `scimitar::Entity::GetComponentByType<TriggerComponent>()` | `_ZN8scimitar6Entity18GetComponentByTypeINS_16TriggerComponentEEEPT_v` | — (declaration only) | — |

Note the namespace fact this settles: `BuildEntityWithSelector` belongs to **EntityBuilder /
EntityGroupBuilder**, not to `Entity`. The mod's comment calls `0x1E57790` the "EntityBuilder vtable";
the map says the name is real and the class is a builder.

## L2 verified against the pinned exe — vtable slots

New tool `ops/tools/pe_probe.py` (refuses to read an unpinned exe; D-021). Reading
`vtable 0x1E57790` in `AC4BFSP.exe` (`bc11ad79…`):

| slot | offset | value | mod's claim |
|---|---|---|---|
| 17 | `+0x44` | `0x005FAC00` | confirmed |
| 39 | `+0x9C` | `0x005FD730` | confirmed |

So the PC half of P1-6 is no longer a comment: slot 17 of that vtable **is** `0x5FAC00`.

**Still not `[MAP]`:** PS3 has two builders (`EntityBuilder` 0xd8, `EntityGroupBuilder` 0x38) and the PC
has one function at slot 17 (94 B). Which PS3 symbol it is needs a body-shape comparison (call targets,
vtable slot offsets) — size alone does not decide, and the oracle forbids name-similarity-only matching.
Next step: disassemble `0x006aa328` and `0x006aa400` with capstone and compare the two call shapes
against `5FAC00.c` (vtable `+0x4C` and `+0x40`).

## Still open, with the exact next query

- `index_funcs.tsv` (subprogram index) is being written now; when it lands, grep it for
  `GetComponentByType`, `IsEnemyOfThePlayer`, `PlayerPerceptionMonitor`, `SetGlobalMatrixInternal`,
  `BuildEntityWithSelector`, `SetLife` to get the PS3 side of rows 1, 4, 5, 6, 7.
- P1-2 (owner of `+0x9C`) stays blocked on the ELF (no `Entity` definition) — the PC accessors are
  already in hand; what is missing is a PS3 type whose member table reaches that word.

| # | target | L1 status | next step |
|---|---|---|---|
| 1 | `Entity::GetComponentByType`, container grow path | not yet queried (function index) | use `index_funcs.tsv` once written |
| 2 | `+0x9C` setter/getter | **blocked on ELF** (no Entity definition) | PC decompile of `sub_73B4B0` / `sub_54EC00` |
| 3 | `Faction` get/allies/enemies | `[PS3]` indexes 1/2 | find PC property accessor |
| 4 | `CLConflict::IsEnemyOfThePlayer`, `PlayerPerceptionMonitor` | function index | |
| 5 | `SetGlobalMatrixInternal`, CharacterController filter setter | function index | |
| 6 | `BuildEntityWithSelector` + vtable slots | function index | PC vtable `0x1E57790` slot 17 already in `phase1.cpp:597` |
| 7 | `CSrvNPCHealth::SetLife` | function index | PC address `0x19FB4C0` already in D-009 |
