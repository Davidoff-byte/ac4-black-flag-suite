# Engine facts (cross-bucket, verified)

Facts that more than one bucket had to rediscover. **Rule: a fact enters this file only with a source
journal + the `FUN_` evidence, and only if it is cross-cutting.** Anything subsystem-specific stays in
its journal. If a fact here is contradicted by newer evidence, correct it here and note the correction --
this file is meant to stop 22 agents re-deriving the same engine behaviour.

---

## E1 — Object creation is reflection-based; constructors have no callers

Class/descriptor-driven allocation, not `new`:

- A static **class record** is registered once by `FUN_0058AAC0` (`part_00017.c:21888-23936`, ~1,800
  descriptors).
- **There is more than one registrar** (added 2026-10-27 by `@ac4bf-data-params`):
  `FUN_0090CCA0` = `::System::ObjectModel::RegisterClasses` registers **333 + 27 more** descriptors
  (caller `FUN_00467B40`), so "register everything once at boot" is false -- enumerate the records
  themselves (`data/data-params.records.tsv`, 2,335 rows, crc self-validating) rather than trusting
  one registrar's count. A record carries: name pointer, kind=2, 32-bit class id, **instance size**, and a
  **factory**.
- The generic factory `FUN_00a38120(descriptor, 0)` allocates and constructs; the descriptor carries
  the allocation size, the element stride and the ctor pointer.
- Consequence: **every ctor in a reflected class family has 0 static callers.** `gamedb.py callers`
  returning 0 on a ctor is normal here and is *not* evidence of dead code.

Sources: `journal/20-forge-streaming.md` (all 5 ctors, 0 static callers; class record +0x0C = size,
+0x24 = factory), `journal/12-crowd.md` (CrowdActor ctor reached only from the descriptor table at
`part_00232.c:10299`).

**Do not conflate the two descriptor shapes seen so far** -- the stream/attribute descriptors read by
the reflection serializer (size at `+0x18`, stride `+0x58`, ctor at `+0x30`) are a different structure
from the static class record above. Treat them as separate until someone proves the relation.

### RESOLVED 2026-10-27: the two record offsets are the same record, two anchors

Forge (`+0x0C` size, `+0x24` factory) and Net/MP (`+0x0C` name, `+0x14` id, `+0x18` size, `+0x30`
factory) were both right -- Forge anchored at the **name pointer**, Net/MP at the **record base** (8 bytes
lower). Dumped `StreamableObject`'s record and every field cross-checks:

| record offset | value | meaning |
|---|---|---|
| `+0x0C` | `0x01E61B9C` -> `"StreamableObject"` | name pointer |
| `+0x10` | `2` | **parent class id** -- `2` means *no parent* (corrected 2026-10-27, see below) |
| `+0x14` | `0xBDD97252` | class id (matches the vtable map) |
| `+0x18` | `0x60` | **instance size** (matches Forge's independently derived `0x60`) |
| `+0x30` | `0x006DADD0` | **factory** (matches Forge's independently derived `FUN_006DADD0`) |

Record = `0x02797638`, 0x34 bytes. Two independent measurements agreeing on size *and* factory is what
settles it -- not the offset arithmetic.


**E1 field correction (2026-10-27, from `@ac4bf-graphics-render`):** record `+0x10` is the **parent class
id**, not a "kind". Proven by crc32: the chain `ManagedObject -> Component -> VisualComponent -> Visual ->
{Visual*Component}` reads as class ids at `+0x10` of each record, and `2` in that slot is the
**no-parent** sentinel (which is why `StreamableObject` showed 2). It also answers what table
`0x025975E0` is. `Component`-derived vs `Visual`-derived classes can now be told apart statically from the
record instead of from their slot layout.

**Registry coverage is incomplete in BOTH directions (E1 caveat):**

* rows with no class: 727 of the 866 `name=?` vtables carry `id == 0` (E7) -- they are not classes;
* classes with no registry vtable: `PostEffect` (`id 0xE3B2F767`) has a **class record but no entry in `vt_class_map.txt`** -- it does own
  vtable `0x02593798` (11 slots, ctor `FUN_00903B40`); the registry simply omits it (`@ac4bf-data-params`, wave 3). So "not in the registry" never means "not a class" -- the record table is the
  authority, and it is larger (2,335 records dumped in `data/data-params.records.tsv`, self-validating by
  crc32).

**Use Net/MP's offsets** (`name+0x0C, kind+0x10, id+0x14, size+0x18, factory+0x30`, record base), and when
someone quotes Forge's numbers, add 0x0C to compare. Third independent dump (`06-animation-skeleton`, all 52 of its classes): off the name pointer -- name `+0x00`, id `+0x08`, size `+0x0C`, factory `+0x24`; identical record.



## E2 — Vtable dispatch leaves no call edge

Slots are called through `[reg+0xNN]`, so `gamedb.py callers` is empty for slot functions. To find who
installs/owns a class, scan the corpus for the vtable constant (`&PTR_FUN_<addr>`) and name the enclosing
function: `tools/who.py`. Validated on `Entity` (`0x01E4CE90` -> `FUN_0052a4a0`, independently proven in
the Entity pilot).

## E3 — Vtable lengths have no automatic rule

A vtable has no terminator and tables are packed back-to-back. Spacing arithmetic, "any referenced
address" and "slot-0 function installs it" were each tested and each wrong in a measurable fraction of
cases (see `RUN-LOG.md`). A length is only settled by:

1. the next table head `H` (address referenced as `PTR_FUN_H`) **whose own slot-0 dtor/ctor stores `H`**,
   and
2. the class record's instance size / the dtor's evidence.

Examples: `ShipHealthData` 14 (head `0x026A8594`, slot0 `FUN_01286ea0`), `StreamableObject` 8 (head
`0x01E63CB8` = `+8*4`, dtor `FUN_006DA9F0`, size `0x60`), `CharacterBehavior` 60, `CharacterTask` 25,
`ActionChase` 25. `vt.py` prints the upper bound plus candidates; the agent confirms and records.

**Two more length caveats (from `@ac4bf-animation-skeleton`, wave 5):**

* in the `.data`-resident clusters several tables carry a **trailing NULL slot** that belongs to the table,
  so a walk that stops on the zero under-reports by one -- check whether the class's dtor/Clone covers
  that slot before trimming it;
* a slot-0 store that *tail-jumps* to `FUN_00A1C980` (`mov [ecx], 0x01E7F474`) is a **destructor chain**,
  not a constructor -- reading it as a ctor turns a class with no ctor in the corpus (factory = 0 in its
  record) into a class with a phantom one.

**Multiple inheritance adjustor thunks (from `@ac4bf-components-other`, wave 2):** a class can carry a
**secondary vtable at `primary - 0x10`**, installed at its `+0x24`, whose slot 0 is an **adjustor thunk**
(`sub ecx, 0x24; jmp <primary dtor>`). That is what made `BarrelSound` look 48 slots long; its real length
is 44. If a walk ends on a `sub ecx, imm; jmp` body, you are looking at an adjustor, not a table end.

**Method ranking, measured over six disputed classes (`LENGTHS.tsv`, C2 2026-10-27):** the **installing
dtor/ctor won 6/6**; the descriptor-getter hint was right 4/6; **the zero-dword stop decided 0/6 and produced
every wrong value in the set**. So: rule 1 (the function that installs the next head) is the authority, the
getter is a hint, and a zero dword is the weakest signal of all -- do not stop a walk on it and call the result
a length.

Settled there: `SoundPlayClip` **37**, `CrowdEntitySelector` **8**, `NavalManager` **25**,
`ParticleSystem` **24** (both 48 and 53 over-read a non-table at `0x02594CB0`),
`CinematicStreamingOperator` **19** (the "7" was the record-API prefix), `GcLComplexCrowdLife` **29**.

**Known blind spot (E3 caveat, from `06-animation-skeleton`):** the candidate test assumes the next
table's slot 0 is a function that installs *that* table. A class whose slot 0 is an **inherited base
dtor** fails it, so the boundary goes undetected and the walk over-reads -- `AnimalJumpAttackEntry` was
reported as 27 slots when the truth is 10 (`0x026CF140` has its own ctor `FUN_014f61f0` plus Clone).
Treat "no candidate" as "not proven", never as "no boundary".

**Second confirmed instance (05-ai-navigation, 2026-10-27), and the check that catches it:**
`AILockCondition` (0x01E3FA48) reported one candidate at `+0x100` = **64 slots**; the real length is
**26**. Two sibling tables sit in between (0x01E3FAB0 26 slots, 0x01E3FB18 12 slots); both take their
vptr store from their **non-deleting dtor** while slot 0 is the deleting dtor, so neither is offered as
a candidate. Practical rule: for **every** dword-aligned head inside a walk, look it up in
`data/vt_refs.tsv` -- a head stored by a function that is *not* its slot 0 is still a boundary. Then
read that function: a genuine next class re-runs the root base ctor (`FUN_005D09E0` in this family),
whereas a secondary vtable of the same object does not. Byte-identical neighbouring tables are also a
trap: `AIStatechartEvent` 0x01E6C218 and 0x01E6C240 have identical 10-slot bodies and are two
different classes (their ctors differ only by one field write).


### E3b — `vt.py slots=` over-reads packed "record" tables by a large factor

AnvilNext's reflection**record** classes have 8-10 slot vtables laid **back to back** in `.rdata`, and
every sibling inherits the *same* slot-0 deleting dtor, which stores the base head rather than its own --
so `vt.py` never detects a boundary in that family. Measured in the audio bucket (wave 4):
`slots=80` for `SoundRTPC` (really **10**), `slots=49` for `SoundPlayClip` (**37**), `slots=120` for
`SoundWeaponsEvent` (**10**); each of those walks crosses 7-12 packed sibling tables.
Decisive test, static, no process: a record class puts a **type-descriptor getter**
(`mov eax,[global]; ret`) in `slot[5]` and `xor eax,eax; ret` in `slot[6]`; a class has exactly one type
descriptor, so a second getter at `p+5` proves a new table starts at `p`.
Tool: `py "bf-coop\subsystem-re\data\audio.pe.py" scan 0x<vtable> <n>` (static VA->file-offset reader).
Source: `journal/11-audio.md` AUDIO-027, AUDIO-041, AUDIO-048, AUDIO-056, AUDIO-065.

**Cumulative accuracy (kept honest as buckets measure it):** 11/14 (first cross-check) + 8/13 (Naval) +
12/16 (`journal/27-components-other.md`, which also hits the member-sub-object case: `BallisticTrajectory`
72 vs 63) = **31/43 (~72%)**. Naval's five overshoots (`Mine` 92!=89,
`PatrolPath` 52!=44, `BackAndForth` 48!=13, `Wind` 46!=45, `Flee` 10!=9) all come from scanning across
interleaved string/float literals between tables. Treat the number as a starting hypothesis and settle the
length with a terminator or the dtor -- never quote it as fact.

**Why the getter rule works at all (E3b law, now 16/16: 10/10 in `01-action-anim`, 6/6 in `24-operators`):**
slot 5 is always the class's own descriptor getter (`mov eax,[imm]; ret`), and that `imm` is the **same
descriptor its Clone passes to `FUN_00a38120`**. The getter is not a marker -- it is the class's identity.

**Failure modes measured so far (all reproduced, each with a case):**

* an **ASCII string** (class name or source comment) between two tables -- `ActionDisableWitnessPropagation`
  (36-byte string at `+0x64`, 34 vs real 25), `ActorUnderwaterSwimGotoHackOperatorData` (22 vs real 13);
* the next table's slot 5 is **not a getter** -- `ActionDiscoverWorldUpgradeRuleSettings` landed on the
  sibling at `+0x70` (28 vs 25);
* an **embedded sub-object** with its own vtable fakes an early boundary -- `CrowdEntitySelector` (8 vs 22);
* **interleaved float/string literals** make it overshoot -- the Naval five above.

Rule correction from the same family: `0x00422EB0` (`+0x60` of the Action tables) is a shared `return 1`
stub, **not** a terminator -- `ActionEagleVision` overrides slot 24 (`0x019CC540`) and is still 25 slots.

**Cross-bucket check of the getter rule (2026-10-27, orchestrator).** Implemented it in `vt.py` and measured
it against lengths other buckets had verified by hand -- so the rule is not just audio-specific:

| class | getter rule | hand-verified |
|---|--:|--:|
| SoundRTPC / SoundWeaponsEvent | 10 / 10 | 10 / 10 |
| ShipHealthData / ShipLeash | 14 / 13 | 14 / 13 |
| StreamableObject | 8 | 8 |
| ActionChase / CharacterTask / CharacterBehavior | 25 / 25 / 60 | 25 / 25 / 60 |
| HumanSwivelGunData / ShipCannonBankComponent / Entity | 8 / 44 / 34 | 8 / 44 / 34 |
| SoundPlayClip | 49 | **37, confirmed** (terminator; the rule fails here) |
| CrowdEntitySelector | 8 | **22, confirmed** -- embedded sub-object fakes an early boundary |
| MultiTargetTracker2 | 42 | **36, confirmed** |

11 of 14 exact, so **3 confirmed failures**: `SoundPlayClip` (no getter in the next table), `CrowdEntitySelector` (embedded sub-object fakes an early boundary), `MultiTargetTracker2`. Best automatic signal found, **not a verdict**. `vt.py` now prints
`descriptor-getter boundary: N slots` next to the other candidates.

### E3b addendum — C2 (2026-10-27): the six disputed lengths, settled, and one failure mode corrected

`LENGTHS.tsv` / `LENGTHS.md` settle every disputed length by E3 rule 1 (read the function that stores the
next head), 6/6. On those six the getter rule scored 4/6: right on `CrowdEntitySelector` 8,
`ParticleSystem` 24, `CinematicStreamingOperator` 19, `GcLComplexCrowdLife` 29; off-by-one on
`NavalManager` (26, because the pad zero at +0x64 shifts the next getter) and silent on `SoundPlayClip`
(the next table has no slot-5 getter, so it reports the 49-slot walk).

**Correction to the failure-mode list above:** `CrowdEntitySelector`'s early boundary is **not** an
embedded sub-object. 0x02694E8C (+0x20) is a *neighbouring class* — its own ctor `FUN_010c5ae0` stores it
at `0x010C5AE9` and builds three 0x110 members, and its getter is 0x028BDB88 against this class's
0x028BDB58. CrowdEntitySelector itself is 8 slots, and its class record is 0x1C bytes, which is what
rules the embedded-sub-object reading out. The getter rule was *right* here; the hand-verified "22" was
the over-read.

## E4 — The decompiled corpus has holes

1,704 vtable slot targets are real functions (normal MSVC prologue) that the gamedb index does not
contain; 680 of them are referenced by 2+ vtables. `data/vt_gap_functions.tsv` (regenerate with
`tools/gaps.py`) lists every missing address, its first bytes and a verdict. Verified instance:
`FUN_006D3750` (quat-slerp sampler) and `0x006D3870` -- found by `06-animation-skeleton`, absent from the
index, recovered with capstone. **"Not in corpus" must never be written as "thunk/import".**

**Recovery tool already in the repo:** `py "bf-coop\tools\bdis.py" <VA - 0x400000>` disassembles the
on-disk PE with capstone (no game process, no IDA session). Verified 2026-10-27 on
`0x00412590`/`0x00582940`; it also settles the one thing the Ghidra C text cannot express -- which
object is in `ECX` at a call to an `in_ECX` function (see `journal/05-ai-navigation.md` verification
log). Prefer it over opening IDA for single-function checks.

## E5 — Reflected classes serialize through a fixed slot trio

For the reflection/stream family: `slot[02]` = read-from-stream, `slot[03]` = clone into a new
descriptor instance, `slot[05]` = return the type descriptor. Seen across Crowd (7 classes) and Forge (5
classes); check it before reading those slots in any other bucket.

Source: `journal/12-crowd.md`, `journal/20-forge-streaming.md`.

## E6 — Section layout, and the one zero-filled region

| section | VA | vsize | rawsize | note |
|---|---|---|---|---|
| `.text` | `0x00401000` | `0x1A389F2` | `0x1A38A00` | code, raw-backed |
| `.rdata` | `0x01E3A000` | `0x90874A` | `0x908800` | vtables + descriptors, raw-backed (no BSS tail) |
| `.data` | `0x02743000` | `0x26FEFE0` | `0x37AA00` | **raw-backed only to VA `0x02ABDA00`** |
| `.shared` | `0x04E42000` | `0x4001C` | `0x40200` | raw-backed |
| `.tls` / `.rsrc` | `0x04E83000` / `0x04E84000` | small / `0x3F98D8` | raw-backed | |

The **only** zero-filled region is `.data` above VA `0x02ABDA00`. Everything in `.rdata` (where all
vtables live) is on disk and statically readable.

Section header fields are **RVAs**; add `0x400000` before comparing with any VA. Getting this wrong has
already produced one wrong claim (`CORRECTIONS.md` C-001: `0x2343000` is the RVA of `.data`, i.e. VA
`0x02743000`, so "raw ends at RVA `0x26BDA00`" means VA `0x02ABDA00`, not `0x026BDA00`).

## E7 -- Class ids are `crc32(name)`

The 32-bit "class id" carried by the descriptor registry (e.g. `0x5B8B9990` for `CrowdDutyRegion`,
`0xF8779824` for `CrowdLifeStation`) is exactly the CRC-32 of the class name string. Verified 17/17 on
the Crowd bucket (`zlib.crc32` over `data/crowd.classes.txt` vs the id column of
`data/crowd.vtables.tsv`). Two consequences:

- a bare 32-bit id found in a record can be resolved to a name offline, without a symbol table;
- **it also means a name-looking string next to a serializer is meaningful evidence**: `FUN_01453950`
  (a slot of the `0x026C4628` table) opens with `FUN_00a51370("PlayerProgressionCharacterData",0,0xa288e89f,this)`
  and `crc32("PlayerProgressionCharacterData") = 0xa288e89f`, so that is a real class lookup and not a
  decompiler artifact (see `journal/12-crowd.md` open question on grid slot[37]).

Source: `journal/12-crowd.md` CROWD-019.

### E7 verified fleet-wide, and what the "866 unresolved vtables" really are

I ran the check over the **whole registry** (`tools/namecheck.py`, `tools/resolve_by_id.py`):

| metric | value |
|---|--:|
| vtable rows in `vt_class_map.txt` | 3,246 |
| named rows | 2,380 |
| …whose `id == crc32(name)` | **2,380 (100%)** |
| rows with `name=?` | 866 |
| …of those with **`id == 00000000`** | **727** -- not a class entry at all |
| …of those with a real id | 139 rows over 113 distinct ids, none matching a named class |

Two corrections to how the fleet has been reading its own registry:

1. **The `name=` field is hash-verified, so it is trustworthy.** The unreliable field is the
   `str@+off=<string>` payload next to the vtable (this is the "garbage string" the Other triage saw,
   e.g. `FormationSlotAssignment str@+4=d3t`) -- that string can be junk while the name is still correct.
2. **"866 unresolved vtables" does not mean 866 unnamed classes.** 727 carry id 0 (secondary/dispatch
   tables, no class), leaving 139 genuinely unnamed table rows. Bucket counts that were inflated by those
   rows should be read as "vtable rows", not "classes".


## E1 addendum -- the descriptor list is a *registry insert*, not a factory

`journal/12-crowd.md` CROWD-021 read the consumer that CROWD-017 could not: the ~4172-entry
`local_4934` descriptor table in `FUN_01a66ea0` (part_00232.c:9183-13888) is walked at the end and each
pointer is passed to `FUN_00a3f4c0`, which inserts that descriptor's attribute entries (`+0x56` entry
count, `+0x04` entry array) into a registry object. `FUN_00a3f4c0` has 9 callers including
`FUN_0058AAC0` -- i.e. the same function E1 names as the class-record registrar. So "descriptor table"
in this binary means *attribute registration*, and nothing in that path allocates an instance; allocation
is only `FUN_00a38120(descriptor, 0)`, which is called from the class's own clone slot.

