# entity-identity.md — HandleContainer / ManagedObject / entity lifecycle

**Question:** how does the engine name, create, stream and destroy entities — and is there anything
that makes the *player* entity special (a flag, a player slot, a component set)?

**Answer so far:** entities are `ManagedObject`s resolved through one global registry
(`PTR_DAT_027f27c4` → `FUN_00a38120`). The known `GetObjectID` address is a 4-line thunk; the real
work is in `0x00A200D0`. There is **no `HandleContainer`, `EntityBuilder`, `DuplicationManager` or
`BuildEntityWithSelector` symbol or string in this corpus** — "no evidence found" for all four.

## Key evidence (verbatim)

`FUN_009f0b10` — the real object lookup, `part_00064.c:16348`:

```c
undefined4 FUN_009f0b10(undefined4 param_1)
{
  undefined4 uVar1;
  uVar1 = FUN_00a38120(PTR_DAT_027f27c4,param_1);   // registry lookup: (globalMgr, handle)
  FUN_00a2b630();
  FUN_01426100(uVar1);
  return uVar1;
}
```

`FUN_009f0b50` — the known `GetObjectID` (`part_00064.c:16362`) is a thunk, **not** the worker:

```c
void FUN_009f0b50(void)
{
  undefined4 in_ECX;
  FUN_00a200d0(in_ECX,0,1);
  return;
}
```

`FUN_00734500` — flat array slot write, i.e. the entity/player table is a plain pointer array:

```c
  *(undefined4 *)(in_ECX + param_2 * 4) = param_1;
```

Registry consumers of `FUN_009f0ab0` (`ManagedObject`):

```
FUN_006c7990  part_00032.c:6950  "SaveGame"
FUN_00785bc0  part_00041.c:11051 "MissionHistory"
FUN_00fdc6d0  part_00115.c
FUN_01ba4b10  part_00243.c       (next to "ProgressionCharacterSelector")
```

Because *save*, *mission history* and *progression* all resolve entities through the same
`ManagedObject` path, serialisation is handle-based — a puppet created on both machines with the same
handle would serialise coherently.

## Candidates

| # | Address | Name | File:line | Why | Conf |
|---|---|---|---|---|---|
| 1 | `0x00A200D0` | FUN_00a200d0 | part_00067.c | Real body behind `GetObjectID` (`0x9F0B50` thunk → `(obj,0,1)`) | 3 |
| 2 | `0x009F0AB0` | FUN_009f0ab0 | part_00064.c:16320 | `"ManagedObject"` string; base-class registration | 3 |
| 3 | `0x009F0B10` | FUN_009f0b10 | part_00064.c:16348 | Handle → object via `FUN_00a38120(PTR_DAT_027f27c4, handle)`; the canonical resolver | 3 |
| 4 | `0x00A38120` | FUN_00a38120 | part_00067.c:14768 | The registry/hash-map lookup itself (6035 call sites, 2 callees) | 3 |
| 5 | `0x009F0B50` | FUN_009f0b50 | part_00064.c:16362 | Known `GetObjectID`; 2-line thunk — useful as an anchor, useless as a RE target | 3 |
| 6 | `0x009F0B60` | FUN_009f0b60 | part_00064.c:16374 | Immediate neighbour of `GetObjectID` — next object accessor in the vtable block | 2 |
| 7 | `0x01426100` | FUN_01426100 | part_00163.c:7075 | Callee of the resolver, 1667 callers, 0 callees — post-lookup fixup / refcount | 2 |
| 8 | `0x00A2B630` | FUN_00a2b630 | part_00067.c:3994 | Called inside the resolver between lookup and fixup | 2 |
| 9 | `0x00734500` | FUN_00734500 | part_00037.c:14382 | `*(ecx+idx*4)=ptr` — flat entity/player slot table (`RegisterPlayer`-shaped) | 2 |
| 10 | `0x018317F0` | FUN_018317f0 | part_00207.c | Sole caller of `0x734500` | 2 |
| 11 | `0x00527270` | FUN_00527270 | part_00013.c:12442 | `"::Data::Entity::Init"` + `"::Data::Entity::%s"` — entity class registration/init | 3 |
| 12 | `0x005131F0` | FUN_005131f0 | part_00012.c:10449 | `"::Data::Entity"` — base entity data class | 3 |
| 13 | `0x00670D80` | FUN_00670d80 | part_00028.c:16511 | `"::Data::Entity::ActionComponent"` — entity↔action component binding | 3 |
| 14 | `0x006C7990` | FUN_006c7990 | part_00032.c:6950 | `"SaveGame"` string and a caller of `ManagedObject` — entity serialisation | 3 |
| 15 | `0x006C7AB0` | FUN_006c7ab0 | part_00032.c:6983 | `"SaveGameDataObject"` — the data-object wrapper for saves | 3 |
| 16 | `0x00785BC0` | FUN_00785bc0 | part_00041.c:11051 | `"MissionHistory"`; calls `ManagedObject` — proof missions walk entities by handle | 3 |
| 17 | `0x00663590` | FUN_00663590 | part_00028.c:5839 | `"Ai::SpawningManagerUpdate"` / `SpawningManagerUpdate1/2` — AI spawn pipeline | 3 |
| 18 | `0x0072A160` | FUN_0072a160 | part_00037.c:5970 | Validates every entity in a trigger zone by index (`"Entity at index %d is invalid: %s"`) — a ready-made entity enumerator | 3 |
| 19 | `0x015D3DB0` | FUN_015d3db0 | part_00181.c:11104 | `"SceneSpawnerID=0x%08llX"` — scene spawner identity format | 2 |
| 20 | `0x016001B0` | FUN_016001b0 | part_00183.c:17920 | `"SceneSpawnerID_0x%llX_InEntityID_0x%08llX"` — spawner↔entity pairing (deterministic IDs!) | 3 |
| 21 | `0x0051AF60` | FUN_0051af60 | part_00013.c:4328 | `"Invalid Domino Entity %s. Entity must either be INSIDE …"` — Domino entity validation | 3 |
| 22 | `0x009B35D0` | FUN_009b35d0 | part_00062.c:2198 | `"CreateOrUpdateEntityOperation"` — UbiServices cloud entity op | 2 |
| 23 | `0x009B4C70` | FUN_009b4c70 | part_00062.c:3503 | `"CreateEntityOperation"` | 2 |
| 24 | `0x009B4E40` | FUN_009b4e40 | part_00062.c:3599 | `"UpdateEntityOperation"` | 2 |
| 25 | `0x009CD920` | FUN_009cd920 | part_00063.c:5811 | `"EntityReturnValue"` — service-layer entity handle | 1 |
| 26 | `0x009D4FA0` | FUN_009d4fa0 | part_00063.c:11947 | `"SearchEntityReturnValue"` | 1 |
| 27 | `0x009D67E0` | FUN_009d67e0 | part_00063.c:13119 | `"NS_UBISERVICES::List<NS_UBISERVICES::Entity>"` | 1 |
| 28 | `0x01BA4B10` | FUN_01ba4b10 | part_00243.c | Caller of `ManagedObject`, adjacent to `"ProgressionCharacterSelector"` | 2 |
| 29 | `0x01BA4BB0` | FUN_01ba4bb0 | part_00243.c:12957 | `"ProgressionCharacterSelector"` — the one string that selects *which character* an entity is | 3 |
| 30 | `0x00FDC6D0` | FUN_00fdc6d0 | part_00115.c | Caller of `ManagedObject` in the present-day/Animus block | 1 |
| 31 | `0x008AD750` | FUN_008ad750 | part_00052.c:9804 | `"::Graphic::GraphicWorld::Entity::Components"` — render-side component list | 3 |
| 32 | `0x008AF3E0` | FUN_008af3e0 | part_00052.c:11193 | `"::Graphic::GraphicWorld::Entity"` — render entity; a puppet needs one of these too | 3 |
| 33 | `0x016D5460` | FUN_016d5460 | part_00192.c:13841 | `"can only spawn items in one of the CrowdLife inventory slots"` — crowd spawning rules | 2 |

