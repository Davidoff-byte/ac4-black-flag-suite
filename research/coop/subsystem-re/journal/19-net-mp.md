# 19 -- Net/MP

> Owner agent: `.opencode/agents/ac4bf-net-mp.md`
> Registry: `bf-coop/logs/ai/vt_class_map.txt` -- 8 distinct class names, 8 resolved vtables, 0 unresolved (`name=?`)
> **STATUS: done 2026-10-27**


## What this subsystem actually does
All 8 classes exist in `AC4BFSP.exe` as first-class entries of the engine's **reflection/class
registry**: each has a 0x34-byte record in `.data` carrying a name string, a 32-bit class id, the exact
instance size and a factory pointer (NET_MP-001). They are therefore not stripped dead code and not
accidental leftovers -- the linker kept them because the registry references them. The reflection root
every object registers with is `ManagedObject` (id 0xBB96607D) via vtable slot 1 (NET_MP-025).

The 8 classes fall into three engine families (NET_MP-005..008):
* three `OnlineEvent` subclasses (`OnlineCommerceURLRefreshDoneEvent`, `OnlineGlobalEventsEvent`,
  `OnlineUplayRequestLegalOptInsEvent`) -- queued engine events;
* two `UniverseComponent` / `MandatoryUniverseComponent` subclasses (`OnlineGameplayManager`,
  `OnlineUniverseComponents`) -- world-level game components;
* `MultiplayerMenuComponent : OnlineMenuComponent`, `NetChallenge : Statechart`, and
  `NetChallengeEventData` (parent id unresolved, NET_MP-022).

The events are **live**: each has a dedicated spawn helper that allocates the exact registered size,
runs a constructor and appends the pointer to one shared global event queue (`DAT_02AC1FBC` /
`DAT_02AC1FC0`) (NET_MP-010). For the commerce and global-events events the helper's caller chain ends in
vtable slots of menu/online managers (NET_MP-011, NET_MP-012); for the Uplay opt-in event the caller is
only installed as a function pointer (NET_MP-013). `OnlineUniverseComponents` is live through a global
singleton `DAT_04DFA388` that gameplay code writes through with no null check (NET_MP-015).

The two `NetChallenge` classes and `MultiplayerMenuComponent` have **no construction site other than
their own reflection factory** (NET_MP-009) -- the engine can create them by class id, but no SP code
path in this binary does so directly. `MultiplayerMenuComponent` is still a live UI contract: one of
its slots publishes the wide string `L"TitleMenuMultiplayer"` to its owner's vtable (NET_MP-014).

Net effect for co-op: the *plumbing* (reflection records, event queue, class ids, vtable dispatch) is
real, present and reusable; the *multiplayer gameplay* behind these 8 names is not implemented here --
`OnlineGameplayManager` is a 0x310-byte component with arrays and a clone, but nothing in SP ever
constructs it (NET_MP-018).

## Scope
Role per `bf-coop/CODE-MAP.md`: Online* (vestigial MP in SP)

### Seed questions
1. Which Online* classes are actually present/instantiated in the SP binary?
2. Is any SP code path reachable through them (dead code vs live hooks)?
3. What does their existence imply for a co-op hook (reuse vs rewrite)?

## Class inventory (8 classes)
Full list: `../data/net-mp.classes.txt` | Vtables: `../data/net-mp.vtables.tsv`

`slots dumped` = contiguous code-pointer run measured by `vt.py` (an over-estimate: `vt.py` walks until a
non-code dword, so adjacent vtables merge -- see NET_MP-019). `slots (own)` = the extent I could defend.

| class | vtable | class id | instance size | slots dumped | slots (own) | slots read | status |
|---|---|---|--:|--:|--:|--:|---|
| `MultiplayerMenuComponent` | `0x02712B88` | 1270DB70 | 0xA0 | 63 | 56 (VERIFIED) | 4 | done |
| `NetChallenge` | `0x01E6CBC4` | CF57A245 | 0x84 | 87 | ? (run 87) | 2 | done |
| `NetChallengeEventData` | `0x01E450E8` | A935DF36 | 0x14 | 40 | 37 (VERIFIED) | 5 | done |
| `OnlineCommerceURLRefreshDoneEvent` | `0x0259E544` | 58AE63E9 | 0x18 | 70 | 10 (UNVERIFIED) | 1 | done |
| `OnlineGameplayManager` | `0x026B28D0` | F655C8CB | 0x310 | 23 | 23 | 5 | done |
| `OnlineGlobalEventsEvent` | `0x0259E75C` | B7DDB1C9 | 0x1C | 31 | 10 (UNVERIFIED) | 1 | done |
| `OnlineUniverseComponents` | `0x026C6E80` | F10BE53F | 0x238 | 23 | 23 | 5 | done |
| `OnlineUplayRequestLegalOptInsEvent` | `0x0259E708` | E41A3E16 | 0x40 | 10 | 10 (VERIFIED) | 1 | done |

