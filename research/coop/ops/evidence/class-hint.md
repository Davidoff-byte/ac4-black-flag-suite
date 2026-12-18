# Is the ship's sub-entity count a usable class hint? — static verdict

Scope: static + existing-live-evidence only. IDA was **not** used for this note (dispatch: "No IDA
required (tree + live evidence)"). Sources actually read: `ship-max-upgrades.md`,
`ship-components-live.md`, `ghost-identity-by-proxy.md`, `ship-archetype-route.md`,
`ghost-identity.md` §1/§1b/§1c, plus four greps of the decomp tree
`C:\Users\Administrator\ac4-decomp` (128,340 files) and a repo-wide scan for `[ShipDump]` logs.

**Verdict in one line:** the `u16` at `+0x146` is the **generic EntityGroup child-array count**, not a
hull-geometry field. It is copied verbatim by duplication, it is **decremented at runtime** by two
proven prune routines, and **no capture has ever recorded its value per ship class** — so it is *not*
proven class-deterministic and is **not usable as a class hint today**. No proven robust hint exists
without spawning; fall back to nearest-tier on `maxHP`, with the failure mode stated in §5.

---

## 0. A correction that matters (offset arithmetic, verified)

`+0x140` and `+320` are the **same field**, as are `+0x146` and `+326` (0x140 = 320, 0x146 = 326).
`ghost-identity-by-proxy.md` F6 and `ship-archetype-route.md` §1 speak of `+0x140`/`+0x146`;
`0x503600`'s decompiled body writes `v5 + 320` and reads `a1 + 326`. Both describe one array.

Consequence: there is **not** a separate "hull/mast/sail array". `+0x140` is the EntityGroup's
**whole child list** — every child entity of the ship. `ship-archetype-route.md` §3 and
`ghost-identity.md` §1 call the hull/masts/sails "the sub-entities in the `+0x140` array" and, in
`ghost-identity.md` UNPROVEN-3, expect the **player-marker component** to be a child in the same
array. So the count is a *child-graph* count, which mixes visual parts with non-visual children.
That is the structural reason it is a weak class hint, independent of any measurement.

---

## 1. Sub-entity count per ship class — the data does not exist

**No capture records `+0x146`.** Stated plainly, with what was checked:

| check | result |
|---|---|
| repo-wide scan for `[ShipDump]` (all `.log`/`.txt`/`.md`/`.cpp`/`.h`) | 7 files mention it; the only *log-like* artefact in the tree is `solo-comps.log`, and it is a **peer transport log** (`RX player … / RX entity …`), not a `[ShipDump]` dump |
| `ship-components-live.md` | reports 105,208 `[ShipDump]` lines / 5,585 snapshots — but the dump content is **component class ids only** (23 ids). No child array, no `+0x146` |
| `hull-hp-found.md` (via `ship-max-upgrades.md` §1.5 / `ghost-identity-by-proxy.md` §1.3) | per-ship `+0xB4`, `+0xD0`, vtable, `local` flag — **no child count** |
| `ghost-identity.md` UNPROVEN-3, `ghost-identity-by-proxy.md` UNPROVEN-9 | both explicitly state the child classes / child array were **never dumped** |
| `ghost-identity-implementation.md` §2.2 / probe F-B2 | defines the exact probe that would settle it ("Print `obj, max, subEntityCount` for every ship in one world") — i.e. **not yet run** |

So the table the dispatch asks for cannot be filled:

| tier (`maxHP`) | observed live? | sub-entity count |
|---|---|---|
| 350 | yes (`hull-hp-found.md`) | **not recorded** |
| 900 | named as a tier in `ship-max-upgrades.md` §5 | **not recorded** |
| 12000 | yes — player Jackdaw **and** ≥1 AI ship | **not recorded** |
| 52000 | yes | **not recorded** |

Any count-per-class number in a future document must cite probe F-B2 output; none exists.

---

## 2. Is the count class-deterministic? — static analysis

### 2.1 The count is *copied*, never recomputed, by every clone path

`0x503600` (`EntityGroup::Duplicate`, the call the ghost uses):

```c
// ac4-decomp/503600.c:17-18
sub_616640(*(unsigned __int16 *)(a1 + 326), dword_4DD5EE0);                     // resize to SOURCE count
sub_4F9870(*(int **)(v5 + 320), *(_DWORD *)(a1 + 320),
           (int *)*(unsigned __int16 *)(a1 + 326), a4);                          // copy SOURCE count pointers
```

Nothing re-derives the count from a class or archetype: the destination is sized from
`a1 + 326`, the source's own count.

The same shape on another EntityGroup-derived class (`0x12129A0`, descriptor `off_28ED2E8`), where the
copy is even more explicit:

```c
// ac4-decomp/12129A0.c:115-124
v19 = *(unsigned __int16 *)(this + 326);
sub_A09AB0(v4 + 320, v19, 4, dword_4DD5EE0, 0);
*(_WORD *)(v4 + 326) = v19;
v11 = *(_DWORD *)(v4 + 320);
v12 = *(float **)(this + 320);
for ( k = v11 + 4 * *(unsigned __int16 *)(this + 326); v11 != k; ++v12 ) { ... }
```

and the same for the `+0x140`/`+0x146`-shaped array in the same function (`:43-52`):
`v15 = *(u16*)(this+146); … *(_WORD *)(v4+146) = v15;`.

**Read:** the count is inherited from whatever entity is being copied. It is *entity state*, never a
class constant — identical in kind to the `+0xB4` finding, except that here the value is also the
length of a live pointer array.

### 2.2 The count is **decremented at runtime** — two proven sites

**(i) The duplicate callback drops children that fail to resolve** (`0x5034B0`, the callback
`0x503600` registers, i.e. it runs on *every* ship duplication):

```c
// ac4-decomp/5034B0.c:32-56
v6 = *(_DWORD **)(*(_DWORD *)(this + 320) + 4 * v5);
if ( (*v6 & (*(_DWORD *)(v14 + 60) | ((int)v6[2] >> 31))) != 0 )
{
  *(_DWORD *)((*v6 & (*(_DWORD *)(v14 + 60) | ((int)v6[2] >> 31))) + 0x58) = this;   // re-parent
}
else
{
  ... _InterlockedDecrement((volatile signed __int32 *)(*v8 + 8)) ...                 // release child
  memcpy_0(v8, v8 + 1, 4 * ((v9 - (int)(v8 + 1)) >> 2));                             // memmove out
  *(_WORD *)(this + 326) = v10 - 1;                                                  // COUNT DROPS
  v5 = v13 - 1;
}
```

So a duplicated ship's count is already **≤ the source's count**, and can be less. The ghost's
structural fingerprint is not even guaranteed to equal its source's.

**(ii) A general prune removes unlinked children** (`0x504890`) — the routine that walks the array and
compacts it whenever a child's handle is null:

```c
// ac4-decomp/504890.c:13-38
result = *(_DWORD *)(this + 320);
if ( result != result + 4 * *(unsigned __int16 *)(this + 326) )
{
  do
  {
    if ( *(_QWORD *)(*(_DWORD *)result + 12) )
      result += 4;                                    // keep
    else
    {
      ... memcpy_0((void *)v6, (const void *)(v6 + 4), 4 * ((v7 - (v6 + 4)) >> 2));
      *(_WORD *)(this + 326) = v10 - 1;               // drop
      result = v9 + *(_DWORD *)(this + 320);
    }
  }
  while ( result != *(_DWORD *)(this + 320) + 4 * *(unsigned __int16 *)(this + 326) );
}
```

This is generic EntityGroup code, not ship code: any child whose handle at `child + 12` is null is
removed and the count falls.

**Full clear** also exists (`0x4FBFF0`: `*(_WORD *)(this + 326) = 0;` after releasing the array) —
a teardown/clear path.

**No increment site was found.** Whole-tree grep for the literal write pattern `+ 326) =` returns 38
lines across the entire 128,340-file tree; within the EntityGroup/ship region (`4F…`, `50…`, `51…`,
`52…`, `61…`) there are 49 references and every *write* is a copy, a `- 1`, or a `0`. Additions must
go through the generic vector helper (`sub_616640` / `sub_A09AB0`) at a site whose decompilation does
not spell out the field — **so "there is no add path" is NOT claimed** (see UNPROVEN 3).

### 2.3 What this settles about determinism

- **Same class ⇒ same count** is *not established*. It is not even established that the same
  *instance* keeps its count: `sub_504890` is a compaction pass over the child list, and its natural
  trigger is a child being unlinked (despawn, streaming out, torn-off part) — the exact events a
  class hint must survive.
- What *is* established: the count is **not read from, or written from, any class/archetype
  descriptor anywhere in the decompiled tree**. There is no `count = classdesc->nParts` site to point
  at. So if the count happens to correlate with class, it does so only because the spawn path put
  the same number of children on that class of ship — an effect, not a contract.

---

## 3. Under what conditions the count changes, and whether that breaks the hint

| condition | mechanism | evidence | effect on count |
|---|---|---|---|
| Ship is duplicated (the ghost itself) | `0x5034B0` fixup drops any child whose handle does not resolve | quote §2.2(i) | **downward, at clone time** |
| A child is unlinked / despawned / streamed out | `0x504890` compaction | quote §2.2(ii) | downward, any time it runs |
| Entity group cleared/torn down | `0x4FBFF0` | `*(_WORD *)(this + 326) = 0;` | to zero |
| Mast/sail destroyed by damage | **not established** — no code links damage to child removal; ships may instead keep damaged children | **UNPROVEN** | unknown |
| LOD / streaming of the visual parts | **not established** | — | unknown |

**Does that break it as a hint?** Yes, for a selector that must run **before** duplication and match a
*remote* ship:

1. The peer's count is measured in the peer's world; the local candidate's count is measured in the
   local world. `sub_504890` is world-state dependent, so the two can differ for the same class
   (a child that streamed out on one machine only).
2. The local count you read is the count of a ship you are about to duplicate — and duplication may
   itself reduce it (`0x5034B0`). Equality on the *source* is not equality on the *ghost*.
3. It has never been measured. A hint whose variance is unmeasured cannot be ranked above a hint
   whose variance is measured (which `maxHP` now is: proven stable per instance, `ship-max-upgrades.md`).

---

## 4. Ranked candidates for a class hint without spawning

Ranking criterion: (i) proven readable pre-spawn, (ii) proven stable across the session/damage,
(iii) proven to differ between ship classes. **No candidate satisfies all three.**

| # | candidate | readable pre-spawn | stability | class-discriminative | cost | rank |
|---|---|---|---|---|---|---|
| 1 | **(d) component-class-set signature** — walk `entity+0x60` array, compare each component's `+0x2C/+0x2E` class-id range pair | **yes**, proven mechanism: `sub_1038330` (72 xrefs) does exactly this walk and returns `component+0x64` (`ghost-identity-by-proxy.md` §4) | **highest of the four** — per-ship component sets are "stable across snapshots" (`ship-components-live.md`); ids are class-level, not instance data | **not shown** — all observed ships carry the same 23 ids; `ghost-identity-by-proxy.md` §4: "a frigate and a gunboat carry the same component types … unproven, but expected to be identical" | highest (walk + compare a set) but still cheap | **1 (only because it is the only candidate that is both readable and stable; discrimination is the open gap)** |
| 2 | **(c) `SailManager` field** | yes, it is a component (id `1804543191`) | **expected poor** — sail state is gameplay-mutable by definition (`sail-state.md` exists as a separate mutable-state note) | no field decoded at all | low | 2 |
| 3 | **(b) `WatercraftAttributes` field** | yes, component id `91423769`, size `0xC4` | **proven static under damage**: a full `0xC4` watch showed **zero deltas** under damage (`hull-hp-oracle.md`, quoted in `ghost-identity-by-proxy.md` §4) | **no field semantics decoded**; class descriptor read only (`ship-archetype-route.md` UNPROVEN 4) | low | 3 — stability is proven, discrimination is absent |
| 4 | **(a) `+0x146` child count** | yes, one `u16` read | **proven mutable** (§2.2) and copied-not-derived (§2.1); value never measured per class | unknown; plausibly tracks hull geometry, plausibly not (§0) | lowest | **4 — cheapest, least trustworthy** |

Note on 1 vs 2/3: `AnimComponent` (id `2357895581`) was not examined at field level in any note in the
tree; it is listed with `SailManager` only because the dispatch names it. There is **no** evidence
either way for any of its fields.

---

## 5. Verdict, and the recommended fallback

**No robust class hint exists.** None of (a)–(d) is proven class-discriminative. (d) is the only one
that is both pre-spawn-readable and proven stable, and the one measurement that exists
(`ship-components-live.md`, all observed ships → the same 23 ids) points *against* it discriminating.

Recommendation:

1. **Do not wire `+0x146` as a class hint.** It is a mutable child-graph length on the exact object
   whose duplication the selector is choosing. Wiring it makes the selector's key depend on the
   operation it is trying to control. If it must ship for logging, log it — do not match on it.
2. **Select on `maxHP` by nearest tier, never equality.** `ship-max-upgrades.md` proves `+0xB4` is
   per-instance (ctor default `1000.0f` vs live `12000.0f` on the same class, and a duplicate carrying
   `1000`), so it is a *magnitude*, not an identity. Match `argmin |log(local/peer)|` and log the
   chosen source's tier, so a mismatch is visible rather than silent.
3. **State the failure mode in the log and the UI contract:**
   - **F-tier-ambiguous:** `12000` covers the player Jackdaw **and** at least one AI ship
     (`ghost-identity-by-proxy.md` F2). Nearest-tier therefore *cannot* separate Jackdaw from a
     frigate at that tier — the ghost may wear the wrong silhouette at the most common tier.
   - **F-upgraded:** an upgraded peer hull (spawn default is `1000`; live tiers span 350–52000) may
     match no local ship; nearest-tier then picks the closest arbitrary class, or none if a distance
     threshold rejects.
   - **F-mixed-fleet:** nearest-tier on a mixed fleet can invert two classes whose tiers are adjacent
     (e.g. 900 vs a tuned 1000 default); log both values.
4. **If a real hint is wanted, the cheapest closing experiment is already specified and unrun:** probe
   **F-B2** (`ghost-identity-implementation.md` §2.2/§"F-B2") — print `obj, max, subEntityCount` for
   every ship in one world; PASS iff two ships of the same `maxHP` tier always agree. That converts
   candidate (a) from unmeasured to measured in one run, and it is the only thing that could promote
   it. Until that output exists, (a) stays last.

---

## 6. UNPROVEN (explicit)

1. **The `+0x146` value for any ship class.** Never captured; no `[ShipDump]` log in the tree carries
   it. `solo-comps.log` is a transport log, not a dump.
2. **That the hull/masts/sails — and only they — are children in `+0x140`.** `ship-archetype-route.md`
   UNPROVEN-7 says this is inferred from the re-parenting loop; `ghost-identity.md` UNPROVEN-3 expects
   a *marker component* in the same array. Child class ids were never dumped.
3. **That no add path exists for the child array.** The whole-tree write grep found no increment, but
   the decomp tree is partial (128,340 files; `ship-max-upgrades.md` UNPROVEN-7 notes the GcLShip ctor
   is missing from it) and additions plausibly go through `sub_616640` / `sub_A09AB0`, whose callers
   were not enumerated. Absence of an increment site here is **not** proof of absence.
4. **Whether damage, LOD or streaming changes the count.** No code links damage to child removal was
   found; `sub_504890` is a plausible runtime pruner but **its callers were not read**, so "it runs at
   runtime" is an inference from its shape, not a traced fact.
5. **Whether `0x504890` is reached per frame, per streaming event, or only at teardown.**
6. **Field semantics of `WatercraftAttributes` (`0xC4`), `SailManager`, `AnimComponent`,
   `ShipPhysicComponent` (`0x8C0`, 89 % unobserved).** No field-level decoding exists in any note.
7. **That the 23-component set differs between ship classes.** Measured only as "the same set on the
   ships present in one session"; `ghost-identity-by-proxy.md` §4 predicts it does not differ.
8. **What `child + 12` means in `0x504890`** (the handle/null test). Read as a validity check because
   a zero there triggers removal; not confirmed against a handle type.
9. **The `SHIPTYPE` enum values.** `ship-archetype-route.md` §3/UNPROVEN-3 leaves the 8-name table ↔
   `SHIPTYPE` join as an inference; that note is also marked SUPERSEDED above.

---

## 7. Reproduction

```
# no capture of +0x146 exists
Get-ChildItem -Recurse -Include *.log,*.txt,*.md,*.cpp,*.h | Select-String '\[ShipDump\]' -List
#   -> 7 files, all prose/code; the only .log (solo-comps.log) is "RX player/RX entity" transport

# the child array is +0x140 == +320, count +0x146 == +326
Get-Content C:\Users\Administrator\ac4-decomp\503600.c        # sub_616640(v5+320, *(u16*)(a1+326)) / sub_4F9870
Get-Content C:\Users\Administrator\ac4-decomp\5034B0.c        # :51  *(_WORD *)(this + 326) = v10 - 1;
Get-Content C:\Users\Administrator\ac4-decomp\504890.c        # :34  *(_WORD *)(this + 326) = v10 - 1;
Get-Content C:\Users\Administrator\ac4-decomp\12129A0.c       # :43-52 / :115-124  clone copies counts verbatim
Get-Content C:\Users\Administrator\ac4-decomp\4FBFF0.c        # :17  *(_WORD *)(this + 326) = 0;

# whole-tree writer census (38 literal writes; no increment inside the EntityGroup region)
findstr /S /N /C:"+ 326) =" C:\Users\Administrator\ac4-decomp\*.c
```
