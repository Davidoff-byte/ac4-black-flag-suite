# 11 -- Audio

> Owner agent: `.opencode/agents/ac4bf-audio.md`
> Registry: `bf-coop/logs/ai/vt_class_map.txt` -- 24 distinct class names, 24 resolved vtables, 0 unresolved (`name=?`)
> **STATUS: done 2026-10-27** (24/24 classes read; claims AUDIO-001..085; audit: 0 missing anchors)


## What this subsystem actually does
> Complete summary (24 of 24 classes read); every sentence carries a claim id.

The bucket is dominated by **reflection-record classes**, not by a mixer. A record class is
`{slot0 deleting dtor, slot1/slot4 shared ret-4 stub FUN_01243a70, slot2 read-from-stream,
slot3 clone, slot5 type-descriptor getter (`mov eax,[global]; ret`), slot6 `xor eax,eax; ret`}`, i.e.
ENGINE-FACTS E5's slot trio plus two stubs (AUDIO-056..067). They are allocated by the reflection
factory with the same global the slot[5] getter returns (AUDIO-059, AUDIO-063), and their constructors
have zero static callers (ENGINE-FACTS E1). `.rdata` packs these 10-slot tables back to back (AUDIO-027).

There are two event roots: **AudioBaseEvent** (vtable 0x01E53068, ctor FUN_00756120, three serialised
members) and the **AIAction** base (vtable 0x01e62558, ctor FUN_006c80d0) (AUDIO-001..004, AUDIO-020).

Sound *events* carry handles, not samples: SoundBanksEvent holds a ref-counted sound-bank handle at
+0x08 with type hash 0x49f387b1 and a byte at +0x0c (AUDIO-030); SoundBankAIAction holds the same hash
at +0x24 (AUDIO-021); SoundWeaponsEvent holds a ref-counted object at +0x08 (hash 0x0984415e) and a u32
at +0x0c (AUDIO-067); SoundSetEvent holds two bare u32 (AUDIO-062); SoundLogicEvent adds nothing
(AUDIO-043); SoundBanksDLCAddon holds a container at +0x0c (AUDIO-026) and SoundPackagesDLCAddon only
inherits the addon base but owns an array at +0x0c with its count at +0x12 (AUDIO-047).

The **ambience/music** side is three pieces: SoundAmbiencePlayer is a process-wide singleton
(DAT_04deede0) with enable/disable slots that add it to a global listener container (AUDIO-012..014);
SoundAmbienceSetInstance is one ref-counted set handle at +0x14 (AUDIO-015..016); and
SoundCombatMusicAction is the combat-music AI action holding one reference at +0x20 (hash 0x3c69d179)
with a dedicated clear/stop slot (AUDIO-032..036).

Playback is SoundPlayClip: an embedded object at +0x70 plus a handle at +0xd0 and two byte flags at
+0xd4/+0xd5 (AUDIO-049, AUDIO-050). Global sound-debug state is *not* in an object: SoundDebugOptions'
deserialiser writes 24 globals directly (AUDIO-040). SoundPostEventOperator is the Wwise "post event"
operator with two embedded objects at +0x30/+0x54 (AUDIO-053..055). RogueWaveAudioTracker and
SoundAmbienceTriggerEventSeed (read in the previous pass) are the only two classes here that touch
gameplay state rather than a serialised record.

The **operator** half of the bucket is a small hierarchy: SoundPostEventOperator (19 slots) and
SoundStopOperator (19) are siblings on the same base ctor FUN_005a4610 and both carry two embedded
sound objects at +0x30/+0x54; SoundSpeechOperator (19) derives from the *post* operator, adds the
"already emitted" byte at +0xa8 and owns the real voice post path FUN_004be150 (a sound object is
resolved from +0x7c and handed to FUN_006d9200), while SoundSpeechOperatorData (11) is the serialisable
data half holding one object at +0x60 (AUDIO-068..075, AUDIO-077). Speech emission is therefore
stateful across frames: slot 16 FUN_006d72e0 compares a float deadline at +0x80 against the world clock
and reports "wait" until it expires (AUDIO-072).

The AI-action half is uniform: SoundBankAIAction, SoundCombatMusicAction and SoundWallaCombatDensityAction
are all **25 slots**, all built on FUN_006c80d0, and each adds exactly one member (+0x24 bank handle,
+0x20 sound reference, +0x20 density float default -1.0f respectively), with SoundBankAIAction and
SoundStopOperator/SoundSpeechOperator sharing the same commit thunk 0x00408BA0 -> 0x005B1390
(AUDIO-082, AUDIO-081). No audio class in the bucket owns a mixer or a buffer: they are all graph
nodes that name a Wwise object by handle or type hash, which the runtime resolves elsewhere.

## Scope
Role per `bf-coop/CODE-MAP.md`: Sound*, AudioEvent

### Seed questions
1. What is the audio event model (AudioEvent, AudioBaseEvent, RTPC, SoundPlayClip)?
   **Answered.** There is no single event object. `AudioBaseEvent` is a 10-slot reflected record with
   three serialised members (name ref +0x04, u32 +0x0c, 3-bit flag at +0x10 bits 25-27) whose slot 7 is
   the only virtual that touches the name object (AUDIO-001..003). Every concrete event is a 10-13 slot
   subclass adding one or two handles: AudioEvent none (AUDIO-004), SoundSetEvent two u32 (AUDIO-062),
   SoundBanksEvent a bank handle (AUDIO-030), SoundWeaponsEvent a weapon handle + u32 (AUDIO-067),
   PresentDayBigScreensSwapAudioTrackEvent a track ref (AUDIO-084). `SoundRTPC` is *not* an event and not
   a big class: it is a 12-byte record with one u32 at +0x08, one of eight packed 10-slot blocks
   (AUDIO-056..059). `SoundPlayClip` is the only class that names actual playback data: an embedded
   object at +0x70, a handle at +0xd0 and flags at +0xd4/+0xd5 (AUDIO-049, AUDIO-050).
2. How do entities/banks bind sounds (SoundBankEntityComponent, SoundSetEvent)?
   **Answered.** On the entity side `SoundBankEntityComponent` (44 slots) embeds its bank list container
   at +0x10 behind three interface vtables at +0x0c/+0x10/+0x14 and keeps a resolved index at +0x24
   refreshed from the ushort at +0x1e (AUDIO-022..024); on the graph side `SoundBankAIAction` (25 slots)
   posts a bank handle at +0x24 to the entity named by the base AIAction selectors (AUDIO-020, AUDIO-021,
   AUDIO-082). `SoundSetEvent` does **not** touch banks -- it writes two u32 into its own event record
   (AUDIO-062). DLC content ships as `SoundBanksDLCAddon` / `SoundPackagesDLCAddon`, which own a
   container at +0x0c rather than a bank handle (AUDIO-026, AUDIO-046).
3. What is the ambience/music stack (SoundAmbiencePlayer, combat music density)?
   **Answered.** `SoundAmbiencePlayer` is a process-wide singleton (ctor writes DAT_04deede0) whose
   slots 14/20 subscribe and unsubscribe it in a global listener container, driving the embedded member
   at +0x58 and the callback block at +0x14 (AUDIO-012..014, AUDIO-085). `SoundAmbienceSetInstance`
   selects the set: one ref-counted handle at +0x14 (AUDIO-015..016), and
   `SoundAmbienceTriggerEventSeed` fires it after the delay stored in its +0x08 float (AUDIO-019).
   Combat music is `SoundCombatMusicAction`, a 25-slot AIAction with one sound reference at +0x20
   (hash 0x3c69d179) and a dedicated clear/stop slot (AUDIO-032..036), paired with
   `SoundWallaCombatDensityAction`, a 25-slot AIAction carrying the crowd-walla density float at +0x20
   defaulting to -1.0f (AUDIO-079..081).

## Class inventory (24 classes)
Full list: `../data/audio.classes.txt` | Vtables: `../data/audio.vtables.tsv`

| class | vtable | class id | slots dumped | slots read | status |
|---|---|---|--:|--:|---|
| `AudioBaseEvent` | `0x01E53068` | DF260DA5 | 10 | 9 | read -- AUDIO-001..003 |
| `AudioEvent` | `0x01E530F8` | A7A64A34 | 12 | 6 | read -- AUDIO-004..006 |
| `PresentDayBigScreensSwapAudioTrackEvent` | `0x0269ABF8` | 5BAB3C38 | 10 | 6 | read -- AUDIO-007..008, length corrected by AUDIO-084 |
| `RogueWaveAudioTracker` | `0x0270CFC0` | F62793A8 | 45 | 8 | read -- see AUDIO-009..011 |
| `SoundAmbiencePlayer` | `0x026AF6B0` | 0750F4EA | 23 | 7 | read -- AUDIO-012..014 |
| `SoundAmbienceSetInstance` | `0x027087F8` | FF0012C3 | 10 | 6 | read -- AUDIO-015..016 |
| `SoundAmbienceTriggerEventSeed` | `0x01E6A1C0` | DDEAC99F | 13 | 5 | read -- AUDIO-017..019 |
| `SoundBankAIAction` | `0x01E6D8C0` | 420223B8 | 25 | 9 | read -- AUDIO-020..021, length re-measured as 25 by AUDIO-082 |
| `SoundBankEntityComponent` | `0x01E4C9F8` | DAB4219F | 44 | 9 | read -- AUDIO-022..024, length re-measured as 44 by AUDIO-083 |
| `SoundBanksDLCAddon` | `0x01E54230` | CEAC32B7 | 18 | 6 | read -- AUDIO-025..028 |
| `SoundBanksEvent` | `0x01E71F54` | 38B76675 | 10 | 6 | read -- AUDIO-029..032 |
| `SoundCombatMusicAction` | `0x026F7020` | F419BBC7 | 25 | 6 | read -- AUDIO-033..036 |
| `SoundDebugOptions` | `0x01E544DC` | FE14E3AE | 8 | 6 | read -- AUDIO-037..040 |
| `SoundLogicEvent` | `0x01E6A074` | 65BA85CD | 10 | 7 | read -- AUDIO-041..043 |
| `SoundPackagesDLCAddon` | `0x01E54B60` | 01FFF6FB | 18 | 8 | read -- AUDIO-044..047 |
| `SoundPlayClip` | `0x01E49660` | A22A1BCD | 37 | 9 | read -- AUDIO-048..051 |
| `SoundPostEventOperator` | `0x01E62FD0` | 50959037 | 19 | 8 | read -- AUDIO-052..055 |
| `SoundRTPC` | `0x01E436BC` | 1BDE971A | 10 | 8 | read -- AUDIO-056..059 |
| `SoundSetEvent` | `0x01E6A018` | 0EFFFE90 | 10 | 6 | read -- AUDIO-060..063 |
| `SoundSpeechOperator` | `0x01E46700` | 914EB85E | 19 | 11 | read -- AUDIO-068..072 |
| `SoundSpeechOperatorData` | `0x01E46A40` | 04AC4A3D | 11 | 8 | read -- AUDIO-073..075 |
| `SoundStopOperator` | `0x01E63020` | 45BD9D50 | 19 | 9 | read -- AUDIO-076..078 |
| `SoundWallaCombatDensityAction` | `0x026DC410` | 75B015AA | 25 | 9 | read -- AUDIO-079..081 |
| `SoundWeaponsEvent` | `0x027197F8` | 1F41BF57 | 10 | 7 | read -- AUDIO-064..067 |

### Corrected vtable lengths (IMPORTANT for every later pass)

**WARNING -- the first version of this table was wrong.** It computed
`(next_registered_vtable - this_vtable) / 4` from `vt_class_map.txt`, which measures the gap to the
next *named* class, not the length of this table: `.rdata` is packed with **unnamed sibling tables**
between two registered heads (and 4-byte padding after some tables). `vt.py`'s `slots=` is equally
useless on its own: it is only an upper bound, and on the audio "reflection record" families it
over-reads by **8x** because every sibling table inherits the same deleting dtor in slot 0 (which
stores the *base* table, e.g. `FUN_00461560` stores `0x01E4366C`), so no boundary is ever detected.

**Method that works (used for every row below) and is re-runnable:**
`py "bf-coop\subsystem-re\data\audio.pe.py" scan 0x<vtable> <n>` reads the raw dwords from the exe
(static, no process) and tags each slot. Two structural facts make the length measurable:

* a record-family class puts its **type descriptor getter** in `slot[5]` (`mov eax,[global]; ret`),
  and `slot[6]` is `xor eax,eax; ret` -- a class has exactly **one** type descriptor, so a second
  `TYPEGET` at `p+5` proves a new table starts at `p`;
* the next class's `slot[0]` is a deleting dtor that stores **its own** head (`who.py` confirms).

Rows measured this way (all `VERIFIED-DECOMP`, see AUDIO-025..055):

| class | vtable | slots | how the end was established |
|---|---|--:|---|
| SoundRTPC | 0x01E436BC | **10** | next table 0x01E436E4, TYPEGET 0x0274D1BC (own is 0x0274D194) |
| SoundSpeechOperator | 0x01E46700 | **19** | walk ends: slot 19 = 0xBA83126F (not code); one type getter only (0x00497130 -> 0x02753F80) |
| SoundSpeechOperatorData | 0x01E46A40 | **11** | walk ends: slot 11 = 0x75333025 (not code); one type getter only (0x00497120 -> 0x02753F58) |
| SoundPlayClip | 0x01E49660 | **37** | next table 0x01E496F4 (its own dtor FUN_004EFBF0 stores it) |
| SoundBankEntityComponent | 0x01E4C9F8 | **44** | next table 0x01E4CAA8 whose ctor FUN_00524f30 runs a different root base (FUN_005d3860) -- AUDIO-083 |
| AudioBaseEvent | 0x01E53068 | 10 | slot 10 is not a code pointer |
| AudioEvent | 0x01E530F8 | 12 | not re-measured this pass |
| SoundBanksDLCAddon | 0x01E54230 | **18** | next table 0x01E54278, TYPEGET 0x02772D9C (own 0x02772D98) |
| SoundDebugOptions | 0x01E544DC | **8** | next table 0x01E544FC, TYPEGET 0x0277358C (own 0x02773474) |
| SoundPackagesDLCAddon | 0x01E54B60 | **18** | walk ends: slot 18 is ASCII `..\.` |
| SoundPostEventOperator | 0x01E62FD0 | **19** | walk ends: slot 19 = 0 |
| SoundStopOperator | 0x01E63020 | **19** | walk ends: slot 19 = 0 (padding dword), next table 0x01E63070 at slot 20 -- AUDIO-076 |
| SoundSetEvent | 0x01E6A018 | **10** | next table 0x01E6A040, TYPEGET 0x027A7AB0 (own 0x027A7A64) |
| SoundLogicEvent | 0x01E6A074 | **10** | next table 0x01E6A09C, TYPEGET 0x027A7AF4 (own 0x027A7AF0) |
| SoundAmbienceTriggerEventSeed | 0x01E6A1C0 | 13 | registry bound (previous pass) |
| SoundBankAIAction | 0x01E6D8C0 | **25** | next table 0x01E6D924 = the vtable of a class that embeds a SoundBankAIAction sub-object at +0x24 -- AUDIO-082 |
| SoundBanksEvent | 0x01E71F54 | **10** | next table 0x01E71F7C, TYPEGET 0x027B8530 (own 0x027B8508) |
| PresentDayBigScreensSwapAudioTrackEvent | 0x0269ABF8 | **10** | next table 0x0269AC20 = separate 8-byte ref-counted object class, not a second base -- AUDIO-084 |
| SoundAmbiencePlayer | 0x026AF6B0 | 23 | previous pass (scan end) |
| SoundWallaCombatDensityAction | 0x026DC410 | **25** | walk ends: slot 25 = 0 (padding dword), next table 0x026DC478 at slot 26 -- AUDIO-079 |
| SoundCombatMusicAction | 0x026F7020 | **25** | next table 0x026F7084, TYPEGET 0x029FA118 (own 0x029F9C64) |
| SoundAmbienceSetInstance | 0x027087F8 | 10 | previous pass |
| RogueWaveAudioTracker | 0x0270CFC0 | 45 | previous pass |
| SoundWeaponsEvent | 0x027197F8 | **10** | next table 0x02719820, TYPEGET 0x027F3204 (own 0x02A77F3C) |

