# mission-save-feasibility.md — can mission/progression state be co-op'd? (T4)

**Question.** Can mission / progression state ever be shared between two clients, or is mission co-op
structurally impossible without rewriting the mission scripts?

**Verdict: (b) possible but large.** Mission progress is a small, data-shaped cursor
(`MissionStepSaveData` = one `u32` + two bits, `MissionConditionSaveData` = one value + one object ref)
and the engine already exports a flat mission vocabulary into the save summary
(`mission`, `missionState`, `missionConstaints`, `missionConstaintValues`). What makes it *large* —
not impossible — is that the live evaluator is a per-frame array of heap objects with vtables
(`ScriptedEventUpdate`), fed by engine-wide event callbacks, whose conditions bind to **entity
`m_ObjectID`s**. There is no "graph as data" view at runtime; the only such view is the save
serialiser, which runs off the main thread.

Corpus root: `C:\Users\Administrator\bf4_re\sp_src` (272 files, 134 020 functions, 361 841 edges).
All addresses below are VAs from `// ==== FUN_... @ ... ====` headers or `gamedb read` output.

---

## 1. The mission state object

`::Ai::Mission::MissionManager` is a **single global instance**, published through `DAT_02ac1e8c`.

`FUN_00632bf0` — `"::Ai::Mission::MissionManager::Init"` (`part_00025.c:11671`):

```c
  *(undefined1 *)(in_ECX + 0x32) = 0;
  ...
  DAT_02ac1e8c = in_ECX;
  FUN_01b1d740(DAT_02abeae4 + 0x1c8,in_ECX,&LAB_00628470,0,0);
  FUN_01b1d740(DAT_02abeae4 + 0x18c,in_ECX,FUN_00628480,0,0);
```

Two decisive facts here:

* the manager **publishes itself into a global** (`DAT_02ac1e8c = in_ECX`) — one mission state per
  process, not per player, not per entity;
* `Init` does almost no work beyond **registering two event callbacks** into the global dispatcher at
  `DAT_02abeae4`. Mission advance is therefore *event-driven*, not polled. (Hypothesis, from the shape
  of `FUN_01b1d740`'s argument list: `(dispatcher+offset, context, fn, 0, 0)` — a subscribe call.
  The subscribe implementation was not opened.)

Accessor: `FUN_0061edc0` (`part_00024.c:12336`) is the 5-line global getter
`return DAT_02ac1e8c;` — **many** callers across the whole corpus (first 10:
`FUN_004074a0`, `FUN_00412630`, `FUN_004679e0`, `FUN_00486e10`, `FUN_00501ae0`, `FUN_00501b20`,
`FUN_005691c0`, `FUN_00569320`, `FUN_00569370`, `FUN_005693c0`). Any co-op code that wants "the
mission" gets the same singleton the AI does.

Teardown: `FUN_00628510` (`part_00025.c:3065`) releases the current-mission smart pointer and
`DAT_02ac1e8c = 0;`.

**Allocation site: missing link.** No constructor that `new`s the manager was located; the only
evidence of its lifetime is `Init` (publishes `in_ECX`) and the teardown above (zeroes the global).
Since `Init` is registered into the boot/event path rather than called from a `new`, the object is
almost certainly a static/member of the game-session singleton — but that is inference, not a read.

### Layout observed (offsets proven by the lines cited)

| Offset | Meaning | Evidence |
|---|---|---|
| `+0x0c` | smart pointer to the **current mission** (vtable at `*(p)`, refcount at `p+8`; the `& (int)*(p+2) >> 0x1f` idiom is the refcount sign test) | `FUN_00633480`, `FUN_0062fd50`, `FUN_00628510` |
| `+0x10` / `+0x16` | array + `u16` count of per-mission records | `FUN_00628480` (`*(ushort *)(in_ECX + 0x16)`) |
| `+0x2e` | `char` state read by two functions | `part_00025.c:5337, 7129` |
| `+0x32` | `byte`, cleared by `Init` | `part_00025.c:11674` |
| `+0x130` | flag byte, **bit 6** = "current step exhausted" | `FUN_00623aa0` |
| `+0x131` | flag byte, **bit 1** = mission system suspended (early-out of the whole tick) | `FUN_00633480` |
| `+0x100` / `+0x106` | array + count of "active" mission objects dispatched per frame | `FUN_0062fd50` |

### Who writes it

`FUN_00633480` — `"::Ai::MissionManager::Update"` (`part_00025.c:12142`) is the only per-frame writer
found, and it is a strict two-branch state machine:

```c
  if ((*(byte *)(in_ECX + 0x131) & 2) == 0) {
    if ((**(uint **)(in_ECX + 0xc) & (int)(*(uint **)(in_ECX + 0xc))[2] >> 0x1f) != 0) {
      if ((*(byte *)(in_ECX + 0x130) & 0x40) == 0) {
        FUN_00623aa0();                 // refresh the "exhausted" bit
      } else {
        FUN_0062f8e0(); FUN_00632c80(); FUN_0062fa10(); FUN_0062fd50();
      }
```

`FUN_00623aa0` is the objective-advance detector — it walks the manager's record array, calls the
current record's vtable slot 0, then recomputes bit 6 from a comparison:

```c
    *(byte *)(in_ECX + 0x130) =
         *(byte *)(in_ECX + 0x130) ^
         ((*(uint *)(uVar1 + 0x28) == (uint)*(ushort *)(uVar1 + 0x1e)) << 6 ^
         *(byte *)(in_ECX + 0x130)) & 0x40;
```

So "the current mission is done" is literally `counter(+0x28) == count(+0x1e)` on the current
mission record. That is one integer comparison away from being a sync-able boolean.

`FUN_00632c80` (`part_00025.c:11692`) then walks the per-mission object array, and for each object
either dispatches it through the global output (`*(*DAT_02ac40f0 + 0x14)`) when a refcount/flag test
passes, or calls `FUN_00631970` when it does not. `FUN_0062fd50` (`part_00025.c:9164`) copies the
`+0x100/+0x106` array and calls vtable slot `+0xa4` on every element whose low flag byte
(`*(byte*)(obj+0xb) & 7`) equals 2 — i.e. **a type-tagged per-frame dispatch**. This is the closest
thing the corpus has to "the mission graph ticks itself".

### Who reads it

* `FUN_0061edc0` (the getter) — the whole game.
* `FUN_00628480` — event callback: picks the **first** record whose `+8` dword is zero and releases
  its `+0x24`/`+0x28` smart pointers, replacing them with the sentinel `&DAT_04dd5f8c`. In words: an
  event handler that *clears the sub-objects of one record*. Which record it picks is "first free
  slot", not "the player's".
* `FUN_00631eb0` and `FUN_01370b70` re-register `FUN_0062fe30` against `DAT_02ac1e8c`
  (`part_00025.c:11930`, `:12528`) — the mission system re-subscribes during its own lifetime, again
  confirming event-driven advance.

> **Co-op relevance.** Nothing in the manager is per-player. There is one current mission and one
> progress cursor for the process. Two clients can each hold that state coherently *as data*; what
> they cannot currently do is attribute progress to *which* player caused it.

---

## 2. The Domino graph

### What "DominoStep" actually is

`FUN_00470b00` (`part_00005.c:12178`) is **not** the Domino evaluator. It is the engine's
**frame-graph registrar**: 331 lines of the form

```c
  local_24 = 0x470020;
  *(undefined8 *)(in_ECX + 0x108) = 0x470020;
  pcStack_18 = FUN_011a3180;
  *(ulonglong *)(in_ECX + 0x110) = CONCAT44(FUN_011a3180,local_1c);
  FUN_00a10250("BeginFrame");
  FUN_00a0e6d0("Engine::BeginFrame");
```

and, for Domino specifically:

```c
  local_c = FUN_006476e0;
  pcStack_8 = (code *)0x0;
  puVar5 = (undefined8 *)FUN_016abf40(&local_24,DAT_02ac08a0,&local_c);
  *(undefined8 *)(in_ECX + 0x9b8) = *puVar5;
  *(undefined8 *)(in_ECX + 0x9c0) = puVar5[1];
  FUN_00a10250("DominoStep");
  FUN_00a0e6d0("Engine::DominoStep");
```

So the Domino step occupies frame slot `+0x918` (timer) with its callable stored as an 8-byte pair at
`+0x9b8/+0x9c0`, and the registered worker is **`FUN_006476e0`**.

### The evaluator: `FUN_006476e0` = `"ScriptedEventUpdate"`

`part_00026.c:12051`. Its own trace label is `"ScriptedEventUpdate"` — Domino is a **scripted-event
dispatcher**, not a boolean-expression evaluator. Per frame it does, in order:

```c
    if (*(short *)(in_ECX + 0x112) != 0) {                  // list A
      do {
        if (*(int *)(*(int *)(in_ECX + 0x10c) + uVar9 * 4) != 0) {
          FUN_00646c00();                                   //   per-node state update
        }
        ...
    if (*(short *)(in_ECX + 0x11a) != 0) {                  // list B
      do {
        if (*(int *)(*(int *)(in_ECX + 0x114) + uVar9 * 4) != 0) {
          (**(code **)**(undefined4 **)(*(int *)(in_ECX + 0x114) + uVar9 * 4))();   // fire
        }
        ...
    if (*(short *)(in_ECX + 0x102) != 0) {                  // list C: raw fn pointers
      do {
        (**(code **)(*(int *)(in_ECX + 0xfc) + uVar9 * 4))();
        ...
    piVar6 = *(int **)(in_ECX + 0xec);                      // intrusive list D
    while (cVar5 != '\0') {
      iVar3 = *piVar6; piVar6 = (int *)piVar6[1];
      (**(code **)(iVar3 + 4))();                            // vtable slot 1
      cVar5 = (char)piVar6[4];                               // active byte at +0x10
    }
```

and it is gated by a countdown:

```c
    if (0 < *(int *)(in_ECX + 0x11c)) {
      *(int *)(in_ECX + 0x11c) = *(int *)(in_ECX + 0x11c) + -1;
```

**So the condition list lives at `[this+0x10c]`, count `u16[this+0x112]`**, with a sibling fire list at
`[+0x114]/u16[+0x11a]`, a flat callback list at `[+0xfc]/u16[+0x102]`, and an intrusive node list at
`[+0xec]` (node = `{vtable, next@+4, ..., active@+0x10}`).

### Simple flag set, or entangled with entity/AI state?

**Entangled — but only through one channel.** The graph is:

* **not** a bitfield: every node is a heap object with its own vtable, updated and fired individually
  (`FUN_00646c00` for state, vtable slot 0 for fire);
* **entity-bound**: `FUN_0051af60` (`part_00013.c:4328`) is Domino's node validator and its failure
  text is explicit — `"Invalid Domino Entity %s. Entity must either be INSIDE a DataLayer or must be
  Omnipresent. "` — plus port validation
  `"Invalid script completed output port. Not found in specified domino script. "` and the matching
  failure port message. A Domino node *names an entity and two script output ports*.