## Findings -- claim table
Every row needs an anchor. Grades: `VERIFIED-DECOMP` / `VERIFIED-PROBE` / `UNVERIFIED`.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| NET_MP-001 | All 8 classes exist as 0x34-byte reflection records in `.data`; the record holds name ptr at +0x0C, parent class id at +0x10, own id at +0x14, instance size at +0x18, flags at +0x1C, the marker 0x7FFF7FFF at +0x2C and the factory function pointer at +0x30 (bases: 0x2752A58 NetChallengeEventData, 0x27AE198 NetChallenge, 0x2A65C38 MultiplayerMenuComponent, 0x27F19B8 OnlineCommerceURLRefreshDoneEvent, 0x2926490 OnlineGameplayManager, 0x27F14D8 OnlineGlobalEventsEvent, 0x297CA40 OnlineUniverseComponents, 0x27F1A18 OnlineUplayRequestLegalOptInsEvent) | static PE read of AC4BFSP.exe `.data` with `vt.PE` (section .data RVA 0x2343000); each record's +0x0C dereferences to the exact ASCII class name and +0x14 to the exact registry class id from `vt_class_map.txt` | VERIFIED-DECOMP (static binary data read) |
| NET_MP-002 | The registry's size field matches the constructors: 0x14 for NetChallengeEventData whose ctor stops at +0x10; 0x238 for OnlineUniverseComponents whose ctor last writes +0x230; 0x18/0x1C/0x40 for the three events, which are exactly the heap sizes their spawn helpers request | FUN_004847d0 (part_00006.c:1166-1175); FUN_01473130 (part_00166.c:8852-8867); FUN_009bc950 (part_00062.c:10457-10487) alloc 0x18; FUN_009cd570 (part_00063.c:5591-5621) alloc 0x1C; FUN_009840a0 (part_00059.c:14459-14489) alloc 0x40 | VERIFIED-DECOMP |
| NET_MP-003 | Vtable slot 0 is the deleting destructor that re-installs the class's own vtable; slot 3 is Clone (allocates a same-class object through the class descriptor and field-copies); slot 1 is the reflection registration | slot0 FUN_004847f0 stores `&PTR_FUN_01e450e8` then frees; slot1 FUN_00481be0 calls `FUN_00a51370("NetChallengeEventData",0,0xa935df36,this)`; slot3 FUN_00484820 calls `FUN_00a38120(PTR_PTR_02750b2c,..)` and copies +4/+8/+0xC/+0x10 (part_00006.c:1196-1210) | VERIFIED-DECOMP |
| NET_MP-004 | NetChallengeEventData declares exactly 4 reflected properties at +0x04, +0x08, +0x0C, +0x10 (the middle two with member type hashes 0x88187B7C and 0xCA03B6C4), which is why the 20-byte class has a 37-slot vtable of per-member handlers | FUN_00481be0 (part_00005.c:17943-17959): `FUN_00a51380(this+4,PTR_PTR_02750bb0)`, `FUN_00a50210(0x88187b7c,this+8,PTR_PTR_02750bb4)`, `FUN_00a50210(0xca03b6c4,this+0xc,PTR_PTR_02750bb8)`, `FUN_00a51380(this+0x10,PTR_PTR_02750bbc)` | VERIFIED-DECOMP |
| NET_MP-005 | NetChallenge derives from Statechart (id 0x63CDD027, size 0x5C) and its own fields therefore start at +0x5C; the ctor's first stores are +0x5C..+0x6C | record 0x27AE198 parent field = 0x63CDD027; class record 0x27F3760 name "Statechart" id 0x63CDD027 size 0x5C; FUN_00792da0 (part_00041.c:21633-21648) writes param_1[0x17]..param_1[0x1b] and a u16 at param_1+0x20 | VERIFIED-DECOMP |
| NET_MP-006 | MultiplayerMenuComponent derives from OnlineMenuComponent (id 0xFA1947F1, size 0xA0) and adds no fields of its own | record 0x2A65C38 parent field = 0xFA1947F1 size 0xA0; class record 0x2900658 name "OnlineMenuComponent" id 0xFA1947F1 size 0xA0 factory 0x1265330 | VERIFIED-DECOMP |
| NET_MP-007 | The three Online*Event classes all derive from OnlineEvent (id 0x2B17DAC9, size 0x14, factory 0 = abstract) and all three ctors first install the shared base vtable 0x0259DF64 before their own | three records' +0x10 = 0x2B17DAC9; record 0x27F13D8 name "OnlineEvent" id 0x2B17DAC9 size 0x14 factory 0; FUN_009ae5c0, FUN_009b1c30, FUN_009af5f0 each store `&PTR_FUN_0259df64` then their own vtable | VERIFIED-DECOMP |
| NET_MP-008 | OnlineGameplayManager derives from UniverseComponent (id 0xEED18A51, size 8) and OnlineUniverseComponents from MandatoryUniverseComponent (id 0xC62E24DD, size 8); both bases are abstract (factory 0) | OGM record 0x2926490 +0x10 = 0xEED18A51; OUC record 0x297CA40 +0x10 = 0xC62E24DD; records 0x2784748 "UniverseComponent" and 0x27847A8 "MandatoryUniverseComponent", both size 8 factory 0 | VERIFIED-DECOMP |
| NET_MP-009 | NetChallenge, NetChallengeEventData and MultiplayerMenuComponent have no construction site in the SP binary other than their own reflection factory: their registered constructor has zero callers and its address occurs exactly once in the whole file, in the `.data` factory slot | `gamedb.py callers` = 0 for FUN_004847d0, FUN_00792da0, FUN_01a01ac0; full-PE dword scan finds each address only at 0x2752A88 / 0x27AE1C8 / 0x2A65C68 | VERIFIED-DECOMP |
| NET_MP-010 | The three OnlineEvent subclasses are constructed by dedicated spawn helpers that allocate the registered size, run the ctor, append the object to the global event array DAT_02AC1FBC (count in low 15 bits of DAT_02AC1FC0, capacity in the high 16) and then call FUN_00AC6580 | FUN_009bc950 alloc 0x18 + FUN_009ad580 + queue push (part_00062.c:10457-10487); FUN_009cd570 alloc 0x1C + FUN_009b0fe0 (part_00063.c:5591-5621); FUN_009840a0 alloc 0x40 + FUN_009ae660 (part_00059.c:14459-14489) | VERIFIED-DECOMP |
| NET_MP-011 | OnlineGlobalEventsEvent is spawned by FUN_009CE1A0 only after two virtuals of its owner return true (owner vtable +0x30 and +0x24); that method is called from FUN_009D0690, FUN_009D0890 and FUN_009D6D30, and two of those are `.rdata` vtable slots at 0x025A19B0 and 0x025A19BC | FUN_009ce1a0 (part_00063.c:6254-6278); `gamedb.py callers FUN_009ce1a0` -> 3 | VERIFIED-DECOMP |
| NET_MP-012 | OnlineCommerceURLRefreshDoneEvent is spawned by FUN_009BD1D0 (gated on owner vtable +0x30), whose callers are FUN_009BE570 (itself the vtable slot at 0x0259F7EC) and FUN_01385E10 (vtable slot 0x026B6560 = slot 50 of MarketplaceMenuComponent at 0x026B6498, fired only when its state field at +0xA0 equals 3) | FUN_009bd1d0 (part_00062.c:10884-10915); FUN_01385e10 (part_00155.c:4385-4413); dword scan 0x01385E10 -> 0x26B6560, 0x009BE570 -> 0x259F7EC | VERIFIED-DECOMP |
| NET_MP-013 | OnlineUplayRequestLegalOptInsEvent is spawned by FUN_00985260, which has no direct callers and is only referenced as a code offset at 0x0098875B, i.e. registered as a function pointer rather than called | FUN_00985260 (part_00059.c:15395-15429) calls FUN_009840a0 then FUN_00982390/FUN_00649fe0; `gamedb.py callers` = 0; PE scan finds 0x00985260 once in `.text` at 0x0098875B | VERIFIED-DECOMP |
| NET_MP-014 | MultiplayerMenuComponent slot 30 publishes the wide string L"TitleMenuMultiplayer" to its owner through virtual `[this+0x4C]`, so the class is the title menu's Multiplayer entry component | FUN_01a10fe0 (part_00228.c:12805-12823): `(**(code **)(*in_ECX + 0x4c))(L"TitleMenuMultiplayer", uVar1)` | VERIFIED-DECOMP |
| NET_MP-015 | OnlineUniverseComponents is a singleton: its ctor stores `this` in global DAT_04DFA388, and unrelated gameplay code FUN_014ACB50 writes byte +0x160 through that pointer with no null check | FUN_01473130 (part_00166.c:8852-8867) `DAT_04dfa388 = in_ECX`; FUN_014acb50 (part_00169.c:975-985) `*(undefined1 *)(DAT_04dfa388 + 0x160) = 1` | VERIFIED-DECOMP |
| NET_MP-016 | OnlineUniverseComponents is a composite of three sub-objects at +0x08, +0x38 and +0x1A8, built through three class-descriptor pointers PTR_PTR_02975F14 / 18 / 1C, each (un)initialised via `virtual +0x1C` and released via FUN_01486ED0 | FUN_0146a260 (part_00166.c:2493-2503); FUN_01486ed0 (part_00167.c:12163-12181) `(**(code**)(*(int*)(in_ECX+8)+0x1c))()` etc. | VERIFIED-DECOMP |
| NET_MP-017 | OnlineGameplayManager layout as consumed by Clone: array members at +0x30, +0x38, +0x40 (element counts u16 at +0x36/+0x3E/+0x46), a second array type at +0x48 (count +0x4E), arrays at +0x50..+0x78 (counts +0x56..+0x7E), +0x80 and +0x8C/+0x94 arrays, +0x0A0 array with u16 count +0x0A6, then fixed members +0xA8..+0x1B0, +0x1B8, +0x1D0..+0x218, +0x220, +0x238, +0x240..+0x268 | FUN_0133e2d0 (part_00151.c:14781-14952) — every offset above appears as an explicit src/dst pair with its u16 count | VERIFIED-DECOMP |
| NET_MP-018 | OnlineGameplayManager's registered factory is a one-line wrapper FUN_01348DD0 -> ctor FUN_01348810, and the wrapper has no callers, so OGM is only reachable through the reflection factory; it also carries a secondary vtable 0x026B28C0 at this+0x08 (multiple inheritance) | FUN_01348810 (part_00151.c:23500-23646) `*in_ECX = &PTR_FUN_026b28d0; in_ECX[2] = &PTR_LAB_026b28c0;`; FUN_01348dd0 (part_00151.c:23685-23690); `gamedb.py callers FUN_01348dd0` = 0; factory slot 0x29264C0 = 0x01348DD0 | VERIFIED-DECOMP |
| NET_MP-019 | `vt.py`'s contiguous-run slot count over-reads into neighbouring vtables for the small event classes: the run for OnlineCommerceURLRefreshDoneEvent is 70 slots because seven 10-slot Event vtables sit back to back, each with its own distinct slot-0 destructor; the true count for OnlineUplayRequestLegalOptInsEvent is 10 because slot 10 is a non-code dword | `vt.py --class OnlineUplayRequestLegalOptInsEvent` -> slots=10 and the walk stops; `vt.py --class OnlineCommerceURLRefreshDoneEvent` -> 70 with slot 0/10/20/30/40/50/60 = 0x009AE5F0, 0x009AE6B0, 0x009AE710, 0x009AE7B0, 0x009AE860, 0x009AE8D0, 0x009B0AB0 | VERIFIED-DECOMP |
| NET_MP-020 | MultiplayerMenuComponent's vtable really is 56 slots: at 0x02712C68 (slot 56) the bytes are UTF-16 text ("updateCloseMenu", "updateConnectionLost"), not code pointers, so the table ends before them | static PE read at 0x02712C68 = `75 00 70 00 64 00 61 00 74 00 65 00 43 00 6C 00 6F 00 73 00 65 00 4D 00 65 00 6E 00 75 00` | VERIFIED-DECOMP |
| NET_MP-021 | NetChallengeEventData's vtable is 37 slots: slot 37 is FUN_00481F00, a destructor that installs the *different* vtable 0x01E4517C, so slots 0..36 belong to this class and 0x01E4517C is the next class's table | FUN_00481f00 (part_00005.c:18136-18146) `*in_ECX = &PTR_LAB_01e4517c`; 0x01E450E8 + 37*4 = 0x01E4517C | VERIFIED-DECOMP |
| NET_MP-022 | NetChallengeEventData's parent id field is 0x00000002, which matches no class record in the registry, and it is the only one of the 8 whose parent is not a real class id (the other seven resolve to named records) | record 0x2752A58 +0x10 = 0x00000002; hash scan for 0x00000002 gives no record where it sits at +0x14 with a name ptr at +0x0C | UNVERIFIED (how to check: dump the full 0x34-byte record at 0x2752A58 and the neighbouring records in IDA and identify what id 2 denotes in the reflection header) |
| NET_MP-023 | The class names only exist as record data, not as code-referenced strings: the corpus string index finds exactly one of the 8 names referenced from code (NetChallengeEventData inside FUN_00481BE0), the other 7 name strings are reached only through the record field at +0x0C | `gamedb.py str NetChallengeEventData` -> FUN_00481be0; `gamedb.py str OnlineGameplayManager` / `MultiplayerMenuComponent` / `OnlineUniverseComponents` -> no match | VERIFIED-DECOMP |
| NET_MP-024 | The three event spawn helpers all funnel into one shared queue implementation: same count/capacity packing (count masked with 0x3FFF, capacity in the high word of DAT_02AC1FC0), same growth call FUN_00A09AB0, same trailing FUN_00AC6580 | FUN_009bc950, FUN_009cd570, FUN_009840a0 all end with `DAT_02ac1fc0 = CONCAT22(count+1, low)` then `*(int*)(DAT_02ac1fbc - 4 + count*4) = obj` then FUN_00ac6580 | VERIFIED-DECOMP |
| NET_MP-025 | Vtable slot 1 is the reflection registration virtual, and its default implementation registers the object as "ManagedObject" with id 0xBB96607D; a class overrides the slot only to register its own name and id | FUN_009f0ab0 (part_00064.c:16320-16332) `FUN_00a51360("ManagedObject",0,0xbb96607d,this)`; NetChallengeEventData overrides the same slot in FUN_00481be0 with `FUN_00a51370("NetChallengeEventData",0,0xa935df36,this)` | VERIFIED-DECOMP |
| NET_MP-026 | The OnlineUniverseComponents singleton is lifecycle-managed: the destructor FUN_01473180 re-installs the vtable and then clears DAT_04DFA388 to 0, while the ctor sets it to this | FUN_01473180 (part_00166.c:8872-8887) `*in_ECX = &PTR_FUN_026c6e80; DAT_04dfa388 = 0;`; FUN_01473130 sets `DAT_04dfa388 = in_ECX` | VERIFIED-DECOMP |
| NET_MP-027 | Slot 3 is a genuine same-class clone in every class where it was read: the descriptor passed to FUN_00A38120 dereferences to that class's own record (Commerce 0x027F0E20 -> 0x27F19B8; OUC 0x02975F80 -> 0x297CA40; MMC 0x02A62800 -> 0x2A65C38; OGM 0x02923264 -> 0x2926490; GlobalEvents 0x027F0D38 -> 0x27F14D8; UplayOptIns 0x027F0E24 -> 0x27F1A18; NetChallenge 0x027AB374 -> 0x27AE198; NetChallengeEventData 0x02750B2C -> 0x2752A58) | FUN_009b1050 (part_00062.c:184-201); FUN_014731d0 (part_00166.c:8892-8904); FUN_01a01b10; FUN_0133e2d0; FUN_009b7130; FUN_009ac2a0; FUN_0078c830; FUN_00484820; descriptor derefs read with `vt.PE` | VERIFIED-DECOMP |
| NET_MP-028 | OnlineCommerceURLRefreshDoneEvent has a refcounted object pointer at +0x14: the ctor zeroes it and Clone increments the source's refcount via FUN_00407A00 before storing it | FUN_009ae5c0 `param_1[5] = 0` (=+0x14); FUN_009b1050 `puVar2 = *(undefined1 **)(in_ECX + 0x14); if (puVar2 == 0) puVar2 = &DAT_01e3e570; FUN_00407a00(puVar2)` | VERIFIED-DECOMP |