**Three rows the fleet brief listed as "known good" are wrong in the other direction**: the brief said
SoundRTPC 80, SoundPlayClip 49, SoundWeaponsEvent 120 (i.e. it quoted `vt.py`'s upper bound). Measured
from the raw bytes, those walks cross 8 / 2 / 12 packed sibling tables. Recorded as a disagreement in
AUDIO-027 rather than silently adopted.

The last row of the old (wrong) table is kept below as the audit trail:
`(next_registered_vtable - this_vtable) / 4` computed for the whole bucket:

SUPERSEDED -- do not use (spacing estimate, kept for the audit trail; the three rows in **bold** are
provably wrong, see the table above):

| class | vtable | slots | next vtable |
|---|---|--:|---|
| SoundRTPC | 0x01E436BC | **81 (really 10)** | 0x01E43800 Terrain |
| SoundSpeechOperator | 0x01E46700 | 30 | 0x01E46778 CharacterBehavior |
| SoundSpeechOperatorData | 0x01E46A40 | 18 | 0x01E46A88 CinematicSceneComponent |
| SoundPlayClip | 0x01E49660 | **50 (really 37)** | 0x01E49728 PlayerReferencingSpecification |
| SoundBankEntityComponent | 0x01E4C9F8 | 84 | 0x01E4CB48 CameraZone |
| AudioBaseEvent | 0x01E53068 | 11 | 0x01E53094 FXLinkTableInstance |
| AudioEvent | 0x01E530F8 | 14 | 0x01E53130 SceneActorStateCondition |
| SoundBanksDLCAddon | 0x01E54230 | **42 (really 18)** | 0x01E542D8 SetArrayElementOperator |
| SoundDebugOptions | 0x01E544DC | **43 (really 8)** | 0x01E54588 MissionStepGroupOperatorAny |
| SoundPackagesDLCAddon | 0x01E54B60 | **26 (really 18)** | 0x01E54BC8 CinematicCameraSwitcherTrack |
| SoundPostEventOperator | 0x01E62FD0 | **20 (really 19)** | 0x01E63020 SoundStopOperator |
| SoundStopOperator | 0x01E63020 | 20 | 0x01E63070 ICinematicEntityAnimationClip |
| SoundSetEvent | 0x01E6A018 | **23 (really 10)** | 0x01E6A074 SoundLogicEvent |
| SoundLogicEvent | 0x01E6A074 | **83 (really 10)** | 0x01E6A1C0 SoundAmbienceTriggerEventSeed |
| SoundAmbienceTriggerEventSeed | 0x01E6A1C0 | 13 | 0x01E6A1F4 StreamingInstallWorldAvailableEvent |
| SoundBankAIAction | 0x01E6D8C0 | 54 | 0x01E6D998 (name=?) |
| SoundBanksEvent | 0x01E71F54 | **39 (really 10)** | 0x01E71FF0 CameraTargetModifier |
| PresentDayBigScreensSwapAudioTrackEvent | 0x0269ABF8 | 33 | 0x0269AC7C PresentDayBigScreensFxTextFadeOutStartEvent |
| SoundAmbiencePlayer | 0x026AF6B0 | <=491 (no tight bound) | 0x026AFE60 AIActivityOperator |
| SoundWallaCombatDensityAction | 0x026DC410 | 26 | 0x026DC478 NavigationSpeedCouplingCondition |
| SoundCombatMusicAction | 0x026F7020 | **56 (really 25)** | 0x026F7100 CLAbstract |
| SoundAmbienceSetInstance | 0x027087F8 | 10 | 0x02708820 (name=?) |
| RogueWaveAudioTracker | 0x0270CFC0 | 45 | 0x0270D074 TargetingEvent |
| SoundWeaponsEvent | 0x027197F8 | **153 (really 10)** | 0x02719A5C SurfaceRenderingRegisterEvent |

## Findings -- claim tableEvery row needs an anchor. Grades: `VERIFIED-DECOMP` / `VERIFIED-PROBE` / `UNVERIFIED`.

| id | claim | evidence | grade |
|----|-------|----------|-------|
| AUDIO-085 | SoundAmbiencePlayer vtable 0x026AF6B0 is exactly 23 slots: slot 23 holds 0x494CCCCD (a constant, not a code pointer), slot 5 is the single type getter 0x012B4510 -> 0x02916B40, and slots 15-19 are the shared noop FUN_01426100 while slots 14/20 are the enable/disable pair | audio.pe.py scan 0x026AF6B0 26; AUDIO-013 | VERIFIED-DECOMP |
| AUDIO-084 | CORRECTION: PresentDayBigScreensSwapAudioTrackEvent vtable 0x0269ABF8 is 10 slots, and 0x0269AC20 is not a second base interface of the event but a separate 8-byte ref-counted object class (ctor FUN_01156500, deleting dtor FUN_01156520, factory FUN_0116d2d0 allocates 8 bytes via FUN_00a085b0 and stores 0x0269AC20); this supersedes AUDIO-008 | FUN_01156500 (part_00131.c:8619-8625); FUN_01156520 (8630-8641); FUN_0116d2d0 (part_00132.c:18040-18077) | VERIFIED-DECOMP |
| AUDIO-083 | CORRECTION: SoundBankEntityComponent vtable 0x01E4C9F8 is 44 slots, not 84 -- slot 44 0x01E4CAA8 is a separate class whose ctor FUN_00524f30 runs a different root base ctor FUN_005d3860 (SoundBankEntityComponent runs FUN_00717cd0) and reinstalls the shared interface vtables 0x01E4C9D0/0x01E4C9C8 at +0x10/+0x14 | FUN_00524f30 (part_00013.c:10940-10951); FUN_00524ee0 (10923-10935) | VERIFIED-DECOMP |
| AUDIO-082 | CORRECTION: SoundBankAIAction vtable 0x01E6D8C0 is 25 slots, not 54 -- slot 25 0x01E6D924 is the primary vtable of a different class whose ctor FUN_007a0990 stores 0x01E6D8C0 into param_1[9] and initialises that embedded sub-object at +0x44/+0x48, and slot 30 0x01E6D938 carries its own type getter 0x027AFBBC | FUN_007a0990 (part_00042.c:11261-11273); FUN_0079e420 (9222-9248); audio.pe.py scan 0x01E6D8C0 60 | VERIFIED-DECOMP |
| AUDIO-081 | SoundWallaCombatDensityAction inherits the AIAction target-selector slots 18-21 (FUN_00411c90/FUN_004169e0 for the selector at this+0xc offset +0xa and FUN_00411cf0/FUN_00416a20 for offset +0x12, both gated on the virtual at +0x3c) and overrides only slot 15, which is 0x00429B10 (mov eax,[ecx+0xc]; test eax,eax; real code, absent from the corpus) | FUN_00411c90 (part_00001.c:1066-1104); FUN_004169e0 (5726-5742); FUN_00411cf0 (1109-1147); FUN_00416a20 (5747-5763); vt_gap_functions.tsv 0x00429B10 first_bytes 8b410c85c0740b83 | VERIFIED-DECOMP |
| AUDIO-080 | SoundWallaCombatDensityAction ctor FUN_0162d320 runs the AIAction base ctor FUN_006c80d0, stores 0x026DC410, sets the dword at +0x20 to 0xbf800000 (-1.0f) and the byte at +0x10 to 0; slot 2 FUN_01630430 reads one u32 into +0x20 and slot 3 FUN_0162d380 copies it | FUN_0162d320 (part_00185.c:1811-1819); FUN_01630430 (3986-3998); FUN_0162d380 (1840-1850) | VERIFIED-DECOMP |
| AUDIO-079 | SoundWallaCombatDensityAction vtable 0x026DC410 is 25 slots: slot 25 is a zero dword and the next table 0x026DC478 starts at slot 26 (26-slot spacing minus the padding dword); its only type getter is slot 5 0x0162A190 = mov eax,[0x029B5BB4]; ret | audio.pe.py scan 0x026DC410 27; vt_gap_functions.tsv 0x0162A190 first_bytes a1 b4 5b 9b 02 c3 | VERIFIED-DECOMP |
| AUDIO-078 | SoundStopOperator slot 15 FUN_006d7370 is the stop path: it reads the sound id from [param_3+0x50], calls FUN_0052da20 then FUN_006f79c0(id,0) and reports state 1; slot 16 FUN_006d72c0 always reports state 0 with this+0x54 | FUN_006d7370 (part_00033.c:7321-7342); FUN_006d72c0 (7268-7278) | VERIFIED-DECOMP |
| AUDIO-077 | SoundStopOperator derives from the SoundPostEventOperator base: ctor FUN_006cac40 runs the same base ctor FUN_005a4610, stores 0x01E63020 and calls FUN_00707480 twice; slot 2 FUN_006c7d70 deserialises the same two embedded objects at +0x30 and +0x54 (PTR_PTR_02794d98 / PTR_PTR_02794d9c) and slot 3 FUN_006cacb0 deep-copies them | FUN_006cac40 (part_00032.c:10108-10116); FUN_006c7d70 (7122-7131); FUN_006cacb0 (10139-10150) | VERIFIED-DECOMP |
| AUDIO-076 | SoundStopOperator vtable 0x01E63020 is 19 slots: slot 19 is a zero dword and the next table 0x01E63070 (ICinematicEntityAnimationClip) starts at slot 20; its only type getter is slot 5 0x006C7DB0 = mov eax,[0x02794DA0]; ret | audio.pe.py scan 0x01E63020 22; vt_gap_functions.tsv 0x006C7DB0 first_bytes a1 a0 4d 79 02 c3 | VERIFIED-DECOMP |
| AUDIO-075 | SoundSpeechOperatorData slots 8 and 10 are not in the corpus but their bytes are: slot 10 0x0049ACB0 is `lea eax,[ecx+0x64]; ret` and slot 8 0x00595660 is `xor eax,eax; mov [ecx+0x10],eax; mov [ecx+0xc],eax` (a shared base virtual referenced by 149 vtables) | vt_gap_functions.tsv first_bytes 0x0049ACB0 = 8d4164c3, 0x00595660 = 33c089411089410c | VERIFIED-DECOMP |
| AUDIO-074 | SoundSpeechOperatorData ctor FUN_0049fce0 runs base FUN_006cd460, stores 0x01E46A40, clears the byte at +0x60 and calls FUN_006f79a0 (field registration) and FUN_006c7ee0; its one data member is the object at +0x60, deserialised by slot 2 FUN_0049ac80 with PTR_PTR_02753f34 and deep-copied by slot 3 FUN_0049acc0 with PTR_PTR_02753f84 | FUN_0049fce0 (part_00007.c:9821-9830); FUN_0049ac80 (4751-4759); FUN_0049acc0 (4764-4774) | VERIFIED-DECOMP |
| AUDIO-073 | SoundSpeechOperatorData vtable 0x01E46A40 is 11 slots: slot 11 is 0x75333025 (not a code pointer) and its only type getter is slot 5 0x00497120 = mov eax,[0x02753F58]; ret | audio.pe.py scan 0x01E46A40 22; vt_gap_functions.tsv 0x00497120 first_bytes a1 58 3f 75 02 c3 | VERIFIED-DECOMP |
| AUDIO-072 | SoundSpeechOperator slot 16 FUN_006d72e0 is a wait guard: when this+0x78 == 0 and this+0xa4 != 0 and (float this+0x80 - FUN_00408f10()) > 0.0005 it returns state 1 (wait) else 0 with the embedded object at this+0x54 | FUN_006d72e0 (part_00033.c:7283-7316) | VERIFIED-DECOMP |
| AUDIO-071 | SoundSpeechOperator slot 15 FUN_004be150 is the post path: when the byte at +0xa8 is 0 and the entity at +0x7c is valid it resolves the sound object through FUN_00695470/FUN_006b28f0/FUN_00752c00/FUN_009ed490/FUN_00774150 and a virtual at +0x14 of *DAT_02ac40f0, then calls FUN_006d9200 | FUN_004be150 (part_00008.c:21765-21819) | VERIFIED-DECOMP |
| AUDIO-070 | SoundSpeechOperator serialises one byte at +0xa8: slot 2 FUN_0049ad30 runs base FUN_006cab30 then reads 1 byte into +0xa8; slot 3 FUN_0049add0 allocates with PTR_PTR_02753f80 (its own slot 5 descriptor), runs base clone FUN_006cabe0 and copies the byte | FUN_0049ad30 (part_00007.c:4790-4802); FUN_0049add0 (4836-4846) | VERIFIED-DECOMP |
| AUDIO-069 | SoundSpeechOperator derives from SoundPostEventOperator: ctor FUN_0049ad70 runs FUN_006c7cb0, stores 0x01E46700, then clears the byte at +0xa8 and the base byte at +0x78 that the base ctor had set to 1 | FUN_0049ad70 (part_00007.c:4807-4815); FUN_006c7cb0 (part_00032.c:7071-7092) | VERIFIED-DECOMP |
| AUDIO-068 | SoundSpeechOperator vtable 0x01E46700 is 19 slots, not the 30 of the spacing bound: slot 19 is 0xBA83126F (not a code pointer), only one type getter exists (slot 5 0x00497130 = mov eax,[0x02753F80]; ret) and the registry's next head 0x01E46778 is 11 dwords further on | audio.pe.py scan 0x01E46700 22; vt_gap_functions.tsv 0x00497130 first_bytes a1 80 3f 75 02 c3 | VERIFIED-DECOMP |
| AUDIO-067 | SoundWeaponsEvent deserialises a ref-counted object at +0x08 (type hash 0x984415e) and a u32 at +0x0c; clone FUN_01a7d470 copies both on top of the AudioBaseEvent copy | FUN_01a7d3d0 (part_00233.c:2613-2626); FUN_01a7d470 (part_00233.c:2659-2670) | VERIFIED-DECOMP |
| AUDIO-066 | SoundWeaponsEvent ctor FUN_01a87b20 runs the AudioBaseEvent base init FUN_00650df0 then stores vtable 0x027197F8, +0x08 = &DAT_04dd5f8c and +0x0c = 0 | FUN_01a87b20 (part_00233.c:12553-12561) | VERIFIED-DECOMP |
| AUDIO-065 | SoundWeaponsEvent vtable 0x027197F8 is 10 slots and not the 120 that vt.py prints: slot 10 FUN_01a7d740 is the deleting dtor of the packed neighbour 0x02719820 (it stores that head), whose slot 5 type getter is 0x027F3204 against SoundWeaponsEvent 0x02A77F3C | audio.pe.py scan 0x027197F8 20; FUN_01a7d740 (part_00233.c:2752-2763) | VERIFIED-DECOMP |
| AUDIO-064 | SoundWeaponsEvent slot 0 FUN_01a7d420 is its deleting dtor: it stores 0x027197F8, releases the ref-counted object at +0x08 (decrement at object+4, delete via FUN_00a094d0 when it reached 0 and the flags at object+8 are clear) and calls FUN_0064d820 | FUN_01a7d420 (part_00233.c:2631-2654) | VERIFIED-DECOMP |
| AUDIO-063 | SoundSetEvent clone FUN_00753f70 allocates with type descriptor PTR_PTR_027a7a64, the same global its slot 5 getter FUN_00752990 loads, then copies +0x08 and +0x0c | FUN_00753f70 (part_00039.c:7722-7733); slot 5 bytes A1 64 7A 7A 02 C3 | VERIFIED-DECOMP |
| AUDIO-062 | SoundSetEvent slot 2 FUN_01786970 runs the base name read FUN_0064d790 then reads two u32 into +0x08 and +0x0c (stream length check of 8 bytes) | FUN_01786970 (part_00199.c:3404-3418) | VERIFIED-DECOMP |
| AUDIO-061 | SoundSetEvent ctor FUN_00753f20 runs the AudioBaseEvent base init FUN_00650df0 then stores vtable 0x01E6A018 with +0x08 = 0 and +0x0c = 0; dtor slot 0 FUN_00753f40 resets the vtable, calls FUN_0064d820 and frees when flag&1 | FUN_00753f20 (part_00039.c:7693-7701); FUN_00753f40 (part_00039.c:7706-7717) | VERIFIED-DECOMP |
| AUDIO-060 | SoundSetEvent vtable 0x01E6A018 is 10 slots: slot 10 FUN_00753fd0 is the deleting dtor of the next table 0x01E6A040 and the type getter at slot 15 is 0x027A7AB0 against SoundSetEvent 0x027A7A64 | audio.pe.py scan 0x01E6A018 23; vt.py boundary candidate +0x28 | VERIFIED-DECOMP |
| AUDIO-059 | SoundRTPC clone slot 3 FUN_00461480 allocates via FUN_00a38120 with type descriptor PTR_PTR_0274d194, identical to the descriptor its slot 5 getter FUN_0045d2e0 loads, and copies +0x08 | FUN_00461480 (part_00004.c:11910-11920); slot 5 bytes A1 94 D1 74 02 C3 | VERIFIED-DECOMP |
| AUDIO-058 | SoundRTPC slot 2 FUN_00461420 reads one u32 from the stream into +0x08; slot 9 FUN_005d1770 zeroes +0x04 | FUN_00461420 (part_00004.c:11881-11893); slot 9 bytes C7 41 04 00 00 00 00 C3 | VERIFIED-DECOMP |
| AUDIO-057 | SoundRTPC ctor FUN_00461460 (duplicated as FUN_0045d2f0) installs vtable 0x01E436BC and writes only +0x04 = 0 and +0x08 = 0, a 12-byte record | FUN_00461460 (part_00004.c:11898-11905); FUN_0045d2f0 (part_00004.c:8044-8052) | VERIFIED-DECOMP |
| AUDIO-056 | SoundRTPC vtable 0x01E436BC is 10 slots and not the 80 that vt.py prints: the raw dwords show a 10-slot block whose slot 5 getter returns 0x0274D194, then 0x01E436E4 starts another block whose slot 5 getter returns 0x0274D1BC, and further ctors FUN_0045d340 / FUN_0045d360 / FUN_0045d390 install 0x01E4370C / 0x01E43734 / 0x01E4375C at 0x28 stride | audio.pe.py scan 0x01E43694 40; FUN_0045d340 (part_00004.c:8069-8079); FUN_0045d360 (8082-8093); FUN_0045d390 (8096-8107) | VERIFIED-DECOMP |
| AUDIO-055 | SoundPostEventOperator slot 7 FUN_016635f0 dispatches virtual +0x1c on the embedded objects at +0x30 and +0x54 then calls FUN_005955d0 | FUN_016635f0 (part_00187.c:10408-10417) | VERIFIED-DECOMP |
| AUDIO-054 | SoundPostEventOperator clone FUN_006cabe0 allocates with PTR_PTR_02794d54 (the slot 5 descriptor global) and deep-copies the embedded objects at +0x30 and +0x54 plus the byte at +0x78 | FUN_006cabe0 (part_00032.c:10091-10103) | VERIFIED-DECOMP |
| AUDIO-053 | SoundPostEventOperator slot 2 FUN_006cab30 runs base reader FUN_00598c10, deserialises the embedded objects at +0x30 (PTR_PTR_02794d48) and +0x54 (PTR_PTR_02794d4c) and reads one byte into +0x78 | FUN_006cab30 (part_00032.c:10044-10058) | VERIFIED-DECOMP |
| AUDIO-052 | SoundPostEventOperator ctor FUN_006c7cb0 runs base ctor FUN_005a4610 and initialises +0x78 = 1, +0x7c = 0, +0x80 = 0x40000000, +0x88 through +0x9c = 0, +0xa0 = 0 and +0xa4 = 0 | FUN_006c7cb0 (part_00032.c:7071-7092) | VERIFIED-DECOMP |
| AUDIO-051 | SoundPostEventOperator vtable 0x01E62FD0 is 19 slots: the raw walk ends on a zero dword at slot 19 and the slot 5 getter 0x006c7ca0 returns 0x02794D54 | audio.pe.py scan 0x01E62FD0 21; slot 5 bytes A1 54 4D 79 02 C3 | VERIFIED-DECOMP |
| AUDIO-050 | SoundPlayClip slot 2 FUN_004f3180 deserialises byte +0xd4, the embedded object at +0x70 (PTR_PTR_0275a424), byte +0xd5 and the handle at +0xd0 (PTR_PTR_0275a42c), then calls FUN_0070ebd0 with (+0xd4 == 0) | FUN_004f3180 (part_00010.c:13109-13129) | VERIFIED-DECOMP |
| AUDIO-049 | SoundPlayClip ctor FUN_004f3210 runs base ctor FUN_00480eb0, installs 0x01E49660, calls FUN_00711e30, sets +0xd0 = 0, byte +0xd4 = 1 and byte +0xd5 = 0 | FUN_004f3210 (part_00010.c:13134-13147) | VERIFIED-DECOMP |
| AUDIO-048 | SoundPlayClip vtable 0x01E49660 is 37 slots and not the 49 that vt.py prints: slot 37 FUN_004efbf0 is a deleting dtor that stores the adjacent head 0x01E496F4, and the following head 0x01E49728 has its own type getter 0x0275A44C against SoundPlayClip 0x0275A430 | FUN_004efbf0 (part_00010.c:10303-10313); audio.pe.py scan 0x01E49660 50 and 0x01E49728 12 | VERIFIED-DECOMP |
| AUDIO-047 | SoundPackagesDLCAddon non-deleting dtor FUN_005cc4d0 frees the array at +0x0c (element count from the ushort at +0x12, stride 4) gated by bits 0x4000 and 0x8000 of the dword at +0x10, the second path through FUN_0080ac30 and a virtual call at +0x14 | FUN_005cc4d0 (part_00020.c:20960-20977) | VERIFIED-DECOMP |
| AUDIO-046 | SoundPackagesDLCAddon slot 2 FUN_005d15c0 only forwards to the base deserialiser FUN_004f0760, and clone FUN_005b31e0 only allocates PTR_PTR_02772d70 and runs the base copy FUN_004ee2d0, so the class adds no serialised fields of its own | FUN_005d15c0 (part_00021.c:1805-1810); FUN_005b31e0 (part_00020.c:433-441) | VERIFIED-DECOMP |
| AUDIO-045 | SoundPackagesDLCAddon ctor FUN_005cded0 runs base ctor FUN_004f4370, stores vtable 0x01E54B60 and calls FUN_00a062a0(0); its deleting dtor slot 0 FUN_005ccf60 calls the non-deleting dtor FUN_005cc4d0 and then frees when flag&1 | FUN_005cded0 (part_00020.c:22327-22334); FUN_005ccf60 (part_00020.c:21520-21528) | VERIFIED-DECOMP |
| AUDIO-044 | SoundPackagesDLCAddon vtable 0x01E54B60 is 18 slots: the raw walk ends on the ASCII dword 0x2E5C2E2E at slot 18, and its slot 5 getter 0x005B0C90 returns 0x02772D70 | audio.pe.py scan 0x01E54B60 27 | VERIFIED-DECOMP |
| AUDIO-043 | SoundLogicEvent slot 2 FUN_01bffd00 only calls the base AudioBaseEvent reader FUN_0064d790, and clone FUN_00754080 only allocates PTR_DAT_027a7af0 and runs the base copy FUN_0064d7d0, so SoundLogicEvent adds no fields | FUN_01bffd00 (part_00247.c:17755-17760); FUN_00754080 (part_00039.c:7805-7813) | VERIFIED-DECOMP |
| AUDIO-042 | SoundLogicEvent ctor FUN_00754030 runs the AudioBaseEvent base init FUN_00650df0 and only stores vtable 0x01E6A074 | FUN_00754030 (part_00039.c:7778-7784) | VERIFIED-DECOMP |
| AUDIO-041 | SoundLogicEvent vtable 0x01E6A074 is 10 slots: the following 10-slot blocks at 0x01E6A09C, 0x01E6A0C4 and 0x01E6A0EC carry their own type descriptor getters (0x027A7AF4, 0x027A7AF8, 0x027A7AFC against SoundLogicEvent 0x027A7AF0) and reuse the same slot-0 dtor FUN_00754050 | audio.pe.py scan 0x01E6A074 40; FUN_00754050 (part_00039.c:7789-7800) | VERIFIED-DECOMP |
| AUDIO-040 | SoundDebugOptions slot 2 FUN_005b48c0 deserialises into 24 globals and not into the object: 17 bytes (DAT_02772602 through DAT_027732c3), four dwords (_DAT_02ac180c, _DAT_02ac1c10, DAT_02ac1c14, DAT_02ac1c18) and DAT_02ac1c38, _DAT_02ac1c3c, DAT_02ac1c3a; the length check is 0x27 bytes | FUN_005b48c0 (part_00020.c:1882-1937) | VERIFIED-DECOMP |
| AUDIO-039 | SoundDebugOptions has no instance fields: ctor FUN_005b4a50 only stores vtable 0x01E544DC and clone FUN_005b4a90 only allocates PTR_PTR_02773474 and calls FUN_00a2b630 | FUN_005b4a50 (part_00020.c:1942-1947); FUN_005b4a90 (part_00020.c:1968-1977) | VERIFIED-DECOMP |
| AUDIO-038 | SoundDebugOptions dtor FUN_005b4a60 stores the vtable, calls FUN_00a1c980 and frees when flag&1 | FUN_005b4a60 (part_00020.c:1952-1963) | VERIFIED-DECOMP |
| AUDIO-037 | SoundDebugOptions vtable 0x01E544DC is 8 slots: slot 8 FUN_005b4b80 is the deleting dtor of the next table 0x01E544FC and the next type getter is 0x0277358C against SoundDebugOptions 0x02773474 | audio.pe.py scan 0x01E544DC 43 | VERIFIED-DECOMP |
| AUDIO-036 | SoundCombatMusicAction dtor FUN_017d7c30 releases the ref-counted object at +0x20 (decrement at object+8, delete via FUN_00a0c160) then calls the AIAction dtor FUN_006c6cb0 | FUN_017d7c30 (part_00203.c:3849-3872) | VERIFIED-DECOMP |
| AUDIO-035 | SoundCombatMusicAction slot 7 FUN_015972c0 is the clear/stop path: it releases the object at +0x20, stores &DAT_04dd5f8c and calls thunk_FUN_009f2eb0 | FUN_015972c0 (part_00179.c:3073-3093) | VERIFIED-DECOMP |
| AUDIO-034 | SoundCombatMusicAction slot 2 FUN_017cb890 runs the AIAction reader FUN_006cb180 then reads a ref-counted object into +0x20 with type hash 0x3c69d179 (PTR_PTR_029f9c60); clone FUN_017ce510 allocates PTR_PTR_029f9c64 and deep-copies +0x20 | FUN_017cb890 (part_00202.c:9757-9765); FUN_017ce510 (part_00202.c:12456-12466) | VERIFIED-DECOMP |
| AUDIO-033 | SoundCombatMusicAction ctor FUN_017dc530 runs the AIAction base ctor FUN_006c80d0, stores vtable 0x026F7020, +0x20 = &DAT_04dd5f8c, +0x08 = 1 and byte +0x10 = 0 | FUN_017dc530 (part_00203.c:8715-8724) | VERIFIED-DECOMP |
| AUDIO-032 | SoundCombatMusicAction vtable 0x026F7020 is 25 slots: slot 25 FUN_017d7e20 is the deleting dtor of the next table 0x026F7084 and the next type getter is 0x029FA118 against 0x029F9C64 | audio.pe.py scan 0x026F7020 56 | VERIFIED-DECOMP |
| AUDIO-031 | SoundBanksEvent dtor FUN_007d6cb0 releases the ref-counted object at +0x08 (decrement at object+4, delete via FUN_00a094d0 when it reached 0 and the flags at object+8 are clear) then calls FUN_0064d820 | FUN_007d6cb0 (part_00045.c:1927-1950) | VERIFIED-DECOMP |
| AUDIO-030 | SoundBanksEvent slot 2 FUN_007d0700 reads byte +0x0c and then a ref-counted sound-bank handle into +0x08 with type hash 0x49f387b1 -- the same hash SoundBankAIAction uses for its bank handle at +0x24, though the type pointer differs (PTR_PTR_027b8504 against PTR_PTR_027afb90) | FUN_007d0700 (part_00044.c:8348-8361); AUDIO-021 | VERIFIED-DECOMP |
| AUDIO-029 | SoundBanksEvent ctor FUN_007dae30 runs the AudioBaseEvent base init FUN_00650df0, stores vtable 0x01E71F54, +0x08 = &DAT_04dd5f8c and byte +0x0c = 0 | FUN_007dae30 (part_00045.c:5861-5869) | VERIFIED-DECOMP |
| AUDIO-028 | SoundBanksEvent vtable 0x01E71F54 is 10 slots: slot 10 FUN_007d6d00 is the deleting dtor of the next table 0x01E71F7C and the next type getter is 0x027B8530 against 0x027B8508 | audio.pe.py scan 0x01E71F54 26; FUN_007d6d00 (part_00045.c:1955-1978) | VERIFIED-DECOMP |
| AUDIO-027 | DISAGREEMENT WITH THE FLEET BRIEF: the vt.py upper bound is not a length. For SoundRTPC, SoundPlayClip and SoundWeaponsEvent the brief's 80 / 49 / 120 are exactly vt.py's upper bounds, and the raw dword walk gives 10 / 37 / 10 because each walk crosses packed sibling tables that reuse one slot-0 dtor so no boundary is detectable by the tool | audio.pe.py scan of 0x01E43694, 0x01E49660 and 0x027197F8 (static read of the exe) | VERIFIED-DECOMP |
| AUDIO-026 | SoundBanksDLCAddon slot 2 FUN_005b0ca0 runs the base reader FUN_004f0760 then deserialises the container at +0x0c (PTR_PTR_02772d74); clone FUN_005b3280 allocates PTR_PTR_02772d98 and deep-copies +0x0c with FUN_00a27530 | FUN_005b0ca0 (part_00019.c:14708-14716); FUN_005b3280 (part_00020.c:463-473) | VERIFIED-DECOMP |
| AUDIO-025 | SoundBanksDLCAddon ctor FUN_005b6a50 runs base ctor FUN_004f4370, stores vtable 0x01E54230, calls FUN_00520ad0 and sets byte +0x1c = 0; the vtable is 18 slots because slot 18 FUN_005b32f0 is the deleting dtor of the next table 0x01E54278 (store confirmed by who.py) | FUN_005b6a50 (part_00020.c:3985-3993); FUN_005b3240 (part_00020.c:446-458); audio.pe.py scan 0x01E54230 42 | VERIFIED-DECOMP |
| AUDIO-024 | SoundBankEntityComponent slot 7 FUN_00508750 rebuilds the component state: FUN_00590a80/FUN_00593b00 on this+0xc, then a virtual dispatch through (*(this+0x10))+0x1c | FUN_00508750 (part_00012.c:94-111) | VERIFIED-DECOMP |
| AUDIO-023 | SoundBankEntityComponent holds its bank list at +0x10, deserialised by slot 2 FUN_00515420 which then sets byte +0x20 = 1 and +0x24 = (uint)*(ushort*)(this+0x1e); slot 3 FUN_0050d500 deep-copies +0x10 with FUN_00a27530 | FUN_00515420 (part_00012.c:12330-12340); FUN_0050d500 (part_00012.c:5085-5095) | VERIFIED-DECOMP |
| AUDIO-022 | SoundBankEntityComponent ctor FUN_00524ee0 installs vtable 0x01E4C9F8 plus three embedded sub-object vtables at +0x0c, +0x10 and +0x14, zeroes the ushort at +0x20 and sets +0x24 = 0xffffffff | FUN_00524ee0 (part_00013.c:10923-10935); vtable reference at part_00013.c:10927 per who.py --class SoundBankEntityComponent | VERIFIED-DECOMP |
| AUDIO-021 | SoundBankAIAction serialises two members: the u32 at +0x20 and the ref-counted bank handle at +0x24 (type hash 0x49f387b1); clone copies both and the dtor releases +0x24 | FUN_0079d310 (part_00042.c:8160-8173); FUN_0079d360 (part_00042.c:8178-8189); FUN_0079e3d0 (part_00042.c:9194-9217) | VERIFIED-DECOMP |
| AUDIO-020 | SoundBankAIAction ctor FUN_007a0960 sets vtable 0x01E6D8C0 with +0x08 = 1, +0x20 = 0 and +0x24 = &DAT_04dd5f8c, on top of base FUN_006c80d0 which stores vtable 0x01e62558 and the target selector strings 'Target Entity' (+0x14) and 'Entity2' (+0x18) | FUN_007a0960 (part_00042.c:11247-11256); FUN_006c80d0 (part_00032.c:7399-7413) | VERIFIED-DECOMP |
| AUDIO-019 | SoundAmbienceTriggerEventSeed slot 8 FUN_00763740 is its trigger entry: gated on FUN_00416300(), stores a ref-counted object into (*(this+0x04))+0x0c, then schedules via FUN_007431e0, which turns the float at +0x08 into a millisecond delay with FUN_0064a000 | FUN_00763740 (part_00040.c:589-642); FUN_007431e0 (part_00038.c:10733-10782) | VERIFIED-DECOMP |
| AUDIO-018 | SoundAmbienceTriggerEventSeed adds no fields: its ctor FUN_00754480 only runs base ctor FUN_00735500 (vtable 0x01e6872c, +0x04/+0x08/+0x0c zeroed, byte +0x10 = 1) and stores vtable 0x01E6A1C0 | FUN_00754480 (part_00039.c:8076-8082); FUN_00735500 (part_00037.c:15469-15480) | VERIFIED-DECOMP |
| AUDIO-017 | SoundAmbienceTriggerEventSeed vtable 0x01E6A1C0 has 13 slots; vt.py's 57 rows over-read into StreamingInstallWorldAvailableEvent (next registered vtable 0x01E6A1F4) | vt.py --class SoundAmbienceTriggerEventSeed; bf-coop/logs/ai/vt_class_map.txt next entry after 0x01E6A1C0 = 0x01E6A1F4 name=StreamingInstallWorldAvailableEvent | VERIFIED-DECOMP |
| AUDIO-016 | SoundAmbienceSetInstance vtable 0x027087F8 is 10 slots (bounded by the next registered vtable 0x02708820), so vt.py's 52 rows are an over-read into the neighbouring vtables (rows 52-57 are ASCII 'meunDatabase') | vt.py --class SoundAmbienceSetInstance; bf-coop/logs/ai/vt_class_map.txt next entry after 0x027087F8 = 0x02708820 | VERIFIED-DECOMP |
| AUDIO-015 | SoundAmbienceSetInstance ctor FUN_0194ec90 stores vtable 0x027087F8, +0x14 = &DAT_04dd5f8c (empty shared ref) and +0x18 = 0; slot 2 deserialises a ref-counted handle into +0x14 with type hash 0x3cfd0bbb and slot 3 deep-copies it with FUN_00a2d870 | FUN_0194ec90 (part_00219.c:8348-8358); FUN_01945070 (part_00218.c:20838-20846); FUN_0194b980 (part_00219.c:5131-5141) | VERIFIED-DECOMP |
| AUDIO-014 | SoundAmbiencePlayer has a 23-slot vtable (0x026AF6B0..0x026AF70B) and derives from the base class whose ctor FUN_006383f0 installs vtable 0x01e5aca0 with only +0x04 initialised | vt.py --class SoundAmbiencePlayer (23 rows, last at 0x026AF70C which resolves to class None); FUN_006383f0 (part_00026.c:475-483) | VERIFIED-DECOMP (23 slots = vt.py scan end; the registry gives no tighter bound -- next registered vtable is 0x026AFE60) |
| AUDIO-013 | SoundAmbiencePlayer slot 14 FUN_012b4520 and slot 20 FUN_012b4560 are the enable/disable pair that adds/removes the player in a global listener container (FUN_0066cd30 / FUN_0066ce20) and that touches the embedded member at +0x58 and the callback block at +0x14 | FUN_012b4520 (part_00145.c:3357-3370); FUN_012b4560 (part_00145.c:3375-3389); FUN_0066cd30 (part_00028.c:13613-13668); FUN_0066ce20 (part_00028.c:13673-13701) | VERIFIED-DECOMP |
| AUDIO-012 | SoundAmbiencePlayer is a process-wide singleton: its ctor writes the object pointer to global DAT_04deede0 | FUN_013096d0 (part_00148.c:24634-24659), store 'DAT_04deede0 = in_ECX' after the vtable 0x026AF6B0 store at part_00148.c:24642 (who.py --class SoundAmbiencePlayer) | VERIFIED-DECOMP |
| AUDIO-011 | RogueWaveAudioTracker slot 2 FUN_019a9090 deserialises exactly one u32 from the stream into +0x140 and slot 3 FUN_019a9150 clones the object by FUN_00a38120(PTR_PTR_02a51ea0) + FUN_0078d220 base copy + copy of +0x140 | FUN_019a9090 (part_00223.c:3600-3612); FUN_019a9150 (part_00223.c:3649-3659) | VERIFIED-DECOMP |
| AUDIO-010 | RogueWaveAudioTracker ctor FUN_019a90d0 installs vtable 0x0270CFC0 and initialises +0x140 = 0x3f4ccccd (float 0.8f), +0x144 = 0, +0x148 = 0, byte +0x14c = 0, +0x150 = 0 | FUN_019a90d0 (part_00223.c:3617-3628); vtable constant referenced at part_00223.c:3621 per who.py --class RogueWaveAudioTracker | VERIFIED-DECOMP |
| AUDIO-009 | RogueWaveAudioTracker vtable 0x0270CFC0 has 45 slots; entries 45-54 read by vt.py are the adjacent TargetingEvent vtable 0x0270D074 (vtable+0xB4) | vt.py --class RogueWaveAudioTracker (55 rows, slot 45 = FUN_019a92b0 installing PTR_FUN_0270d074); vt.py 0x0270D074 --json -> class TargetingEvent, classid 2AF79ED3, slot 0 = 0x019A92B0 | VERIFIED-DECOMP |
| AUDIO-008 | PresentDayBigScreensSwapAudioTrackEvent carries a second base interface with vtable 0x0269AC20 whose deleting dtor occupies slot [10] of the primary vtable | FUN_01156520 (part_00131.c:8630-8641) | VERIFIED-DECOMP (SUPERSEDED by AUDIO-084: 0x0269AC20 is a separate 8-byte ref-counted class and the event table is 10 slots) |
| AUDIO-007 | PresentDayBigScreensSwapAudioTrackEvent adds one serialized member at +0x08, read by slot 2 FUN_0114A9B0 with descriptor PTR_PTR_028D4580 and deep-copied by slot 3 FUN_011564B0 via FUN_00a275a0(new+8, this+8, stream) | FUN_0114A9B0 (part_00131.c:3-17); FUN_011564B0 (part_00131.c:8602-8614) | VERIFIED-DECOMP |
| AUDIO-006 | AudioEvent clone slot 3 FUN_00756230 allocates a new event with type descriptor PTR_DAT_027a79c0 and then runs the AudioBaseEvent clone FUN_00756160 on it | FUN_00756230 (part_00039.c:9569-9577) | VERIFIED-DECOMP |
| AUDIO-005 | AudioEvent is used as a container element type: FUN_00596960 resizes an array with element stride 0x2c and constructs each element via FUN_007561F0 | FUN_00596960 (part_00018.c:5990-6023) | VERIFIED-DECOMP |
| AUDIO-004 | AudioEvent adds no fields to AudioBaseEvent: ctor FUN_007561F0 repeats the base ctor body and only swaps the vtable to 0x01E530F8, and its deserialize override FUN_007561E0 forwards unchanged to FUN_007560B0 | FUN_007561F0 (part_00039.c:9549-9564); FUN_007561E0 (part_00039.c:9541-9546) | VERIFIED-DECOMP |
| AUDIO-003 | AudioBaseEvent slot 7 FUN_007528F0 dispatches a virtual call through +0x1c of the object held at +0x04, which is the only vtable slot that reaches the event name reference | FUN_007528F0 (part_00039.c:6071-6077) | VERIFIED-DECOMP |
| AUDIO-002 | AudioBaseEvent serialises exactly three members: the base-name reference at +0x04 (FUN_0064d790, type hash 0xbb96607d), a u32 at +0x0c, and a 3-bit value stored in +0x10 bits 25-27 taken from the low 3 bits of the next stream dword | FUN_007560B0 (part_00039.c:9472-9497) + FUN_0064D790 (part_00027.c:2483-2493) | VERIFIED-DECOMP |
| AUDIO-001 | AudioBaseEvent ctor FUN_00756120 sets vtable 0x01E53068, zeroes +0x08 and +0x0c, and masks the u32 at +0x10 with 0xf1fffffe (clearing bit 0 and the 3-bit flag field at bits 25-27) | FUN_00756120 (part_00039.c:9502-9514) | VERIFIED-DECOMP |
| | | | |

## Data layouts (evidence only)
| type | offset | field | size | write site | read site | grade |
|---|---|--:|---|---|---|---|
| `SoundAmbiencePlayer` | +0x14 | callback block (first fp 0x1304650) | 8 | FUN_013096d0 | FUN_012b4520 / FUN_012b4560 via FUN_0065c570 / FUN_00660a50 | VERIFIED-DECOMP |
| `SoundAmbiencePlayer` | +0x58 | embedded member, vtable &PTR_LAB_026ad124 | 4 | FUN_013096d0 | FUN_012b4520 / FUN_012b4560 via FUN_00796370 / FUN_0078c570 | VERIFIED-DECOMP |
| `SoundAmbiencePlayer` | +0x5c | self pointer | 4 | FUN_013096d0 | (callback payload) | VERIFIED-DECOMP |
| `RogueWaveAudioTracker` | +0x140 | float, default 0.8f | 4 | FUN_019a90d0 | FUN_019a9090 (deser) / FUN_019a9150 (clone) | VERIFIED-DECOMP |
| `RogueWaveAudioTracker` | +0x148 | tracked-entity marker dword | 4 | FUN_019b2e80 | FUN_019b2f20 | VERIFIED-DECOMP |
| `SoundAmbienceSetInstance` | +0x14 | ref-counted set/name handle (default &DAT_04dd5f8c) | 4 | FUN_0194ec90 | FUN_01945070 / FUN_0194b980 / FUN_0194ed00 | VERIFIED-DECOMP |
| `SoundBankAIAction` | +0x20 | u32 parameter | 4 | FUN_0079d310 | FUN_0079d360 | VERIFIED-DECOMP |
| `SoundBankAIAction` | +0x24 | ref-counted sound-bank handle | 4 | FUN_007a0960 / FUN_0079d310 | FUN_0079e3d0 | VERIFIED-DECOMP |
| `SoundBankEntityComponent` | +0x10 | bank-list container, embedded vtable &PTR_FUN_01e4c9d0 | 4 | FUN_00524ee0 | FUN_00508750 / FUN_00515420 / FUN_0050d500 | VERIFIED-DECOMP |
| `SoundBankEntityComponent` | +0x24 | u32 (default 0xffffffff), refreshed from the ushort at +0x1e | 4 | FUN_00524ee0 | FUN_00515420 | VERIFIED-DECOMP |

| `SoundRTPC` | +0x08 | u32 read from the stream, allocation type PTR_PTR_0274d194 | 4 | FUN_00461460 | FUN_00461420 / FUN_00461480 | VERIFIED-DECOMP |
| `SoundBanksDLCAddon` | +0x0c | container deserialised with element type PTR_PTR_02772d74 | 4 | base ctor FUN_004f4370 (no explicit init in FUN_005b6a50) | FUN_005b0ca0 / FUN_005b3280 / FUN_008c6130 | VERIFIED-DECOMP |
| `SoundBanksEvent` | +0x08 | ref-counted sound-bank handle, type hash 0x49f387b1 | 4 | FUN_007dae30 / FUN_007d0700 | FUN_007d6cb0 / FUN_007d0750 | VERIFIED-DECOMP |
| `SoundBanksEvent` | +0x0c | byte | 1 | FUN_007dae30 | FUN_007d0700 / FUN_007d0750 | VERIFIED-DECOMP |
| `SoundCombatMusicAction` | +0x20 | ref-counted sound reference, type hash 0x3c69d179 | 4 | FUN_017dc530 / FUN_017cb890 | FUN_017d7c30 / FUN_015972c0 / FUN_017ce510 | VERIFIED-DECOMP |
| `SoundPlayClip` | +0x70 | embedded object deserialised with PTR_PTR_0275a424 | 4 | base ctor FUN_00480eb0 (no explicit init in FUN_004f3210) | FUN_004f3180 / FUN_004efa60 / FUN_004eddc0 | VERIFIED-DECOMP |
| `SoundPlayClip` | +0xd0 | handle deserialised with PTR_PTR_0275a42c | 4 | FUN_004f3210 | FUN_004f3180 / FUN_004efa60 | VERIFIED-DECOMP |
| `SoundPlayClip` | +0xd4 | byte; deserialiser then calls FUN_0070ebd0 with (+0xd4 == 0) | 1 | FUN_004f3210 | FUN_004f3180 / FUN_004efa60 | VERIFIED-DECOMP |
| `SoundPlayClip` | +0xd5 | byte | 1 | FUN_004f3210 | FUN_004f3180 / FUN_004efa60 | VERIFIED-DECOMP |
| `SoundPostEventOperator` | +0x30 | embedded object deserialised with PTR_PTR_02794d48 | 4 | base ctor FUN_005a4610 (no explicit init in FUN_006c7cb0) | FUN_006cab30 / FUN_006cabe0 / FUN_016635f0 | VERIFIED-DECOMP |
| `SoundPostEventOperator` | +0x54 | embedded object deserialised with PTR_PTR_02794d4c | 4 | base ctor FUN_005a4610 | FUN_006cab30 / FUN_006cabe0 / FUN_016635f0 | VERIFIED-DECOMP |
| `SoundPostEventOperator` | +0x78 | byte, default 1 | 1 | FUN_006c7cb0 | FUN_006cab30 / FUN_006cabe0 | VERIFIED-DECOMP |
| `SoundSetEvent` | +0x08 | u32 | 4 | FUN_00753f20 | FUN_01786970 / FUN_00753f70 | VERIFIED-DECOMP |
| `SoundSetEvent` | +0x0c | u32 | 4 | FUN_00753f20 | FUN_01786970 / FUN_00753f70 | VERIFIED-DECOMP |
| `SoundWeaponsEvent` | +0x08 | ref-counted object, type hash 0x984415e (PTR_PTR_02a77f80) | 4 | FUN_01a87b20 | FUN_01a7d3d0 / FUN_01a7d420 / FUN_01a7d470 | VERIFIED-DECOMP |
| `SoundWeaponsEvent` | +0x0c | u32 | 4 | FUN_01a87b20 | FUN_01a7d3d0 / FUN_01a7d470 | VERIFIED-DECOMP |
| `SoundSpeechOperator` | +0x78 | byte inherited from SoundPostEventOperator, cleared to 0 by this class | 1 | FUN_0049ad70 | FUN_006d72e0 | VERIFIED-DECOMP |
| `SoundSpeechOperator` | +0xa8 | byte, "already emitted" flag | 1 | FUN_0049ad70 / FUN_0049ad30 | FUN_004be150 (gate) / FUN_0049add0 (copy) | VERIFIED-DECOMP |
| `SoundSpeechOperator` | +0x80 | float countdown upper bound compared with FUN_00408f10() | 4 | base ctor FUN_006c7cb0 (0x40000000 = 2.0f) | FUN_006d72e0 | VERIFIED-DECOMP |
| `SoundSpeechOperator` | +0xa4 | dword gate for the wait path | 4 | base ctor FUN_006c7cb0 | FUN_006d72e0 | VERIFIED-DECOMP |
| `SoundSpeechOperatorData` | +0x60 | embedded object deserialised with PTR_PTR_02753f34 / copied with PTR_PTR_02753f84 | 4 | FUN_0049fce0 (byte cleared) | FUN_0049ac80 / FUN_0049acc0 / 0x0049ACB0 (lea eax,[ecx+0x64]) | VERIFIED-DECOMP |
| `SoundStopOperator` | +0x30 | embedded object deserialised with PTR_PTR_02794d98 | 4 | base ctor FUN_005a4610 (no explicit init in FUN_006cac40) | FUN_006c7d70 / FUN_006cacb0 | VERIFIED-DECOMP |
| `SoundStopOperator` | +0x54 | embedded object deserialised with PTR_PTR_02794d9c | 4 | base ctor FUN_005a4610 | FUN_006c7d70 / FUN_006cacb0 / FUN_006d72c0 (returned) | VERIFIED-DECOMP |
| `SoundWallaCombatDensityAction` | +0x20 | float/u32 density parameter, default 0xbf800000 (-1.0f) | 4 | FUN_0162d320 | FUN_01630430 (write) / FUN_0162d380 (copy) -- no in-class reader | VERIFIED-DECOMP |
| `SoundWallaCombatDensityAction` | +0x10 | byte, set to 0 by the ctor (same slot as SoundBankAIAction +0x08/+0x10 family) | 1 | FUN_0162d320 | none in the class | VERIFIED-DECOMP |

## Function naming map
| address | old name | new name | evidence |
|---|---|---|---|
| 0x019a90d0 | FUN_019a90d0 | Audio_RogueWaveAudioTracker_Ctor | who.py --class RogueWaveAudioTracker; vtable store at part_00223.c:3621 |
| 0x019a9090 | FUN_019a9090 | Audio_RogueWaveAudioTracker_Deserialize | slot 2, AUDIO-011 |
| 0x019a9150 | FUN_019a9150 | Audio_RogueWaveAudioTracker_Clone | slot 3, AUDIO-011 |
| 0x019b2e80 | FUN_019b2e80 | Audio_RogueWaveAudioTracker_TrackEntity | slot 40, reads +0x148/+0x08 |
| 0x019b2f20 | FUN_019b2f20 | Audio_RogueWaveAudioTracker_UntrackEntity | slot 41, clears +0x148 |
| 0x013096d0 | FUN_013096d0 | Audio_SoundAmbiencePlayer_CtorSingleton | AUDIO-012 |
| 0x0130ba60 | FUN_0130ba60 | Audio_SoundAmbiencePlayer_Create | sole caller of FUN_013096d0 |
| 0x012b4520 | FUN_012b4520 | Audio_SoundAmbiencePlayer_Enable | AUDIO-013 |
| 0x012b4560 | FUN_012b4560 | Audio_SoundAmbiencePlayer_Disable | AUDIO-013 |
| 0x0194ec90 | FUN_0194ec90 | Audio_SoundAmbienceSetInstance_Ctor | AUDIO-015 |
| 0x01945070 | FUN_01945070 | Audio_SoundAmbienceSetInstance_Deserialize | slot 2, hash 0x3cfd0bbb |
| 0x0194b980 | FUN_0194b980 | Audio_SoundAmbienceSetInstance_Clone | slot 3 |
| 0x0194ed00 | FUN_0194ed00 | Audio_SoundAmbienceSetInstance_ResetInstance | slot 7 |
| 0x00754480 | FUN_00754480 | Audio_SoundAmbienceTriggerEventSeed_Ctor | AUDIO-018 |
| 0x00763740 | FUN_00763740 | Audio_SoundAmbienceTriggerEventSeed_Trigger | slot 8, AUDIO-019 |
| 0x007a0960 | FUN_007a0960 | Audio_SoundBankAIAction_Ctor | AUDIO-020 |
| 0x0079d310 | FUN_0079d310 | Audio_SoundBankAIAction_Deserialize | AUDIO-021 |
| 0x0079d360 | FUN_0079d360 | Audio_SoundBankAIAction_Clone | AUDIO-021 |
| 0x00524ee0 | FUN_00524ee0 | Audio_SoundBankEntityComponent_Ctor | AUDIO-022 |
| 0x00515420 | FUN_00515420 | Audio_SoundBankEntityComponent_Deserialize | AUDIO-023 |
| 0x0050d500 | FUN_0050d500 | Audio_SoundBankEntityComponent_Clone | AUDIO-023 |
| 0x00508750 | FUN_00508750 | Audio_SoundBankEntityComponent_Rebuild | slot 7, AUDIO-024 |

| 0x00461460 | FUN_00461460 | Audio_SoundRTPC_Ctor | AUDIO-057 |
| 0x0045d2f0 | FUN_0045d2f0 | Audio_SoundRTPC_Ctor_dup | AUDIO-057 |
| 0x00461420 | FUN_00461420 | Audio_SoundRTPC_Deserialize | AUDIO-058 |
| 0x00461480 | FUN_00461480 | Audio_SoundRTPC_Clone | AUDIO-059 |
| 0x0045d2e0 | FUN_0045d2e0 | Audio_SoundRTPC_TypeDescriptor | AUDIO-056 |
| 0x00461560 | FUN_00461560 | Audio_SoundRTPC_Slot0_BaseDeletingDtor | AUDIO-056 (stores 0x01E4366C) |
| 0x005b6a50 | FUN_005b6a50 | Audio_SoundBanksDLCAddon_Ctor | AUDIO-025 |
| 0x005b3240 | FUN_005b3240 | Audio_SoundBanksDLCAddon_DeletingDtor | AUDIO-025 |
| 0x005b0ca0 | FUN_005b0ca0 | Audio_SoundBanksDLCAddon_Deserialize | AUDIO-026 |
| 0x005b3280 | FUN_005b3280 | Audio_SoundBanksDLCAddon_Clone | AUDIO-026 |
| 0x008c6130 | FUN_008c6130 | Audio_SoundBanksDLCAddon_ApplyContainer | AUDIO-026 (slot 7) |
| 0x007dae30 | FUN_007dae30 | Audio_SoundBanksEvent_Ctor | AUDIO-029 |
| 0x007d6cb0 | FUN_007d6cb0 | Audio_SoundBanksEvent_DeletingDtor | AUDIO-031 |
| 0x007d0700 | FUN_007d0700 | Audio_SoundBanksEvent_Deserialize | AUDIO-030 |
| 0x007d0750 | FUN_007d0750 | Audio_SoundBanksEvent_Clone | AUDIO-030 |
| 0x017dc530 | FUN_017dc530 | Audio_SoundCombatMusicAction_Ctor | AUDIO-033 |
| 0x017d7c30 | FUN_017d7c30 | Audio_SoundCombatMusicAction_DeletingDtor | AUDIO-036 |
| 0x017cb890 | FUN_017cb890 | Audio_SoundCombatMusicAction_Deserialize | AUDIO-034 |
| 0x017ce510 | FUN_017ce510 | Audio_SoundCombatMusicAction_Clone | AUDIO-034 |
| 0x015972c0 | FUN_015972c0 | Audio_SoundCombatMusicAction_Clear | AUDIO-035 (slot 7) |
| 0x005b4a50 | FUN_005b4a50 | Audio_SoundDebugOptions_Ctor | AUDIO-039 |
| 0x005b4a60 | FUN_005b4a60 | Audio_SoundDebugOptions_DeletingDtor | AUDIO-038 |
| 0x005b48c0 | FUN_005b48c0 | Audio_SoundDebugOptions_DeserializeIntoGlobals | AUDIO-040 |
| 0x005b4a90 | FUN_005b4a90 | Audio_SoundDebugOptions_Clone | AUDIO-039 |
| 0x00754030 | FUN_00754030 | Audio_SoundLogicEvent_Ctor | AUDIO-042 |
| 0x00754050 | FUN_00754050 | Audio_SoundLogicEvent_DeletingDtor | AUDIO-041 |
| 0x01bffd00 | FUN_01bffd00 | Audio_SoundLogicEvent_DeserializeForwarder | AUDIO-043 |
| 0x00754080 | FUN_00754080 | Audio_SoundLogicEvent_Clone | AUDIO-043 |
| 0x005cded0 | FUN_005cded0 | Audio_SoundPackagesDLCAddon_Ctor | AUDIO-045 |
| 0x005ccf60 | FUN_005ccf60 | Audio_SoundPackagesDLCAddon_DeletingDtor | AUDIO-045 |
| 0x005cc4d0 | FUN_005cc4d0 | Audio_SoundPackagesDLCAddon_Dtor | AUDIO-047 |
| 0x005d15c0 | FUN_005d15c0 | Audio_SoundPackagesDLCAddon_DeserializeForwarder | AUDIO-046 |
| 0x005b31e0 | FUN_005b31e0 | Audio_SoundPackagesDLCAddon_Clone | AUDIO-046 |
| 0x004f3210 | FUN_004f3210 | Audio_SoundPlayClip_Ctor | AUDIO-049 |
| 0x004efa20 | FUN_004efa20 | Audio_SoundPlayClip_DeletingDtor | AUDIO-048 |
| 0x004f3180 | FUN_004f3180 | Audio_SoundPlayClip_Deserialize | AUDIO-050 |
| 0x004efa60 | FUN_004efa60 | Audio_SoundPlayClip_Clone | AUDIO-050 |
| 0x004eddc0 | FUN_004eddc0 | Audio_SoundPlayClip_Refresh | AUDIO-050 (slot 7) |
| 0x006c7cb0 | FUN_006c7cb0 | Audio_SoundPostEventOperator_Ctor | AUDIO-052 |
| 0x006c7d20 | FUN_006c7d20 | Audio_SoundPostEventOperator_Ctor2 | AUDIO-052 |
| 0x006caba0 | FUN_006caba0 | Audio_SoundPostEventOperator_DeletingDtor | AUDIO-052 |
| 0x006cab30 | FUN_006cab30 | Audio_SoundPostEventOperator_Deserialize | AUDIO-053 |
| 0x006cabe0 | FUN_006cabe0 | Audio_SoundPostEventOperator_Clone | AUDIO-054 |
| 0x016635f0 | FUN_016635f0 | Audio_SoundPostEventOperator_Commit | AUDIO-055 (slot 7) |
| 0x00753f20 | FUN_00753f20 | Audio_SoundSetEvent_Ctor | AUDIO-061 |
| 0x00753f40 | FUN_00753f40 | Audio_SoundSetEvent_DeletingDtor | AUDIO-061 |
| 0x01786970 | FUN_01786970 | Audio_SoundSetEvent_Deserialize | AUDIO-062 |
| 0x00753f70 | FUN_00753f70 | Audio_SoundSetEvent_Clone | AUDIO-063 |
| 0x01a87b20 | FUN_01a87b20 | Audio_SoundWeaponsEvent_Ctor | AUDIO-066 |
| 0x01a7d420 | FUN_01a7d420 | Audio_SoundWeaponsEvent_DeletingDtor | AUDIO-064 |
| 0x01a7d3d0 | FUN_01a7d3d0 | Audio_SoundWeaponsEvent_Deserialize | AUDIO-067 |
| 0x01a7d470 | FUN_01a7d470 | Audio_SoundWeaponsEvent_Clone | AUDIO-067 |
| 0x0049ad70 | FUN_0049ad70 | Audio_SoundSpeechOperator_Ctor | AUDIO-069 |
| 0x0049ada0 | FUN_0049ada0 | Audio_SoundSpeechOperator_DeletingDtor | AUDIO-068 (slot 0) |
| 0x0049ad30 | FUN_0049ad30 | Audio_SoundSpeechOperator_Deserialize | AUDIO-070 |
| 0x0049add0 | FUN_0049add0 | Audio_SoundSpeechOperator_Clone | AUDIO-070 |
| 0x004be150 | FUN_004be150 | Audio_SoundSpeechOperator_PostSpeech | AUDIO-071 (slot 15) |
| 0x006d72e0 | FUN_006d72e0 | Audio_SoundSpeechOperator_WaitGuard | AUDIO-072 (slot 16) |
| 0x00497130 | FUN_00497130 | Audio_SoundSpeechOperator_TypeDescriptor | AUDIO-068 (bytes a1 80 3f 75 02 c3) |
| 0x0049fce0 | FUN_0049fce0 | Audio_SoundSpeechOperatorData_Ctor | AUDIO-074 |
| 0x0049fd10 | FUN_0049fd10 | Audio_SoundSpeechOperatorData_DeletingDtor | AUDIO-073 (slot 0) |
| 0x0049ac80 | FUN_0049ac80 | Audio_SoundSpeechOperatorData_Deserialize | AUDIO-074 |
| 0x0049acc0 | FUN_0049acc0 | Audio_SoundSpeechOperatorData_Clone | AUDIO-074 |
| 0x00497120 | FUN_00497120 | Audio_SoundSpeechOperatorData_TypeDescriptor | AUDIO-073 |
| 0x006cac40 | FUN_006cac40 | Audio_SoundStopOperator_Ctor | AUDIO-077 |
| 0x006cac70 | FUN_006cac70 | Audio_SoundStopOperator_DeletingDtor | AUDIO-076 (slot 0) |
| 0x006c7d70 | FUN_006c7d70 | Audio_SoundStopOperator_Deserialize | AUDIO-077 |
| 0x006cacb0 | FUN_006cacb0 | Audio_SoundStopOperator_Clone | AUDIO-077 |
| 0x006d7370 | FUN_006d7370 | Audio_SoundStopOperator_Stop | AUDIO-078 (slot 15) |
| 0x006d72c0 | FUN_006d72c0 | Audio_SoundStopOperator_IdleResult | AUDIO-078 (slot 16) |
| 0x006c7db0 | FUN_006c7db0 | Audio_SoundStopOperator_TypeDescriptor | AUDIO-076 |
| 0x0162d320 | FUN_0162d320 | Audio_SoundWallaCombatDensityAction_Ctor | AUDIO-080 |
| 0x0162d350 | FUN_0162d350 | Audio_SoundWallaCombatDensityAction_DeletingDtor | AUDIO-079 (slot 0) |
| 0x01630430 | FUN_01630430 | Audio_SoundWallaCombatDensityAction_Deserialize | AUDIO-080 |
| 0x0162d380 | FUN_0162d380 | Audio_SoundWallaCombatDensityAction_Clone | AUDIO-080 |
| 0x0162a190 | FUN_0162a190 | Audio_SoundWallaCombatDensityAction_TypeDescriptor | AUDIO-079 |
| 0x00429b10 | 0x00429B10 | Audio_AIAction_Slot15_NotInCorpus | AUDIO-081 (real code, absent from corpus) |
| 0x01156500 | FUN_01156500 | Audio_PresentDayAudioTrackRef_Ctor | AUDIO-084 |
| 0x01156520 | FUN_01156520 | Audio_PresentDayAudioTrackRef_DeletingDtor | AUDIO-084 |
| 0x0116d2d0 | FUN_0116d2d0 | Audio_PresentDayAudioTrackRef_Create | AUDIO-084 |
| 0x00524f30 | FUN_00524f30 | Audio_SoundBankEntityComponent_SiblingCtor_0x01E4CAA8 | AUDIO-083 |
| 0x007a0990 | FUN_007a0990 | Audio_ActionContainer_Ctor_0x01E6D924 | AUDIO-082 |

## Class notes
> One `### Class <Name>` block per class, added as you finish it.

### Class AudioBaseEvent
Base class of the audio event hierarchy (vtable 0x01E53068, 10 slots). ctor FUN_00756120 (part_00039.c:9502-9514): FUN_00650df0(), vtable 0x01E53068, +0x08 = 0, +0x0c = 0, and the u32 at +0x10 is masked with 0xf1fffffe (clears bit 0 and bits 25-27 = a 3-bit flag field). Deserialize primitive FUN_007560B0 (part_00039.c:9472-9497): base read FUN_0064d790, then +0x0c = u32 from stream, then low 3 bits of the next dword are written into +0x10 bits 25-27. Clone primitive FUN_00756160 (part_00039.c:9519-9536): allocates via FUN_00a38120(type PTR_PTR_027a79bc), copy-ctor FUN_0064d7d0, FUN_00a275a0 for +0x10, FUN_00a2b6c0 for +0x08, copies +0x0c. Slot map: [0] FUN_0059AF40 deleting dtor (calls dtor FUN_007528d0 = vtable reset + FUN_006f8e80 + FUN_0064d820, then frees when flag&1); [1] and [4] FUN_01243A70 no-op stub (empty body); [2] FUN_007560B0 deserialize; [3] FUN_00756160 clone; [5] 0x007528C0 not in corpus; [6] FUN_006C7780 constant 0; [7] FUN_007528F0 calls virtual +0x1c on the object at +0x04 then a no-op; [8] 0x0059D9E0 not in corpus; [9] FUN_0064A080 returns FUN_005220E0(param) when param != 0 else 0.

### Class AudioEvent
Thin subclass of AudioBaseEvent (vtable 0x01E530F8, 12 slots). ctor FUN_007561F0 (part_00039.c:9549-9564) runs the AudioBaseEvent ctor body unchanged (FUN_00650df0, vtable 0x01E53068, +0x08 = 0, +0x0c = 0, +0x10 &= 0xf1fffffe) and then only swaps the vtable pointer to 0x01E530F8: no extra field is initialised, so AudioEvent adds no state. Its two overridden serialisation slots therefore add nothing: [2] FUN_007561E0 (part_00039.c:9541-9546) just forwards to the base FUN_007560B0, [3] FUN_00756230 (part_00039.c:9569-9577) allocates with type PTR_DAT_027a79c0 and calls the base clone FUN_00756160. Slot map: [0] FUN_0059AF40 deleting dtor (same code as the base), [1]/[4] FUN_01243A70 no-op, [5] 0x00752910 not a function start, [6] FUN_006C7780 constant 0, [7] FUN_007528F0 virtual dispatch on +0x04, [8] 0x0059E8F0 not in corpus, [9] FUN_0064A080, [10] 0x00610043 and [11] 0x006C006C not function starts (the table runs past its last real slot). Use as container element: FUN_00596960 (part_00018.c:5990-6023) resizes a vector with element size 0x2c and constructs every element through the AudioEvent ctor FUN_007561F0; FUN_00592440 (part_00018.c:1410-1416) does the same for one element. Ctors of three further concrete events call FUN_007561F0: FUN_00592440, FUN_00594330, FUN_00596960.

### Class PresentDayBigScreensSwapAudioTrackEvent
AudioBaseEvent subclass that swaps the present-day big-screen audio track (vtable 0x0269ABF8, **10 slots** per AUDIO-084; the earlier "12 slots / second base" reading was the over-read into the neighbouring table). ctor FUN_0114A9F0 (part_00131.c:22-31): FUN_00650df0(), vtable 0x0269ABF8, then FUN_006f79a0() (base field registration). The table at 0x0269AC20 that starts at slot 10 is **not** a second base of the event: FUN_01156500 (8619-8625) is its ctor (base FUN_00650df0, stores 0x0269AC20), FUN_01156520 (8630-8641) its deleting dtor, and FUN_0116d2d0 (part_00132.c:18040-18077) its factory -- it allocates an 8-byte object (FUN_00a085b0(8,4,DAT_04dd5ee0)), writes 0x0269AC20 into it and swaps the ref-counted pointer at +0x04. So it is a tiny reference-counted "audio track reference" class, and AUDIO-008 ("second base interface") is superseded. Slot map: [0] FUN_01156470 deleting dtor (vtable reset 0x0269ABF8 + FUN_006f8e80 + FUN_0064d820 + free on flag&1); [1]/[4] FUN_01243A70 no-op; [2] FUN_0114A9B0 deserialize (part_00131.c:3-17) = base FUN_0064d790 then reads the field group at +0x08 with descriptor PTR_PTR_028D4580; [3] FUN_011564B0 clone (part_00131.c:8602-8614) = alloc type PTR_PTR_028D4584, copy-ctor FUN_0064d7d0, FUN_00a275a0(new+8, this+8, stream); [5] 0x0114A9E0 not a function start; [6] FUN_006C7780 constant 0; [7] FUN_0114AA10 = virtual +0x1c on the +0x04 object; [8] 0x0116D270 not in corpus; [9] FUN_0064A080. Only one member is added over the base event: the +0x08 group that holds the replacement track reference. ctor called from FUN_01455D30.

### Class RogueWaveAudioTracker
RogueWaveAudioTracker (vtable 0x0270CFC0, 45 slots; vt.py reported 55 but entries 45-54 belong to TargetingEvent at 0x0270D074 -- vtable+0x27*4 boundary, verified by vt.py 0x0270D074 -- so the tracker vtable is 45 slots and FUN_019a92b0/FUN_019a9220/FUN_019a92e0 at slots 0/2/3 of 0x0270D074 are TargetingEvent methods, not tracker methods). Owner/ctor FUN_019a90d0 (part_00223.c:3617-3628): FUN_00790490(), then vtable store 0x0270cfc0, +0x140 = 0x3f4ccccd (float 0.8f), +0x144 = 0, +0x148 = 0, byte +0x14c = 0, +0x150 = 0. Deleting dtor slot 0 FUN_019a9120 (part_00223.c:3633-3644). Deserialize slot 2 FUN_019a9090 (part_00223.c:3600-3612): base reader FUN_00783c60 then reads one u32 from the stream into +0x140 (bound check via reader+0x14/+0x18). Clone slot 3 FUN_019a9150 (3649-3659): alloc FUN_00a38120(PTR_PTR_02a51ea0), base copy FUN_0078d220, copy +0x140. Tracker-specific methods in the tail slots: slot 40 FUN_019b2e80 (part_00224.c:341-381) resolves the owner entity at [this+0x08], takes *(entity+0x5c), calls FUN_012a8be0 on it, and if this succeeds and +0x148 is still 0 it stores a masked dword from (entity+0x328) into +0x148, then bumps a refcount on a shared object at [*(this+0x08)+0xc8] and calls FUN_019af680; slot 41 FUN_019b2f20 (386-405) clears +0x144 and, when +0x148 is set, if byte +0x14c != 0 calls FUN_007886f0(0)/FUN_006fc970, clears +0x14c, FUN_006f8e80(), then clears +0x148.

### Class SoundAmbiencePlayer
Singleton ambience driver (vtable 0x026AF6B0, 23 slots; 0x026AF70C is not a class vtable so 23 is the real length). Base class ctor FUN_006383f0 (part_00026.c:475-483) sets vtable 0x01e5aca0 and +0x04 = 0, so SoundAmbiencePlayer derives from a 8-byte virtual base. Ctor FUN_013096d0 (part_00148.c:24634-24659): FUN_006383f0(), vtable 0x026AF6B0, +0x14..+0x1b = 0, +0x1c = 0, +0x20 = 0, two FUN_00a062a0(0) calls, FUN_00ac70e0, FUN_0078c550, then +0x58 = &PTR_LAB_026ad124 (embedded member vtable), **DAT_04deede0 = this (global singleton pointer)**, +0x14 = 0x1304650 (callback slot), +0x1c/+0x20 = callback pair incl. FUN_011a3180, +0x5c = this, +0x60 = &LAB_01304930, +0x08 = 0. Slot 0 FUN_01309780 deleting dtor. Slot 2 FUN_0130e160 -> FUN_01a75160 -> FUN_01426140 -> FUN_01243a70 = no-op. Slot 3 FUN_012c3d70 clone: FUN_00a38120(PTR_DAT_02916b40) + FUN_008c5c00. Slots 14/20 are the subscribe/unsubscribe pair: FUN_012b4520 (part_00145.c:3357-3370) does FUN_0065c570(this+0x14), FUN_00595fb0()/FUN_00777350, FUN_00796370(this+0x58), +0x08 = FUN_005556b0(); FUN_012b4560 (3375-3389) does FUN_00660a50(this+0x14), FUN_00777360, FUN_0078c570(this+0x58) and a virtual call through (*(this+0x48))+0x1c. Those go FUN_00777350 -> FUN_0066cd30 (part_00028.c:13613-13668, append ref-counted element to a global list keyed on FUN_00a0bde0(0,0,arg)) and FUN_00777360 -> FUN_0066ce20 (13673-13701, remove). Slot 7 FUN_012d79b0 iterates an array at [this+0xc] with ushort count at [this+0x12], element stride 0x24, calling FUN_012d7590 on each. Slots 15-19, 21, 22 are shared null stubs.

### Class SoundAmbienceSetInstance
Serializable ambience-set reference (vtable 0x027087F8, **10 slots** -- bounded by the next registered vtable 0x02708820; vt.py prints 52 rows because it keeps scanning into the neighbouring vtables, and rows 52+ are the ASCII string 'meunDatabase'). Ctor FUN_0194ec90 (part_00219.c:8348-8358): base ctor FUN_016e4a50, vtable 0x027087F8, +0x14 = &DAT_04dd5f8c (shared static empty ref), +0x18 = 0. Deleting dtor slot 0 FUN_0194ecb0 (part_00219.c:8363-8386); a second vtable-store site FUN_0194b9d0 (5146-5166) is the non-deleting dtor: it releases the refcounted object at [this+0x14] (dec at +0x08 of that object, delete via FUN_00a0c160 when it hits 0) and then calls base dtor FUN_016e4a80. Slot 2 FUN_01945070 (part_00218.c:20838-20846) deserialises the payload: FUN_009fc0b0(hash 0x3cfd0bbb, this+0x14, type PTR_PTR_02a3f9e8). Slot 3 FUN_0194b980 (part_00219.c:5131-5141) clones: FUN_00a38120(PTR_PTR_02a3f9ec) + FUN_00678550(base copy) + FUN_00a2d870(new+0x14, this+0x14, 0). Slot 7 FUN_0194ed00 (8391-8411) resets the instance ref: releases [this+0x14], stores &DAT_04dd5f8c, then FUN_01426100 (null stub). Slots 5 (0x019450A0), 8 (0x01954F20), 9 (0x0196F4E0) are not function starts in the corpus. So the object is 0x1c bytes of payload: a single ref-counted name/instance handle at +0x14 and a dword at +0x18.

### Class SoundAmbienceTriggerEventSeed
Event-seed that triggers an ambience (vtable 0x01E6A1C0, **13 slots** per the registry bound at 0x01E6A1F4 -- vt.py prints 57 rows and the rows from 13 up belong to StreamingInstallWorldAvailableEvent). Ctor FUN_00754480 (part_00039.c:8076-8082) only calls base ctor FUN_00735500 (part_00037.c:15469-15480: vtable 0x01e6872c, +0x04 = 0, +0x08 = 0, +0x0c = 0, byte +0x10 = 1) and swaps the vtable to 0x01E6A1C0, so it adds no fields of its own. Slot 0 dtor FUN_007544A0, slot 2 FUN_00752930 -> FUN_00738600 (base deserialize), slot 3 clone FUN_007544D0 = FUN_00a38120(PTR_DAT_027a7bec) + FUN_00743070. Slot 8 FUN_00763740 (part_00040.c:589-642) is the trigger path: it is gated on FUN_00416300() (global enable check), stores a ref-counted object (param_2 or DAT_04dd5f8c when param_2==0) into (*(this+0x04))+0x0c, then calls FUN_00595fb0(0) (world) and FUN_007431e0(world, 0). FUN_007431e0 (part_00038.c:10733-10782) is a scheduling helper that reads the float at +0x08 and, when > 0, calls FUN_0064a000(x, (int)round(+0x08) * 1000) i.e. a delay in seconds converted to milliseconds, else FUN_00649fe0 / FUN_0064d890. Slots 5, 7, 9, 11, 12 are not function starts in the corpus (0x00752B60, 0x01423420, 0x0075E580, 0x00409D20, 0x00409D30).

### Class SoundBankAIAction
An AI action that posts a sound bank at a target entity (vtable 0x01E6D8C0, **25 slots** -- AUDIO-082. The old "54 slots per the registry bound 0x01E6D998" was wrong: the raw dword walk shows a complete 25-slot block, then slot 25 = 0x01E6D924, the primary vtable of a *different* class whose ctor FUN_007a0990 embeds a SoundBankAIAction-shaped sub-object at +0x24 and whose slot 30 is yet another table with its own type getter). Ctor FUN_007a0960 (part_00042.c:11247-11256): base FUN_006c80d0, vtable 0x01E6D8C0, +0x20 (param_1[8]) = 0, +0x24 (param_1[9]) = &DAT_04dd5f8c (shared empty ref), +0x08 (param_1[2]) = 1. Base ctor FUN_006c80d0 (part_00032.c:7399-7413) installs vtable 0x01e62558 and initialises the target-entity selector: +0x04/+0x08/+0x0c = 0, +0x10 = 1, +0x14 = 'Target Entity' (string literal), +0x18 = 'Entity2' (string literal), ushort +0x1c = 1. Slot 0 dtor FUN_0079e3d0 (part_00042.c:9194-9217) releases the ref-counted object at +0x24 then base dtor FUN_006c6cb0. Slot 2 FUN_0079d310 (8160-8173) deserialises: base FUN_006cb180, one u32 read into +0x20, then FUN_009f55c0(hash 0x49f387b1, this+0x24, PTR_PTR_027afb90), i.e. +0x24 is the sound-bank reference. Slot 3 FUN_0079d360 (8178-8189) clones: FUN_00a38120(PTR_PTR_027afb94), FUN_004d2710 base copy, copy +0x20, FUN_00a2b760(new+0x24, this+0x24, 0). Slot 7 is the jmp thunk 0x00408BA0 -> 0x005B1390 (bytes e9 eb871a00), the shared "commit" virtual that SoundPostEventOperator and SoundSpeechOperator also install.

### Class SoundBankEntityComponent
Entity component that binds sound banks to an owning entity (vtable 0x01E4C9F8, **44 slots** -- AUDIO-083. The old "84 slots per the registry bound 0x01E4CB48" was wrong: slot 44 = 0x01E4CAA8 is a separate class whose ctor FUN_00524f30 (part_00013.c:10940-10951) runs a different root base ctor FUN_005d3860 instead of FUN_00717cd0, and slot 69 = 0x01E4CB0C is a third one). Ctor FUN_00524ee0 (part_00013.c:10923-10935): base FUN_00717cd0, vtable 0x01E4C9F8, then three embedded sub-object vtable pointers +0x0c = &PTR_LAB_01e4c9f0, +0x10 = &PTR_FUN_01e4c9d0, +0x14 = &PTR_LAB_01e4c9c8; then FUN_00a062a0(0), ushort at +0x20 = 0, +0x24 = 0xffffffff. Slot 0 dtor FUN_00520ba0. Slot 2 FUN_00515420 (part_00012.c:12330-12340) deserialises the bank list held at +0x10 (FUN_009fba00(this+0x10, PTR_PTR_0275f7a4)), then byte +0x20 = 1 and +0x24 = (uint)*(ushort*)(this+0x1e). Slot 3 FUN_0050d500 (5085-5095) clones with FUN_00a38120(PTR_PTR_0275f7c8) + FUN_00717d40 and deep-copies +0x10 via FUN_00a27530. Slot 5 FUN_00508740 (85-89) returns the type descriptor PTR_PTR_0275f7c8. Slot 7 FUN_00508750 (94-111) is the rebuild/resolve step: FUN_00590a80(this+0xc), FUN_00593b00(this+0xc), then a virtual call through (*(this+0x10))+0x1c and thunk_FUN_009f2eb0. Slots 21/23 (FUN_007145c0, FUN_00714050) are the shared entity-component enable/disable thunks that dispatch through (*(this))+0xa8 with the flag bit 0x4000000 of [this+0x04] - not sound-specific.

### Class SoundRTPC
10-slot reflection record at 0x01E436BC, **not** the 80 slots `vt.py` prints (AUDIO-056, AUDIO-027). It
belongs to a packed family of 10-slot siblings at 0x28 stride -- 0x01E4366C, 0x01E43694, 0x01E436BC,
0x01E436E4, 0x01E4370C, 0x01E43734, 0x01E4375C, 0x01E43784, 0x01E437AC, 0x01E437D4 -- each with its own
ctor and its own slot[5] type-descriptor getter (0x0274D194 for this one). Ctor FUN_00461460
(part_00004.c:11898-11905; duplicated as FUN_0045d2f0 at 8044-8052): +0x04 = 0, vtable 0x01E436BC,
+0x08 = 0, so a 12-byte object with one member. Slot map: [0] FUN_00461560 - a deleting dtor that stores
0x01E4366C, i.e. the *base* head, not this table (the same head is stored by 33 unrelated corpus
functions as an array-element placeholder); [1] and [4] FUN_01243A70 (`ret 4`); [2] FUN_00461420
deserialize u32 into +0x08; [3] FUN_00461480 clone with type PTR_PTR_0274d194; [5] FUN_0045D2E0 type
getter (`mov eax,[0x0274D194]; ret`); [6] FUN_006C7780 `xor eax,eax; ret`; [7] FUN_01426100 `ret`;
[8] FUN_0075F090 `mov eax,4; ret`; [9] FUN_005d1770 `mov dword [ecx+4],0; ret`. Owner: the ctor has 0
static callers, so instances come from the reflection factory (ENGINE-FACTS E1).

### Class SoundBanksDLCAddon
DLC sound-bank addon record, vtable 0x01E54230, **18 slots** (slot 18 FUN_005b32f0 is the deleting dtor
of the adjacent head 0x01E54278, AUDIO-025). Base is the class whose ctor is FUN_004f4370 / dtor
FUN_004f07a0 / deserialiser FUN_004f0760 -- the same base SoundPackagesDLCAddon uses. Ctor FUN_005b6a50
(part_00020.c:3985-3993): FUN_004f4370(), vtable, FUN_00520ad0(), byte +0x1c = 0. Slot map: [0]
FUN_005b3240 deleting dtor (vtable + FUN_0051f380 + FUN_004f07a0 + free on flag&1); [2] FUN_005b0ca0
deserialize (base then FUN_009fba00(this+0x0c, PTR_PTR_02772d74)); [3] FUN_005b3280 clone (alloc
PTR_PTR_02772d98, base copy FUN_004ee2d0, deep copy of +0x0c); [5] FUN_005B0CD0 type getter
(0x02772D98); [7] FUN_008C6130 dispatches virtual +0x1c on *(this+0x0c) then thunk_FUN_009f2eb0, i.e.
"apply the bank container"; slots 10-17 are the 8-slot secondary block shared with the other addon /
action classes (0x0169EB60 = `xor al,al; ret`, 0x017591A0 = `mov al,1; ret`), not this class's own
virtuals -- their owner class is an open question.

### Class SoundBanksEvent
Entity-side "post this bank" event, vtable 0x01E71F54, **10 slots** (AUDIO-028), derived from
AudioBaseEvent (ctor FUN_00650df0 + FUN_0064d820 in the dtor). Ctor FUN_007dae30 (part_00045.c:5861-5869):
base init, vtable, +0x08 = &DAT_04dd5f8c (shared empty ref), byte +0x0c = 0. Member +0x08 is a
ref-counted **sound-bank handle with type hash 0x49f387b1** (AUDIO-030) -- the same hash
SoundBankAIAction uses at +0x24, so the two classes carry the same handle type. Slot map: [0]
FUN_007d6cb0 deleting dtor (vtable, release +0x08, FUN_0064d820, free); [2] FUN_007d0700 deserialize
(base name ref, byte +0x0c, bank ref); [3] FUN_007d0750 clone (alloc PTR_PTR_027b8508, base copy, copy
+0x0c, FUN_00a2b760 for +0x08); [5] FUN_007CCC70 type getter (0x027B8508); [6] FUN_006C7780; [8]
FUN_0043A2E0; [9] FUN_0064A080.

### Class SoundCombatMusicAction
The combat-music AI action, vtable 0x026F7020, **25 slots** (AUDIO-032), derived from the AIAction base
(ctor FUN_006c80d0, dtor FUN_006c6cb0 -- the same base as SoundBankAIAction). Ctor FUN_017dc530
(part_00203.c:8715-8724): base, vtable, +0x20 = &DAT_04dd5f8c, +0x08 = 1, byte +0x10 = 0. One serialised
member: the ref-counted reference at +0x20, type hash **0x3c69d179** (AUDIO-034). Slot map: [0]
FUN_017d7c30 deleting dtor (release +0x20 via the +8 counter, FUN_00a0c160, then AIAction dtor); [2]
FUN_017cb890 deserialize; [3] FUN_017ce510 clone; [5] FUN_017CB8C0 type getter (0x029F9C64); [7]
FUN_015972C0 = stop/clear the music: release +0x20, reset it to &DAT_04dd5f8c, thunk_FUN_009f2eb0
(AUDIO-035); slots 10-17 the shared secondary block; slots 18-24 the 0x00411C90 / 0x004169E0 /
0x017ED690 / 0x017ED6F0 group inherited from the AIAction base (not read this pass).

### Class SoundDebugOptions
Process-wide sound debug options object, vtable 0x01E544DC, **8 slots** (AUDIO-037). It holds *no*
instance state: the ctor FUN_005b4a50 only stores the vtable (AUDIO-039) and the clone FUN_005b4a90 only
allocates PTR_PTR_02773474 and calls FUN_00a2b630. Its slot[2] FUN_005b48c0 is the interesting one: it
deserialises a 0x27-byte block into **24 global variables** (DAT_02772602 .. DAT_027732c3, then
_DAT_02ac180c / _DAT_02ac1c10 / DAT_02ac1c14 / DAT_02ac1c18, then DAT_02ac1c38 / _DAT_02ac1c3a /
DAT_02ac1c3c), i.e. the object is a handle onto a global option table rather than a data holder
(AUDIO-040). Slot map: [0] FUN_005b4a60 deleting dtor; [1]/[4] FUN_01243A70; [2] FUN_005b48c0; [3]
FUN_005b4a90; [5] FUN_005B1360 type getter (0x02773474); [6] FUN_006C7780; [7] FUN_01426100.

### Class SoundLogicEvent
Logic-gate event, vtable 0x01E6A074, **10 slots** (AUDIO-041), derived from AudioBaseEvent. It adds
**no fields**: ctor FUN_00754030 = base init + vtable only (AUDIO-042); slot[2] FUN_01bffd00 is a
deduplicated forwarder that only calls the base reader FUN_0064d790, and slot[3] FUN_00754080 only
allocates PTR_DAT_027a7af0 and runs the base copy FUN_0064d7d0 (AUDIO-043). The three following 10-slot
tables at 0x01E6A09C / 0x01E6A0C4 / 0x01E6A0EC are *siblings* (type getters 0x027A7AF4 / 0x027A7AF8 /
0x027A7AFC) that reuse the same slot-0 dtor FUN_00754050 -- which is why `vt.py` walks 140 slots here.

### Class SoundPackagesDLCAddon
DLC sound-package addon, vtable 0x01E54B60, **18 slots** (the raw walk ends on the ASCII dword at slot
18, AUDIO-044). Same base as SoundBanksDLCAddon (FUN_004f4370 ctor / FUN_004f07a0 dtor / FUN_004f0760
deserialiser). Ctor FUN_005cded0 (part_00020.c:22327-22334): base, vtable, FUN_00a062a0(0). It adds no
serialised fields (slot[2] FUN_005d15c0 and slot[3] FUN_005b31e0 are forwarders, AUDIO-046), but it does
own an embedded array: the non-deleting dtor FUN_005cc4d0 frees the array at +0x0c whose element count
is the ushort at +0x12 (stride 4), gated by bits 0x4000 / 0x8000 of the dword at +0x10, the second path
through FUN_0080ac30 and a virtual call at +0x14 (AUDIO-047). Slot 0 FUN_005ccf60 is the deleting dtor
(calls FUN_005cc4d0, then frees).

### Class SoundPlayClip
"Play a clip" entity component, vtable 0x01E49660, **37 slots** -- not 49 (AUDIO-048). Ctor FUN_004f3210
(part_00010.c:13134-13147): FUN_00480eb0() base, vtable, FUN_00711e30(), +0xd0 = 0, byte +0xd4 = 1,
byte +0xd5 = 0 (AUDIO-049). Slot[2] FUN_004f3180 deserialises byte +0xd4, the embedded object at +0x70
(PTR_PTR_0275a424), byte +0xd5 and the handle at +0xd0 (PTR_PTR_0275a42c), then calls
FUN_0070ebd0(+0xd4 == 0) (AUDIO-050); slot[3] FUN_004efa60 clones all four. Slot[7] FUN_004eddc0
dispatches virtual +0x1c on *(this+0x70) then thunk_FUN_007adb50. Slot[0] FUN_004efa20 deleting dtor;
slot[5] FUN_004EDDB0 type getter (0x0275A430). Slots 37+ belong to the adjacent 12-slot table
0x01E496F4 whose own deleting dtor is FUN_004EFBF0.

### Class SoundPostEventOperator
Operator that posts a Wwise event, vtable 0x01E62FD0, **19 slots** (AUDIO-051). Ctor FUN_006c7cb0
(part_00032.c:7071-7092) runs base ctor FUN_005a4610 and initialises +0x78 = 1, +0x7c = 0, +0x80 =
0x40000000, +0x88..+0x9c = 0, +0xa0 = 0, +0xa4 = 0 (AUDIO-052); a second ctor FUN_006c7d20 differs only
in its cleanup calls. Slot[2] FUN_006cab30 deserialises two **embedded objects** at +0x30
(PTR_PTR_02794d48) and +0x54 (PTR_PTR_02794d4c) plus one byte into +0x78 (AUDIO-053); slot[3]
FUN_006cabe0 clones them (AUDIO-054); slot[7] FUN_016635f0 dispatches virtual +0x1c on both embedded
objects then calls FUN_005955d0 (AUDIO-055). Slot[0] FUN_006caba0 deleting dtor; slot[5] FUN_006C7CA0
type getter (0x02794D54).

### Class SoundSetEvent
"Set a sound state" event, vtable 0x01E6A018, **10 slots** (AUDIO-060), derived from AudioBaseEvent
(ctor FUN_00650df0, dtor tail FUN_0064d820). Ctor FUN_00753f20 (part_00039.c:7693-7701): base, vtable,
+0x08 = 0, +0x0c = 0 (AUDIO-061). Slot[2] FUN_01786970 reads **two u32** into +0x08 and +0x0c after the
base name reference (AUDIO-062); slot[3] FUN_00753f70 clones both with allocation type PTR_PTR_027a7a64,
which is exactly what slot[5] FUN_00752990 returns (AUDIO-063). Slot[0] FUN_00753f40 deleting dtor.

### Class SoundWeaponsEvent
Weapon-sound event, vtable 0x027197F8, **10 slots** -- not 120 (AUDIO-065, AUDIO-027), derived from
AudioBaseEvent. Ctor FUN_01a87b20 (part_00233.c:12553-12561): base init, vtable, +0x08 =
&DAT_04dd5f8c, +0x0c = 0 (AUDIO-066). Slot[2] FUN_01a7d3d0 reads a ref-counted object into +0x08 (type
hash 0x0984415e, PTR_PTR_02a77f80) and a u32 into +0x0c (AUDIO-067); slot[3] FUN_01a7d470 clones both.
Slot[0] FUN_01a7d420 deleting dtor (releases +0x08, FUN_0064d820) (AUDIO-064); slot[5] FUN_01A74500
type getter (0x02A77F3C).

### Class SoundSpeechOperator
Speech/voice-line operator, vtable 0x01E46700, **19 slots** (AUDIO-068 -- slot 19 is the float
0xBA83126F, so the table cannot be 30 slots), derives from **SoundPostEventOperator**: its ctor
FUN_0049ad70 (part_00007.c:4807-4815) simply runs the SoundPostEventOperator ctor FUN_006c7cb0, stores
0x01E46700, and then clears the byte at +0xa8 and the +0x78 byte its base had set to 1 (AUDIO-069).
Only one member is added: the byte at +0xa8, read by slot[2] FUN_0049ad30 (base FUN_006cab30 plus a
1-byte read) and copied by slot[3] FUN_0049add0 together with its allocation type PTR_PTR_02753f80 --
the same global slot[5] FUN_00497130 returns (AUDIO-070). Slot[15] FUN_004be150 (part_00008.c:21765-
21819) is the post path: gated on +0xa8 == 0 it resolves the speaker object at [param_3+0x7c]
(FUN_00695470, FUN_006b28f0, FUN_00752c00, FUN_009ed490, FUN_00774150, then a virtual at +0x14 of
*DAT_02ac40f0) and finally calls FUN_006d9200 (AUDIO-071). Slot[16] FUN_006d72e0 is the wait guard:
while +0x78 == 0 and +0xa4 != 0 and (float +0x80 - FUN_00408f10()) > 0.0005 it reports state 1, else
state 0 with the embedded object at this+0x54 (AUDIO-072). Slots 1/4/8/9/11 are the shared no-op
FUN_01243A70, 6/12/14 the const0 FUN_006C7780, 10 the always-false FUN_0169EB60, 13 the always-true
FUN_017591A0, 17 the empty FUN_0054DEB0 and 18 the constant-1 FUN_00A02B10; slot 7 is a jmp thunk to
0x005B1390 -- the same "commit" virtual as SoundPostEventOperator and SoundBankAIAction.

### Class SoundSpeechOperatorData
The serialisable data half of a speech operator, vtable 0x01E46A40, **11 slots** (AUDIO-073: slot 11 is
0x75333025, not code; one type getter 0x00497120 -> 0x02753F58). Ctor FUN_0049fce0 (part_00007.c:9821-
9830): base FUN_006cd460, vtable 0x01E46A40, byte +0x60 = 0, FUN_006f79a0 (reflection field
registration), FUN_006c7ee0 (AUDIO-074). It owns exactly one serialised member, the object at +0x60:
slot[2] FUN_0049ac80 = base FUN_006cad80 + FUN_009fbbe0(PTR_PTR_02753f34, this+0x60,
PTR_PTR_02753f84), slot[3] FUN_0049acc0 = FUN_00a38120(PTR_PTR_02753f58) + base copy FUN_006c7de0 +
FUN_00a275a0(PTR_PTR_02753f84, new+0x60, this+0x60, stream) (AUDIO-074). Slot[10] 0x0049ACB0 is
`lea eax,[ecx+0x64]; ret` (returns the address of the +0x60 member plus 4) and slot[8] 0x00595660 is a
shared base reset `xor eax,eax; mov [ecx+0x10],eax; mov [ecx+0xc],eax` referenced by 149 vtables; both
are absent from the decompiled corpus but readable from the PE (AUDIO-075). Slot[7] FUN_0049ad10 calls
FUN_01800fc0 then thunk_FUN_01426100; slot[0] FUN_0049fd10 is the deleting dtor (vtable, FUN_01426100,
FUN_006f8e80, FUN_006cad90, free on flag&1).

### Class SoundStopOperator
Stop-event operator, vtable 0x01E63020, **19 slots** (AUDIO-076: slot 19 is a zero padding dword and the
next table 0x01E63070 starts at slot 20). It is a sibling of SoundPostEventOperator, not a subclass
rewrite: ctor FUN_006cac40 (part_00032.c:10108-10116) runs the same base ctor FUN_005a4610, stores the
vtable and calls FUN_00707480 twice; the deleting dtor FUN_006cac70 calls FUN_00704bd0 twice then
FUN_0059fd90 (AUDIO-077). Slot[2] FUN_006c7d70 deserialises the **same two embedded objects** as
SoundPostEventOperator but with different descriptors -- +0x30 (PTR_PTR_02794d98) and +0x54
(PTR_PTR_02794d9c) -- and slot[3] FUN_006cacb0 deep-copies both with FUN_00a27530 (AUDIO-077). Slot[15]
FUN_006d7370 is the stop action: it lifts the id out of [param_3+0x50], calls FUN_0052da20 then
FUN_006f79c0(id, 0) and reports state 1; slot[16] FUN_006d72c0 always reports state 0 with this+0x54
(AUDIO-078). Slot[5] FUN_006C7DB0 type getter (0x02794DA0); slots 1/4/8/9/11 no-op, 6/12/14 const0, 10
always-false, 13 always-true, 17 empty, 18 constant 1.

### Class SoundWallaCombatDensityAction
Crowd-walla combat-density AI action, vtable 0x026DC410, **25 slots** (AUDIO-079: slot 25 is a zero
padding dword, next table 0x026DC478 at slot 26). Same AIAction shape as SoundBankAIAction and
SoundCombatMusicAction: ctor FUN_0162d320 (part_00185.c:1811-1819) runs the AIAction base ctor
FUN_006c80d0, stores the vtable, writes 0xbf800000 (-1.0f) to +0x20 and 0 to the byte at +0x10
(AUDIO-080). Its only own member is the dword at +0x20: slot[2] FUN_01630430 reads one u32 from the
stream into it, slot[3] FUN_0162d380 copies it after FUN_004d2710, and nothing in the class reads it --
the consumer is slot[15] 0x00429B10 which is real code (`mov eax,[ecx+0xc]; test eax,eax; jz ...`) but
missing from the corpus, so how the density value reaches the mixer is UNVERIFIED (AUDIO-081). Slots
18-21 are inherited AIAction selector helpers (FUN_00411c90/FUN_004169e0 and FUN_00411cf0/FUN_00416a20),
slot[7] is the shared jmp thunk 0x00408BA0 -> 0x005B1390, slot[24] returns 1, slot[5] FUN_0162A190 type
getter (0x029B5BB4).

## Open questions / next probes
- [ ] Who owns slots 10-17/10-18 of the addon and operator classes: `py "bf-coop\subsystem-re\tools\re_subsystem.py" fn 0x0169EB60` and `... fn 0x017591A0` are only `xor al,al; ret` / `mov al,1; ret`, so decompile a class that overrides one of slots 14-17 (e.g. 0x005B0CE0 at SoundBanksDLCAddon slot 15) and check which ctor calls it.
- [ ] SoundRTPC slot[0] FUN_00461560 stores 0x01E4366C (the *neighbouring* head) instead of its own: `py "bf-coop\subsystem-re\data\audio.pe.py" scan 0x01E4366C 12` and `py "bf-coop\tools\gamedb.py" callers FUN_00461560` -- decide whether 0x01E4366C is a shared base table or a 1-slot placeholder.
- [ ] Instance sizes: `py "bf-coop\tools\gamedb.py" func FUN_0058AAC0` descriptor table, look up type globals 0x0274D194 / 0x027a7a64 / 0x02A77F3C to get the reflected instance size for SoundRTPC / SoundSetEvent / SoundWeaponsEvent and cross-check the 12-byte / 20-byte layouts.
- [ ] Who reads the 24 globals SoundDebugOptions writes: `py "bf-coop\tools\gamedb.py" callers FUN_005b48c0` and a reader of DAT_02772602.
- [x] ANSWERED 2026-10-27: SoundWallaCombatDensityAction (0x026DC410) is 25 slots, not 26 -- slot 25 is a zero padding dword (AUDIO-079).
- [x] ANSWERED 2026-10-27: SoundAmbiencePlayer is 23 slots; slot 23 holds 0x494CCCCD, a constant rather than a code pointer, so the table cannot run on.
- [ ] Still open: who creates/ticks the SoundAmbiencePlayer singleton (`gamedb.py callers FUN_0130ba60`, readers of DAT_04deede0) and how the SoundWallaCombatDensityAction float reaches the mixer (slot 15 = 0x00429B10, absent from the corpus; disassemble with `bdis.py 0x29B10`).

## Verification log
| when | what was checked | tool | result |
|---|---|---|---|
| 2026-10-27 | `py` launcher is a broken WindowsApps stub ("The specified disk or diskette cannot be accessed") and `python` is the Store alias; the real interpreter is C:\Users\Administrator\AppData\Local\Python\bin\python.exe (3.14.6) | shell | worked around; all tools re-run OK |
| 2026-10-27 | vtable lengths of the 11 classes in this pass measured from raw exe dwords instead of `vt.py` slot counts | `data/audio.pe.py scan` | SoundRTPC 10, SoundPlayClip 37, SoundWeaponsEvent 10 -- all three below the brief's numbers |
| 2026-10-27 | C2: SoundPlayClip 49 vs 37 re-checked against the E3 rule | `data/lengths_probe.py 0x01E49660 55`, `data/disva.py dis 0x004EFBF0` | **37 confirmed.** `0x004EFBFA mov dword ptr [esi],0x1E496F4` -- FUN_004efbf0 is slot 37 of this table and the next table's deleting dtor, so the next head is 0x01E49660+0x94+4. Record 0x0275BEC8 size 0xD8. `LENGTHS.tsv` |
| 2026-10-27 | every slot address in the class notes resolved to a function or to a known stub | `tools/vt.py --json`, `tools/re_subsystem.py fn` | ok; `0x005B0CE0` / `0x00408BA0` are a conditional getter / a jmp thunk to 0x005B1390 |
| 2026-10-27 | ctor callers for all 11 classes | `tools/gamedb.py callers` | 0 callers each, as ENGINE-FACTS E1 predicts for reflected classes |
| 2026-10-27 | final 4 classes (SoundSpeechOperator, SoundSpeechOperatorData, SoundStopOperator, SoundWallaCombatDensityAction) | `data/audio.pe.py scan` + `data/audio.dump.py` + `who.py` | lengths 19 / 11 / 19 / 25; every slot resolved |
| 2026-10-27 | the 4 type getters of those classes read from the PE bytes | `data/vt_gap_functions.tsv` first_bytes | a1 80 3f 75 02 c3 / a1 58 3f 75 02 c3 / a1 a0 4d 79 02 c3 / a1 b4 5b 9b 02 c3 -- all `mov eax,[global]; ret` |
| 2026-10-27 | 3 earlier lengths re-measured and corrected (SoundBankAIAction 54 to 25, SoundBankEntityComponent 84 to 44, PresentDayBigScreensSwapAudioTrackEvent 12 to 10) | `audio.pe.py scan` + `audio.dump.py` of the boundary ctors FUN_007a0990 / FUN_00524f30 / FUN_01156500 | each boundary table has a different root base or its own factory, so it is a different class |
| 2026-10-27 | SoundRTPC 10-slot claim cross-checked independently of the type getter: the +10 block's slot 2/3 use a different serializer descriptor (PTR_PTR_0274d1b8 vs PTR_PTR_0274d194) and a ref-counted member instead of a u32 | `data/audio.dump.py` FUN_004614C0 / FUN_004614F0 | confirms 0x01E436E4 is a different class; SoundRTPC is 10 slots |
| 2026-10-27 | the bucket journal was found to be written by two runs; before each edit the file size/mtime was polled and the writer had been idle for more than a minute | `os.stat` poll | edits applied to the newest text only |

## Open questions (wave 2 hand-off) -- status after wave 5 (2026-10-27, bucket closed)
1. ANSWERED. SoundBankAIAction is 25 slots (AUDIO-082) and SoundBankEntityComponent is 44 slots
   (AUDIO-083); the "undumped slots 14-53 / 27-83" were never part of either class.
2. ANSWERED. `audio.pe.py scan 0x026AF6B0 26` shows 23 code slots and then 0x494CCCCD at slot 23 (a
   string/float constant, not a code pointer), so 23 is a hard terminator and not a scan artefact
   (consistent with AUDIO-014). Slot 5 is the single type getter 0x012B4510 -> 0x02916B40.
3. OPEN. `py "bf-coop\tools\gamedb.py" callers FUN_0130ba60` and readers of DAT_04deede0 -- who creates
   and ticks the SoundAmbiencePlayer singleton. This is the last ownership gap in the bucket.
4. ANSWERED (waves 4-5): SoundCombatMusicAction 25 slots, member +0x20 (hash 0x3c69d179), clear slot 7
   (AUDIO-032..036); SoundWallaCombatDensityAction 25 slots, float +0x20 default -1.0f (AUDIO-079..081).
5. TRANSFERRED TO THE FLEET: the audio bucket's "record" classes are packed 10-slot tables and
   `vt.py slots=` over-reads them by up to 8x (AUDIO-027, AUDIO-056, AUDIO-065). Any bucket that sees a
   `slots=` value that is a multiple of 10 with no boundary candidate must re-measure with a raw dword
   walk before trusting it. See `data/audio.vtlen.py` (added this wave).
6. OPEN, concrete. How the density float of SoundWallaCombatDensityAction reaches the mixer: slot 15 is
   0x00429B10, real code (`mov eax,[ecx+0xc]; test eax,eax; jz ...`) that is missing from the corpus.
   Next probe: `py "bf-coop\tools\bdis.py" 0x29B10` (VA-0x400000) and follow the call from the slot-15
   dispatcher.
7. OPEN, concrete. Instance sizes for the record classes: read the descriptors 0x0274D194 (SoundRTPC),
   0x027A7A64 (SoundSetEvent), 0x02A77F3C (SoundWeaponsEvent) with
   `py "bf-coop\subsystem-re\data\audio.pe.py" dwords 0x0274D194 20` and compare +0x18 against the
   12-byte / 20-byte layouts claimed here.
8. OPEN, concrete. Who reads the 24 globals SoundDebugOptions writes (AUDIO-040):
   `py "bf-coop\tools\gamedb.py" callers FUN_005b48c0` plus a reader of DAT_02772602.
