# Proxy source set — implementation-ready patch plan (M1–M4, m1)

Status: **spec for a later code job.** No code was changed for this note. No IDA session was opened
for it; every binary fact below is carried from the evidence files named in each line, and every fact
about the *mod* is taken from the current tree (`ref/AC4Coop/src/phase1.cpp`, symbol names, not line
numbers). Anything not backed by one of those two sources is listed in **UNPROVEN** at the end.

Inputs (all read for this note):

* `ops/evidence/proxy-review-f5ec107.md` — the adversarial review of `f5ec107`, source of the four
  MAJORs and of m1.
* `ops/evidence/ghost-identity-implementation.md` — hull write order, resolver recipes, F-E gate,
  §7 pre-code probes.
* `ops/evidence/ghost-identity-by-proxy.md` — duplicate semantics, `0x503600`, naval list geometry,
  F-E/F6, §8 UNPROVEN.
* `ops/evidence/entity-id.md` — the minted id, its width, and that it is **not** stable across respawn.

Scope: **local state only. No wire change.** `GhostIdentity`/`PlayerState`, PROTO 11 and the
`g_ghostPeerMaxHP` store in `ApplyRemoteState` are untouched. The `5f4b1a5` layout question (review
m3) is out of scope and stays open; this patch neither reads nor writes any new wire field.

---

## 0. Symbols in play (current tree)

| symbol | role today | problem |
|---|---|---|
| `g_proxySrcs[8]` | raw `void*` history of sources used | M2 — never pruned, compared by pointer only, ABA |
| `g_proxySrcCount` | int, monotonic, process-lifetime | M1 — never reset; `>= 8` permanently disables selection |
| `SelectProxySource` | walks `[mgr+0x3E8]`, filters, **records the choice on the way out** | M1 — records before the duplicate exists |
| `DuplicateShip` | vtable slot 3 (`0x01E4A128` → `0x00503600`) | returns `void*`, may return null |
| `SpawnGhostShip` | caller; `if (dup)` then `GhostSetHullIdentity` | burns the slot on the failure path |
| `g_proxyFallbackLog` | `(++ % 60) == 0` attempt-based throttle | m5 — rate is `fps/60`, not 1 Hz |
| `GhostSetHullIdentity` | `WriteShipHullMax` (result ignored) then current | m1 — no failure check, no `cur <= max` clamp |
| `g_ghostShip`, `g_ghostObjId` | current ghost handle + its id | M3 — not consulted by the selector |
| `ResolveEntityById` / `ResolveEntityByIdRaw` | id → live entity through the engine registry | M4 — not used in the selector |
| `ReadShipHullHP` / `ReadShipHullMax` / `WriteShipHullMax` | hull accessors, bool returns | M4 — current HP not read per candidate |

One structural note that shapes the whole patch: in the naval walk the handle is already in hand
(`entry+0` → `hc`), and `hc+0x0C` is the id, a **cached field read with no lock and no call**
(`entity-id.md` §1.1, §2.1: "the cheaper and safer one"). So id-keying the source set costs the
candidate loop **zero** extra engine calls — the ids fall out of the walk we already do.

---

## 1. The four MAJORs, as written

**M1** — "a source slot is consumed *before* the duplicate succeeds, and nothing ever frees one → the
feature permanently disables itself in ≤8 frames". Quote: "Next frame: another candidate chosen,
another slot burned. Eight frames of failure → `g_proxySrcCount == 8` → `SelectProxySource` returns
`nullptr` forever → `no-candidate` → silent Jackdaw fallback **for the rest of the process**."

**M2** — "the comment describes pruning behaviour the code does not have; freed pointers become a
silent blacklist". Quote: "There is no 'vtable / hull read below' *on `g_proxySrcs` entries* anywhere.
The only use is an identity compare against a candidate the loop already validated … So a stale entry
cannot 'fail' anything — it just sits there." Consequence quoted: "**ABA**: the engine's allocator
recycles freed entity blocks."

**M3** — "the selector excludes the local ship but not the ghost, and the proxy ghost is a *perfect*
fingerprint match (delta 0)". Quote: "`g_ghostShip` / `g_ghostObjId` are not consulted." And: "the
hazard is that `GhostSetHullIdentity` makes the ghost the **best possible candidate**."

**M4** — "a sinking/wreck source is eligible, and the design note's own survival gate (F-E) is neither
run nor mitigated". Quote: "`+0xD0` (current) is never consulted, and there is no despawning flag, no
'middle of the sink animation' test, no `ResolveEntityById` liveness check."