## Data layouts (evidence only)
| type | offset | field | size | write site | read site | grade |
|---|---|---|--:|---|---|---|
| class record (all 8) | +0x0C | `char* name` | 4 | n/a (linker-emitted) | deref gives the exact class name, e.g. 0x292649C -> 0x026AF9D0 "OnlineGameplayManager" | VERIFIED-DECOMP |
| class record (all 8) | +0x10 | `u32 parentClassId` | 4 | n/a | 0x2B17DAC9 (OnlineEvent) for the 3 events; 0x63CDD027 (Statechart) for NetChallenge | VERIFIED-DECOMP |
| class record (all 8) | +0x14 | `u32 classId` | 4 | n/a | equals the registry id from `vt_class_map.txt` for all 8 | VERIFIED-DECOMP |
| class record (all 8) | +0x18 | `u32 instanceSize` | 4 | n/a | cross-checked against ctor writes and heap alloc sizes (NET_MP-002) | VERIFIED-DECOMP |
| class record (all 8) | +0x1C | `u32 flags` | 4 | n/a | 0x08 for the 3 events, 0x00100008 for NetChallengeEventData, 0 for the rest | VERIFIED-DECOMP |
| class record (all 8) | +0x2C | `u32 0x7FFF7FFF` | 4 | n/a | present in all 8 records and in the 5 base-class records | VERIFIED-DECOMP |
| class record (all 8) | +0x30 | `void* factory` | 4 | n/a | equals the ctor found by `who.py`, or its one-line wrapper for OGM/OUC | VERIFIED-DECOMP |
| NetChallengeEventData | +0x04 | reflected property slot 1 | 4 | FUN_004847d0 `param_1[1] = 0xffffffff` | FUN_00481be0 registers it via FUN_00a51380 | VERIFIED-DECOMP |
| NetChallengeEventData | +0x08 | reflected property slot 2 (member type 0x88187B7C) | 4 | FUN_004847d0 `param_1[2] = 0` | FUN_00481be0 `FUN_00a50210(0x88187b7c, this+8, ...)` | VERIFIED-DECOMP |
| NetChallengeEventData | +0x0C | reflected property slot 3 (member type 0xCA03B6C4) | 4 | FUN_004847d0 `param_1[3] = 0` | FUN_00481be0 `FUN_00a50210(0xca03b6c4, this+0xc, ...)` | VERIFIED-DECOMP |
| NetChallengeEventData | +0x10 | reflected property slot 4 | 4 | FUN_004847d0 `param_1[4] = 0` | FUN_00481be0 registers it via FUN_00a51380 | VERIFIED-DECOMP |
| NetChallenge | +0x5C..+0x6C | 5 dwords zeroed on construction (first derived members) | 20 | FUN_00792da0 `param_1[0x17..0x1b] = 0` | FUN_0078c830 clone copies +0x5C and +0x60..+0x6C | VERIFIED-DECOMP |
| NetChallenge | +0x70 | array ptr, u16 count at +0x76 | 8 | FUN_00792da0 implicit via FUN_00a062a0 | FUN_0078c830 `FUN_00a2b720(*(iVar4+0x70), *(in_ECX+0x70), *(u16*)(in_ECX+0x76), 0)` | VERIFIED-DECOMP |
| NetChallenge | +0x78 | array ptr, u16 count at +0x7E, 0x10-byte elements | 8 | FUN_00792da0 | FUN_0078c830 `FUN_00a275c0(PTR_PTR_027aad44, iVar4+0x78, in_ECX+0x78, param_2, 0x10, count)` | VERIFIED-DECOMP |
| NetChallenge | +0x80, +0x81 | two u8 flags | 2 | FUN_00792da0 writes u16 0 at +0x80 | FUN_0078c830 copies both | VERIFIED-DECOMP |
| OnlineGameplayManager | +0x30, +0x38, +0x40 | 3 arrays (u16 counts at +0x36/+0x3E/+0x46) | 8 each | FUN_01348810 | FUN_0133e2d0 clone | VERIFIED-DECOMP |
| OnlineGameplayManager | +0x48 | array of a different element type (PTR_PTR_02923460), count +0x4E | 8 | FUN_01348810 | FUN_0133e2d0 | VERIFIED-DECOMP |
| OnlineGameplayManager | +0xA0 | array ptr, u16 count +0xA6 | 8 | FUN_01348810 | FUN_0133e2d0 `FUN_00a09ab0(count,4,...)` then element loop | VERIFIED-DECOMP |
| OnlineGameplayManager | +0x2E0 | handle registered/cleared by the object | 4 | FUN_0130fe30 `*(in_ECX+0x2e0) = param_1` | FUN_0130fe40 `if (*(in_ECX+0x2e0) == param_1) *(in_ECX+0x2e0) = 0` | VERIFIED-DECOMP |
| OnlineGameplayManager | +0x08 | secondary vtable 0x026B28C0 (MI interface, 3 slots) | 4 | FUN_01348810 and FUN_01338d40 `in_ECX[2] = &PTR_LAB_026b28c0` | vtable walk at 0x026B28C0 | VERIFIED-DECOMP |
| OnlineUniverseComponents | +0x08, +0x38, +0x1A8 | three sub-objects built from descriptors PTR_PTR_02975F14/18/1C | 4 each | FUN_0146a260 | FUN_01486ed0 `virtual +0x1C` on each | VERIFIED-DECOMP |
| OnlineUniverseComponents | +0x160 | u8 flag written by gameplay code | 1 | FUN_014acb50 | n/a (write only, seen) | VERIFIED-DECOMP |
| OnlineUniverseComponents | +0x224 | qword delegate (code 0x01473240 + FUN_011a3180) | 8 | FUN_01486f40 | FUN_0146a2c0 `FUN_00660a50(in_ECX+0x224)` | VERIFIED-DECOMP |
| (global) | 0x02AC1FBC / 0x02AC1FC0 | event queue: ptr array / packed u16 count + u16 capacity | 8 | FUN_009bc950, FUN_009cd570, FUN_009840a0 | same three helpers | VERIFIED-DECOMP |
| (global) | 0x04DFA388 | `OnlineUniverseComponents*` singleton | 4 | FUN_01473130 | FUN_014acb50 | VERIFIED-DECOMP |

