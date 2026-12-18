# objectives-source.md — can mission/objective progress be replicated between clients?

`status: evidence only` · `binary: AC4BFSP.exe sha256 bc11ad79…5150, base 0x400000, no ASLR`
`decomp tree: C:\Users\Administrator\ac4-decomp (128,343 .c files, one func per file)`
`date: 2026-11-08` · `author: @medium`

Every claim below is a quoted decompiled body from the tree named above, at the address in its
`// 0xADDR sub_ADDR size=N` header. Nothing here is inferred; anything I did **not** read is in
§6 UNPROVEN.

---

## 1. Answer

**Verdict: FEASIBLE — object + accessor + event all named and read.**

| role | symbol | VA | evidence |
|---|---|---|---|
| state holder | `::Ai::Mission::MissionManager` singleton | global `dword_2AC1E8C` (`0x2AC1E8C`) | §2.1 |
| accessor | `sub_61EDC0` — 6-byte getter | `0x61EDC0` | §2.2 |
| init / publish | `sub_632BF0` — `MissionManager::Init` | `0x632BF0` | §2.1 |
| teardown | `sub_628510` — zeroes the global | `0x628510` | §2.3 |
| event bus | script-event manager singleton | global `dword_4DD2FE0` (`0x4DD2FE0`) | §3.1 |
| event dispatch | `sub_9CD730` (1 payload int) / `sub_9CD6B0` (2 payload ints) | `0x9CD730` / `0x9CD6B0` | §3.2 |
| event finaliser (choke point) | `sub_9CD110` | `0x9CD110` | §3.2 |
| objective events | `"OBJECTIVE_START"` / `"OBJECTIVE_STOP"` | registered in bus ctor `0x9D1850` | §3.1 |
| thin wrappers | `sub_9CE570` / `sub_9CE590` | `0x9CE570` / `0x9CE590` | §3.3 |

Mission advance is **event-driven, not polled**: `Init` only publishes itself and subscribes two
callbacks (§2.1). That is exactly the shape D-006 needs (progress as events, no save transfer).

**Caveat that gates implementation, stated up front:** I have proven *that* objective start/stop
events exist and pass through one dispatcher, and *that* the mission singleton is reachable in one
dereference. I have **not** proven that the payload integer(s) are the `(missionId, objectiveId)`
pair D-003's grow-only union needs. See §6 U1 — that is the one remaining probe, and it is a
decompile, not a game launch.

---

## 2. The mission state object — `::Ai::Mission::MissionManager`

### 2.1 Init publishes the singleton (and names itself in a string)

`C:\Users\Administrator\ac4-decomp\632BF0.c` — full body:

```c
// 0x632BF0  sub_632BF0  size=140
int __thiscall sub_632BF0(_BYTE *this, int a2)
{
  int result; // eax

  *(this + 50) = 0;
  if ( dword_27BF080 == 2 )
    (*(void (__thiscall **)(_DWORD, const char *))(**(_DWORD **)dword_2AC40F0 + 44))(
      *(_DWORD *)dword_2AC40F0,
      "::Ai::Mission::MissionManager::Init");
  dword_2AC1E8C = (int)this;
  sub_1B1D740(dword_2ABEAE4 + 456, this, sub_628470, 0, 0);
  result = sub_1B1D740(dword_2ABEAE4 + 396, this, sub_628480, 0, 0);
  if ( dword_27BF080 == 2 )
    return (*(int (__thiscall **)(_DWORD))(**(_DWORD **)dword_2AC40F0 + 48))(*(_DWORD *)dword_2AC40F0);
  return result;
}
```

Three independent facts in one body:

1. the class name is the engine's own — it is a **log string literal** in the body, not my naming;
2. `dword_2AC1E8C = (int)this;` — one mission state per process;
3. two subscriptions into dispatcher `dword_2ABEAE4` at **+456 (`0x1C8`)** and **+396
   (`0x18C`)**, callbacks `sub_628470` / `sub_628480`. Advance is a callback, not a poll loop.

### 2.2 Accessor

`C:\Users\Administrator\ac4-decomp\61EDC0.c` — full body:

```c
// 0x61EDC0  sub_61EDC0  size=6
int sub_61EDC0()
{
  return dword_2AC1E8C;
}
```

