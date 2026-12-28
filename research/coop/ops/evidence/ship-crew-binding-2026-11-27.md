# Enemy ships + crew on ships — where it breaks, 2026-11-27 (two-instance live)

Source run: host PID 14980 / guest PID 9832, both `[Build] asi=6eab6ac38bf410876eaf34f21cd49af923d19d9e484ffd5e6b4b86247cce4c4f commit=9bccee3`.
Logs: `<install>\phase1_log_14980.txt`, `phase1_log_9832.txt`. Ini: `ShipSync=1 ShipClassBind=2 SpawnKeyBind=1 ShipMirror=0 ShipGhost=1 ShipRelevanceRadiusM=1000`.
Change under test below is **newer than the run** (asi `5e8dc303a5ebf3d3404f5e1882978059013b903de977ca70a01f14f15e6d01a2`) — nothing below the "Change" heading was observed live.

## What works (measured)

* Ships: the guest binds host ship records to its own AI hulls by class and drives them (`ShipClassBind mode=2`, `err mean` 0.6–1.4 m in steady windows). 35 distinct host ids bound over the session.
* Guards with a static anchor: host `keyed=12`, unkeyed=0 (host `[KeyBind]` line), i.e. the whole 12-guard set is published.

## What does not work (measured)

```
host : [KeyBind] reqKeys=612 entKeys=53 entNoKey=208 | host guards keyed=12 crew=40 unkeyed=0 published=52
guest: [KeyBind] reqKeys=262 entKeys=45 entNoKey=132 | host guards keyed=0 crew=0 unkeyed=0 published=0 | guestReceived=52 crewResolved=0 crewNoShip=26537
guest: [KeyBind] crew miss hostShip=F000CEB1 q=01DE0836 boundGuestShip=00000000 guestSpawnsOnIt=0
```

All 52 records arrive; **every one of the 40 crew keys fails**, and the first 40 miss lines name exactly two host ships: `F000CEB1`, `F002BB22`.

Both are real ships on the host: `[Tune] ship=00000000F000CEB1 …` and `[CoordE] obj=00000000F000CEB1 vt=026A34E8 ent=3A6C0960 logic=3A23F1F0`.

## Root cause chain (each step is a log line or a code line)

1. `SpawnEntityOfKey` (spawn_census.cpp:731-750) resolves a crew key only when the guest owns an entity with `kind 4|2`, `avt == 0x01E4A128`, the **same** `CrewQ(loc)`, **and** `Phase1_ScbHostOf(e.anc) == shipLo`.
2. `Phase1_ScbHostOf` (phase1.cpp:5520) scans the ShipClassBind table. `boundGuestShip=00000000` means the host ship named in the key is not in that table.
3. The table is `s_scb[64]` (phase1.cpp:5512), one entry per bound host ship, 10 s TTL, **at most one host ship per local hull** (`phase1.cpp:5541-5542`: a hull already used by another host record is `taken` and skipped).
4. `ShipClassBindFor` picks the nearest **free** hull of the same class (phase1.cpp:5537-5547) and binds it; if every hull of that class is taken it increments `noLocalOfClass` and returns nothing. **A binding is never preempted** while its hull stays in the naval list (`lastMs` is refreshed on every success, phase1.cpp:5532).

Measured over 197 five-second summary windows:

| | typical | sum | max |
|---|---|---|---|
| `hostRecs` | 204 | — | — |
| `noLocalOfClass` | 0–102 | 2881 | 180 |
| `noClass` | 0–50 | 922 | 50 |
| `localAI` (guest AI hulls) | 7–9 | — | **9** |
| `table` (bound host ships) | 2–9 | — | **9** |

The guest has **≤9 hulls**; the host sends **10–20 records** per window. So the first ≤9 host ships bind and every later ship is dropped for the life of the binding — 2881 recorded drops. `F000CEB1`/`F002BB22` are among the dropped; neither is in the 35 ids the guest ever bound.

### Second, independent defect: `noClass`

922 records arrived with `arch == 0`, including whole windows where **all 20** records were classless (`hostRecs=20 bound=0 noClass=20`). The host sets `es.arch = ReadShipClass(ent)` (`phase1.cpp:4971`), which returns 0 when `entity+0x9C` fails `(f&7)==3 && (f&0x1F8)==0xE8` (`ship-type-entity-field.md` §4, `sub_11AA850` body). That document listed "whether every ship entity carries subtype 0xE8" as **UNPROVEN #4**; this run is the first live instance of it failing. Not yet attributed to a ship category (a `+0x9C` probe per record is needed) — **UNVERIFIED**.