## E8 — The Entity ↔ AI contract

Two Entity fields are the AI subsystem's attachment points, each proven by the engine's own failure
strings (not inferred from layout):

| field | holds | evidence |
|---|---|---|
| `entity+0xa0` | `AIActivity*` | engine string `"%s does not have an aiactivity set"` |
| `entity+0xac` | `AICondition*` | engine string `"%s does not have an aicondition set"` |

`AIActivityOperator` slot 16 steps the activity through `AIActivity vt[17]` -> `vt[15]`.

Source: `journal/05-ai-navigation.md` (AI_NAVIGATION claims from wave 3).

**Why this matters beyond AI:** it is the only *entity-relative* handle pair found so far for "what is
this NPC currently doing", so a co-op sync or a debug overlay should read these rather than re-walking the
behaviour trees.

## E9 — Physics is Havok 2011_3_1 behind a thin wrapper

- `PhysicWorkspace` is `TtWorkspace` (the class string sits right after its table): it owns a **0xe0-byte
  Havok world at `+0x88`** (world vtable `0x01E58508`), a listener proxy at `+0x90` wired to world
  `+0xd0`, a context pointer at `+0x8c` taken from `*(owner+0x7f4)`, and a chain at `+0xa4`.
- Four verified owners of a workspace: global `+0x2c`, actor `+0x10c`, an in-place base of vtable
  `0x02729308`, and one dead instance.
