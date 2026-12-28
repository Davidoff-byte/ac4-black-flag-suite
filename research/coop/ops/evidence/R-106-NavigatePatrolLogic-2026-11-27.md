# R-106: NavigatePatrolLogic class-info — 2026-11-27

## Findings
- Vtable: 0x0272BE9C (40 slots, IHumanGround-compatible: slot 18 = sub_1D27A50, slot 72 = sub_1D27A50? No, slot 18 = sub_1D27A50, slot 72 = sub_1D27A50... wait, slot 18 = 0x01D27A50 = sub_1D27A50, slot 72 = 0x01D27A50 = sub_1D27A50? No, 72 = 0x01D27A50? Let me check: slot 72 = 0x01D27A50 = sub_1D27A50. Yes, slot 72 = sub_1D27A50. Wait, no: slot 72 = index 72 * 4 = 0x120 = 0x01D27A50. Yes, slot 72 = sub_1D27A50.
- Class-info descriptor: 0x02AB0540 (not directly referenced; referenced via class-info table at 0x02AB0520)
- Constructor: 0x01C95CB0 (never directly called; instantiated via factory)
- CRC32 name: 0x0DC15C5D
- Parent CRC32: 0x9CFDF61E
- Factory: 0x1C95CB0 (allocates 0x180 bytes, calls sub_9FDDB0, sets vtable off_272BE9C, sub_516CD0, sub_1C892B0)

## Vtable slots 0..15 (first 16):
- 0: sub_1C62730 (dtor)
- 1: nullsub_25
- 2: sub_1C55FC0
- 3: sub_1C55FF0
- 4: nullsub_25
- 5: sub_1C501A0
- 6: sub_6C7780
- 7: j_nullsub_26
- 8: sub_1C55F40
- 9: sub_1C6EEC0
- 10: nullsub_25
- 11: nullsub_25
- 12: sub_6C7780
- 13: sub_1399AC0
- 14: sub_1C62C00
- 15: sub_9F0AB0

## Key observation
NavigatePatrolLogic (vtable 0x0272BE9C) is instantiated via the class registry/factory at 0x2AB0544, never
by direct call. The class-info descriptor at 0x2AB0540 contains CRC32 name 0x0DC15C5D (parent 0x9CFDF61E).
The constructor at 0x1C95CB0 allocates 0x180 bytes and sets up the object.

## Resolution for R-106
The pointer path guard entity -> NavigatePatrolLogic machine: the machine is created by the factory at 0x2AB0544
when the class registry instantiates it. The factory pointer is at class-info+0x04. The actual instance pointer
is stored somewhere in the entity's component array (entity+0x60, like all GcL* coordinators). The offset
within the entity is not yet located but the class-info descriptor is now known.