---

## 2. Source set redesign — store ids, not pointers

### 2.1 Layout

```
// Replaces g_proxySrcs[8] / g_proxySrcCount.
// A pair records "this exact duplicate was made from this exact source object".
// srcId  = id of the ship we duplicated (excluded from future selection).
// ghostId= id of the duplicate we created (excluded as a candidate, F11/M3).
struct ProxySrcPair { uint32_t srcId; uint32_t ghostId; };   // 8 bytes

static ProxySrcPair g_proxySrcRing[8];   // ring buffer, not a growing array
static int  g_proxySrcCount = 0;         // min(inserted since last clear, 8) - diagnostic only
static int  g_proxySrcNext  = 0;         // next write slot
```

Capacity **8**, unchanged from today, so nothing downstream that assumed a small bound changes.

### 2.2 Id width — 32 bits stored, and why that is safe *and* where it stops being safe

The id is stored 64-bit (`hc+0x0C`, `entity-id.md` §1.1) but **every producer observed is 32-bit**:
the mint is `_InterlockedIncrement` on a dword (`0xA1C9A0`), and the component path returns a dword
(`entity-id.md` §1.4). The high half is described there as "a *namespace tag*, not a counter".

Therefore: store `uint32_t`, compared on low 32 bits, and **log the full `uint64_t` once per spawn**
(§7) so the tag can be checked. If any logged ship id has `HIDWORD != 0`, widen the two fields to
`uint64_t` — a change confined to this struct and the two comparators, no call-site churn. Do not
widen "just in case": `entity-id.md` UNPROVEN-2 says the hi half for real ships is *not established*,
and a silent 32-bit truncation is exactly the kind of unverified assumption this project forbids.

### 2.3 Why an id beats a pointer *here*

1. **No dereference, so no UAF class.** Comparison is `pair.srcId == candId`. A stale value cannot be
   a freed page, a recycled allocation, or a vtable call. Compare `g_proxySrcs[k] == se`, which can
   only ever be a pointer compare anyway (M2) — the pointer buys nothing and costs the reader a false
   belief that validation happens.
2. **ABA is structurally impossible, not mitigated.** The mint is a process-wide interlocked
   increment; `sub_A1F2F0` refuses to map one object twice (`entity-id.md` §1.4). A freed entity block
   that is later reused by a different ship carries a **different** id. An entry therefore cannot
   silently blacklist an unrelated ship — which is precisely M2's "invisible" failure.
3. **Survives list reorder.** `entity-id.md` §1.4: the id "survives **list reorder**, it does not
   survive **destruction**". The naval list swapped a slot through three different ships in two
   minutes (`ghost-identity-by-proxy.md` §3, carried from live data), so anything keyed by index is
   already dead; a pointer survives reorder but not destruction; the id survives both *as an identity*
   — it simply ends when the object ends.
4. **Free of charge in the walk.** `hc+0x0C` is a field read on a pointer we already hold.

### 2.4 The limit, stated plainly

**The id is not stable across respawn** (`entity-id.md` §1.4; UNPROVEN-3 there covers only whether the
*player* ship is destroyed-and-recreated on death, not the general rule). A ship destroyed and
re-created is a different object with a new id.

For this feature that is the **correct** semantics, not a defect:

* a pair is a record about *one duplicate of one object*;
* when the source is destroyed, its id dies with it, so the pair can never match anything again. It
  becomes **prunable**, not poisonous;
* a replacement ship at the same address gets a new id and is therefore **selectable**, which is what
  we want after a world rebuild. The pointer version made that replacement permanently invisible.

Corollary that must be respected: `ResolveEntityById(ghostId)` returning null means "that duplicate no
longer exists" and is the pruning condition (see 2.6). It does **not** mean the source should be
recycled — the pair is dropped as a unit.

### 2.5 Eviction policy

Ring buffer, **oldest overwritten**. `ProxySrcRemember(srcId, ghostId)` always writes at
`g_proxySrcNext`, then `g_proxySrcNext = (g_proxySrcNext + 1) % 8`, and
`g_proxySrcCount = min(g_proxySrcCount + 1, 8)`.

