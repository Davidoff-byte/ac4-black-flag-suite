# MANHUNT-SPAWN-CLOSURE — land-NPC spawn path check + naval hunter-ship identity

Follow-up to `MANHUNT-SPAWN-IDENTITY.md` (NATIVE-P3C-MANHUNT-CLOSURE). STATIC ONLY: no game launch/input, no source/build/frozen-doc edits, no IDB mutation/save, no `define_func` (only `get_bytes`/`disasm`/`decompile`/`find_bytes`/`xrefs_to`/`entity_query`/`lookup_funcs`). Allowed write: this file only.
SP IDB `D:\AC4-RE\ida\AC4BFSP.exe.i64`, session `navalfleet2` (headless, auto-analysis ready, hexrays ready, imagebase `0x400000`). MP not re-queried this pass (prior pass in `MANHUNT-SEAM.md` §7).

## 0. Verdicts

| Question | Verdict |
|---|---|
| Does ANY land-NPC spawn path exist via `SpawnNPCParams`? | **YES — generic engine spawn paths exist** (e.g. `sub_187DB70` → `sub_FCDB00` → `sub_569560`, plus default-fill helpers `sub_11E9D60`, `sub_139CFC0`, `sub_15C9B70`, `sub_1300410`). None is reached from the notoriety/wanted cluster `0x013CE110`; none identifies a bounty-hunter/guard/civilian archetype/role/model. |
| Is there a **land bounty-hunter** spawn path via `SpawnNPCParams`? | **NOT SUPPORTED / UNPROVEN.** The only notoriety-driven hunter spawner (`0x013CE110`) deterministically replaces `SpawnNPCParams` with `SpawnShipParams` before spawning (re-verified in asm). No SP hunter-archetype class/string found (prior + this pass). |
| Native land bounty hunters with full models | **NOT CONFIRMED / UNPROVEN** (contradicted for the proven notoriety path: it spawns a ship request). |
| Native naval wanted/hunter ships | **CONFIRMED static** at spawn-request/param level (`SpawnShipParams` + `SpawnPositionBlobParams` 650/750 + `BlobStrategyParams` + notoriety manager timer/wanted-level gate). **Concrete ship archetype/model id = LEAD ONLY** (downstream 0x40-byte task object / activation path not traced to an archetype id). |
| Silent special-NPC heat decrease | **STAYS BLOCKED / UNPROVEN** (no new evidence; see `MANHUNT-SEAM.md` §4). |

## 1. Tool non-empty proof

- `get_bytes` 64/64 at `0x0270A538`, `0x0270B310`, `0x02721C10`; `decompile` returned bodies for `0x4F3270`, `0x4FB020`, `0x4FEC00`, `0x1B7FC10`, `0x1B7F7C0`, `0x1996740`, `0x1B70370`, `0x1300270`, `0x12DAB00`, `0x1300410`, `0x156EAE0`, `0x187DB70`, `0x1989330`, `0x79DA40`, etc.; `disasm` returned prologue-verified bodies at `0x1826F90`, `0x185F2A0`, `0x13D2620`; `find_bytes` returned exact global/table hits (`58 11 ac 02` 10 hits, `5e 11 ac 02` 8 hits, `20 26 3d 01` → `0x2945C6C`, `e8 a7 6f 02` → `0x185F2AF/0x185F57F`). No mutation tools called.

## 2. All callers of `SpawnNPCParams` ctor `0x189E010` (target 1)

`xrefs_to 0x189E010` = 4 code xrefs (plus class-info references to vt `0x26FD610` and ci `0x02A19260`):