## Change (not yet run)

`[Coop] ShipClassBindSteal`, default **0**, `src/phase1.cpp`, re-read once a second like the mode.

When no free hull of the record's class exists, take the hull whose current host ship is **furthest from the peer** and give it to the new ship — but only when the new ship is ≥25 m closer (hysteresis, so two nearby hulls cannot swap every frame). Only hulls bound to a record of the **same class** are eligible, so class fidelity is unchanged. The evicted host ship loses its hull and reverts to the 10 s TTL/nearest-free path if it returns.

Counters: `stolen` added to the `[ShipClassBind]` summary; one `[ShipClassBind] steal host=… cls=… -> local ship … (peer dist A -> B m)` line per steal.

## PASS / FAIL bar (written before the run)

With `ShipClassBind=2 ShipClassBindSteal=1 SpawnKeyBind=1`, one two-instance run:

* **PASS** — `stolen > 0` in the summary; **and** the host ids in the table are a subset of the host ships nearer than 1000 m to the peer; **and** `crewResolved > 0` for at least one crew-carrying ship, i.e. `crewNoShip` stops growing.
* **FAIL** — `stolen` stays 0 while `noLocalOfClass > 0` (preemption never fires); or steals fire but `crewResolved` stays 0, which would move the blocker from the ship binding to the crew **offsets** — the existing `guestSpawnsOnIt=N: …` diagnostic then prints the guest's own `CrewQ`/kind list on the bound hull to compare with `q`.

**Control**: `ShipClassBindSteal=0` must reproduce today's numbers exactly (no `steal` lines, same `noLocalOfClass`, `crewResolved=0`). The flag is the only difference between the two arms.

## Nothing in this path spawns a ship

Asked and checked. In this configuration **no enemy ship is created by the mod on either machine**:

* `ShipClassBind` (phase1.cpp:5524-5560) only ever returns an `Entity*` taken from `GetShipEntity(mgr, s)` — the guest's **own** naval manager list — and writes that hull's transform. No construction, no `World::AddEntity`. It repoints the guest's existing AI ships; it cannot add one.
* `ShipMirror` is the only path that constructs ships (`MirrorApply` → `MirrorPickSource` → `DuplicateShip` → `[ShipMirror] created proxy=…`, phase1.cpp:5381-5394). It is gated on `ShipMirrorEnabled()`, and the ini has `ShipMirror=0`.
* The one ship the mod **does** create here is the peer's own ship ghost (`ShipGhost=1`): `ConstructGhostBody` + `World::AddEntity` (phase1.cpp:4046, 4065).

Log proof (both pids):

```
[ShipMirror] instantiate route: dup=…        × 4 (host) / × 2 (guest)   <- the ghost, not a proxy
[ShipSync] auto-spawned ghost ship …         × 4 / × 2
shipmirror-create                            0 occurrences in both logs
[ShipSpawn] / [ShipCtor] / DuplicateShip     0 occurrences in both logs
```

So the guest's enemy fleet is **the guest's own game's fleet, teleported to the host's ship positions** — hence the class/position mismatch and the ≤9 ceiling. Real spawning is only `ShipMirror=1` (clones; carries the fast-travel UAF and the sail-visual limitation) or the `ShipSpawnFire` request probe (default 0; `ship_spawn_probe.cpp:230` records one route that crashed both copies).

## Unverified

1. The change has **not been run** in the game. All numbers above come from build `6eab6ac3…` (commit `9bccee3`).
2. The game has not been asked whether the steal heuristic keeps the visible fleet stable (hull pop when a steal moves a hull between two ships >25 m apart).
3. `noClass` attribution: ghost ship / a real classless hull / a post-load transient — undecided.
4. Whether the guest's crew on a bound hull sits at the host's offsets. `guestSpawnsOnIt` is 0 today only because no hull was bound; it becomes answerable the moment a crew ship binds.
5. `k_crewNoShip` counts failed `SpawnEntityOfKey` calls, not distinct keys, so 26537 is an attempt count, not a key count.