Why eviction and not "refuse when full": the review offers "key the record to the ghost's lifetime …
That also removes the need for a capacity eviction policy (M2)". That holds only while every
`DespawnGhostShip` actually destroys the duplicate. It does not: the despawn path deliberately does
**not** `RemoveEntity` the ghost ("Move it far away instead", quoted in the review at M3), so the
duplicate object — and therefore its live `ghostId` — persists. With 8 such retirements the ring would
be legitimately full of *live* pairs, and refusing to insert would reintroduce M1 in slow motion.
Oldest-overwrite is the only policy that keeps the invariant in §7 true by construction:

> **Invariant P1:** no code path can leave the source set in a state where selection is impossible.
> Insertion never fails; exclusion is always a finite set of ≤8 pairs.

The cost of an eviction is bounded and harmless: the evicted pair's source becomes selectable again,
so that source may be duplicated a second time (a hidden duplicate moved far away). One extra
duplicate per eviction, never unbounded, never a disablement.

### 2.6 Pruning by id resolution

`ProxySrcPrune()` — run once per selection pass, before filtering:

```
for k in [0, 8):
    if (!g_proxySrcRing[k].ghostId) continue;              // empty slot
    if (!ResolveEntityById(g_proxySrcRing[k].ghostId))     // duplicate object is gone
        zero the slot and g_proxySrcCount--
```

Cost: ≤8 registry lookups per selection pass, and selection runs at spawn time only (the auto path
gates on `!g_ghostShip`, so at most once per ghost lifetime plus retries). Do **not** call it per frame.

Note the interaction with `ResolveEntityById` reliability — see §5.3. Pruning must treat "null" as
"gone" and "different entity" as **keep + log**, because a hidden ghost that was moved far away is
still ours; if the resolver ever returns the wrong object we must not free a pair on that basis alone.

### 2.7 Clear-all on world change

`ProxySrcClearAll()` — zero the ring, `count = 0`, `next = 0`, and zero the ghost-id history (§3).

Call site: the existing world-change detection (the file already tracks `s_lastWorld` /
`World::GetCurrentWorld()` for the identity band). Hook it there, not in a new poller. On a world
change every entity in the old world is dead or unmoored, so every pair is meaningless — this is the
one place where "reset everything" is provably right, and it is the reset M1 says is missing.

---

## 3. Ghost exclusion (M3)

### 3.1 Two checks, cheapest first

In the candidate filter, before any hull read:

```
if (se == (Entity*)g_ghostShip)  continue;          // the live ghost, by handle
if (candId == g_ghostObjId)      continue;          // the live ghost, by id (survives a cleared handle)
if (ProxyGhostIdKnown(candId))   continue;          // any duplicate we have ever created (history)
```

`g_ghostObjId` already exists (`g_ghostObjId`, set in `GhostTrack` from
`((ManagedObject*)ent)->GetObjectID()` inside `__try`, cleared in `DespawnGhostShip`). Reuse it; do
not add a second "current ghost id" variable. Note it is declared `uint64_t` — **compare the
`uint64_t` directly.**