## Queries used

```powershell
gamedb sql -r . --json --sql "SELECT f.id,f.name,f.file_id,p.path,f.start_line,f.end_line,f.sym_id \
  FROM functions f JOIN files p ON p.id=f.file_id \
  WHERE f.name IN ('FUN_009f0b50','FUN_009f0b10','FUN_009f0ab0')"
-- -> 0x9F0B50 part_00064.c:16362-16369 ; 0x9F0B10 :16348-16357 ; 0x9F0AB0 :16320

gamedb sql -r . --json --sql "SELECT substr(s.text,1,58) t,f.name fn,f.start_line ln,p.path \
  FROM strings s JOIN functions f ON f.file_id=s.file_id AND s.line BETWEEN f.start_line AND f.end_line \
  JOIN files p ON p.id=s.file_id \
  WHERE s.text LIKE '%Entity%' OR s.text LIKE '%ManagedObject%' OR s.text LIKE '%Duplication%' \
     OR s.text LIKE '%HandleContainer%' LIMIT 35"

gamedb sql -r . --json --sql "SELECT sd.name dst,sf.name src,count(*) c FROM edges e \
  JOIN symbols sd ON sd.id=e.dst_id JOIN symbols sf ON sf.id=e.src_id \
  WHERE sd.name IN ('FUN_009f0ab0','FUN_009f0b10') GROUP BY e.dst_id,e.src_id"
-- -> FUN_009f0ab0 <- FUN_006c7990, FUN_00785bc0, FUN_00fdc6d0, FUN_01ba4b10
-- -> FUN_009f0b10 <- FUN_0041ace0, FUN_0041af50, FUN_0041c620, FUN_0041d5c0, FUN_00420ea0, FUN_00428120
```

## Evidence gaps (stated, not guessed)

- `HandleContainer`, `DuplicationManager`, `EntityBuilder`, `BuildEntityWithSelector` — **no strings,
  no named functions**. The 881 non-`FUN_` symbols are almost entirely CRT/Win32/UPlay imports
  (`gamedb sql ... WHERE kind='method'` shows one kind only), so component-class names are absent
  from the symbol table by construction.
- No string distinguishes player from NPC entity. The distinguishing signal will have to be found
  structurally (which entity the pad manager's `+0x1d9` slot is bound to, or which handle
  `CameraManager`/`FocusCameraManager` follows), not by name.