| Xref | Containing code | Behaviour | Spawn? |
|---|---|---|---|
| `0x143917B` | registry create `sub_1439100` case 2 (`type=2, class=2`) | alloc 0xE4 (`sub_A085B0(0xE4)`) → `sub_189E010` | generic factory for domain-2 class-2 `SpawnNPCParams`; only reached when a caller asks for type 2 class 2 or leaves default |
| `0x1826FA0` | unmarked thunk at `0x1826F90` (prologue `55 8B EC 8B 45 08 C7 00 00 00 00 00 8D 48 04 5D E9 ...` → `jmp sub_189E010`) | array/collection element ctor: zero `[eax]`, construct at `eax+4`; siblings `0x1826FB0` (`jmp sub_1121420` = SpawnObjectParams) and `0x1826FD0` (`jmp sub_197B9A0` = SpawnShipParams); no xrefs to `0x1826F90` (template/function-pointer use) | no spawn call itself |
| `0x185F2B3`, `0x185F2CC` | unmarked function at `0x185F2A0` (prologue `53 56 57 8B F1 ... E8 ... C7 06 E8 A7 6F 02`; vtable `0x026FA7E8`) | constructs a container/record with two embedded `SpawnNPCParams` at `esi+0x10` and `esi+0xFC` (plus `sub_A062A0` arrays at `+0xF4/+0x1E0/+0x1E8/+0x1F0/+0x1F8`, `sub_78C550` at `+0x204`, callback struct `off_26FA198` at `+0x21C`); called from `0x1865E67` (vtable entry `0x1865E70` = slot at `+0x0` of `0x26FA7E8`); clone/copy at `0x185F380` (`sub_A38120(off_2A09634, ...)`) | no spawn call itself (data container, likely mission/activity config) |

No direct ctor call reaches the spawn service (`sub_569560` or `dword_2AC1E88` slot `+0x84`). Callers of `dword_2AC1E88` slot `+0x84` and `sub_569560` are enumerated below.

### 2.1 Spawn-request builders that keep/add `SpawnNPCParams` (class 2)

The spawn request list at `+0x2C` is filled via `sub_4FB270(req, class)` (class 2 = `SpawnNPCParams`, `slot0(reg,2,2)` → `0x189E010`) or `sub_4FEE80(req, class, obj)`; `sub_4FED70(req, mode=1..3)` defaults to `sub_4FB270(req,2)` when the list is empty (`!sub_4FA850`).

