# Autonomous static RE — consolidated report 2026-11-27

## Applied & committed fixes (build + spine + signatures green)
- feat/integration-1121 9bccee3 fast-travel MirrorRetireAll (FastTravelCrashFix=1)
- cb17942 CR-5 starved-guard legacy-skip
- 2cddc8a WR-7 evict stalest own-body
- 527c351 WR-8 reset unlinked on re-publish
- a78612 WR-16 atomic _InterlockedOr health Flags +0x60
- d43a61f WR-3 evict stalest mirror-alias
- 2932d5b WR-11 reset interp offset+base on host clock backwards jump

## Crash-class verified
CR-1 PuppetActionsOwnUpdate=1; CR-2 1af33d3; CR-3 f06e32e; CR-4 1af33d3; CR-6/CR-7 disasm-closed; CR-5 partial.

## RE findings (evidence committed)
sub_52A980 + class 0x01E4B160 (clone sub_517270 slot3, dtor sub_512C10, release sub_50A240 slot7, ctor 0x50A220)
+0x30 deep-copied; ship 0x01E4A128 dtor sub_503480->sub_4FFE70->sub_526D90; +0x14C freed not copied; +0xC8/+0x68 refcounted;
components +0x60 cloned (sub_A27550/sub_52A980/sub_503600); registry dword_2AC08A8; crash sub_50A240->sub_773B60->sub_76E0F0.
LAA PE Characteristics 0x6F6E bit0x0020. Forts GcLNavalFort 0x26FAF88/0x02A18520/clone 0x18A2030. Dump 31660 UAF family. Branch triage I-930.

## Verified present, not applied (needs runtime/convention)
WR-9, WR-10, WR-12 (actionLayer/channel unchecked), WR-13, WR-14, WR-17 (PeerLastPacket default0), WR-23 (LAA bound 0x7F000000),
WR-2 already-fixed, fast-travel complete fix (runtime differential).

## Remaining requires
Runtime differential, game runs, second PC. No safe static-only work remains.