## Function naming map
| address | old name | new name | evidence |
|---|---|---|---|
| 0x004847D0 | FUN_004847d0 | Net_NetChallengeEventData_Ctor | stores vtable 0x01E450E8; record factory 0x2752A88 |
| 0x00481BE0 | FUN_00481be0 | Net_NetChallengeEventData_RegisterClass | `FUN_00a51370("NetChallengeEventData",0,0xa935df36,this)` + 4 property registrations |
| 0x00484820 | FUN_00484820 | Net_NetChallengeEventData_Clone | allocs via descriptor and copies +4..+0x10 |
| 0x004847F0 | FUN_004847f0 | Net_NetChallengeEventData_Dtor | re-installs own vtable then frees |
| 0x00481F00 | FUN_00481f00 | Net_NextClassAt0x1E4517C_Dtor | installs 0x01E4517C, a different class |
| 0x00792DA0 | FUN_00792da0 | Net_NetChallenge_Ctor | stores vtable 0x01E6CBC4; record 0x27AE198 |
| 0x0078C940 | FUN_0078c940 | Net_NetChallenge_Deinit | called from slot 0, frees +0x70/+0x78 arrays |
| 0x0078C830 | FUN_0078c830 | Net_NetChallenge_Clone | allocs via PTR_PTR_027ab374 = NetChallenge record |
| 0x01A01AC0 | FUN_01a01ac0 | Net_MultiplayerMenuComponent_Ctor | stores vtable 0x02712B88; record 0x2A65C38 |
| 0x01A10FE0 | FUN_01a10fe0 | Net_MultiplayerMenuComponent_PublishTitleMenuEntry | pushes L"TitleMenuMultiplayer" via vtable +0x4C |
| 0x01A01B10 | FUN_01a01b10 | Net_MultiplayerMenuComponent_Clone | allocs via PTR_DAT_02a62800 -> record 0x2A65C38 |
| 0x009AE5C0 | FUN_009ae5c0 | Net_OnlineCommerceURLRefreshDoneEvent_Ctor | record factory 0x27F19D8 |
| 0x009B1050 | FUN_009b1050 | Net_OnlineCommerceURLRefreshDoneEvent_Clone | allocs via PTR_PTR_027f0e20 -> record 0x27F19B8; refcounts +0x14 |
| 0x009F0AB0 | FUN_009f0ab0 | Net_ManagedObject_DefaultRegisterClass | `FUN_00a51360("ManagedObject",0,0xbb96607d,this)` |
| 0x01426100 | FUN_01426100 | Net_EmptyVirtualStub | body is `return;` only |
| 0x009AD580 | FUN_009ad580 | Net_OnlineCommerceURLRefreshDoneEvent_CtorAlt | duplicate ctor body used by the spawn helper |
| 0x009BC950 | FUN_009bc950 | Net_SpawnOnlineCommerceURLRefreshDoneEvent | alloc 0x18 + ctor + queue push |
| 0x009BD1D0 | FUN_009bd1d0 | Net_Owner_PostCommerceURLRefreshEvent | gated on owner vtable +0x30, calls FUN_009bc950 |
| 0x009840A0 | FUN_009840a0 | Net_SpawnOnlineUplayRequestLegalOptInsEvent | alloc 0x40 + ctor + queue push |
| 0x00985260 | FUN_00985260 | Net_Owner_PostUplayLegalOptInsEvent | calls FUN_009840a0; only ref is a code offset at 0x0098875B |
| 0x009AF5F0 | FUN_009af5f0 | Net_OnlineUplayRequestLegalOptInsEvent_Ctor | record 0x27F1A18 |
| 0x009B1C30 | FUN_009b1c30 | Net_OnlineGlobalEventsEvent_Ctor | record 0x27F14D8 |
| 0x009B0FE0 | FUN_009b0fe0 | Net_OnlineGlobalEventsEvent_CtorAlt | duplicate ctor body used by the spawn helper |
| 0x009CD570 | FUN_009cd570 | Net_SpawnOnlineGlobalEventsEvent | alloc 0x1C + ctor + queue push |
| 0x009CE1A0 | FUN_009ce1a0 | Net_Owner_PostGlobalEventsEvent | gated on owner vtable +0x30/+0x24 |
| 0x01348810 | FUN_01348810 | Net_OnlineGameplayManager_Ctor | stores vtable 0x026B28D0 and secondary 0x026B28C0 at +8 |
| 0x01348DD0 | FUN_01348dd0 | Net_OnlineGameplayManager_CreateFactoryThunk | one line: calls FUN_01348810; record factory |
| 0x0133E2D0 | FUN_0133e2d0 | Net_OnlineGameplayManager_Clone | allocs via PTR_PTR_02923264 = OGM record, copies all fields |
| 0x0130FA90 | FUN_0130fa90 | Net_OnlineGameplayManager_GetDescriptor | returns PTR_PTR_02923264 |
| 0x0130FAA0 | FUN_0130faa0 | Net_OnlineGameplayManager_Deinit | frees +0x280/+0x290/+0x2A0/+0x2B0/+0x2E4 |
| 0x0130FE30 | FUN_0130fe30 | Net_OnlineGameplayManager_SetHandle | writes +0x2E0 |
| 0x0130FE40 | FUN_0130fe40 | Net_OnlineGameplayManager_ClearHandle | clears +0x2E0 when it matches |
| 0x01473130 | FUN_01473130 | Net_OnlineUniverseComponents_Ctor | stores vtable 0x026C6E80 and DAT_04DFA388 |
| 0x01473180 | FUN_01473180 | Net_OnlineUniverseComponents_Dtor | re-installs 0x026C6E80 and clears DAT_04DFA388 |
| 0x014731D0 | FUN_014731d0 | Net_OnlineUniverseComponents_Clone | allocs via PTR_PTR_02975f80 -> record 0x297CA40; copies +8/+0x38/+0x1A8 |
| 0x01A01AE0 | FUN_01a01ae0 | Net_MultiplayerMenuComponent_Dtor | re-installs 0x02712B88 |
| 0x0147D830 | FUN_0147d830 | Net_OnlineUniverseComponents_CreateFactoryThunk | one line: calls FUN_01473130 |
| 0x0146A260 | FUN_0146a260 | Net_OnlineUniverseComponents_InitSubObjects | 3 descriptors at +8/+0x38/+0x1A8 |
| 0x01486ED0 | FUN_01486ed0 | Net_OnlineUniverseComponents_ShutdownSubObjects | `virtual +0x1C` on each sub-object |
| 0x01486F40 | FUN_01486f40 | Net_OnlineUniverseComponents_Setup | delegate at +0x224, alloc 0xD0, 24 id registrations |
| 0x0146A2C0 | FUN_0146a2c0 | Net_OnlineUniverseComponents_Deinit | |
| 0x014ACB50 | FUN_014acb50 | Net_Gameplay_SetOnlineUniverseFlag | writes DAT_04DFA388+0x160 |

