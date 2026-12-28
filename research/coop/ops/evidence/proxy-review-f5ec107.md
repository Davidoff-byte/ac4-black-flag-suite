# Adversarial review — GhostProxy (commit `f5ec107`)

**Subject:** `ref/AC4Coop` @ `f5ec107c50cd398706380fdaed21e37f008e80c7`
"GhostProxy (default 0): duplicate a local ship matching the peer's max hull instead of the local
Jackdaw; hull re-established max-first, fallbacks logged" (`src/phase1.cpp`, +142 / −1).

**Method:** read the *committed* blob (`git show HEAD:src/phase1.cpp`), not the working tree. Cross-read
the design note this commit implements (`ops/evidence/ghost-identity-by-proxy.md`, §1, §3.2, §6) and the
vtable/hull facts carried in `hull-hp-found.md`. No build, no live run, no code changes. Everything
below is either quoted from the blob or explicit about being unverified.

**Counts: BLOCKER=0, MAJOR=4, MINOR=6, NIT=5.**

No BLOCKER. Every new dereference is inside `readable()` or `__try`, the two engine calls added
(`vt[0x130/4]`, `0x01038330`) are the same ones the file already uses elsewhere, and the whole feature
is behind an off-by-default ini gate whose failure mode is "fall back to the previous behaviour".

---

## MAJOR

### M1 — a source slot is consumed *before* the duplicate succeeds, and nothing ever frees one → the feature permanently disables itself in ≤8 frames

`SelectProxySource` records the choice on the way out, unconditionally:

```cpp
        if (!best) return nullptr;
        // Remember the source so a later spawn cannot re-use it (it stays visible).
        if (g_proxySrcCount < 8) g_proxySrcs[g_proxySrcCount++] = best;
        if (outIdx) *outIdx = bestIdx;
        if (outMax) *outMax = bestMax;
        return best;
```

The caller only *uses* it afterwards, and may fail:

```cpp
                if (chosen) {
                    void* dup = DuplicateShip(chosen);
                    if (dup) { ... return dup; }
                    if ((g_proxyFallbackLog++ % 60) == 0)
                        L("[GhostProxy] fallback reason=dup-failed\n");
```

The auto path retries **every frame**:

```cpp
        if (s_shipGhost && g_ghostHasSync && !g_ghostShip) {
            GhostTrack(SpawnGhostShip());
```

**Scenario.** One transient `DuplicateShip` failure (Havok pool exhausted → `ConstructGhostBody`
returns null is *not* a failure, but `AddEntity` throwing, or `!dup` from a bad `EGroupDupFn` return, is).
Next frame: another candidate chosen, another slot burned. Eight frames of failure → `g_proxySrcCount == 8`
→ `SelectProxySource` returns `nullptr` forever → `no-candidate` → silent Jackdaw fallback **for the rest
of the process**. `g_proxySrcCount` is a plain static: `DespawnGhostShip` (phase1.cpp:2413-2418) resets
`g_ghostAppliedHP` but not this, and no world-change path touches it.

Two slower-triggering routes to the same end state:
* every **manual F12 spawn** goes through the same `SpawnGhostShip` (phase1.cpp:2399), so eight F12
  presses on live ships exhaust the array;
* every auto-despawn → re-embark cycle (peer disembarks at 9161, re-boards later) burns one, because the
  next spawn picks a *different* source by design. Eight joins = feature off.

**Minimal fix.** Record the source only on success, and key the record to the ghost's lifetime:
store `{sourceId, ghostId}` as `uint64_t` pairs, append *after* `DuplicateShip` returns non-null, and
prune any pair whose `ResolveEntityById(ghostId)` no longer returns the ghost. That also removes the
need for a capacity eviction policy (M2). If a minimal patch is preferred: move the
`g_proxySrcs[...] = best` store into `SpawnGhostShip`'s `if (dup)` branch.

### M2 — the comment describes pruning behaviour the code does not have; freed pointers become a silent blacklist

```cpp
// Sources already used as a proxy. Bounded; a stale pointer (freed on world change) fails the
// vtable / hull read below and is skipped harmlessly, so the list never needs pruning.
static void* g_proxySrcs[8];
```