> **AMENDED 2026-11-08 (R6) — `ObjIdKey()` is cancelled and was never written.** `git grep -n
> "ObjIdKey" HEAD -- .` returns **no matches**; the helper does not exist in `src/` and **must not be
> added**. Its premise — a 64→32 truncation point in the ghost-id ring — does not hold: the id-based
> ring landed in `cb78403` keeps the full `uint64_t` id, so there is nothing to centralise. The four
> places in this spec that named the helper (§3.1 here, §4.2, §5.1, §7) are amended in place; the
> original sentence ("compare through the same `ObjIdKey()` helper used everywhere else so there is
> exactly one truncation point in the file") is kept in this banner as the record of what was removed.

### 3.2 The history ring

```
static uint32_t g_proxyGhostIds[8];
static int      g_proxyGhostCount = 0, g_proxyGhostNext = 0;
```

Written in the same statement that records the pair (so the two can never disagree), oldest-overwrite
at 8. Bounded for the same reason as §2.5.

**Honest status of this check:** today the ghost is registered only via `world->AddEntity((Entity*)dup)`
and *not* via the naval insert `0x109B500`, so it "almost certainly does not appear in `[mgr+0x3E8]`"
(review M3, which labels that an inference from the absence of the call, not a measurement). So the
ghost exclusion is **cheap insurance that costs nothing today and is required the day the naval insert
lands** — the review's own framing. It is not a fix for an observed bug; it is a fix for the bug that
the very next step in the design note (`ghost-identity-by-proxy.md` §3.1 step 5) will create.

The reason it must not be deferred: after `GhostSetHullIdentity` the ghost's `+0xB4` is exactly
`peerMax`, so its `delta` is `0.0f` and it **wins every tie-break against real ships, including the
source it was cloned from** (M3). A ghost-of-a-ghost is the outcome.

### 3.3 One log line that closes the premise

Add to the existing `[GhostProxy] ... idx=` line: `n=` (list count) and
`ghostInList=0|1` (whether any visited `se == (Entity*)g_ghostShip`). This is review item "Requires a
live run" #3 and costs one bool in a loop already running.

---

## 4. Consumption point (M1)

### 4.1 Move the record out of the selector

`SelectProxySource` must become a **pure query**: it returns the best candidate and reports
`outSrcId` (the id it derived from `hc`), `outIdx`, `outMax`. Delete the store at the end of the
function and delete the comment above the array (M2: the comment "as written … is a false statement
about the code and will be believed by whoever edits this next").

### 4.2 Record only after the duplicate exists

In `SpawnGhostShip`'s proxy block, the order becomes:

```
sel = SelectProxySource(g_ghostPeerMaxHP, &idx, &srcMax, &srcId);   // no side effect
if (!sel) -> fallback log (throttled, §4.4)
dup = DuplicateShip(sel);
if (!dup) -> retry bookkeeping (§4.3), fallback log; do NOT record
else      -> ghostId = ((ManagedObject*)dup)->GetObjectID()   // inside __try; 64-bit (R6: no ObjIdKey)
             ProxySrcRemember(srcId, ghostId)      // <-- the only insertion site
             ProxyGhostIdRemember(ghostId)
             GhostSetHullIdentity(dup, g_ghostPeerMaxHP)   // §5, before GhostTrack
             return dup
```

The property this buys, stated as the review states it: on failure "leave the slot unconsumed so the
next frame can retry". The same source may therefore be chosen again next frame — which is what we
want, because the failure says nothing about the source's suitability.

### 4.3 Bounding the retries (the other half of M1)

Not recording on failure alone would let a permanently-failing proxy spin at frame rate: one full
naval walk, one `DuplicateShip` (allocation + deep copy of the sub-entity array), one log, **every
frame**. That is worse than the burnt slot it replaces, so the retry must be bounded:

```
static uint64_t s_proxyDupFailUntil = 0;   // GetTickCount64() gate
static int      s_proxyDupFails     = 0;   // consecutive failures, diagnostic
```

* on `!dup`: `s_proxyDupFails++`; `s_proxyDupFailUntil = now + min(2000, 125 << min(s_proxyDupFails,4))`
  ms — i.e. 250 ms, 500 ms, 1 s, 2 s, capped at 2 s;
* the whole proxy block early-outs while `now < s_proxyDupFailUntil` (the auto path simply does not
  spawn this frame; the Jackdaw fallback still runs, so the ghost appears — degraded, as today);
* on success: `s_proxyDupFails = 0`, `s_proxyDupFailUntil = 0`;
* **no counter here may ever disable selection.** `s_proxyDupFails` is advisory: it shapes the backoff
  and appears in the log, and nothing reads it as a gate on `SelectProxySource`.

This is the "per-second cap" the dispatch asks for, expressed as a backoff because a 4 s cap with no
scheduling would just make the fail storm periodic; the effective attempt rate is ≤4/s for the first
second and ≤0.5/s after, and it decays back to 0 on the first success.

### 4.4 One throttle for every proxy log (m5, in passing)

Replace `(g_proxyFallbackLog++ % 60) == 0` with a wall-clock gate:
`s_proxyLogLast` + `GetTickCount64()`, 1000 ms minimum between fallback lines. The success line is
logged **only when `(srcId, idx)` differ from the previous logged pair** — this is what stops the
"success log + burned slot repeats every frame" pattern the review describes (m5), and the pair record
dies with the ghost id anyway (§2.6), so the repeat has no reason to exist once §4.2 lands.

---

## 5. Dead / despawning source filter (M4)

Only checks that the evidence files actually support are used. Each is marked with where it comes from.

### 5.1 The per-candidate gate, in cost order

```
1. type      : *(uint32_t*)se == 0x01E4A128u            // ship entity vtable (review "checked clean" #4;
                                                        //   slot 3 = 0x00503600, F-A resolved)
2. self-id   : GetObjectID(se) == candId                 // still the same object; defeats ABA (64-bit, R6)
                                                        //   0x9F0B50, never mints (entity-id.md §1.2)
3. in-list   : by construction - we are walking [mgr+0x3E8] this frame (no extra test)
4. hull max  : ReadShipHullMax(se, &maxV)                // readable GcLShip; proleptic type check
5. hull cur  : ReadShipHullHP(se, &curHp) && curHp > 1.0f   // M4's fix
6. resolved  : ResolveEntityById(candId)                 // corroboration, NOT a hard gate - see 5.3
```

Step 2 is the one that actually closes M2: a recycled address fails it, because the recycled object's
id differs. It is a field read (`hc+0x0C`) when the handle is in hand — i.e. **free** in this walk —
and `0x9F0B50` only where no handle exists. `entity-id.md` §2.1: "Both must agree for a live ship."

Step 5 keeps the review's own minimal fix verbatim; `curHp <= 1.0f` is the boundary because the
design note clamps any write to `>= 1.0`, and `+0xD0 <= 0` is the proven zero-health trigger
(`hull-hp-found.md` P4, carried in the review at M4). Log the value, do not just skip.

### 5.2 What a despawning source *cannot* be detected by, statically

There is **no proven field** for "this ship is despawning / streaming out / in the middle of the sink
animation":

* no visibility or render-state byte is proven (`ghost-identity-implementation.md` §1.5: "HIDING IS
  UNPROVEN"; `+0x54C` is a debug-only byte with no proven consumer, UNPROVEN-10);
* no despawning flag was searched for and found in any evidence file — there is no offset to cite, so
  no code may test one;
* `+0xD0 <= 0` catches a ship that has *already* reached zero health; it says nothing about the frames
  before that, nor about a ship the streamer is about to reclaim;
* the entity may leave `[mgr+0x3E8]` before it stops being usable — which is precisely why presence in
  the list is a necessary but not sufficient condition, and why the pair is pruned by the *ghost's*
  id (§2.6), not by the source's list membership.

So the filter is best-effort: it removes wrecks and already-dead hulls and it makes address recycling
impossible, and it does **not** prove the source will survive the next 30 s.

### 5.3 F-E / F6 — the gate that remains unrun, said out loud

`ghost-identity-by-proxy.md` §6: "**F-E (survival):** sink the source while the ghost is alive. **PASS**
iff the ghost persists and remains drivable; FAIL ⇒ candidates must be chosen from ships that will not
sink nearby." F6 (§3.2) is "the deep-copied sub-entity array may keep handles/back-pointers into the
source" — **unproven**. `ghost-identity-implementation.md` §8 item 8 repeats it as unproven.

Nothing in this patch implements, mitigates beyond selection, or records that gate. Consequences the
code must carry until it is run:

* `GhostProxy` stays **off by default** (it already is). This patch does not change the default.
* If F-E fails, the recovery path is already correct in the design (F6 row: "on source death, do not
  touch the ghost … re-duplicate from another source") — the id-keyed pair makes that recovery safe,
  because the dead source's id can never match a replacement ship.
* The live probe is **required** before the gate is turned on for users. No static analysis substitutes
  for it: the failure mode is inside a deep copy of objects whose classes were never dumped
  (`ghost-identity-implementation.md` UNPROVEN-9).

**Corollary risk introduced by this very filter:** if `ResolveEntityById` cannot resolve a
locally-minted id (the reverse map is documented as unusable for minted ids — `entity-id.md` §2.2,
"locally minted ids are never inserted"), then step 6 could return null for **every** candidate and
silently empty the candidate set. That would be a new M1-class bug wearing a liveness check. Hence:

> **Rule:** `ResolveEntityById` may only ever *reject* a candidate if step 2 (self-id) also fails, or
> if the resolver returns a **different non-null** entity. A null from the resolver with a matching
> self-id is logged (`proxy-resolve-miss`) and the candidate is **accepted**. Steps 1, 2, 4, 5 carry
> the filtering; the resolver is corroboration.

This is also why the patch does not use the global id→entity map (`0xA07560`): `entity-id.md` §2.2
rules it out until `HIDWORD(id) != 0` is observed for real ships.

---

## 6. Hull pre-write on the clone (m1)

### 6.1 Is there a window where the ghost displays the wrong max?

Three separate questions, answered separately.

**(a) Between `DuplicateShip` returning and `WriteShipHullMax` running — same frame, no display.** All
of it executes inside one call to `SpawnGhostShip`, and `GhostTrack` (which sets `g_ghostShip` /
`g_ghostObjId` and thereby makes the ghost exist for the liveness probe, the drive loop and the
render-relevant transform write) runs **after** `SpawnGhostShip` returns. There is no engine tick
inside the window, so nothing can render or evaluate health in it. **Not a visible window.**

**(b) The clone's `+0xB4` before our write is UNPROVEN and may be 0.** The duplicate does not copy it
(`0x120FD80` copy list excludes `+0xB4`/`+0xD0`, quoted in `ghost-identity-by-proxy.md` §1.2), and
which init path *does* write it is UNPROVEN-2 there, repeated as m1's own dependency in the review's
"Requires a live run" #4. If it is 0, then anything that divides by it divides by zero —
`ShipHealthCondition::Evaluate` uses the getter at slot `0x1B8` as its divisor (review m1). The
current code cannot detect that, because it **ignores `WriteShipHullMax`'s bool return**.

**(c) The real exposure is the frame after, via the raw drive write.** `GhostSetHullIdentity` leaves
`g_ghostAppliedHP = -1` (review "checked clean" #8), so the drive loop re-writes `g_ghostSyncHP`
**raw and unclamped** on the next frame while `ShipHPSync=1` (m2). A peer at 0 HP then drives the ghost
to 0 and P4's zero-health destroy fires. That is a deliberate behaviour choice, not the pre-write
window — but it is the mechanism by which a wrong-max ghost becomes a dead ghost, so it must be
understood together with (b).

**Verdict:** no display window exists *given the current call order*. The ordering rule below exists to
keep that true, not to fix an observed flicker.

### 6.2 Required ordering

```
1. dup = DuplicateShip(src)                       // constructor has run, entity not yet tracked
2. if (!WriteShipHullMax(dup, peerMax)) { log; delete/abandon dup; return null; }   // MANDATORY check
3. cur = ShipHPSyncEnabled() && g_ghostSyncHP > 0 ? g_ghostSyncHP : peerMax
4. if (cur > peerMax) cur = peerMax                // m1: current <= max, always
5. if (cur < 1.0f)    cur = 1.0f                  // never write <= 0: P4 zero-health destroy
6. WriteShipHullHPRaw(dup, cur); if it fails -> log, still continue (max is already correct)
7. read-back (§6.3)
8. return dup  ->  caller: record pair, GhostSetHullIdentity done, then GhostTrack
```

The hard rule, stated so a future editor cannot reorder it by accident:
**no registration of any kind before step 2.** Today that means `GhostTrack`; the day
`ghost-identity-by-proxy.md` §3.1 step 5 lands it also means the naval insert `0x109B500`, because
`0x109B500` reads `[entity+0xC8]` and the manager may evaluate health on the inserted ship
immediately — with a zero max, that is a divide by zero we would have created.

Step 2's failure branch is the one behaviour change beyond the review's suggestion: the review says
`if (!WriteShipHullMax(...)) { L(...); return; }`. Since the entity was already allocated by step 1,
abandoning it leaks (a duplicate that was never tracked, never hidden, never removed). The spec
therefore abandons it **into the same retirement path `DespawnGhostShip` uses** (move far away) rather
than dropping the pointer; if that path is not reachable from here without touching `g_ghostShip`
state, then log and let the caller discard it **without recording a pair**, so it can never be
selected as a ghost and never blacklists a source. Record the choice in a comment; both variants are
safe, leaking one entity per failed hull write is not.

### 6.3 Read-back — warranted, once

A read-back is warranted because the write path is `+0xB4` through a virtual slot whose post-condition
is asserted nowhere, and because the whole point of the feature is that this number is right:

```
maxBack = read via GcLShip vtable 0x1B8 (0x121F170, `fld [ecx+0B4h]`)
curBack = read via GcLShip vtable 0x1B4
PASS iff |maxBack - peerMax| <= 0.5f  AND  0 < curBack <= peerMax (+0.5f)
otherwise: one log line `[GhostProxy] hull-readback FAIL want=%.1f/%.1f got=%.1f/%.1f`, no retry loop
```

One read-back per spawn, never per frame. A retry is explicitly **not** wanted: if the engine's setter
refused the value (UNPROVEN-5: the raise path was never exercised), the documented fallback is a raw
store of `+0xB4`/`+0xD0` accepting a stale HUD fraction (`ghost-identity-implementation.md` §8 item 5),
and that decision belongs to a human reading a FAIL line, not to a loop.

Note the read-back also settles review "Requires a live run" #4 for free: the first logged `maxBack`
*before* the write would answer "what does the clone's `+0xB4` start as". Log `maxBack` **before**
step 2 as well (`hull-prewrite=%.1f`), once per spawn, at `GhostProxy` verbosity. That is a one-line
probe for an UNPROVEN item that m1 depends on, and it costs nothing.

---

## 7. Per-symbol change list, in build-green order

Each step compiles and runs on its own; no step requires a later one to be correct.

| # | symbol / file | change | why this order |
|---|---|---|---|
| 1 | `phase1.cpp` — new statics next to the old ones: `ProxySrcPair`, `g_proxySrcRing`, `g_proxySrcNext`, `ProxySrcPrune`, `ProxySrcClearAll`, `ProxyGhostIdRemember/Known` (**no `ObjIdKey` — R6 amendment 2026-11-08; ids stay `uint64_t`**) | add, unused | pure addition, nothing calls it yet — build stays green by construction |
| 2 | `SelectProxySource` | add the M3 ghost checks (§3.1) and the M4 gates (§5.1); **keep** the old record-at-end for now | selector becomes correct but behaviour-compatible; if it regresses, the record site is untouched |
| 3 | `SelectProxySource` signature | add `uint32_t* outSrcId`; **delete** the store and the false comment (M2) | call sites must be updated in the same compile unit — see step 4, they are adjacent |
| 4 | `SpawnGhostShip` proxy block | consume after `if (dup)` (§4.2), retry backoff (§4.3), wall-clock log throttle (§4.4) | M1 closed here; the `else` Jackdaw fallback on the same line is untouched |
| 5 | `GhostSetHullIdentity` | check `WriteShipHullMax`, clamp `cur <= peerMax`, read-back + pre-write log (§6.2, §6.3) | independent of 1–4; can ship alone as the m1 fix |
| 6 | world-change hook (`s_lastWorld` / `World::GetCurrentWorld()` site) | call `ProxySrcClearAll()` | needs step 1 only |
| 7 | `DespawnGhostShip` | leave `g_ghostObjId` clearing as-is (it must clear — the probe must not resolve a hidden ghost); add nothing for the ring | the pair survives despawn **by design** (§2.5) and dies on prune |
| 8 | delete `g_proxySrcs`, and re-type `g_proxySrcCount` to the ring's diagnostic count | dead code | last, so a revert of 1–7 is a pure `git checkout` of one file |

Explicitly **not** changed: the naval walk geometry (`mgr+0x3E8`, `+0x3EE`, stride `0xD0`), the type
gate, `DuplicateShip`, `GhostTrack`, the liveness probe, `g_ghostAppliedHP`, the drive loop, the ini
gate/default, `ApplyRemoteState`'s `g_ghostPeerMaxHP` store (m3), the 128-ship window (m6 — log `n`
instead, per §3.3).

**No wire change.** Nothing in this list touches `PlayerState`, `GhostIdentity`, `PROTO`, or any
serialiser. Peers on the current build stay compatible; a peer on an older build is unaffected because
the fields read here are not on the wire.

---

## 8. Oracle

### 8.1 Per-selection line (one line per *attempt*, throttled to 1 Hz on failure)

```
[GhostProxy] peerMax=%.0f n=%d idx=%d srcId=%08X srcIdHi=%08X srcMax=%.0f delta=%.3f
             cur=%.1f resolved=%d selfid=%d ghostInList=%d retry=%d srcCount=%d
```

| field | proves |
|---|---|
| `peerMax` | what the selector was asked for |
| `n` | the list was not silently clamped at 128 (m6) |
| `srcId`, `srcIdHi` | the id and its high half → settles the 32-bit truncation question (UNPROVEN-1) |
| `srcMax`, `delta` | fingerprint agreement, F-B |
| `cur` | the M4 filter saw the value it skipped on |
| `selfid` | step 2 of §5.1 passed (object is still itself) |
| `resolved` | 0 = resolver miss; per §5.3 a miss does **not** reject — so this field is the measurement that decides whether `ResolveEntityById` is trustworthy for minted ids |
| `ghostInList` | closes review "Requires a live run" #3 (does the ghost appear in `[mgr+0x3E8]`) |
| `retry` | current backoff step; 0 means healthy |
| `srcCount` | ring occupancy, `<= 8` always |

Per spawn, once: `[GhostProxy] hull-prewrite=%.1f want=%.1f readback=%.1f/%.1f` (§6.3) — the
`hull-prewrite` field is the probe for UNPROVEN-2 (`+0xB4` init path).

### 8.2 The counter that proves the blacklist cannot saturate

Two assertions, both measurable without a debugger:

1. **By construction (P1):** `g_proxySrcCount <= 8` at all times, and `ProxySrcRemember` has no failure
   path. Oracle: a log/counter assert in debug builds —
   `ASSERT(g_proxySrcCount >= 0 && g_proxySrcCount <= 8)` after every insert and after every prune.
   A run of 9 successful spawns must print `srcCount=8` on the 8th and **`srcCount=8` again on the
   9th** (overwrite, not 9, not a refusal).
2. **Behavioural, with an injected failure:** ini `GhostProxyFailDup=1` (debug-only, `#ifdef _DEBUG`
   or an ini key read only when `GhostProxy` verbosity is on) makes `DuplicateShip` return null after
   the real call. Then:
   * **PASS** iff over 60 s the number of `[GhostProxy]` attempt lines is **≤ 60** (backoff working;
     without the fix it would be ~frame rate) **and** `srcCount` stays **0** (no slot consumed on
     failure) **and** `GhostProxyFailDup=0` afterwards produces a successful spawn on the next
     applicable frame with no restart.
   * **FAIL** iff `srcCount` grows while failures are injected, or selection does not work after the
     injection is removed. Either is M1 back.

3. **ABA oracle (M2), the one that could not be written before:** log a source's `srcId`; sink it;
   respawn a ship; log again. **PASS** iff the new ship's `srcId` differs and it is selectable. The
   pointer version failed this by construction (a recycled address was excluded forever, silently).

### 8.3 World-change oracle

Travel between two worlds twice; **PASS** iff `srcCount` returns to 0 on each change and selection
still works in the new world. This is the reset M1 says no code path performs.

---

## 9. UNPROVEN (do not build on these)

1. **`HIDWORD(id)` for real ships.** `entity-id.md` UNPROVEN-2: locally minted ids have `hi == 0`, but
   whether the ship path mints or assigns an `hi != 0` id is not established. §2.2 therefore logs the
   high half and defers the 32-vs-64-bit decision to that log; do **not** assume either.
2. **Which init path writes `+0xB4` on a freshly duplicated `GcLShip`**, and therefore the clone's max
   before our write (`ghost-identity-by-proxy.md` §8 UNPROVEN-2; review "requires a live run" #4).
   §6.3 logs it as `hull-prewrite`; m1's severity depends on it.
3. **Whether `ResolveEntityById` resolves locally-minted ids at all.** `entity-id.md` §2.2 proves the
   *global map* cannot (minted ids are never inserted) and recommends list scanning instead. The file's
   `ResolveEntityById` is a different path (engine registry), and it is proven only for the ghost. §5.3
   therefore makes the resolver advisory. Measured by the `resolved=` field.
4. **F-E / F6 — source death vs the live ghost.** Unchanged and unrun: "the deep-copied sub-entity
   array may keep handles/back-pointers into the source" (`ghost-identity-by-proxy.md` §3.2 F6, §6
   F-E; `ghost-identity-implementation.md` §8 item 8). Requires the live probe; the patch only narrows
   the candidate set.
5. **That `+0xD0 <= 1.0` is the right cut for "already sinking".** P4 gives `+0xD0 <= 0` firing the
   zero-health event, and the design note clamps writes to `>= 1.0`; the frames *before* that, and
   whether a despawning ship keeps a positive `+0xD0`, are not measured.
6. **That any despawning/streaming flag exists at all.** None was found or searched for in the
   evidence files; the spec tests no such flag and none may be added without a decompile.
7. **Whether `g_ghostShip` ever appears in `[mgr+0x3E8]`** (review M3's own caveat: an inference from
   the absence of `0x109B500`, not a measurement). The §3 check is insurance; `ghostInList` measures it.
8. **That the engine's max setter (slot `0x130`, `0x121F2F0`) accepts a value above the current one**
   (`ghost-identity-implementation.md` §8 UNPROVEN-5). The read-back is what detects a refusal.
9. **`+0x54C` / any hide mechanism** — unchanged and irrelevant here, recorded only so nobody reopens
   it as part of "exclude the ghost": exclusion is by id, not by making anything invisible.
10. **`5f4b1a5`'s `PlayerState` growth inside PROTO 11** (review m3) — out of scope, still open, and
    still a reason `g_ghostPeerMaxHP` can be garbage. This patch does not validate it; `delta` will be
    nonsense if it is, which is why `peerMax`/`delta` are logged.