* **`DominoTargetTracker`** is `FUN_007211c0`, a 2-line `FUN_00407a00("DominoTargetTracker")`
  (reflection/class-name registration only; the tracker's body was not opened — missing link).

Verdict for replication: the *state* is a small per-node record (see §3), but the *nodes* hold live
entity references. You cannot ship the graph; you can only ship `(node id, value)` pairs and let the
peer's own graph resolve its own entities — which requires the two peers' entity ids to agree
(see `40-entity/objectid-anatomy.md`).

---

## 3. SaveGame: what is serialised, and is there a live "save data" object?

### The write path

`FUN_0043d1b0` — `"::Engine::SaveGame::SaveToFile"` (`part_00003.c:8678`):

```c
  FUN_00a473f0(param_1,&local_3c,2,1);            // serialise the root object to a buffer
  ...
  if (*(ushort *)(param_1 + 0x3e) != 0) {         // then, for each of N children:
    piVar5 = *(int **)(param_1 + 0x38);
    ...
        (**(code **)(*(int *)*piVar5 + 0x2c))(&pvStack_2c);   //   child -> blob via vtable+0x2c
        ...                                                   //   append blob to the file buffer
```

So a save file is **a header blob plus N concatenated per-object blobs**, each produced by a virtual
`Serialize(buffer)` at vtable `+0x2c`. Children are a flat pointer array `[+0x38]`, count `u16[+0x3e]`.

### The object tree

| Class string | Function | Shape seen in the body |
|---|---|---|
| `"SaveGame"` | `FUN_006c7990` (`part_00032.c:6950`) | 9 nested object refs at `+0x14,+0x18,+0x1c,+0x20,+0x24,+0x2c,+0x30,+0x34` + a bool at `+0x45`, a struct at `+0x28`, an object at `+0x48`; calls `FUN_009f0ab0` (`"ManagedObject"` base) |
| `"SaveGameDataObject"` | `FUN_006c7ab0` (`part_00032.c:6983`) | one object ref `+0x4`, one value `+0x8` |
| `"SaveGameObject"` | `FUN_004ebcd0` (`part_00010.c:6488`) | `u32` at `+0x10`, array at `+0x14` count `u16[+0x1a]` with **stride 0x10**, object `+0x8`, bool `+0x1c`, value `+0x20` |
| `"MissionSaveData"` | `FUN_007896b0` (`part_00041.c:14140`) | see below |
| `"MissionConditionSaveData"` | `FUN_00778510` (`part_00040.c:15938`) | value `+0x0`, object `+0x8` |
| `"MissionStepSaveData"` | `FUN_007785b0` (`part_00040.c:15974`) | `u32` `+0x4`, **two bits** `+0x8` |

**`MissionSaveData` — the mission record.** Its body is two variable-length arrays plus scalars:

```c
  FUN_00a4f9f0(0x5fdacba0,in_ECX + 4,PTR_PTR_027aa4b8);   // fixed struct at +0x4
  FUN_00a4f7f0(in_ECX + 0x24,PTR_PTR_027aa4bc);           // scalar at +0x24
  FUN_00a51380(in_ECX + 8,PTR_PTR_027aa4c0);              // nested object at +0x8
  FUN_00a4f7a0(in_ECX + 0x25,PTR_PTR_027aa4c4);           // bool at +0x25
  FUN_00a4f7a0(in_ECX + 0x26,PTR_PTR_027aa4c8);           // bool at +0x26
  ... array 1: ptr +0xc, count u16[+0x12], per element FUN_00a51910(...)   // conditions
  ... array 2: ptr +0x1c, count u16[+0x22], per element FUN_00a53870(...)  // steps
```

Array 1's element serialiser is **`FUN_00a51910`, and it calls `0x009F0B50` (`GetObjectID`) at
`part_00066.c:17516`** — i.e. **a saved mission condition stores entity ObjectIDs**. That is the
single most important line in this whole question for co-op: mission conditions are already
handle-based, so *if* ids agree across clients, the condition payload is replicable verbatim.

**`MissionStepSaveData` — the progress cursor is 6 bytes.**

```c
  FUN_00a4f9f0(0xb3195056,in_ECX + 4,PTR_PTR_027aa3a8);   // u32 id at +0x4
  ... FUN_00a4f7a0 -> bit 0 of byte +0x8
  ... FUN_00a4f7a0 -> bit 1 of byte +0x8
```

The entire "how far through this step am I" state of a mission node is **a 32-bit id and two
booleans**. That is a 6-byte wire record.

### Is there a live in-memory save-data object to diff?

**Yes — but only during a save/load operation, and it is a scratch tree, not a live mirror.**
The `FUN_00a51370` / `FUN_00a51380` / `FUN_00a4f7a0` / `FUN_00a4f9f0` family is a *bidirectional*
reflection-driven (de)serialiser: every class body guards its own class registration with

```c
  if (*(char *)(*(int *)(param_1 + 8) + 6) == '\0') {
    FUN_00a51370("MissionSaveData",0,0x5ed7b213,in_ECX);
  }
```

— the name+32-bit-hash pair is emitted only on the write direction. The same function, driven the
other way, *consumes* the same field descriptors (`PTR_PTR_027aa4xx`) into `in_ECX`. So the class
descriptors are a field dictionary, and the object being filled is a temporary built from (or into)
the live objects.

Consequence for a co-op harness: **there is no resident "save data" object you can poll and diff.**
To get a diffable snapshot you must either (a) call the serialiser on demand into a scratch buffer
(the save path does exactly this, and it is safe to do from the main thread as long as you do not go
through `SaveToFile`), or (b) add a mirror. Note the real save path is invoked from a background
thread (`"SaveGameManagerBackgroundThread"` `0x00447db0`, listed in `00-targets/mission-save.md`);
**that function was not opened in this session — treat its threading as unverified.**

### The flat summary vocabulary (the cheapest sync message in the build)

`FUN_009924a0` (`part_00060.c:10319`), gated on `*(int *)(in_ECX + 0x30) == 3`, emits, in order:

```
totalRecipes completedRecipes craftableRecipes reales cloth metal <lit> sugar <lit> <lit>
maxCrew mission missionConstaints missionConstaintValues missionState
totalSync categoryProgress globalProgress currentSequencySync
SecondsPlayedTotal SecondsPlayedCurrentMainMission
```

Each is appended by `FUN_009918f0(&list, "key")` and the list is flushed by `FUN_009a5c60(8,...)`.
This is the **save-slot summary screen's** record. It is the vocabulary a co-op status message should
copy: `mission` (id), `missionState` (state enum), `missionConstaints` (names),
`missionConstaintValues` (values), `currentSequencySync` (sequence-level progress).

Two more facts from the same function: `totalSync` / `categoryProgress` / `globalProgress` are the
*progression* counters (viewpoints, collectibles, memory sequences), and the writer only touches the
seconds counters when the value actually changed (`if (*(int *)(in_ECX + 0x24) != local_2c)`) — i.e.
the engine already uses **change-detection before writing**, which is exactly the shape a delta
protocol wants.

The load-side twin `FUN_00995c70` (`part_00060.c:13219`, 375 lines) calls `0x009F0b50` at
`part_00060.c:13269`, confirming the same object-id vocabulary on the way back in.

---

## 4. Verdict

**(b) possible but large — not (c).** Mission co-op does not require rewriting mission scripts,
because the mission graph is data, not compiled branches: every node serialises individually through
a named, hashed save-data class, and the *progress* of a node is 6 bytes. The reason it is "large"
rather than "straightforward" is that the runtime representation is a live object graph with entity
bindings, and there is no supported way to hand that graph to a second player.

The three strongest pieces of evidence:

1. **Progress is a tiny, typed cursor, not scattered state.**
   `MissionStepSaveData` (`FUN_007785b0`) = `{u32 id @+4, bit0 @+8, bit1 @+8}`;
   `MissionConditionSaveData` (`FUN_00778510`) = `{value @+0, object ref @+8}`. A whole mission's
   advance is therefore a list of `(node id, small value)` pairs — a diffable, wire-friendly set.

2. **The engine already publishes mission progress as flat named scalars.**
   `FUN_009924a0` emits `mission`, `missionState`, `missionConstaints`, `missionConstaintValues`,
   `currentSequencySync` into the save summary, and guards its own writes with change detection.
   A co-op status message can be a near-copy of this record, so the *protocol vocabulary* is free.

3. **But the live evaluator and its inputs are entity-bound and event-driven.**
   `FUN_00632bf0` (`Init`) only *subscribes* two callbacks — progress arrives as engine events; the
   per-frame body is `FUN_006476e0` (`"ScriptedEventUpdate"`), which iterates heap objects and fires
   their vtables; each node must name an entity "INSIDE a DataLayer or Omnipresent"
   (`FUN_0051af60`); and the condition serialiser calls `GetObjectID` (`0xA51910` → `0x9F0B50` at
   `part_00066.c:17516`). So any replicated condition is a *foreign entity id* — cross-client id
   agreement is a hard prerequisite, not an optimisation.

### The three graded designs (Hypotheses, not tested)

| Design | What is synced | Cost | Risk |
|---|---|---|---|
| **H1 — shared cursor** (recommended MVP) | `(mission id, step id, bit0, bit1)` only; each client keeps running its **own** Domino graph, gated so only the host's graph may *advance* the shared cursor | small: one message type, one settle point in `MissionManager::Update` | clients disagree the moment their entity sets differ (spawns are local: `SpawningManagerUpdate` `0x00663590`), giving "step complete on host, not on peer" |
| **H2 — mirrored graph** | H1 + `MissionConditionSaveData`-shaped `(node id, value, entity id)` triples, applied on the peer by writing the node's value and re-firing | medium: needs a node-addressing scheme inside the Domino list and an id-mapping layer | needs `m_ObjectID` to be a session-stable key — see `objectid-anatomy.md`, where it is *session-scoped*, so an explicit mapping layer is mandatory |
| **H3 — full simulation hand-off** | whole mission graph ownership migrates between peers | very large | the manager is a process singleton (`DAT_02ac1e8c`) with event subscriptions (`FUN_01b1d740`) and a frame slot (`+0x918`); migrating it means re-subscribing and re-seating a frame callable |

### Evidence gaps (stated, not guessed)

- **MissionManager allocation site: missing link.** `Init` publishes `in_ECX`; no `new` was found.
  Consequence: we do not know whether the manager survives a level transition, which decides whether
  mission state can be *reused* across the co-op session or must be re-derived.
- **`FUN_01b1d740`'s semantics** (subscribe vs. register) were not opened; the shape is inferred from
  two call sites in `Init`.
- **`DominoTargetTracker` (`FUN_007211c0`)** is a 2-line class-name registration; the tracker's actual
  field layout is missing.
- **Threading of the save path** (`0x00447db0`) is inherited from the candidate list, not verified.
- **`FUN_00646c00`** (the per-node state update in `ScriptedEventUpdate`) was not opened; whether it
  re-reads entity state every frame or only on events decides whether H1 drifts immediately or only
  on spawn/despawn.