## Class notes

### Class NetChallengeEventData
`OnlineEvent`-like payload object, 0x14 bytes. Reflection record 0x2752A58: name "NetChallengeEventData",
id `A935DF36`, size 0x14, flags 0x00100008, parent id 0x00000002 (unresolved, NET_MP-022), factory 0x004847D0.

Vtable 0x01E450E8, own extent 37 slots (NET_MP-021):
[00] `0x004847F0` deleting dtor (re-installs 0x01E450E8, then frees)
[01] `0x00481BE0` **RegisterClass** -- `FUN_00a51370("NetChallengeEventData",0,0xA935DF36,this)` plus four
     property registrations (+4, +8 with member type 0x88187B7C, +0xC with 0xCA03B6C4, +0x10) (NET_MP-004)
[02] `0x0131B370` (not read)
[03] `0x00484820` **Clone** -- allocates through the descriptor and copies +4/+8/+0xC/+0x10 (NET_MP-003)
[04] `0x01243A70` shared no-op stub
[05] `0x00481C70` not in corpus (gap; real function per `vt_gap_functions.tsv`)
[06] `0x006C7780` shared stub, [07] `0x01426100` shared stub
[08] `0x004849D0` dtor variant, [09] `0x009F0AB0` default RegisterClass base impl, [10] `0x00481D40`
[11] `0x00484A00` copy helper (`FUN_00a38120(PTR_DAT_02750d04,..)` + `FUN_005a19d0`)
[13]/[15] gaps, [22] gap, [23] `0x0059A7C0`, [24] `0x0059DCE0`, [27] `0x0054DEB0`, [29] `0x009ED490`
[37] `0x00481F00` **not this class** -- dtor installing 0x01E4517C (end of table)