There is no "vtable / hull read below" *on `g_proxySrcs` entries* anywhere. The only use is an identity
compare against a candidate the loop already validated:

```cpp
            for (int k = 0; k < g_proxySrcCount; ++k) if (g_proxySrcs[k] == se) { used = true; break; }
```

So a stale entry cannot "fail" anything — it just sits there. Consequences:
1. **It is never reclaimed** (see M1: no eviction, no reset).
2. **ABA**: the engine's allocator recycles freed entity blocks. Once a *new* ship is placed at the
   address of a source that was freed by a world change, that ship is excluded forever, and the exclusion
   is invisible (no log distinguishes "used" from "recycled address"). This also makes the real number of
   usable sources lower than 8, non-deterministically.

**Minimal fix.** Decouple from raw addresses: store `uint64_t` object ids (`GetObjectID()`), compare on
id, and prune entries that no longer resolve. Then delete the comment — as written it is a false
statement about the code and will be believed by whoever edits this next.

### M3 — the selector excludes the local ship but not the ghost, and the proxy ghost is a *perfect* fingerprint match (delta 0)

```cpp
            if (se == localShip) continue;
            bool used = false;
            ... // g_proxySrcs check only
```

`g_ghostShip` / `g_ghostObjId` are not consulted. Today the ghost is only registered via
`world->AddEntity((Entity*)dup)` (DuplicateShip, step 4) — *not* via the naval insert `0x109B500` that
`ghost-identity-by-proxy.md` §3.1 step 5 prescribes — so it almost certainly does not appear in
`[mgr+0x3E8]`, and the loop cannot reach it. That is an inference from the absence of a naval-insert
call, not a measurement.

The hazard is that `GhostSetHullIdentity` makes the ghost the **best possible candidate**:

```cpp
    WriteShipHullMax(ghost, peerMax);
```

`delta` becomes exactly `0.0f`, which beats every real ship, including the exact-class source it was
cloned from. So the moment anyone implements §3.1 step 5 (naval-insert the duplicate — needed if the
ghost is ever to be collision-relevant), the selector will pick the *previous ghost* first, every time,
producing a ghost-of-a-ghost and a source entry pointing at it. `DespawnGhostShip` deliberately does
**not** `RemoveEntity` the ghost ("Move it far away instead", phase1.cpp:2410-2414), so an untracked,
hidden duplicate stays live in the world as a selectable-looking entity.

**Minimal fix.** Two lines at the top of the candidate filter:
`if (se == (Entity*)g_ghostShip) continue;` and exclude any entity whose id is in a small
`g_proxyGhostIds[]` history. Cheap insurance that costs nothing today and is required the day the
naval insert lands. **Live check to confirm the premise:** log `n` and whether `g_ghostShip` appears in
the walk (one line in the existing `[GhostProxy] ... idx=` log).

### M4 — a sinking/wreck source is eligible, and the design note's own survival gate (F-E) is neither run nor mitigated

The only per-candidate state read is max hull:

```cpp
            float maxV = 0.0f;
            if (!ReadShipHullMax(se, &maxV)) continue;
```

`+0xD0` (current) is never consulted, and there is no despawning flag, no "in the middle of the sink
animation" test, no `ResolveEntityById` liveness check. So a ship already at `+0xD0 <= 0` — which per
`hull-hp-found.md` P4 is the state that fires the zero-health event — is a legal source. Duplicating it
gives a ghost with a wreck's sub-entity state (burning/damaged children are deep-copied by `0x4F9870`),
which the mod then teleports to the peer and drives. Visually that is a sinking ghost.

Separately, `ghost-identity-by-proxy.md` §6 marks F-E as a gate: *"**F-E (survival):** sink the source
while the ghost is alive. **PASS** iff the ghost persists and remains drivable; FAIL ⇒ candidates must be
chosen from ships that will not sink nearby."* §3.2 F6 is still **unproven**: the deep-copied sub-entity
array may keep handles/back-pointers into the source. Nothing in this commit implements or records that
gate; the tie-break (below) is the only, indirect, mitigation.