| Function | Code (decompiled) | Outcome |
|---|---|---|
| `sub_11E9D60(req)` (`0x011E9D60`, 0x54) | `if(!sub_4F33A0(req)) sub_4FED70(req,3); if(!sub_4FA810(req)) sub_4FB170(req,1); if(!sub_4FA850(req)) sub_4FB270(req,2); (*(u16*)(sub_E10E50(req)+56)) |= 1;` | default filler for a request: leaves `SpawnNPCParams` if list was empty/not class 2. Helper only. |
| `sub_139CFC0(this,a2,a3)` (`0x0139CFC0`, 0x52) | stores `*(this+2)=a2`; if a3: `sub_4FED70(req,1); sub_4FB270(req,2); *(sub_4EFD00(req)+20)=0;` | embedded request at `this+3` dwords + explicit `SpawnNPCParams`. Caller not traced. |
| `sub_15C9B70(this,a2)` (`0x015C9B70`, 0x6D) | if a2 changed `sub_6B0570(this+12, this+26)`; if `!sub_4F33A0(req)`: `sub_4FED70(req,3); sub_4FB170(req,1); sub_4FB270(req,2); (*(u16*)(sub_E10E50(req)+56)) &= ~1;` then `sub_4937D0(this+2)`. | embedded request at `this+26` dwords; keeps `SpawnNPCParams`; caller `sub_10462A0` (0x0C thunk). |
| `sub_1300410(this,a2,a3)` (`0x01300410`, 0x126) | alloc `0x60` req `sub_501D70`; `sub_6B0570(req)`; `sub_4FED70(req,2)` (strategy `SphereStrategyParams`, type1 class 1, default `SpawnNPCParams`); sets strategy via `sub_4EFD00(req)` (`+16`/`+12` floats, `+24=1`); `sub_4FB170(req,1)`; `v15 = sub_1300270(a2)`; `sub_4FEE80(req,2,v15)`; then **direct** `(*(vt+132))(dword_2AC1E88, *(this+352), req)` → same spawn dispatch as `0x013CE110`, then `sub_79C6C0(res, this+8,0)`, `*(res+49)=1`, `sub_79B8D0(res)`. | **real spawn path**; list entry is `v15` returned by `sub_1300270(a2)` (built from objects with `sub_4F33A0` class 4/5 = `SpawnInventoryParams`/`SpawnShipParams` unwrap, `sub_4F33C0` → template vtable `+12`), not literally `SpawnNPCParams` although the helper call `sub_4FEE80(2,v15)` names class 2; if `v15` is a SpawnNPCParams-like object this is an NPC path. Caller `sub_1303330` (`0x01303445`). |
| `sub_187DB70(this)` (`0x0187DB70`, 0xDC) | iterates array ptr `[v2+0x70]` count `[v2+0x6C]`; gets request `v4` from `(*(vt+12))(v3,0,0)`; `sub_6B0570(worldCtx, v4)`; if `!sub_4F33A0(v4)` `sub_4FED70(v4,3)`; if `!sub_4FA810(v4)` `sub_4FB170(v4,1)`; if `!sub_4FA850(v4)` `sub_4FB270(v4,2)` → **`SpawnNPCParams`**; `(*(u16*)(sub_E10E50(v4)+56)) |= 1`; **`sub_FCDB00(world, v4, 0, 0)`** → `sub_569560` spawn. | **concrete land-NPC (generic NPC) spawn path keeping `SpawnNPCParams`**; caller thunk `sub_1886A20` (xref from vtable/table slot `0x026FC094`, `find_bytes`/xref). No notoriety linkage found. |
| `sub_156EAE0(this)` (`0x0156EAE0`, 0x328) | per element: alloc req `sub_501D70`; `sub_6B0570(req)`; `sub_4FED70(req,3)`; `sub_4FB170(req,1)`; creates `sub_197B9A0` = **`SpawnShipParams`**; `sub_12FBD20(...)` copies vector; `sub_4FEE80(req,5,shipParams)` (replaces default `SpawnNPCParams`); `sub_FCDB00(world, req,0,0)` → spawn. | **ship spawn** (same replacement pattern as tick). |
| `sub_12DAB00(this)` (`0x012DAB00`, 0x136) | alloc req; `sub_F87FF0(req, this+6136,3)`; `sub_507370(...)`; `sub_4FED70(req,3)`; `sub_4FB170(req,1)`; `v11 = (*(vt+12))(sub_4F33C0(v10),0,0)`; `sub_4FEE80(req,2,v11)`; sets `(*(u16*)(sub_E10E50(req)+56)) |=1`; `sub_FCDB00(world, req,0,0)` → spawn. | spawn path; list entry `v11` (same `sub_4F33C0` object family as `sub_1300410`), not plain `SpawnNPCParams`. Caller `sub_12E1D20` (`0x12E1D20` 8-byte thunk). |

Direct `sub_569560` callers (`xrefs_to 0x569560` = 6): `sub_79B820` (0x0079B820, uses prebuilt request `v1+0x78`, timing fields `v1+0x108..0x118`), `sub_696220` (0x00696220, branch on `*(this+63)==1/2`), `sub_609200` (0x00609200, prebuilt request `v1+0x78`), `sub_FCDB00` (generic wrapper), `0x013CE110` (tick), `sub_1600210` (0x01600210, prebuilt request `this+0x68`). None of them constructs `SpawnNPCParams` explicitly; they consume already-built request objects.

### 2.2 Encoding families for the "list contains SpawnNPCParams" claim