Owner / instantiation: **vestigial in SP code**. `gamedb.py callers FUN_004847d0` = 0 and the address
occurs exactly once in the file, in its own `.data` factory slot (NET_MP-009). The class is fully
registered and reflectable, but no SP function ever constructs it; it would only appear if something
created class id `A935DF36` through the factory.

### Class NetChallenge
`Statechart` subclass, 0x84 bytes. Record 0x27AE198: id `CF57A245`, size 0x84, parent 0x63CDD027
("Statechart", size 0x5C), factory 0x00792DA0. Derived fields therefore begin at +0x5C (NET_MP-005).

Vtable 0x01E6CBC4, measured contiguous run 87 slots; the run is *not* proven to end there (same
over-read risk as the event vtables, NET_MP-019) so treat >40 as unverified.
[00] `0x00790070` deleting dtor -> `0x0078C940` (frees +0x70 and +0x78 arrays)
[01] `0x01243A70` shared no-op
[02] `0x0077B6A0` member-teardown style helper (16 lines)
[03] `0x0078C830` **Clone** -- `FUN_00a38120(PTR_PTR_027ab374,..)`; 0x027AB374 dereferences to record
     0x27AE198 = NetChallenge, so this is a genuine same-class clone; copies +0x5C, +0x60..+0x6C, +0x70
     array, +0x78 array of 0x10-byte elements, +0x80/+0x81 flags
[05] `0x007776F0` gap, [07] `0x006DDA60` gap
[13] `0x007900F0` dtor variant, [15] `0x00782DB0`, [16] `0x0078C9C0` clone variant
[21] `0x00790460`, [24] `0x00797620`, [28] `0x0077EDB0`, [35] `0x00790510`
[37] `0x00783C60`, [38] `0x0078D220` clone variant, [42] `0x007882F0`
[49] `0x007884C0`, [56] `0x0078D380`, [57]/[58] `0x00788400`/`0x00788430`, [71]/[72] `0x00788360`/`0x007883B0`
[79] `0x00788630`, [80] `0x00790540`, [82] `0x00783D10`, [83] `0x00790570` (slots 3, 16, 38 are copy/clone
variants of the same shape; the rest were not read -- a class this large is consistent with a Statechart
that carries a serialised member list, but that is UNVERIFIED)

Owner / instantiation: **vestigial in SP code** -- ctor FUN_00792DA0 has 0 callers and appears once in
the file (factory slot 0x27AE1C8). Its id `CF57A245` also appears as a *member type* in two other
classes' property tables (0x27AB1A4, 0x27AB1F8) and once at 0x2744300, i.e. other classes declare a
NetChallenge field even though nothing creates one.

### Class MultiplayerMenuComponent
`OnlineMenuComponent` subclass, 0xA0 bytes (parent id 0xFA1947F1, size 0xA0 -> MMC adds no fields,
NET_MP-006). Record 0x2A65C38, factory 0x01A01AC0.