**Minimal fix.** `float curHp; if (!ReadShipHullHP(se, &curHp) || curHp <= 1.0f) continue;` — one extra
virtual getter per candidate, on the spawn path only. And record the F-E result in the evidence file
before this gate is turned on for users. **Needs a live run** (sink a source; watch the ghost).

---

## MINOR

### m1 — `WriteShipHullMax`'s result is ignored, and `current <= max` is never enforced
```cpp
    WriteShipHullMax(ghost, peerMax);
    float cur = peerMax;
    if (ShipHPSyncEnabled() && g_ghostSyncHP > 0.0f) cur = g_ghostSyncHP;
    if (cur < 1.0f) cur = 1.0f;
    WriteShipHullHPRaw(ghost, cur);
```
If the max write fails (`ShipGcLObj` null, unreadable vtable slot) the current write still happens
against whatever `+0xB4` the clone has — and per §1.2 the clone's max is *not* inherited, so it may be 0.
`+0x1B8` is the divisor `ShipHealthCondition::Evaluate` uses (design note §1.1), so 0 max + non-zero
current is a worse state than doing nothing. Also `g_ghostSyncHP` (peer *current*) can exceed `peerMax`
(after an upgrade, or a stale/bogus packet), giving current > max.
**Fix:** `if (!WriteShipHullMax(ghost, peerMax)) { L(...); return; }` and `if (cur > peerMax) cur = peerMax;`.

### m2 — "so the ghost can never sink" holds for one frame only
The doc comment claims the `>= 1.0` clamp guarantees the ghost cannot sink. With `ShipHPSync=1` the drive
loop rewrites it raw, unclamped, one frame later:
```cpp
            if (ShipHPSyncEnabled() && g_ghostShip && g_ghostSyncHP != g_ghostAppliedHP) {
                ...
                if (WriteShipHullHPRaw(g_ghostShip, g_ghostSyncHP)) g_ghostAppliedHP = g_ghostSyncHP;
```
A peer at 0 HP therefore drives the ghost to 0 and P4's zero-health destroy fires — which is arguably
correct behaviour (a sinking peer should sink), but then the comment is wrong and should say so.

### m3 — `s.shipMaxHP` is accepted with no range validation, unlike every other hull path
```cpp
        g_ghostPeerMaxHP = s.shipMaxHP;   // ... (0 = unknown)
```
Every other consumer validates: `ReadShipHullMax` → `if (!(v > 0.0f) || !(v <= 1.0e7f)) return false;`,
`WriteShipHullMax` → same bound. This one takes the wire float raw, and it is not gated on `s.valid`
(the `if (!g_puppet || !s.valid) return;` test comes *after* the ship block). Compounding it: `5f4b1a5`
grew `PlayerState` 560→576 **inside PROTO 11** with no layout/version tag, so a peer built before that
commit has its `shipMaxHP` read out of thin air. NaN is handled (`> 0.0f` is false), a finite garbage
value is not — it silently drives class selection.
**Fix:** `g_ghostPeerMaxHP = (s.shipMaxHP > 0.0f && s.shipMaxHP <= 1.0e7f) ? s.shipMaxHP : 0.0f;`.

### m4 — the camera proxy silently becomes "distance from world origin"
```cpp
        float camX = 0.0f, camZ = 0.0f;
        if (localShip && readable(localShip, sizeof(HookMath::Transform))) {
```
`GetLocalShip()` inside the selector is a *separate* resolve from the `shipEnt` that `SpawnGhostShip`
already validated. If it fails (human transient), `camX/camZ` stay 0 and the tie-break "farthest from
camera" becomes "farthest from (0,0)" — a different, arbitrary choice, with no log. Pass the already
resolved `shipEnt` in instead of re-resolving.

### m5 — fallback logging is attempt-based, not time-based, and the success log is unthrottled
`(g_proxyFallbackLog++ % 60) == 0` fires once per 60 *attempts*; attempts are per frame (9157), so the
rate is `fps/60` Hz — 1 Hz at 60 fps, faster under an uncapped/fast-forwarded frame loop. Same shape as
the pre-existing `hpdbg % 30`, so this is consistent rather than novel, but it is not a rate limit in
wall-clock terms. Meanwhile the success log has no limit at all:
`L("[GhostProxy] peerMax=%.0f chose=%08X ...")` — if a spawned proxy ghost is dropped by the liveness
probe on the next frame (9150), the pair "success log + a burned source slot" repeats every frame.
**Fix:** `GetTickCount64()`-gate the fallbacks at 1 s and log the success path only when `chose`/`idx`
change.

