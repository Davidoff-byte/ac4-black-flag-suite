# The engine class descriptor: name -> id -> object size (2026-11-08)

This is the structure every previous name-based search was missing. Every class in the image has a
descriptor in `.data` with this layout, verified byte-for-byte on two classes:

```
  +0x00  ptr   -> class name string (in the .rdata name blob)
  +0x04  u32   -> base class id       (crc32 of the base class name)
  +0x08  u32   -> this class id       (crc32 of this class name)
  +0x0C  u32   -> object size in bytes
  ...    flags / code pointers (7FFF7FFF at +0x20 is present in every descriptor seen)
```

## Two verified descriptors

| VA | name ptr | base id | class id | size |
|---|---|---|---|---|
| `0x291AD4C` | `0x026A9C00` = `"NavalHealthBarComponent"` | `0x494006D8` = crc32(`"AbstractHealthBarComponent"`) | `0x5FC84515` = crc32(`"NavalHealthBarComponent"`) | `0x8C` |
| `0x28C1504` | `0x02692CC4` = `"WatercraftAttributes"` | `0xCB0F23F4` = crc32(`"Component"`) | `0x05730419` = 91423769 | `0xC4` |
| `0x2ABB2A4` | (`0x01E7E498`, code) | `0x342886A8` (unnamed base) | `0x795CEEA3` = 2036133539 | `0x8C0` |

`0xCB0F23F4` = crc32(`"Component"`) — so most ship components derive directly from `Component`.

## How the ids were found

`xrefs_to` returns **nothing** for these name strings: the name blob is not a pointer table, and the
ids never appear as immediates in the code that uses them (they are registered at load time). So the
strings were found by raw byte scan of the image for the *descriptor's* dword, and the descriptor then
yields both ids and the size. Tools:

- `ops/tools/find_ptr.py` — raw little-endian dword scan of the whole file, annotated with section/VA.
- `ops/tools/dump_va.py` — dword dump at a VA, annotating any dword that points at a printable string.
- `ops/tools/class_size.py` — id -> (descriptor VA, base id, object size).
- `ops/tools/crc_scan.py` — id -> name by hashing every printable string in the image.

`crc_scan.py` is validated: given the three known ids it resolves
`91423769 -> WatercraftAttributes`, `2036133539 -> ShipPhysicComponent`, `1262645193 -> ShipHealthData`.
The same tool reports that **no string in the image hashes to 3144731556**, the one ship component
that stayed unresolved. Its descriptor (`0x27D79BC`) has base `0xEC658D29` — the same base as
`VisualTargetingComponent` (1364444245) and `VisualBowSplashComponent` (2455389939) — and size `0x78`.

## Object sizes of all 23 live ship components

| id | class | size |
|---|---|---|
| 2036133539 | `ShipPhysicComponent` | **0x8C0 (2240)** |
| 91423769 | `WatercraftAttributes` | 0xC4 (196) |
| 3118473014 | `WatercraftElement` | 0x34 (52) |
| 1804543191 | `SailManager` | 0x2D0 (720) |
| 3780995325 | `NavalTargetingComponent` | 0xA0 (160) |
| 1364444245 | `VisualTargetingComponent` | 0xA0 (160) |
| 2357895581 | `AnimComponent` | 0x210 (528) |
| 870870259 | `AIComponent` | 0xE0 (224) |
| 3893575776 | `SoundComponent` | 0x140 (320) |
| 3669238175 | `SoundBankEntityComponent` | 0x28 (40) |
| 715225515 | `EventListenerComponent` | 0x1C (28) |
| 2918307302 | `TriggerComponent` | 0xB8 (184) |
| 3683139299 | `TriggerEventSenderComponent` | 0x130 (304) |
| 1303865978 | `POIComponent` | 0x20 (32) |
| 476739111 | `DynamicActionBlockPusher` | 0x1C (28) |
| 1139133171 | `BulkFishAvoidanceComponent` | 0x18 (24) |
| 2299661283 | `CustomNavigationComponent` | 0x42C (1068) |
| 3374079800 | `MovingNavMeshComponent` | 0x14 (20) |
| 3417066870 | `NavMeshLinkingComponent` | 0x58 (88) |
| 2455389939 | `VisualBowSplashComponent` | 0x540 (1344) |
| 3195084550 | `DominoComponent` | 0x128 (296) |
| 492202595 | `GameplayCoordinatorComponent` | 0x80 (128) |
| 3144731556 | *(unnamed)* | 0x78 (120) |

Sum per ship: 8,112 bytes. Eight ships: ~65 KB, which is small enough to watch every dword every tick.

## What this corrects

The T32 probe watched `0x100` bytes of `ShipPhysicComponent`, i.e. **11% of the object** — the other
`0x7C0` was never sampled. `WatercraftAttributes` (`0xC4`) *was* fully covered by the `0x100` window
and produced **zero** deltas across the whole session, so it is ruled out as a hull-HP holder.

T33 therefore watches, each tick, every dword of every one of the 23 components of every ship, at
their real sizes, logging at most 3 changes per offset to keep the physics churn from drowning the
damage step.

UNPROVEN: that hull HP lives in `ShipPhysicComponent`. It is the largest component (0x8C0) and the only
one with a known runtime consumer (`sub_1229DD0`), which is why it is first, but the watch covers all 23.