Vtable 0x02712B88, **56 slots verified** -- slot 56 (0x02712C68) is UTF-16 text, not code (NET_MP-020):
[00] `0x01A01AE0` deleting dtor (installs 0x02712B88)
[01] `0x009F0AB0` default RegisterClass base impl (shared)
[02] `0x019FC230` -> `FUN_013ddc00` (base-class behaviour)
[03] `0x01A01B10` **Clone** -- `FUN_00a38120(PTR_DAT_02a62800,..)`; 0x02A62800 dereferences to record
     0x2A65C38 = MultiplayerMenuComponent
[04] `0x01243A70` no-op, [05] `0x019FC240` gap, [06] `0x006C7780` stub, [07] `0x01311310` gap
[10] `0x0169EB60` shared stub
[14] `0x014043F0` **Array::Add** instantiation for the array at this+0x0C (ptr +0x0C, u16 size +0x10,
     u16 capacity +0x12) -- proves MMC holds an array starting at +0x0C
[30] `0x01A10FE0` **publishes L"TitleMenuMultiplayer"** to the owner through virtual +0x4C (NET_MP-014)
[38] `0x007F77F0`, [44] `0x00804BA0`, [45] `0x00804BF0`, [25]/[26] `0x00804C40`/`0x00804CC0`
[51]..[55] `0x01426100` empty stubs, then UTF-16 UI name table at 0x02712C68
("updateCloseMenu" at 0x02712C68, "updateConnectionLost" at 0x02712C8A).

Live vs vestigial: **registered + no direct construction site** (ctor 0 callers, single `.data` factory
slot 0x2A65C68). But it is a real UI contract: its slot 30 exists only to hand the wide string
`TitleMenuMultiplayer` to the owning menu, and the string table immediately after the vtable names the
menu update callbacks. So the class is instantiated by the UI/menu system through the factory, not by
in-place `new`.

### Class OnlineCommerceURLRefreshDoneEvent
`OnlineEvent` subclass (parent 0x2B17DAC9, NET_MP-007), 0x18 bytes. Record 0x27F19B8, factory 0x009AE5C0.

Vtable 0x0259E544. `vt.py` reports 70 slots but that is at least 7 neighbouring Event vtables merged
(NET_MP-019); the class's own table is 10 slots -- **UNVERIFIED** (how to check: find the ctor that
stores 0x0259E56C and confirm the first table ends there).
[00] `0x009AE5F0` deleting dtor; [01] `0x01243A70`; [02] `0x009AB370`; [03] `0x009B1050` **Clone**
(`FUN_00a38120(PTR_PTR_027f0e20,..)` -> record 0x27F19B8, plus a refcount++ on the +0x14 object);
[04] `0x01243A70`; [05]/[07] gaps; [06] `0x006C7780`; [08] `0x0043A2E0`; [09] `0x0064A080`.

Live: **yes, spawn path exists in SP code**. `FUN_009BC950` allocates 0x18, runs the alternate ctor
FUN_009AD580, appends to the global event queue and calls FUN_00AC6580 (NET_MP-010). It is called by
`FUN_009BD1D0`, which is reached from `FUN_009BE570` (vtable slot 0x0259F7EC) and from `FUN_01385E10`,
which is **slot 50 of MarketplaceMenuComponent** (vtable 0x026B6498) and only fires when its state word
at +0xA0 == 3 (NET_MP-012). Interpretation: completing an online-store URL refresh inside the in-game
marketplace menu posts this event.

### Class OnlineGameplayManager
`UniverseComponent` subclass (parent 0xEED18A51, size 8, NET_MP-008), 0x310 bytes. Record 0x2926490,
factory = one-line wrapper 0x01348DD0 -> ctor 0x01348810 (NET_MP-018).

Vtable 0x026B28D0, 23 slots, plus a secondary vtable 0x026B28C0 (3 slots, stored at this+0x08):
[00] `0x0133E2A0` deleting dtor (calls 0x01338D40, which re-installs both vtables)
[01] `0x009F0AB0` default RegisterClass (shared)
[02] `0x013286A0` large per-class method (360 lines, not read)
[03] `0x0133E2D0` **Clone** -- `FUN_00a38120(PTR_PTR_02923264,..)`; 0x02923264 -> 0x2926490 = OGM record
[04] `0x01243A70` no-op
[05] `0x0130FA90` **GetDescriptor** -- `return PTR_PTR_02923264`
[07] `0x0131BBA0` (not read), [14] `0x01344C90` (not read), [18] `0x01342400` (not read)
[20] `0x0130FAA0` deinit -- frees +0x280/+0x290/+0x2A0/+0x2B0/+0x2E4, then FUN_00977EC0/FUN_00777360
[21] `0x0130FE30` set handle at +0x2E0, [22] `0x0130FE40` clear it
Layout: see NET_MP-017 and the data-layout table (arrays at +0x30..+0x78, +0x88..+0x0A0, +0xA8..+0x268).

Live vs vestigial: **vestigial in SP code**. The whole construction path is
record factory 0x29264C0 -> FUN_01348DD0 -> FUN_01348810, and FUN_01348DD0 has zero callers
(NET_MP-018). Nothing sets a global pointer to an OGM either (contrast OnlineUniverseComponents,
NET_MP-015). The class is a fully-formed 0x310-byte component with clone/teardown/handle support that
SP never creates.

### Class OnlineGlobalEventsEvent
`OnlineEvent` subclass, 0x1C bytes. Record 0x27F14D8, factory 0x009B1C30.

Vtable 0x0259E75C; `vt.py` reports 31 slots (over-read, same family bug as the other events, NET_MP-019);
own extent believed 10 slots -- **UNVERIFIED** (same check as OnlineCommerce above).
[00] `0x009B1010` deleting dtor; [01] `0x01243A70`; [02] `0x009AB370`; [03] `0x009B7130` **Clone**
(`FUN_00a38120(PTR_PTR_027f0d38,..)`, 0x027F0D38 -> record 0x27F14D8, copies a 0x28-stride array from
+0x14 with count +0x1A); [04] `0x01243A70`; [07] `0x009ACB60`; [08] `0x0043A2E0`; [09] `0x0064A080`;
[13] `0x009AC4A0`; [23] `0x009B72C0`; [27] `0x009ACB90`.

Live: **spawn path exists**. FUN_009CD570 allocates 0x1C, runs FUN_009B0FE0, queues it (NET_MP-010).
Caller FUN_009CE1A0 gates on two of its owner's virtuals (+0x30, +0x24), then posts, then calls
FUN_009B7380(in_ECX[0xd]) and the shared event flush thunk_FUN_00977EC0/FUN_00649FE0 (NET_MP-011).
Three call sites: FUN_009D0690, FUN_009D0890, FUN_009D6D30 (the last two are `.rdata` slots at
0x025A19B0 / 0x025A19BC).