Do not claim "exactly one writer/replacement" from a single path; the request list `+0x2C` (ptr; count u16 at `+0x32`; cap `+0x30`) is written by at least:
1. `sub_4FED70(req, mode)` → `sub_4FB270(req,2)` fallback (modes 1/2/3 when `!sub_4FA850`);
2. `sub_4FEE80(req, class, obj)` with `obj == null` → `sub_4FB270(req,class)`; with non-null: if first list item equals `obj` no-op, else release existing entry, set count 0, addref and append `obj` (`0x4FEEA5..0x4FEEDC`);
3. direct `sub_4FB270(req, 2)` callers (27 xrefs, e.g. `sub_11E9D60`, `sub_139CFC0`, `sub_15C9B70`, `sub_4FED70`, `sub_4FEE80`, and others not enumerated: `0x4FDC04`, `0x12BA96B`, `0x13B1705`, `0x1632525`, `0x16476ED/7ED/8F0`, `0x1682320`, `0x18A964A/6DA`, etc.);
4. direct field writes/copies (`sub_4FECD0` clone copies `+0x2C/0x30/0x32`, `sub_4F3330` dtor releases, `sub_4FEE80` replace branch).
Therefore the only safe statement is per-callsite (e.g. in `0x013CE110`), not a global single-writer claim.

## 3. Naval hunter ship resolution (target 2)

### 3.1 `dword_2AC1158` / `word_2AC115E` runtime table and spawn dispatch

- Globals are zero in the static image; xrefs show 10/8 data refs only from `sub_4F3270`, `sub_4F32B0`, `sub_4FB020`, `sub_4FEC00` (`find_bytes` for write forms `89 ?? 58 11 ac 02` etc. = 0 hits; table is populated by API calls).
- `sub_4F3270(a1,a2)`: finds pair `*pair==a1`, sets `pair[1]=a2` (update).
- `sub_4FB020(a1)`: allocs 8-byte pair `{a1,0}` and appends to `dword_2AC1158` array (`word_2AC115E` count; cap `unk_2AC115C & 0x3FFF`).
- `sub_4FEC00(a1)`: removes pair and releases `pair[1]` via its vtable `(**(vtable))(v,0)` + global free list `dword_2AC40F0+20`.
- `sub_1B7FC10(a1=world)` (vtable slot `+?` of engine, called from `sub_F72C70` at `0x00F72C70`): `sub_4FB020(world)` then allocs 0x20 object via `sub_1B7F7C0(obj, world)` and stores `sub_4F3270(world, obj)` → **table maps world pointer → per-world gameplay/spawn context object**.
- `sub_1B7F7C0(this, world)` (vtable `0x02721C10`): stores `*(this+1)=world`; creates sub-services: `+2 = sub_1996740(world)` (0x88, vt `0x0270B310`, ctor at `0x01996740`), `+3 = sub_F72B50(world)` (0x6C), `+4 = sub_FFEA10(world)` (0x6C), `+5 = sub_138FCD0(world)` (0x6C), `+6 = sub_1BE3A40(world)` (0x94), `+7 = sub_12A9320(world)` (0x9C). Initializes sub-objects if `*(world+2040)+28` etc.
- `sub_F72ED0(this=dword_2AC1E88, a1=world, a2=spawnobj)` (`0x00F72ED0`): `v3 = sub_4F32B0(world)` returns context object; `result = sub_4F33A0(spawnobj)` = classify strategy = 1 for `BlobStrategyParams`; then `(*(vtable+4))(v3, 1)` → `0x01B70370(v3, 1)` returns `*(v3+2)` = **spawner object from `sub_1996740(world)`** (vtable `0x0270B310`); then `sub_5B06B0(spawner, spawnobj)`:
  - `sub_5B06B0` (`0x005B06B0`): `v2 = (*(vtable+0x28))(spawner, spawnobj)` → vtable `0x0270B310` slot `+0x28` = **`0x01989330`**: allocs 0x40-byte object `sub_79DA40(*(spawner+8))` (vtable `0x01E6D77C`; `+8=*(spawner+8)`, `+0xC=0`, `+0x18..0x28=0`, `+0x2C=4`, word `+0x30=1`, `+0x34/+0x38=&dword_4DD5F8C`, `+0x3C=0`) — this is the **per-spawn task/request wrapper**; then `*(v2+0x10)=spawnobj`; `sub_4EDF60(v2)`; returns `v2`.
  - Back in `sub_569560` (`0x00569560`): `sub_79C6C0(v2, edi+0x5C, 0, 0)` sets `*(v2+0x0C)=edi+0x5C`, `*(v2+0x20)=1`, and `sub_79B8D0(v2)` activates (`(*(*v2))(v2)` slot 0; sets `+0x24=1,+0x28=0,+0x2C=0,+0x20=1`; `sub_48A390(v2)`; `vtable+0x0C` object → its vtable `+0x88` with `v2`).