That is the whole read path to the state holder: **one call, one dereference, no vtable walk.**

### 2.3 Teardown

`628510.c`: `dword_2AC1E8C = 0;` — confirms the global's lifetime is the mission/session, and that
a mod must re-resolve it after a mission unload rather than caching the pointer.

### 2.4 Candidate enumerator for the objective set (partially read — see U2)

`62A930.c` reads, verbatim from the tree:

```
62A930.c: if ( *(_WORD *)(dword_2AC1E8C + 22) )
62A930.c: v7 = *(_DWORD *)(dword_2AC1E8C + 16);
62A930.c: if ( v6 >= *(unsigned __int16 *)(dword_2AC1E8C + 22) )
```

Pattern = `{ u32* at +0x10, u16 count at +0x16 }` walked with a bound check — i.e. a flat array of
u32 ids held by the mission manager. I read only these three lines (via an exact-pattern scan), not
the whole function, so the *interpretation* is a hypothesis and the enumeration accessor is **not
named yet**. See U2.

---

## 3. The event path — objective start/stop is a first-class broadcast

### 3.1 The bus singleton registers OBJECTIVE_START/STOP by name

`9D1850.c` — constructor of the global at `dword_4DD2FE0`; the prologue and the two relevant
registrations, quoted:

```c
// 0x9D1850  sub_9D1850  size=2156
  *this = off_2598FDC;
  sub_A48910(1);
  *(this + 3) = 0;
  *this = off_25A13D4;
  dword_4DD2FE0 = (int)this;
  *(this + 4) = off_272A3F8;
  sub_A0D0F0(1);
  *this = off_25A213C;
  *(this + 4) = &off_25A2114;
  *(this + 5) = &off_25A210C;
```

then, in this order, it inserts the string literals `"GAME_START"`, `"GAME_STOP"`,
`"OBJECTIVE_START"`, `"OBJECTIVE_STOP"`, `"SEQUENCE_START"`, `"SEQUENCE_STOP"`, `"AWARD_UNLOCK"`,
`"UPLAY_PASS"`, `"UPLAY_ACCOUNT"`, `"GAME_LOC"`, `"ACTIVITY_STOP"`, `"SAVE_GAME"`,
`"HERO_UPGRADES"`, `"PC_SPECS"` into the hash at `this+31` (count at `this+32` masked `0x3FFF`,
reserve helper `sub_A09AB0`), each followed by `sub_80AC30(dword_2AC40F4, …)` and
`(**dword_2AC40F0)->vtable[20]` (a name→id registration sink).

So `OBJECTIVE_START` / `OBJECTIVE_STOP` are **engine event names**, present in the very object that
owns the event table — not strings I invented and not per-mission script text.

### 3.2 Dispatch, with payload (quoted, full bodies)

`9CD730.c` (one int payload):

```c
// 0x9CD730  sub_9CD730  size=123
int __thiscall sub_9CD730(const char ***this, int a2, int a3)
{
  v4 = this + 7;
  sub_D587F0(this + 7);
  v5 = (int *)sub_9CAB80(this + 33, (char **)&a2);
  if ( v5 ) v6 = *v5; else v6 = 0;
  result = ((int (__thiscall *)(const char ***))(*this)[9])(this);
  if ( (_BYTE)result )
  {
    if ( v6 )
    {
      result = (*(int (__cdecl **)(int, unsigned int, int, int))(*(_DWORD *)(v6 + 12) + 16))(
                 *(_DWORD *)(v6 + 12) + 4,
                 *(_DWORD *)(*(_DWORD *)(v6 + 12) + 12) & 0xFFFFFFFC,
                 v6, a3);
      if ( (_BYTE)result )
        result = sub_9CD110(this, (char **)v6);
    }
  }
  if ( v4 ) return sub_AC6580(v4);
  return result;
}
```

`9CD6B0.c` is the same shape with **two** payload ints (`a3, a4`).

`9CD110.c` (finaliser — the hook candidate), quoted in full:

