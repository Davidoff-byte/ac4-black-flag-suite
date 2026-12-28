# Boarding battle objectives — what is actually known before any code

Recon of the whole ops tree. Purpose: stop the implementation from starting on a wrong premise.
The premise I had been carrying was **wrong**, so it is corrected first.

## 1. Premise correction

I had recorded "5 `State` enums at `BattleObjective+0x4`". That is a misreading of the note it came from.

`ops/JOURNAL-2026-11-21.md:78-80` actually says:

> `GcLBoardingBattle` is the boarding feature: five objective pointers (`+0x60..+0x74`), each a
> `BattleObjective` (`0x02985DA0`, size `0x14`) whose only live field is a **single `State` enum at `+0x04`**.

So: **five `BattleObjective` objects**, one per `+0x60 + 4*i` slot, and **each holds one `State` value**.
There is one field type, five instances. Nothing in the tree names the enum's values — the "5 enums"
in the open-work list means those five instances, not five distinct enum types.

## 2. Facts with a source

| fact | value | source |
|---|---|---|
| `BattleObjective` | `0x02985DA0`, size `0x14` | `ops/JOURNAL-2026-11-21.md:79` |
| its only live field | `State` @ `+0x04` | same |
| holders | five pointers, `GcLBoardingBattle+0x60 .. +0x74` | `ops/JOURNAL-2026-11-21.md:78` |
| `GcLBoardingBattle` vtable | `0x026AEFD8` (size `0x3E8`) | `ops/evidence/class-info-map.tsv:2793`; corroborated `RE-AC4/symbols/coverage.md:785` |
| live instance count | 1 | `ops/evidence/classes-vs-instances-2026-11-21.md:8` |
| `BoardingCondition` | vtable `0x026C77F0`, `DesiredBoardingState` @ `+0x2C` | `ops/evidence/boarding-threshold-2026-11-20.md:21-24` |

**Two documents disagree on the `GcLBoardingBattle` address.** `SHIP-RE.md:28` says `0x26AA294`;
`class-info-map.tsv:2793` and `coverage.md:785` say `0x026AEFD8`, and `0x26AA294` does not appear in
the class map under that name. Treat `0x026AEFD8` as the registered vtable and the other as an
unverified older note. **Unresolved until checked in the idb.**

## 3. What is NOT known (the actual gap)

These must come out of IDA before any sync code is written, because guessing any of them is exactly
the class of error that has already cost runs:

1. **`BattleObjective::State` values and names.** Nothing anywhere in the tree. Needs: whether
   `0x02985DA0` is a vtable or a class-info pointer (the journal does not say), then the `State`
   property descriptor and its enum labels.
2. **Which slot is which objective.** `+0x60/64/68/6C/70/74` → captain / officers / scouts / flag /
   powder reserve is *not recorded*. `logs/dwarf/all_types_index.txt:244911-244945` lists the FSM
   path names (`Running_Gameplay_BattleObjectivesMonitor_{KillCaptain,KillOfficers,KillScouts,
   DestroyFlag,DestroyPowderReserve,KillEnemyCrew,CustomObjectives,ActiveObjectivesCompletion}Monitor`)
   — those are **statechart state names, not the `State` enum**, and are a naming lead only.
3. **How `+0x04` is written** — setter vs raw store, and whether anything else reads it per tick.
   Without this, an apply is a guess about whether the value sticks (the hull lesson).
4. **Whether the objectives are even live** in a co-op session: they are only instantiated by
   `GcLBoardingBattle` after boarding starts, so this lane may need a boarding session to observe.

## 4. Identity: what can key an objective

Object ids cannot be rewritten (`ops/evidence/object-id-writability-2026-11-21.md`, verdict B: no
rekey API, `GetObjectID` answers from an inline table first). So, as with ships, identity is per
class — and the only stable ordinal here is **the slot index**:

```
key = (+0x60 + 4*i) - base,  i = 0..4      // parent is the GcLBoardingBattle instance
```

which fits the existing schema shape unchanged: `identity` returns the slot index, `extract` reads the
`uint32` at `objective+0x04`, `apply` writes it through whatever mechanism item 3 above identifies.
`ops/evidence/objective-identity.md:376-381` adds a second option — carry the u64 from `sub_9F0B50`
read-only as the wire key, **never** a pointer value — but notes the manager exposes no index, so the
slot ordinal has to be derived from the parent anyway.

## 5. Status

- **Code written: none.** Nothing here is implemented.
- **Blocked on:** IDA job items 3.1–3.3. That job must run **after** the AI-off seam job releases the
  idb, since both open the same `.i64`.
- **Cheapest first slice once unblocked:** one slot (whichever the FSM names suggest is the captain),
  `extract`/`apply` of a single `uint32`, reusing the proven `GcLShip` schema shape verbatim.

## 6. Resolved the same day — `ops/evidence/battle-objective-state-2026-11-21.md`

All three unknowns are now answered statically. **The slot count was also wrong: there are six, not five.**

```
GcLBoardingBattle  vtable 0x026AEFD8 (confirmed) ; 0x26AA294 is the *string*, not a vtable
  +0x60 ObjectiveKillEnemyCrew     +0x68 ObjectiveKillScouts    +0x70 ObjectiveDestroyFlag
  +0x64 ObjectiveKillCaptain       +0x6C ObjectiveKillOfficers  +0x74 ObjectiveDestroyPowderReserve
BattleObjective    class-info 0x02985DA0 (NOT a vtable), object size 0x14, vtable still [UNPROVEN]
  State @ +0x04, enum BattleObjectiveState: 0 Invalid / 1 InProgress / 2 Completed
writers            no setter. Raw stores only: State:=1 at 0x14AA033 (sub_14AA010, guard State!=1),
                   State:=2 at 0x14AA0F6 (sub_14AA0B0, guard State==1 + CompletedCondition)
```

So the sync unit is: read `uint32 [parent + 0x60 + 4*i] -> +0x04`, write the same `uint32` **raw** at
`+0x04` (the engine itself never calls a setter), keyed by slot index.

Two things remain `[UNPROVEN]` and are carried into the implementation as *measurements*, not assumptions:
**persistence** of a raw write (both engine writers are guarded, so a value the monitors disagree with can be
overwritten — the same shape as the hull regen lesson), and the object's **allocator call site** (creation is
by the generic reflection deserializer; nothing references the class-info directly).

Also: `0x02985DA0` being a class-info rather than a vtable means the earlier note's "`BattleObjective`
(`0x02985DA0`, size 0x14)" was quoting the object size from a class-info, which is why it looked like a
template address.

