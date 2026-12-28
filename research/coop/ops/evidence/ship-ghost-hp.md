# Ghost ship hull HP — what the synthetic-peer test established (2026-11-08)

## What worked

- The synthetic peer (PROTO 10, `--ship-hp 7777`) is accepted: `decode_failures=0`, `max_seq_gap=0`,
  and the mod auto-spawned a ghost: `[ShipSync] auto-spawned ghost ship 336CE370`.
- The ghost **does** yield a GcLShip: the apply path logged `gcL=437F4470`, and reading that object
  showed the correct vtable `0x026A34E8` at its head.

## What failed, and why

`[ShipHPSync] want=7777.0 applied=-1.0 ghost=336CE370 gcL=437F4470` repeated — the apply never took.
So `WriteShipHullHP` returned false on every attempt. Inspection of the object at `0x437F4470`:

| field | value |
|---|---|
| vtable (`+0x00`) | `0x026A34E8` (GcLShip — correct) |
| `+0xB4` (max) | **1000** |
| `+0xD0` (current) | **50** |
| `+0x570` | 0 |
| `+0x0A4` | 0 |
| `+0x5D0` | `0x04DD5F8C` (a static default) |

The values are the duplicate's own (50/1000), not the player's 12000 — so a duplicated ship carries an
independent little hull pool.

**Root cause of the failed write:** the setter `sub_1225A10` dereferences `this+1092` and then
`v10+0x58`, and re-enters `sub_1220B60` (which reads the `+0x578` threshold object). On a *duplicated*
GcLShip those sub-objects are not initialised, so the call raises and the `__except` swallows it. The
setter is correct for real ships — the F9/F10 harness proves that — and wrong for a duplicate.

**Fix applied:** the ghost path now uses `WriteShipHullHPRaw` (a direct store to `+0xD0`, guarded by
`readable`), while the harness keeps using the setter so clamps / invulnerability / the zero-health
event still behave.

**Confirmed 2026-11-08 (build `f362cbb1`).** With the peer sending 7777, the diagnostic logged
`gcL=4381BDA0` exactly once (it logs only while the value has not taken), and a targeted memory scan of
the live process found:

```
MATCH: object 0x4381BDA0  field 0x4381BE70 = 7777.0     (vtable 0x26A34E8)
```

That is the ghost's own GcLShip, carrying the peer's value at the predicted offset. A control scan for
12000 finds the player's GcLShip instead, so the two objects are distinct and nothing leaked between
them. End-to-end plumbing therefore works: wire -> `g_ghostSyncHP` -> raw write -> `ghost+GcLShip+0xD0`.

## Second finding: the synthetic peer is the wrong instrument for this path

Observed in game while the peer ran:

- a **hooded Edward** appears for a split second, then vanishes;
- the **Jackdaw icon on the minimap freaks out**.

Both are the *puppet* path, not the hull path. A synthetic peer sends `pos=(0,0,0)` with no real body
behind it, so the mod spawns a puppet and then culls it under its staleness/validity rules. And the
ghost is spawned by **duplicating the local ship entity**, so the map briefly holds two objects that
both claim to be the player's ship, one of which is being teleported to the peer's coordinates each
frame.

Consequence: a synthetic peer can prove the *wire* and the *ghost object exists*, but it cannot
validate a co-op-visible result. Anything about how the peer's ship looks, moves or reads on screen
needs a real second machine (D-01), which is already the recorded gate.

## Honest status of hull HP on the ghost

- The value now reaches the ghost object (pending the raw-write confirmation).
- **Nothing consumes it.** There is no health bar for a ghost ship, and the duplicate is render-only.
  So hull-on-ghost is a data pipe with no display, and should be described as plumbing, not a feature.
- The gap the user actually sees is **ship identity**: the ghost wears the local Jackdaw's model
  because it is a duplicate of the local entity. Syncing which ship class the peer sails is a separate
  piece of work and is the thing that would make a ghost look like a *different* ship.