- **Exact ship archetype/model id is produced inside the 0x40-byte task object / activation (`vt 0x01E6D77C`, `sub_79DA40`, `sub_79B8D0` → vtable `+0x0C` object `+0x88`)**; not traced to an archetype/model/hash in this pass → LEAD ONLY. No `ShipArchetype*`/`SHIPTYPE 0x0269113C`/`NavalShip 0x02681290`/`NavalManager 0x01E673F4` reference was reached from the traced functions.
- `sub_1996740` class: not in class-info table by ctor pointer; vtable `0x0270B310` slots `+0x28=0x1989330`, `+0x14=0x1982900` (script/reflection-ish), `+0x40=0x19967C0`, `+0x44=0x19969C0`, `+0x54=0x199D1F0`; deferred class identity (generic world spawner/AI context).

### 3.2 `SpawnShipParams` field layout / ids

- Descriptor: ci `0x02A4A208`, name `0x027094B4` "SpawnShipParams", type `0x423C7BFE`, id `0x8CB9375D`, size `0x98`, getter `0x197B990` → `off_2A4740C`; ctor `0x197B9A0` (vt `0x0270A538`).
- Vtable `0x0270A538` (16 entries read): `+0x00 0x1982A50` (dtor), `+0x08 0x197B980` (`sub_462970`), `+0x0C 0x1982A80` (clone: `sub_A38120(off_2A4740C,a1); sub_45E230`), `+0x14 0x197B990` (ci getter), `+0x1C 0x197B9E0` (budget check: `sub_4FB3F0(sub_504C50()) < dword_275A480+dword_275A484`), `+0x20 0x422EA0`, `+0x28 0x45B5D0`; base `sub_462A80` (vt `0x01E43BB0`) fields `+0x08/+0x1C/+0x30/+0x3C` refs, `+0x18/+0x24/+0x28/+0x48..` zeroed, byte `+0x94` flags, `+0x88` ref.
- Tick populates ship params: `sub_197B9A0` then `sub_12FBD20(shipParams, *(elem+4))` → `this+0x30` vector copy (`if (this+0x30 != src) sub_A09B60(src,4,...)`) from wanted-level array entry `elem = manager[0xA0][ (edi[0xBC]-1)*4 ]`; so ship type/list data comes from per-wanted-level records (vector at entry+4), not directly resolved here.
- CRC/id resolution note: `Hashes.hl` is a packed binary dictionary (not plain hex text); a `py -3.14` grep for `8CB9375D`/other ids found nothing in raw text. Names were read directly from SP class-info descriptors instead; no `BountyHunter*` id surfaced. No new MP query this pass (prior pass: MP has 0 hits for id/hash bytes `4D33BB76`/`0DB0C51F` and no `NotorietyWantedHunter*` strings).

## 4. Notoriety spawner branch + consumer check (target 3)