- `RigidBody` is **8 slots** (embedded by value in `RigidBodyComponent` **at `+0xa0`**, proven by
  `lea ecx,[esi+0xa0]` before both the ctor and dtor call); 4x4 transform at `+0x10`, refcounted shape at
  `+0x50` (read tag `0x5a5d1303`).
- Queries go through `linearCastFunc` with a shape-pair dispatch table; component attach is
  `owner+0x08` + a type-keyed registry.

Source: `journal/17-physics-collision.md` (9/9, 36 claims). Residual unknown: the
`hkpWorld::stepSimulation` caller is not inside that bucket.

## E10 — `DAT_02AC1FBC` is a DEFERRED-DESTRUCTION list, not an event queue

**Corrected 2026-10-27; the first version of this entry was wrong and is withdrawn (CORRECTIONS C-004).**

`DAT_02AC1FBC` is an array of object pointers drained once per pass by `FUN_0043A360`
(`part_00003.c:6547-6578`):

```
iVar1 = DAT_02AC1FBC + DAT_02AC1FC0._2_2_ * 4;      // count = the u16 at +2 of the count word
for (iVar4 = DAT_02AC1FBC; iVar4 != iVar1; iVar4 += 4)
    FUN_014e52f0();                                  // = (**(code **)*in_ECX)(0)
DAT_02AC1FC0._2_2_ = 0;                              // count cleared
```