### m6 — the 128-ship window is silent
`for (int i = 0; i < (int)n && i < 128; ++i)` — `n` is the real u16 count (the NPC-sync lane at 2589-2590
uses the same field without a cap). In a large fleet action the best-matching ship can sit past index 128;
the result is a *worse* source chosen silently, not `no-candidate`. Either raise the cap (the walk is
cheap) or log `n` when it is clamped.

---

## NIT

### n1 — "byte-identical to the pre-proxy path" is false, though inert
```cpp
// With GhostProxy=0 (default) this is byte-identical to the
// pre-proxy path: one int test on the cached flag and the same DuplicateShip(shipEnt) call.
```
The `SpawnGhostShip` half is accurate after the first call. The commit also adds two stores that run on
**every** ship-state packet with `GhostProxy=0`, in `ApplyRemoteState`:
`g_ghostPeerMaxHP = s.shipMaxHP;` and the `else` branch `g_ghostPeerMaxHP = 0.0f;`. Nothing reads them
when the gate is off, so behaviour is unchanged — but "byte-identical" is not what happened.

### n2 — `outIdx` / `outMax` exist only to feed one log line
`int idx = -1; float srcMax = 0.0f;` → `L("... srcMax=%.0f idx=%d\n", srcMax, idx)`. They are useful
diagnostics (F-B in the design note asks for exactly this), but nothing decides on them. Fine; do not let
them accrete into a selection signal by accident.

### n3 — float `==` in the tie-break
`(delta == bestDelta && dist > bestDist)` — intentional and documented ("then lowest object id"), and
exact equality is the right predicate for a tie-break. Noted only so it is not "fixed" later.

### n4 — `GetShipEntity` skips the handle sign-mask the design note documents
`Entity* ent = (Entity*)*(void**)hc;   // HandleContainer->m_Object`, whereas
`ghost-identity-by-proxy.md` §3.1 describes `entity = *(handle) & (sign-mask)` (`sar 0x1F`/`and` at
`0x109B539`). If tagged handles ever appear, candidates are silently dropped by the `0x01E4A128` test
rather than mis-read (so it fails safe). Pre-existing, shared with the NPC-sync lane — **unverified**;
do not "fix" without a live read.

### n5 — the first frame shows the ghost at the *source*, not at the peer
`DuplicateShip` positions the clone from the source's matrix
(`HookMath::Transform* sm = &((BaseEntity*)shipEnt)->m_GlobalMatrix; ... SetPosition(gpos);`). With a
proxy source that is now a *distant* NPC, so a one-frame flash next to an unrelated ship is possible
before the drive loop moves it. Only visible if the spawn frame is stretched; no fix worth taking.

---

## Checked, and found clean

1. **Hull write order (max, then current) is correct and load-bearing.** The clone's `+0xB4`/`+0xD0` are
   not inherited (`ghost-identity-by-proxy.md` §1.2, from `decompile(0x120FD80)` and its copy list), so
   both start at whatever the allocator left. Since `+0x1B8` (max) is the divisor used by
   `ShipHealthCondition::Evaluate`, writing current first would divide by an uninitialised max. Max-first
   is right.
2. **`vt[0x130/4]` is a pure field write, not an engine setter with side effects.** Body
   (`ghost-identity-by-proxy.md` §1.1): `v2 = 1.0f; if (a2 > 1.0) v2 = LODWORD(a2); *(this + 45) = v2;`
   — one store, nothing else. `xrefs_to(0x121F2F0)` is exactly one **data** reference at `0x26A3618`, and
   `0x26A3618 − 0x26A34E8 (GcLShip vtable) = 0x130`: the slot, with **no subclass override anywhere in
   the image** (a second xref would be needed for one). `readable((void*)vt, 0x134)` guarantees the slot
   is present before the call. *Caveat: carried from the evidence file, not re-queried in IDA in this
   session.*