- `xrefs_to 0x013CE110` = 1 code xref at `0x13D2627`; the caller is a thunk at **`0x13D2620`** (`55 8B EC 8B 4D 08 5D E9 E4 BA FF FF` = `push ebp; mov ebp,esp; mov ecx,[ebp+8]; pop ebp; jmp 0x13CE110`), referenced from table/vtable slot `0x2945C6C` (`find_bytes` `20 26 3d 01`; next thunk at `0x13D2630` referenced from `0x2945C94`).
- Re-verified `0x013CE110` spawn branch (`0x13CE32F..0x13CE47F`): `sub_4FED70(esi,1)` → strategy `BlobStrategyParams` (`+0x24`), type1 `SpawnPositionBlobParams` (`+0x28`), default list `[SpawnNPCParams]`; then `sub_4FB170(esi,4)` (same class), `sub_19C52F0/330` 650/750, and **`sub_4FEE80(esi,5,SpawnShipParams)`** replaces list with `[SpawnShipParams]` (asm `0x4FEEA5..0x4FEEDC` shows non-empty list branch: compare first item, if different release old → count=0 → addref new → append). **No branch keeps `SpawnNPCParams`**; no `SpawnNPCParams` ctor/registry-class-2 request in this function.
- `ModifyNotorietyWantedHunterSpawningRateAction` consumers: descriptor ci `0x028D5D20` / execute `sub_1147EE0` writes manager `+0x178`/`+0x9C` via `sub_1238FB0` (only xref `0x1147EF7`) and timer `+0x260..+0x27C` via `sub_1238FF0` (xrefs only `0x1147F42` and `0x13CE48B`) / `sub_408D70` (xref only `0x13CE496`). No second consumer of the rate/timer fields found; encoding families are class-info/registry, action vtable slot `+0x58` dispatch, direct manager fields, save serializers (`sub_1239080`/`sub_125D030`), and script/mission action data — per-callsite claim only.
- No new SP hunter/land-archetype class/string hits: prior `entity_query strings` regex `witness|inform|silent|stealth|notori|hunter|wanted` (91 hits) showed only `NotorietyWantedHunterSpawnedEvent`, `ModifyNotorietyWantedHunterSpawningRateAction`, `CraftedHunterOutfitDurangoEvent`; `BountyHunter*`/`MetaBountyHunterSpawner`/`ActionWantedSpawnHunters` remain dictionary-only (not SP ids). `sub_12FEB00` is unrelated (xref only from `sub_1302B30`, not in spawn chain).

## 5. Final answer to user "full-model bounty hunters" claim and next static action

- **Land bounty hunters with full models: NOT SUPPORTED by proven SP paths (UNPROVEN).** The notoriety/wanted hunter dispatcher (`0x013CE110` ← thunk `0x13D2620`) builds a **ship** spawn request (`SpawnShipParams` + `SpawnPositionBlobParams` 650/750 + `BlobStrategyParams`) and hands it to the engine spawner (`sub_569560` → `dword_2AC1E88` vt `+0x84` `sub_F72ED0` → world context `sub_1B7F7C0` `+2` spawner `sub_1996740` → `sub_5B06B0` → task object `0x40` vt `0x01E6D77C`).
- **Native naval wanted/hunter ships: CONFIRMED static** at request/param level (committed request type `SpawnShipParams`, ci `0x02A4A208`,id `0x8CB9375D`; timed by `ModifyNotorietyWantedHunterSpawningRateAction` rate × 30000 ms; gated by wanted-level index `[edi+0xBC]` into manager per-level array `[0xA0]/[0xA6]`); **concrete ship archetype/model id remains LEAD ONLY**.
- **Generic land-NPC spawn infrastructure exists** (`SpawnNPCParams` ctor `0x189E010`, paths `sub_187DB70`/`sub_11E9D60`/`sub_15C9B70`/`sub_1300410`), but has no demonstrated notoriety/bounty-hunter hook or hunter archetype; do not conflate with the bounty-hunter claim.
- **Silent special-NPC heat decrease: BLOCKED/UNPROVEN** (unchanged from `MANHUNT-SEAM.md` §4).
- **Next static action** (only if pursuing the ship seam further): decompile vt `0x01E6D77C` slots of the 0x40 task object (`sub_79DA40`) and the `vtable+0x0C → vtable+0x88` activation callee from `sub_79B8D0`; resolve `SpawnShipParams` `+0x30` vector entry format and map to ship archetype/model resource ids; if the goal is land NPCs, search `sub_187DB70`'s class (`vt slot 0x26FC094` → `sub_1886A20`) and `sub_1300270` return class for any mission/notoriety caller and for archetype/role fields before claiming a land-NPC path.
