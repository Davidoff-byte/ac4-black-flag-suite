# Boarding objective sync lane — what was built, and the one thing that decides if it does anything

Build: `feat/integration-1121` @ `3ad7c33`, ASI 828,928 B
sha256 `def73efc3113313407a66a0692d43ed2494dccee902b454d880f49026e43f7c8`, `tree=clean`, gate `VERDICT: OK`.
Default **0** (`[Coop] BoardObjectiveSync`), so nothing runs unless opted in.

## 1. What it does

A second schema row beside the proven `GcLShip` one, same shape (`identity` / `extract` / `apply`, channel
`IC_COORD`):

```
{ 0x026AEFD8u, "GcLBoardingBattle", BoardIdentity, BoardExtract, BoardApply, kBoardFields }
CF_OBJ_CREW=3 +0x60 | CAPTAIN=4 +0x64 | SCOUTS=5 +0x68 | OFFICERS=6 +0x6C | FLAG=7 +0x70 | POWDER=8 +0x74
extract: p = *(void**)(logic + 0x60 + 4*i); if (!p) NULL once per (parent, field); st = *(u32*)(p + 4); refuse st > 2
apply:   re-read p inside __try after a vtable gate; *(u32*)(p + 4) = v; refuse v outside 0..2
```

Identity is the **parent's** 64-bit registry id read read-only via `0x9F0B50` (no rekey — object ids cannot be
rewritten), field = slot index. `0x9F0B50` already had its `decomp/units.json` receipt; the new code routes to
the existing `IdentityIdOf` thiscall so `coord_sync.cpp` keeps its no-engine-address invariant.

Schema signature widened: `identity(void* ent, void* logic)` — the key for this class is the parent object, not
the entity. The ship row ignores the new argument, so its behaviour is unchanged.

## 2. The risk that decides whether this lane does anything

`CoordCollect` yields a `GcL*` only when it is reachable as `entity+0x60[] GameplayCoordinatorComponent (0x027AFEF0)
→ +0x60 Coordinator → +0x64 GameplayLogic`. `GcLBoardingBattle` is created by the generic reflection
deserializer (`battle-objective-state-2026-11-21.md` §5), and **no census in this repo has ever listed
`0x026AEFD8` among the measured logic vtables**. If it is not a coordinator's `GameplayLogic`, the host
publishes nothing and the guest logs `obj unresolved` once per key — honest, and inert.

**Free check, no new code:** the coordinator lane already emits a 10 s census (`coord_enum.cpp:188`):

```
[CoordE] vt=%08X n=%u
```

So grep the next `phase1_log_*.txt` for `vt=026AEFD8`. Non-zero ⇒ the class is reachable and the lane is live;
absent ⇒ the lane needs a different enumeration and this row alone is not enough. That single grep decides it
before anyone spends a run on boarding.

## 3. Persistence probe (the point of the lane, not a bonus)

Both engine writers of `+0x04` are guarded (`State != 1` at `0x14AA033`, `State == 1` at `0x14AA0F6`), so a
value the monitors disagree with can be overwritten — the hull regen lesson in a new place. The lane therefore
does not trust a single read:

```
[CoordS] obj slot=%s key=%016llX before=%u applied=%u after=%u after2s=%u
[CoordS] obj stats ok=%ld stale=%ld revert=%ld bad=%ld gone=%ld
```

- `after2s` = `4294967295` when the slot is no longer readable;
- `gone` (parent no longer a live `GcLBoardingBattle`) is kept **out of** `bad`, so the oracle's `bad=0` keeps
  its meaning.

## 4. Oracle

Session with `BoardObjectiveSync=1` during a boarding, guest side:

| check | pass |
|---|---|
| `[CoordE] vt=026AEFD8 n>0` | the class is reachable at all (gate for everything below) |
| `applied` == the host's published value, per slot | the write path works |
| `after2s` == `applied` for at least the captain slot | the value **sticks** |
| `bad=0` | nothing out of range was written |

`revert` non-zero is a **result**: it means a raw write does not hold and the next slice must find the
monitors' own entry point (or apply through `sub_14AA010` / `sub_14AA0B0` with their preconditions satisfied).
Do not loop re-applying.

## 5. Not verified

Nothing here has been run. The lane is a build fact, not a result: enumerability, the key match between the
two machines (the parent ids are read per process and have never been compared across processes —
`objective-identity.md:435-437`), and persistence are all `[UNPROVEN]` until a session produces the lines above.
