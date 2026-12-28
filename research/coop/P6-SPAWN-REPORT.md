# P6 — reliable free-roam spawner → Ah Tabai (Havana dock) — 2026-10-10

Built from the **pristine** forge only (`…\DataPC_Havana.forge.pristine`, 768,344,064 B,
unchanged). The **live** `DataPC_Havana.forge` and the pristine were **not** written (live mtime
still `16:24:58`). The game was **not** run.

Outputs:

| file | size | bind |
|---|---|---|
| `D:\bf4_mod\DataPC_Havana_modP6.forge`  | **770,228,311 B** | Ah Tabai `0x062EA6444C` |
| `D:\bf4_mod\DataPC_Havana_modP6b.forge` | **770,228,329 B** | Duncan Walpole `0x0751BAB7D4` |

Tools (new this session, in `bf-coop\tools\`):
`scan_spawners.py` (READ-ONLY SpawningSpecification scan of a whole forge),
`analyze_spawn_scan.py` (rank the scan by the player's load point),
`probe_p6.py` (READ-ONLY target/offset probe),
`make_hv_spawnp6.py` (the builder + verifier).

---

## 1. The scan — SpawningSpecification (`0xFC668456`) across Havana

`python scan_spawners.py --all` over `DataPC_Havana.forge.pristine`:

```
datablocks scanned=1372   spawner hosts=1573   distinct cells=211
```

Every host is an `Entity` (`0x0984415E`) whose payload embeds a `SpawningSpecification`
(`0xFC668456`) → `SpawnNPCParams` (`0x94D05600`) → `DynamicReference` (`0x9F1640AF`) — the
"which NPC" slot. In **all** 1573 hosts that character DR is serialized **NULL**
(`af 40 16 9f 03 00…`); the actual character is chosen at runtime by the sibling
`ProgressionCharacterSelector` (`0x9F1F876B`). That is the same situation as the P5 courier:
filling the DR is the only lever we have (and the loader *does* read it — Frida `0x237F70`).

### What kind of spawner is each host? (gate = the coordinator/class set)

Frequency of the identifying `GcL*` (gameplay-coordinator) class on the host:

| count | coordinator | meaning |
|---:|---|---|
| 480 | `GcLMilitaryTrap` | Spanish military (free-roam guards/patrols) |
| 392 | `GcLMTPatrol` | patrol sub-mode of the above |
| 132 | `GcLComplexCrowdLife` | ambient crowd-life stations |
| 56  | `GcLMTGuardPost` | fixed guard posts |
| 33  | `GcLObjectCarrier` | dock/worker carrying a crate/barrel (free-roam) |
| 32  | `GclMTBlockingGuards` | blocking guards |
| 30  | `GcLGroupManipulation` | courtesan group (mission `GEN_GM_*`) |
| 1   | `GcLBourgeois` | **the P5 courier — a one-off city *event*** |
| … | `GcLFollow/Tail/Escort/Entice/Chase` | mission coordinators |

Host name families (top): `CIT_CWL_*` 201, `GEN_CWL_*` 196, `GEN_SimpleSpawner_*` 105
(**animals**: cat/dog/goat/chicken/pig), `HAV_Patrol-Spanish-Spawn_*` 103,
`Ingredient-Patrol-Spanish-Spawn_*` 102 (crafting **missions**), `GEN_RoofCat_*` 74,
`CWL_SSC_*` 74, `SQ02_M50_*` 65, `SQ12_M30_*` 60, `HAV_CWL_*` 46, `GEN_ObjectCarrier_*` 33,
`SQ02_M20_*` 28, `HAV_BlockingGuard-Spanish-Spawn_*` 26, `AVT02_M30/M40_*` 44, `ASC_HAV*` 20.

**Verdict: Havana is NOT mission/event-gated.** There are ~700 ambient free-roam NPC spawners
(crowd-life stations, dock workers, Spanish guards/patrols). `DataPC_CaribbeanSea.forge` was not
needed.

Full table (1573 hosts) dumped to `D:\bf4_mod\_spawner_scan.txt`; the dock neighbourhood to
`D:\bf4_mod\_spawner_near_dock.txt`. Every host in the table shows `refs=NULL`.

### Hosts at the player's Havana load position

Player load transform (from the running game, `P3b-SPAWN-REPORT.md`):
`pos=(104.5, −74.2, 2.2)`, i.e. the **Havana dock**. The two nearest *entity* cells are
`Cell00435_DataBlock` (its records sit at x≈97–105, y≈−67…−80 → **contains the load point**) and
`Cell00434_DataBlock` (x≈65–104). `Cell01364_DataBlock` is the terrain/landmark cell (proven to
load — the Frida DR hook caught our P5 courier binding) but holds only 2 spawners: the
**event-gated** `GEN_CityEvent_Courier_001` and the naval `NAV_UNI_SCH_AFleet_TheRevenge_001`.

Hosts within ~60 m of (103,−74) (excerpt; full list in `_spawner_near_dock.txt`):

| cell | d | host | family/gate | char DR |
|---|---:|---|---|---|
| 00435 | 3.9 | `GEN_SimpleSpawner_Cat_019` | animal | NULL |
| 00435 | 4.1 | `GEN_CWL_SOC_ACGA_Sailor_smoking_pipe_standing_001` | crowd-life (ambient) | NULL |
| 00435 | 4.4 | `GEN_ObjectCarrier_Barrel_005` | **GcLObjectCarrier** (dock worker) | NULL |
| 00434 | 4.4 | `GEN_ObjectCarrier_Barrel_005` | **GcLObjectCarrier** (dock worker) | NULL |
| 00434 | 6.0 | `GEN_ObjectCarrier_Crate_Generic_001` | **GcLObjectCarrier** (dock worker) | NULL |
| 00435 | 6.0 | `GEN_CWL_SOC_ACGA_man_fishing_standing_009` | crowd-life (ambient) | NULL |
| 00435 | 6.3 | `GEN_CWL_SOC_ACGA_Smuggler…working_on_crate_001` | crowd-life (ambient) | NULL |
| 00435 | 5.9 | `GEN_CWL_ACGA_sitdock_006` | crowd-life (ambient) | NULL |
| 00433–00464 | 47–88 | `HAV_Patrol/BlockingGuard/Ingredient-Patrol-Spanish-Spawn_*` | GcLMTPatrol | NULL |

(Near-dock **mission** cells — `DataBlock_SQ02M10_Havana_Body`, `…SQ02M20…`,
`…ASC08…`, `…AVT2_M40…` — were excluded; their spawners are mission-only.)

---

## 2. Chosen hosts and why

The P5 host failed because it is a *`GcLBourgeois` city-event* courier (never fires in free roam).
I picked **ambient dock spawners that sit in the player's own cell** (guaranteed streamed when the
player stands there) and that exist during ordinary free roam. Five hosts in two cells, covering
**both** structural families:

| # | cell | host | why |
|---|---|---|---|
| 1 | 00435 | `GEN_ObjectCarrier_Crate_Generic_001` | **GcL-object-carrier** — *same component layout as the proven-read courier* (`GameplayCoordinatorComponent`+`GameplayCoordinator`+`GcL*`+`SpawningSpecification`+`SpawnNPCParams`). An ambient dock worker (carries a crate). |
| 2 | 00434 | `GEN_ObjectCarrier_Crate_Generic_001` | same id, second cell copy — whichever cell materialises, it is edited |
| 3 | 00434 | `GEN_ObjectCarrier_Barrel_005` | second GcL worker |
| 4 | 00435 | `GEN_CWL_SOC_ACGA_Sailor_smoking_pipe_standing_001` | ambient **dock-worker/sailor** crowd-life station (`CrowdLifeCustomActionStation`+`CrowdLifeLoopMode`), 4 m from the load point |
| 5 | 00435 | `GEN_CWL_SOC_ACGA_man_fishing_standing_009` | ambient dock fisherman crowd-life station |

All five: `Entity` class, NULL character DR, and **present in their cell's 10-byte membership
list** (so the loader materialises them by key — no fabricated ids). No mission/event host used.

Spawn **positions were left unchanged**: the hosts are already on the dock (their record transforms
are (103.1,−68.0,2.3), (102.9,−78.4,2.4), (103.0,−69.8,2.3), (97.1,−75.4,2.4)) and their
`SpawnPositionBlobParams` are host-relative/empty `(0,0,0)`, so there is no unambiguous absolute
position to write; moving them risked misplacing the NPC (this is why P5's absolute move is not
repeated here).

---

## 3. Exact edits (fixed offset, same length, no new ids)

The character `DynamicReference` core is `class hash(4) + 19-byte payload = 23 bytes`; it is
serialized NULL and is filled in place — **primary at DR+6, packed duplicate at DR+15**, same
value. Only those 23 bytes change in each record (asserted by the builder).

| cell / record (id) | payload offset of the DR | before (23 B) | after (Ah Tabai, 23 B) |
|---|---|---|---|
| 00435 / `GEN_ObjectCarrier_Crate_Generic_001` (`0xA293DA84A`) | `+0x105` | `af40169f 03 00×18` | `af40169f 0103 4c44a62e06000000 00 4c44a62e06000000` |
| 00435 / `GEN_CWL_SOC_ACGA_Sailor_smoking_pipe_standing_001` (`0xB87D5B6D4`) | `+0x113` | `af40169f 03 00×18` | same filled form |
| 00435 / `GEN_CWL_SOC_ACGA_man_fishing_standing_009` (`0xB79977F16`) | `+0x113` | `af40169f 03 00×18` | same filled form |
| 00434 / `GEN_ObjectCarrier_Crate_Generic_001` (`0xA293DA84A`) | `+0x105` | `af40169f 03 00×18` | same filled form |
| 00434 / `GEN_ObjectCarrier_Barrel_005` (`0xB79977ED6`) | `+0x105` | `af40169f 03 00×18` | same filled form |

`0x062EA6444C` LE = `4c 44 a6 2e 06 00 00 00`; resolves to
`DataPC_extra_chr\CHR_U_AhTabai\CHR_U_AhTabai.EntityBuilder`.
(P6b is identical with `0x0751BAB7D4` LE = `d4 b7 ba 51 07 00 00 00` →
`…\CHR_U_Duncan_Walpole.EntityBuilder`.)

Membership lists are untouched; record and container sizes are unchanged; the repack is
append-at-EOF + TOC repoint (Adler-32 init 0), exactly the proven codec.

---

## 4. Verification (self-check, fresh re-parse)

```
== bind == 0x62EA6444C -> DataPC_extra_chr\CHR_U_AhTabai\CHR_U_AhTabai.EntityBuilder
[Cell00434_DataBlock] resources=303 memberCount=95   blob 735997 B
[Cell00435_DataBlock] resources=212 memberCount=44   blob 1148250 B
== repack == Cell00434 @0x2DCC0000 size=735997 ; Cell00435 @0x2DD73AFD size=1148250
== wrote D:\bf4_mod\DataPC_Havana_modP6.forge size=770228311 ==
  Cell00434 blob-match=True  DR prim=0x62EA6444C dup=0x62EA6444C OK (x2 records)
  Cell00435 blob-match=True  DR prim=0x62EA6444C dup=0x62EA6444C OK (x3 records)
  pristine untouched size=768344064
RESULT: ALL CHECKS PASS
```

Independent TOC diff vs pristine (by entry index):

```
pristine entries=4484   P6 entries=4484   P6b entries=4484
P6  changed entries=2  -> idx2585 Cell00434_DataBlock 0x1e2933f9/736168 -> 0x2dcc0000/735997
                           idx2590 Cell00435_DataBlock 0x1e362b01/1148814 -> 0x2dd73afd/1148250
P6b changed entries=2  -> (same two cells; sizes 736018 / 1148247)
```

i.e. exactly the two edited cells were appended+repointed; every other entry is byte-for-byte at
its pristine offset/size.

---

## 5. How / when it appears in game (NOT tested — the game was not run)

Back up the live forge (`copy DataPC_Havana.forge DataPC_Havana.forge.bak`), then copy
`DataPC_Havana_modP6.forge` over `DataPC_Havana.forge` and load the Havana save (the live forge
currently holds **P5c** — restore from `.pristine` or overwrite with P6 to undo).

- **Where:** the Havana dock, within ~2–6 m of the player's load feet (104.5, −74.2, 2.2) —
  the same spots the ambient sailors/fishermen/dock workers occupy.
- **When:** as soon as the dock cells (`Cell00435`/`Cell00434`) stream in during **ordinary
  free roam** — no mission, no city event, no player action required. These are ambient stations
  that exist continuously, unlike the P5 courier.
- **What to expect:** if the spawner honours `SpawnNPCParams→DynamicReference` (the loader *is*
  proven to read it), Ah Tabai spawns **at each host** — standing/smoking/fishing/mid-carry-loop
  per the station. If the crowd-life `ProgressionCharacterSelector` overrides the DR, the
  `GcLObjectCarrier` (dock-worker) hosts are the fallback bet, since that family is structurally
  identical to the courier whose binding the loader demonstrably read. `P6b` is the identical
  experiment binding **Duncan Walpole** instead.

### Open risk / honest caveat
`Cell00435`/`Cell00434` are the player's *entity* cells (their records bracket the load point and
their member keys are the ones the loader would materialise), but I could not re-run Frida this
session to log exactly which cell keys a dock load produces — so "the cell is streamed" is inferred
from geometry + membership, not captured live. If neither dock cell materialises on load, the
next cheap step is a Frida MASS-key capture of the dock load and a reroute to whichever cell's
keys actually appear (the scan data + `make_hv_spawnp6.py --targets` make that a one-line change).
