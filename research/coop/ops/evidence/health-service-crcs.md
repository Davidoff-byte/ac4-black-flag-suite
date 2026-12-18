# Health-service class CRCs — the 13 getters at 0x1370C90–0x1371280

Extracted 2026-11-08 from `C:\Users\Administrator\ac4-decomp\` (pinned `AC4BFSP.exe`
`bc11ad79…5150`). Each getter has the shape:

```c
if (this[0x58]) return this[0x58];            // cached
v = entity_component_array(*(this+3) + 0x70, u16 count at +0x76)
while (sub_A1D0D0(entry) != <CRC>) ...
this[0x58] = found;
```

`sub_A1D0D0` is `__thiscall`, returns the component's class id
(`*(DWORD*)((*(vtbl+20))(this) + 20)`). So each CRC below is *a service type*, and the one the ship
carries is the hull-health service.

| getter VA | CRC |
|---|---|
| `0x1370C90` | 2035017382 |
| `0x1370CE0` | 1673440085 |
| `0x1370D30` | (comparison form differs — not extracted) |
| `0x1370D80` | 862711292 |
| `0x1370DD0` | (not extracted) |
| `0x1370E20` | 1588608236 |
| `0x1370E70` | 1415013698 |
| `0x1370EC0` | 1534791178 |
| `0x1370F10` | (not extracted) |
| `0x1370F60` | 1271254080 |
| `0x1370FB0` | (not extracted) |
| `0x1371000` | 772694365 |
| `0x1371050` | 767172036 |
| `0x13710A0` | (not extracted) |
| `0x13710F0` | (not extracted) |
| **`0x1371140`** | **1475276487 = `CSrvNPCHealth`** (known: `GetService<CSrvNPCHealth>`, receipt `1371140`) |
| `0x1371190` | 1663621392 |
| `0x13711E0` | (not extracted) |
| `0x1371230` | 1799048071 |
| `0x1371280` | 140689636 |
| `0x13712D0` | (not extracted) |

**How to use it:** dump a ship's component class ids with `[Coop] ShipDump=1` (T30, `CaptureShips`), then
match the printed `crc=` values against the table. The ship's hull-health service will be the getter among
`0x1370C90`–`0x1371280` whose CRC appears on a ship but not on a plain NPC.

Known state before this: `*(ship+0x5C)+0x84` (what `fillShipState` still sends as `hullHP`) is a
regenerating repair/physics value, disproved. `0x19FB4C0` is the only int16 + negative-death life setter in
the binary and it is the NPC one, so the ship health service has no sibling setter — it must be found by
class id, not by shape.

Unproven: which CRC is the ship's, and whether the service object is reachable from the ship entity the same
way it is from an NPC (component array at `+0x60`, count `+0x66`).