### Class OnlineUniverseComponents
`MandatoryUniverseComponent` subclass (parent 0xC62E24DD, size 8, NET_MP-008), 0x238 bytes.
Record 0x297CA40, factory = wrapper 0x0147D830 -> ctor 0x01473130.

Vtable 0x026C6E80, 23 slots:
[00] `0x01473180` deleting dtor -- re-installs 0x026C6E80 and **clears DAT_04DFA388** (NET_MP-026)
[01] `0x009F0AB0` default RegisterClass -- registers as "ManagedObject" id 0xBB96607D (NET_MP-025)
[02] `0x0146A260` init 3 sub-objects (+0x08, +0x38, +0x1A8) from descriptors PTR_PTR_02975F14/18/1C
[03] `0x014731D0` **Clone** -- `FUN_00a38120(PTR_PTR_02975f80,..)`; 0x02975F80 -> record 0x297CA40 = OUC,
     then FUN_00a27530 copies the three sub-objects at +0x08/+0x38/+0x1A8
[05] `0x0146A2B0` gap, [07] `0x01486ED0` shutdown -- `virtual +0x1C` on each sub-object, then destroys
     global DAT_04DE378C
[14] `0x01486F40` setup -- delegate qword at +0x224 (0x01473240 + FUN_011a3180), allocates a 0xD0 object,
     then ~24 `FUN_00698FA0(id, id)` registrations (0x202/0x45F37, 0x100400/0x5BAE1, ...) (NET_MP-016)
[20] `0x0146A2C0` deinit -- FUN_00660A50(+0x224), FUN_00FD03F0, FUN_016649D0, FUN_01B90E30
[21]/[22] `0x01243A70` no-ops

Live: **the strongest live signal in the bucket**. The ctor writes `DAT_04DFA388 = this` (singleton), the
destructor clears it again (NET_MP-026), and FUN_014ACB50 writes `*(u8*)(DAT_04DFA388 + 0x160) = 1` with
no null check (NET_MP-015); its base class is literally named "MandatoryUniverseComponent", i.e. it is
expected to exist for every universe. Only the construction itself goes through the factory (0x297CA70),
which is why `who.py`'s caller list for the ctor looks dead.

### Class OnlineUplayRequestLegalOptInsEvent
`OnlineEvent` subclass, 0x40 bytes (largest of the three events). Record 0x27F1A18, factory 0x009AF5F0.

Vtable 0x0259E708, **10 slots verified** (`vt.py` walk stops at a non-code dword after slot 9, NET_MP-019):
[00] `0x009AF630` deleting dtor; [01] `0x01243A70`; [02] `0x009AB370`; [03] `0x009AC2A0` **Clone**
(`FUN_00a38120(PTR_DAT_027f0e24,..)`, 0x027F0E24 -> record 0x27F1A18, then FUN_009AB040);
[04] `0x01243A70`; [05]/[07] gaps; [06] `0x006C7780`; [08] `0x0043A2E0`; [09] `0x0064A080`.
Ctor zeroes +0x14/+0x18/+0x1C/+0x24/+0x28/+0x2C/+0x34/+0x38 (i.e. param_1[5],[6],[7],[9],[10],[0xb],[0xd],[0xe]).

Live: **spawn helper exists but is only reached as a function pointer**. FUN_009840A0 allocates 0x40,
runs FUN_009AE660, queues it (NET_MP-010). Its caller FUN_00985260 has no direct callers and appears in
the file only as an immediate at 0x0098875B (NET_MP-013). Interpretation: it is installed as a callback
(e.g. a Uplay legal opt-in completion handler) rather than called from a vtable slot.

## Open questions / next probes
- [ ] `py "bf-coop\subsystem-re\tools\vt.py" 0x0259E544 --max 12` then read the ctor that stores
      0x0259E56C (referenced at 0x009AD5CA and 0x009AD62D) to prove where the
      OnlineCommerceURLRefreshDoneEvent table ends; same for 0x0259E75C (OnlineGlobalEventsEvent).
- [ ] FUN_013286A0 (OGM slot 2, 360 lines) never read -- read it to say what OGM would do if ticked.
- [ ] The 3 slots of OGM's secondary vtable 0x026B28C0 (0x013393B0, 0x01322840, 0x0130FE60) are all
      `?:?-?` in the corpus index; check `data/vt_gap_functions.tsv`, then disassemble with capstone or
      IDA to identify the second interface OGM implements.
- [ ] Resolve what record field +0x10 = 0x00000002 means (NetChallengeEventData's parent) by dumping
      neighbouring records at 0x2752A58.
- [ ] Identify the classes owning FUN_009BD1D0's callers beyond MarketplaceMenuComponent: the vtable
      holding slot 0x0259F7EC (FUN_009BE570) is unregistered; find its head by scanning back for its
      deleting destructor.
- [ ] Identify the descriptors PTR_PTR_02975F14 / 0x02975F18 / 0x02975F1C used by
      OnlineUniverseComponents' three sub-objects (they are not 0x34-byte class records; layout unknown).
- [ ] If a live probe is ever authorised: check `[AC4BFSP.exe+0x4DFA388]` (module base + 0xDFA388) is
      non-null in SP, and whether an OnlineCommerceURLRefreshDoneEvent is ever pushed
      (`DAT_02AC1FC0` low 15 bits > 0) when the marketplace menu reports state 3.

## Verification log
| when | what was checked | tool | result |
|---|---|---|---|
| 2026-10-27 | scope + queue | `re_subsystem.py info/queue net-mp` | 8 classes, 0 done at start |
| 2026-10-27 | every vtable slot map | `vt.py --class` x8 | runs of 10/23/23/31/40/56/63/70/87; two ends verified by hand |
| 2026-10-27 | installer / owner per class | `who.py --class` x8 | 2-3 code references each; all land on ctor + dtor (+ one alt ctor) |
| 2026-10-27 | construction reachability | `gamedb.py callers` on 10 ctor addresses | 0 callers for the registered ctors; 1 caller each for the alt ctors / factory thunks |
| 2026-10-27 | single-occurrence check of ctor addresses | full-PE dword scan via `vt.PE` | each registered ctor appears once, in a `.data` record |
| 2026-10-27 | reflection records | `vt.PE` dword reads at 8 record bases + 5 base-class records | name/id/size/flags/0x7FFF7FFF/factory all recovered and consistent |
| 2026-10-27 | vtable slot count of OnlineUplayRequestLegalOptInsEvent and MultiplayerMenuComponent | `vt.py` walk + raw bytes at 0x02712C68 | 10 and 56 respectively |