`FUN_014E52F0` is literally `(**(code **)*in_ECX)(0)` -- **call vtable slot 0 with flag 0**, i.e. the
deleting destructor. So the array is a "destroy these at the end of the pass" list. Its only caller is
`FUN_0043BBE0` (itself with 0 static callers).

**No event dispatch happens here.** The original claim -- that UI and Online spawners push events onto a
shared dispatch queue -- was an over-reading of "allocate, ctor, push" from two buckets that each saw only
their own half. The push *is* real; what it registers is deferred disposal, and the event objects are
transient by design.

Sources: `journal/02-ui-hud.md` (the drain: `FUN_0043A360`, `FUN_014E52F0`) + `journal/19-net-mp.md`
(spawners pushing to the same array). Superseded text in `CORRECTIONS.md` C-004.

## E11 - Tool gotchas the hard way

Everything below cost someone time at least once; each line is the fix, not the story.

| tool | gotcha | use this instead |
|---|---|---|
| `py` (launcher) | the Store alias `%LOCALAPPDATA%\Microsoft\WindowsApps\py.exe` is a **0-byte stub**, fails with `disk or diskette cannot be accessed` | `"bf-coop\subsystem-re\tools\p.cmd"` (real interpreter path) |
| `bf-coop\tools\gamedb.py func` | matches names by **substring only**, no address input | `re_subsystem.py fn 0x<VA>` for any VA |
| `bf-coop\tools\bdis.py` | takes an **RVA**, not a VA | pass `VA - 0x400000` |
| `vt.py` | stops on a zero dword; `.data` clusters can carry a **trailing NULL slot** that belongs to the table | check the dtor/Clone coverage before trimming (E3) |
| `vt.py` | `slots=N` is an **upper bound** unless a boundary signal fired | trust `descriptor-getter boundary` first (E3b) |
| `gaps.py` verdict `unknown-bytes` | is **not** evidence of a thunk -- 1-byte verdicts decode to real bodies | disassemble before writing "thunk" (E4) |
| `re_subsystem.py claim` | a literal `|` in the claim text breaks the table and shifts the grade column | write `OR`, not `|=` |
| `re_subsystem.py note` / `claim` | two invocations issued **in the same command block** race on the journal and lose a write or duplicate an id | run them **serially**, one per block, then re-read the file to confirm |
| id / immediate scans | scanning **aligned dwords only** misses operands that start at odd offsets (`cmp [edi+0xC], 0xbb638cce` sits at `VA mod 4 = 3`) | scan instruction operands with `bdis`, not the raw dword stream -- an "exists nowhere" result from a dword scan is not a negative (`CORRECTIONS` C-005) |