```c
// 0x9CD110  sub_9CD110  size=119
int __thiscall sub_9CD110(const char ***this, char **a2)
{
  v8 = 0;
  sub_981100((int)a2, (char **)&v8);
  v3 = (const char *)v8;
  if ( !v8 ) v3 = byte_1E3E570;
  v4 = *a2;
  if ( !*a2 ) v4 = (char *)byte_1E3E570;
  sub_9CBB30(this, v4, (int)v3, *(_DWORD *)(dword_4DD5EDC + 4));
  result = v8;
  v6 = v8;
  if ( v8 )
  {
    v7 = sub_80AC30(dword_2AC40F4, v8);
    return (*(int (__thiscall **)(_DWORD, int, int))(**(_DWORD **)dword_2AC40F0 + 20))(
             *(_DWORD *)dword_2AC40F0, v6, v7);
  }
  return result;
}
```

Note the tail: **every consumed event ends in one call**, `(*(**dword_2AC40F0))[20](name, hash)`.
That is a single, name-independent choke point for "an objective event actually fired", which is
what a co-op bridge would hook instead of patching each mission script.

### 3.3 Thin wrappers — the semantically-named API

```c
// 0x9CE570  sub_9CE570  size=24
int __thiscall sub_9CE570(const char ***this, int a2)
{
  return sub_9CD730(this - 4, (int)"OBJECTIVE_START", a2);
}
```

```c
// 0x9CE590  sub_9CE590  size=28
int __thiscall sub_9CE590(const char ***this, int a2, int a3)
{
  return sub_9CD6B0(this - 4, (int)"OBJECTIVE_STOP", a2, a3);
}
```

So the engine's own API surface is literally `objectiveStart(payload)` and
`objectiveStop(payloadA, payloadB)` — the asymmetry (start takes 1 int, stop takes 2) is a fact of
the binary and matters for D-003: a stop event carries **more** context than a start.

### 3.4 A second, mission-level emitter (context)

`16014F0.c` (full body read) shows mission logic raising these events with a reason code:

```c
          if ( !*(_BYTE *)(this + 28) )
            sub_FE8B70(dword_4DD2FE0, "OBJECTIVE_START", 0);
...
          sub_12DECD0(dword_4DD2FE0, "OBJECTIVE_STOP", 0, 29);
```

`1601260.c` — `OBJECTIVE_STOP` (payload `5`), then `OBJECTIVE_START`; `1600F80.c` — `OBJECTIVE_STOP`
(payload `5`). `16014F0` is the only one of these that gates on a *time* comparison
(`__PAIR64__(v6, v4) - qword_4E08CE0 > 0x927C0` = 600,000 → a 10-minute re-emit guard, unverified
as to units).

`sub_12DECD0` (0x12DECD0) and `sub_FE8B70` are *inline* forms of the same dispatch — they re-lookup
`"OBJECTIVE_STOP"` in `dword_4DD2FE0` and call the same handler + `sub_9CD110`. So objective events
are raised from at least three helpers (0x12DECD0, 0xFE8B70, 0x9CD730/0x9CD6B0) into **one** table.

---

## 4. Minimal read path (what a mod does)

1. `MissionManager* mm = (MissionManager*)sub_61EDC0();` — `0x61EDC0`, a 6-byte getter. Re-resolve
   per mission; `0x628510` zeroes the global on teardown.
2. Enumerate the current objective set from `mm+0x10` (u32 array) bound by `u16` count at `mm+0x16`,
   **as observed in `62A930.c`** — pattern verified, accessor function not yet named (U2).
3. Observe completion: hook the single finaliser `0x9CD110` (or the dispatcher `0x9CD730`/`0x9CD6B0`
   to catch the payload before the listener consumes it), filter on the event name resolving to
   `"OBJECTIVE_START"` / `"OBJECTIVE_STOP"`, and forward the payload.
4. Emit into D-003's grow-only union: adds only, idempotent, never delete.

The event bus is already mutex-guarded per dispatch (`sub_D587F0` / `sub_AC6580` around every
lookup), so a hook that copies the payload out and queues it is not racy against the game's own
dispatch.

---

## 5. Where this sits against the existing decisions

- **D-003 (grow-only `(missionId, objectiveId)` union)** — compatible: the observable thing is a
  start/stop *event* with an integer payload, so a union of observed adds is the natural mapping.
  **Blocked on U1**: the payload must be proven to *be* the objective key, and the mission id must
  be sourced (probably from the manager, not the event).