3. **Writing the clone's hull cannot corrupt the source.** The duplicate allocates a **new** `GcLShip`
   (`sub_A38120(off_28EC0BC, a2)`) and copies a fixed list of ranges that excludes `+0xB4` and `+0xD0`;
   the ghost's `GcLShip` pointer is its own. This also matches the pre-existing evidence that raw `+0xD0`
   writes to the Jackdaw ghost do not clobber the player's hull.
4. **The source-type gate is the right one.** `*(uint32_t*)se != 0x01E4A128u` is the entity vtable that
   `ghost-identity-by-proxy.md` §"F-A resolved statically" proves has slot 3 (`+0x0C`) = `0x00503600`,
   the generic `EntityGroup::Duplicate`. AI ships are therefore the proven path for `DuplicateShip`, which
   is what this commit now relies on — it is not taking a new risk here.
5. **Local-ship exclusion is sound.** The selector's `GetLocalShip()` resolves `h->m_IsOnShipEntity` then
   `h->m_Data.m_Vehicle` — the identical expression `SpawnGhostShip` used to pick `shipEnt` — so pointer
   equality against the naval-list entity means what it looks like.
6. **Default inertness (GhostProxy=0).** Executed work beyond the pre-commit path: one
   `GetPrivateProfileIntA("Coop", "GhostProxy", 0, Paths::Ini())` on the first spawn ever (then cached in
   `s_ghostProxy`), one int compare per spawn, plus the two inert `g_ghostPeerMaxHP` float stores per
   ship packet noted in n1. No engine call, no allocation, no log, no selection. Quoted:
   `if (GhostProxyEnabled()) {` is the only new statement in `SpawnGhostShip` outside that block, and the
   selector/hull/dup/log code is entirely inside it.
7. **SEH / readability discipline.** `readable((char*)mgr + 0x3E8, 8)` covers the 2-byte count at
   `+0x3EE`; `GetShipHandle` bounds-checks `list + i*0xD0`; `GetObjectID()` and the vtable dispatch are
   inside `__try`; the whole selector is additionally wrapped in its own `__except`. Nested SEH inside
   `SpawnGhostShip`'s `__try` is legal and does not swallow the outer handler.
8. **`g_ghostAppliedHP` interaction is clean.** `GhostSetHullIdentity` leaves it at `-1`, so the drive
   loop's `g_ghostSyncHP != g_ghostAppliedHP` test passes once and re-writes the same value — idempotent,
   with no side effects on a raw field write.
9. **Everything downstream is source-agnostic.** `GhostTrack(dup)` sets `g_ghostShip`/`g_ghostObjId`, the
   liveness probe (`ResolveEntityById`) and the drive loop key off those, and the AI component is disabled
   by `DuplicateShip` regardless of source. A proxy-sourced ghost is driven identically to a
   local-sourced one. The only source-dependent inputs are the initial position (n5) and
   `ConstructGhostBody(srcBody, sourceMatrix)` — both intentional.
10. **The proxy block inherits the world gate by construction**: it sits inside `SpawnGhostShip`, after
    `World::GetCurrentWorld()` and the local-ship resolve, and is only reachable from the auto-spawn
    (`if (s_shipGhost && g_ghostHasSync && !g_ghostShip)`) and the manual F12 path.

---

## Requires a live run (do not infer these)

1. **F-E / F6** — sink or despawn a proxy's source while the ghost is alive; does the ghost persist and
   stay drivable? (`ghost-identity-by-proxy.md` §6 F-E, §3.2 F6 — both still unproven.)
2. **That the proxy path actually produces a visible, correctly-shaped ghost** — F-C ("a second visually
   identical hull appears") has no recorded PASS.
3. **Whether `g_ghostShip` ever appears in `[mgr+0x3E8]`** — decides M3's urgency (one log line).
4. **The clone's `+0xB4` before our write** — §8 item 2 ("which initialisation path writes `+0xB4` on a
   freshly duplicated `GcLShip`") is still listed UNPROVEN in the design note itself. m1 depends on it.

## Suggested order of work

M1 (it is a self-destruct bug, one hunk) → M2 (same hunk: id-keyed prune) → M3 (two lines) →
M4 (one line + the F-E run) → m1 → the rest.