## E12 - Event routing: descriptor id -> listener bucket -> listener slot 1

Established by `@ac4bf-events` (`journal/26-events.md`), 8 classes read; this supersedes the "who dispatches
events" gap left by E10.

**Two distinct contracts:**

| | shape | base vtable | ctor | slot 8 does |
|---|---|---|---|---|
| *Event* | 8-byte transient handle `{vptr, refcounted payload +4}` | `0x01E52FC8` | `FUN_00650DF0` | **clones the handle** (`FUN_0043A2E0`) |
| *EventSeed* | reflected description, size `0x14`: `{payload +4, float delay +8, object +0xC, flag +0x10}` | `0x01E6872C` | `FUN_00735500` | **publishes** (`FUN_00FC8D30` -> `FUN_007431E0`) |

**Dispatch:** `FUN_00796470` takes the event's **slot-5 type descriptor** (`+0x14` = class id, crc32 per
E7), binary-searches a listener's `(id, bucket)` array, and calls **listener slot 1 with the event**. That is
why every class in this family has a real descriptor getter in slot 5 -- the getter is the routing key
(E3b law).

**Sink:** `DAT_02ABEAC4` is a boot-allocated `0x120`-byte dispatcher (`FUN_00450EA0`): a 4-byte handle
vector at `+0`, the id->bucket map at `+8` (count `+0x0E`), and **`0x30`-byte timed entries at `+0x40`**
(count `+0x46`, fire time from `FUN_00408D70(sec)`). `FUN_006E5470` is a lazy singleton **`Channel`**
(vt `0x01E5CBD0`).