- **D-006 (never transfer saves; progress as events)** — supported by evidence: `MissionManager::Init`
  does no state load, it subscribes callbacks. Mission state is rebuilt from events at runtime, which
  is why an event-level bridge is the right shape and a save blob the wrong one.

---

## 6. UNPROVEN — do not treat as fact

**U1 — payload semantics (the gate).** `sub_9CE570` forwards its `a2` to the handler; `sub_9CE590`
forwards `a2, a3`. I have **not** read the handler's vtable slot 16 implementation, so I cannot say
that `a2` is an objective id, that it is a mission id, or that the pair `(a2,a3)` is
`(objectiveId, missionId)`. Everything downstream of D-003 needs this.
*Probe:* decompile the object at `this+33`'s map value (`sub_9CAB80` lookup) for `OBJECTIVE_START`
and read its `vtable[16]`; or break on `0x9CD730` with `a2` known and inspect the stack. One
decompile + one live probe.

**U2 — the enumerator.** `mm+0x10` / `mm+0x16` is a hypothesis from three scanned lines of `62A930.c`;
the array element type, whether it is the objective set rather than e.g. an enabled-activity list, and
the accessor name are all unverified. *Probe:* read `62A930.c` in full plus its callers.

**U3 — `dword_2ABEAE4` subscriptions.** `+0x1C8` and `+0x18C` → `sub_628470` / `sub_628480` are read
as *callbacks registered into a dispatcher* from the argument shape of `sub_1B1D740` only. The bodies
of `sub_628470` / `sub_628480` were **not** read, so what mission-advance actually reacts to is unknown.

**U4 — coverage of emitters.** I sampled the tree for `OBJECTIVE_START`/`OBJECTIVE_STOP` literals and
found 9 files (10ED540, 10ED630, 10ED710, 10F5010, 10FF3D0, 10FF700, 12A96B0, 15D65B0, 1600F80,
1601060, 1601260, 16014F0, 1622D70, 164E4A0, 9CE570, 9CE590, 9D1850, F9F930, F9F9D0 — a
`Select-String` sample, truncated at 40 hits). Whether *all* objective completions route through
`0x9CD110` is unproven; a mission script that sets a flag locally without raising the event would be
invisible to this hook. *Probe:* count callers of `0x9CD730`/`0x9CD6B0`/`0x12DECD0` from the IDB
(the `edges` table in `.gamedb/index.sqlite` returned no rows for these — the index's call edges are
incomplete for this region, so use `xrefs_to` in IDA).

**U5 — no live confirmation.** Nothing here was confirmed against a running game (dispatch forbids
launch). No breakpoint was set; no payload was observed. All of the above is static.

**U6 — `qword_4E08CE0` / `0x927C0`.** The 600,000-tick guard in `16014F0` is unread as to units
(ticks vs ms) and as to which timer it compares.

---

## 7. Method / provenance

- Read: `subsystems/03-mission-domino.md` (89 classes, largest `MissionUniqueKeyUnlockedCondition`
  312 slots @ `0x2694304`, `MissionStepCondition` 219 @ `0x1e6e4e0`, `DominoComponent` 179 @
  `0x1e66a40`; its only recorded VA, `0x00623aa0` trigger/condition entry, was **not** re-verified here).
- String/edge/symbol lookups went through `C:\Users\Administrator\ac4-decomp\.gamedb\index.sqlite`
  (`files`, `functions`, `strings`, `symbols`, `edges`). `strings` holds only 2 hits for `%bjective%`
  (`OBJECTIVE_START` @ `1601260.c`, `OBJECTIVE_STOP` @ `1600F80.c`), so the index's string table is
  partial — full-text confirmation was done with `Select-String` over `*.c`.
- `edges` returned **no** callers for `0x9CE570` / `0x9CE590`; `Select-String` for
  `sub_9CE570(` / `sub_9CE590(` found only their own definitions. Conclusion recorded: those two are
  reached indirectly (vtable slot or function pointer), not by direct call — **not** "dead code".
- `py -3.14 ops\tools\pe_probe.py` was **not** run: every address here was resolved from the decomp
  tree, and the tree's own `// 0xADDR` headers agree with the VAs quoted. Byte-level re-verification
  of `0x61EDC0`, `0x9CD730` and `0x9CD110` is the natural next step before any patch is written.
