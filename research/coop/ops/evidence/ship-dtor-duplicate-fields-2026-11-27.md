# Ship entity dtor + DuplicateShip field comparison — 2026-11-27

## Ship entity class 0x01E4A128
- vtable slot 0 (dtor): sub_503480 -> sub_4FFE70 -> sub_526D90

## sub_4FFE70 (ship dtor) frees:
- **+0x14C (+332)**: *(this+332) freed via allocator UNLESS +0x150 (+336) & 0x8000
- **+0x140 (+320)**: array freed; elements sub_42EAB0 unless +0x144 (+324) & 0x4000; array freed unless +324 & 0x8000
- then sub_526D90

## sub_526D90 (base entity dtor) frees:
- +0x60 (+96) component array (each component dtor + free, then array free)
- +0xAC (+172) sub-array
- +0xD4 (+212) sub-object sub_AC6570
- +0x78 (+120) sub-object vtable[0]+free
- **+0xC8 (+200) refcounted** _InterlockedDecrement +4, free when 0
- **+0x68 (+104) refcounted** _InterlockedDecrement +4, free when 0
- sub_63C280 base

## DuplicateShip sub_503600 copies:
- sub_52A980 -> all components at +0x60 cloned via vtable[3]
- +0x140 (+320) array cloned (sub_4F9870)
- +0x100..+0x13F (+256..+319) by value
- +0x148 (+328) byte by value
- fresh entity allocated; **+0x14C, +0x150, +0xC8, +0x68, +0x78, +0xAC, +0xD4 NOT copied** from source

## KEY FINDING
+0x14C is freed by ship dtor sub_4FFE70 but NOT copied by DuplicateShip. If proxy +0x14C is null/default
(not shared), proxy dtor won't double-free source's +0x14C. But source +0x148 (+328, shared image object per
evidence 0x04DD5F8C) is byte-copied. The conclusive shared member requires comparing a LIVE source vs proxy
memory image (runtime differential) — static field scan shows components are cloned and +0x14C is not shared,
leaving base +0xC8/+0x68 refcounted members or inner members of cloned components as candidates.

## sub_526D90 class note
sub_526D90 sets vtable 0x01E4CE90 (not ship 0x01E4A128); it's the base entity dtor called by sub_4FFE70.