**Consumption:** `AccomplishmentEventMonitor` is the counting consumer -- `FUN_0129DD00` matches id `+8` /
sub-id `+0xC` and accumulates into `+0x14`; its fields serialise exactly, which makes it the safest observed
sync target.

**Closed 2026-10-27 (`@ac4bf-events`, wave 2): the ticker is `FUN_00455AC0`.**

It is reached only through the thunk `0x0045C130` (`mov ecx,[0x2ABEAC4]; jmp 0x455AC0`), which is stored by
the frame-task table `FUN_00470B00` next to the names **`StepDispatchEvents`** / `::Engine::StepDispatchEvents`
-- there are zero direct call sites, which is why a callers search cannot find it. Per step it:

1. scans the timed entries: `cmp cx,[edi+0x46]`, base `[edi+0x40]`, `index*0x30`;
2. compares each entry's time `+8/+0xC` against its deadline `+0x10/+0x14` (or `*(+0x1C)`);
3. cancels, expires into a local `0x30` vector and shifts with `FUN_00436D70`;
4. dispatches via `FUN_00454710(event, map+0x24)` or `FUN_00796470`;
5. then drains the `+0x00` handle vector (count `+0x06`) calling **slot 1** on each handle.

Still unmapped: `0x026C36B4` (a class materialised by the seed's slot 9), and `FUN_0044B090`'s entry writes.

**Dispatcher anatomy, corrected 2026-10-27 (`@ac4bf-events`, wave 3 -- falsification, not a re-read).**
`DAT_02ABEAC4` is **0x48 bytes, not 0x120** (`FUN_00450EA0`, disassembled):

| offset | what | evidence |
|---|---|---|
| `+0x00` | vector of **0xC request nodes** (vtable `0x01E418D4`) allocated from pool `DAT_02ABEAC0`; node slot 1 = `0x00455F30` -> `FUN_00454710(event, node+4)` | node layout + slot 1 body |
| `+0x08` | **CRITICAL_SECTION** (ctor `FUN_00AC70E0`) | not a vector |
| `+0x24` | second CRITICAL_SECTION | ditto |
| `+0x40` | vector of **0x30-byte timed entries**, count u16 `+0x46`, drained by the pump `FUN_00455AC0` into `FUN_00796470` | pump body |

The object that *looks* like "array at +8, count +0x0E" is the **listener map**, read by `FUN_00454710` --
it is not part of the dispatcher, and there is **no +0x08 lane to drain**. That closes the last gap in the
event path by falsification rather than by another scan.

**Corrections this forces:**
* requests ride the **`+0x00`** lane, not `+0x08` (UI/HUD's `FUN_004545A0` append writes there);
* my earlier "+8 id->bucket map inside the dispatcher" was wrong -- it is a lock at +8, and the map is a
  separate object;
* the dispatcher is 0x48 bytes, so any dump claiming 0x120 was measuring past it.

**The census misses event bases** (same wave): `crc32("Event") = 0xFA6F25A3` and
`crc32("EventSeed") = 0x3AE012B2` are the record parent-ids behind vtables `0x01E52FC8` / `0x01E6872C`.
A **third base, `UIEvent`** (`0x01E56EFC`, id `F89B9074`, size 8, no factory) has **353 ctors** calling
`FUN_005F0190`, and `SyncPointReachedEvent` (`0x01E56ED4`) is likewise invisible to the 108-class census --
so the Event family is substantially larger than the triage found.

Also: slot-2 stream tags are themselves crc32 class ids (`0x0984415E` Entity, `0x5FDACBA0` Mission,
`0xBB96607D` ManagedObject), so a payload type is nameable offline (E7).

**Heuristic note:** a next table whose slot 0 merely *delegates* defeats the boundary test in the
under-reporting direction -- `CameraControlPanelInput` is 10 slots not 20, `StartEavesdrop` 10 not 54.

**Why this matters:** this is the first end-to-end, mod-usable event path in the binary -- post via the seed
path, be called via listener slot 1, keyed by a crc32 class id we can compute offline (E7).


## E13 - Save chunks are ordinary reflected classes (PROMOTED: 91 blocks, 90 crc-verified)

From `@ac4bf-data-params` (`journal/25-data-params.md`, DATA_PARAMS claims):

- `BuildingSaveData` / `BuildingsSaveData` are **root-parented 8-slot classes**, and slot 1 is the
  **writer**, which hard-codes its own identity:
  `FUN_00a51370("BuildingSaveData", 0, 0x67d9ee97, this)` -- and `0x67D9EE97` is exactly the id in that
  class's record. Code and record agree, so this is the strongest offline anchor found so far.
- Layouts are plain: a handle + a byte, or two 4-byte arrays with `u16` counts at `+0x0A` / `+0x12`.

**Why it matters:** a save chunk is not a special container format -- it is a reflected class with a writer
slot, so a save-editing tool can be driven off the record table (E1) rather than off a format spec.
**Promoted 2026-10-27 (`@ac4bf-data-params`, wave 3).** A corpus-wide scan (`data/data-params.saveblocks.py`)
finds **91** `FUN_00a51360/70(name, 0, id, this)` block headers; in **90 of them `id == crc32(name)`** (the
single exception, `AssassinAbilitySet`, says `0x3A1A8407` vs crc32 `0xBA317DB0` and is flagged, not
explained).

**There is no central section table.** Each object's own **slot 1 emits its own header**, so a base
sub-object writes the *base* name -- `CityRegionCellData` writes `"ManagedObject"`. The 91 witness list
*is* the single-player save layout, and it can be enumerated statically without a save file.


## E14 - The shared vtable slots (decoded from the exe, not inferred)

The same handful of functions fill thousands of slots. Decoded from the PE first bytes (`vt.PE.rd`), so this
table is byte-verified rather than agent-reported:

| VA | bytes | meaning |
|---|---|---|
| `0x006C7780` | `33 C0 C3` | `xor eax,eax; ret` -- returns **0** |
| `0x01243A70` | `C2 04 00` | `ret 4` -- **no-op taking one argument** |
| `0x01426100` | `C3` | `ret` -- **empty** |
| `0x01426140` | `55 8B EC 5D E9 ...` | `ret 4` via tail-call |
| `0x0169EB60` | `32 C0 C3` | `xor al,al; ret` -- returns **false** |
| `0x017591A0` | `B0 01 C3` | `mov al,1; ret` -- returns **true** |
| `0x01BFF690` | `33 C0 83 79 08 01 0F 94 C0 C3` | `[this+8] == 1` (`sete`) |
| `0x00429B10` | `8B 41 0C 85 C0 ...` | `IsValid`: reads `[this+0xC]`, tests it and its target |
| `0x00408BA0` | `E9 ...` | tail-jump into the reflection member-table **release** chain (`-> 0x005B1390 -> 0x009F2EB0`) |

Two of these were **predicted by agents from decompiled bodies and are now confirmed by the bytes**:
`0x01BFF690` = `[this+8]==1` and `0x00429B10` = an `IsValid` that reads `+0xC` (`@ac4bf-action-anim`).

**Use:** when a dump shows one of these VAs, do not read it -- record it as a no-op/constant slot. It saves a
decompile per class and stops "slot N is trivial" from being re-litigated in every bucket.


## E15 - The authoritative class list is 6,342 records (registry covers 36%)

`tools/records.py` scans `.rdata`/`.data` for the E1 record signature (name ptr `+0x0C`, parent `+0x10`,
own id `+0x14`, size `+0x18`, factory `+0x30`) and validates every hit by `id == crc32(name)`. Output:
**`data/id_names.tsv`** -- id, name, record VA, size, parent id, factory.

| metric | value |
|---|--:|
| class records found | **6,342** |
| …whose id == crc32(name) | all of them (checked per hit) |
| with `factory == 0` (no factory; abstract/never constructed directly) | 359 |
| instance sizes | `0x1` .. `0x1FB0` |
| names in `vt_class_map.txt` | 2,272 |
| records that also have a registry vtable | 2,272 (i.e. **every** registry name is a real record) |
| **records with NO registry vtable** | **4,070** |

**Consequence for scope:** the fleet's 27 buckets cover the *named-vtable* layer, ~36% of the class universe.
The 4,070 record-only classes are concentrated by prefix: Mission 200, Fight 191, Animal 119, Naval 115,
Map 100, Action 93, Gc 85, Sound 67, Ship 64, Player 58, Present 54, World 48. They are real classes with
sizes and parents -- they simply have no vtable in the registry, so the classifier never saw them.

**How to use it:** any 32-bit id met in a payload resolves offline via `id_names.tsv`; any allocation size is
`size` for that class; the parent chain is the inheritance tree. Do **not** conclude "not a class" from
"not in the registry" (E1 caveat).
