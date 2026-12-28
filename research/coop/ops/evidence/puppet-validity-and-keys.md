# Puppet validity, index-keyed state, and the live key map (D3 + D4 + D6)

Read-only static audit of `ref/AC4Coop/src/` (`phase1.cpp`, `net.cpp`, `dllmain.cpp`, `netstate.h`,
`net.cpp`) cross-checked against `ops/evidence/world-transitions.md`, `ops/evidence/entity-id.md` and
`ops/evidence/ship-despawn-and-damage-event.md`. Nothing was compiled, run or edited.

**Line-number drift warning.** `world-transitions.md` was written against an older tree: its puppet
block cites `8603-8631`, the current file has the same code at **`8634-8658`** (+31). Every quote below
is from the file as it exists on disk now (verified by direct read this session), not from the older
doc.

---

## PART A — D3: puppet validity

### A1. How the mod currently decides a puppet is still valid

There are exactly **two** decisions in the whole puppet lifecycle, and neither looks at entity id,
world membership or world id.

**(i) The per-tick liveness probe — vtable compare only** (`phase1.cpp:8629-8638`):

```cpp
8629:        // ---- puppet lifecycle ----
8630:        // Liveness by vtable: g_puppet still points at the entity we built only while its vtbl pointer
8631:        // is unchanged. A world change FREES it (memory unmapped, or reused with a different vtbl) so we
8632:        // drop the dangling ref; a pause/menu leaves it INTACT so we preserve it. ...
8634:        bool puppetAlive = false;
8635:        if (g_puppet) {
8636:            __try { puppetAlive = readable(g_puppet, 8) && (*(void**)g_puppet == g_puppetVtbl); }
8637:            __except (EXCEPTION_EXECUTE_HANDLER) { puppetAlive = false; }
8638:        }
```

That is the entire test: **page readable, plus the vtable pointer equals the one captured at spawn**
(`g_puppetVtbl`, declared `phase1.cpp:65`). Confirmed: the dispatch's `:8610` is this line `:8636` in
the current tree. It proves "some object of this class family is at this address", **not** "my puppet
is still there".

**(ii) The only removal path** (`phase1.cpp:8639-8658`): when `puppetAlive` is false the ref is
dropped (`8640-8649`, no engine call); otherwise the puppet is removed only when the peer has been
absent for ~3 s:

```cpp
8652:            } else if (peerPresent) {
8653:                despawnGrace = 0;                        // healthy: our world, peer present
8654:            } else if (++despawnGrace > 180) {          // ~3s peer absent while we're live -> remove
8655:                Phase1::DespawnPuppet();                 // peer left our world / disconnected
```

**(iii) `DespawnPuppet` re-validates nothing** (`phase1.cpp:1666-1687`, full body):

```cpp
1666: void Phase1::DespawnPuppet() {
1667:     if (!g_puppet) return;
1668:     Entity* dead = g_puppet;
1669:     g_puppet = nullptr;      // stop driving it right away, before the deferred removal runs
1670:     g_blockReg = nullptr;
...
1677:         World* world = World::GetCurrentWorld();
1678:         if (!world)
1679:             return;
1680:
1681:         world->RemoveEntity(dead);
```

Between the liveness decision at `8636` and the removal at `1681` there is **no** re-check: not the
entity id, not the world id, not `readable()`, not a registry lookup. The only re-validation that
exists anywhere is `if (!g_puppet) return;` at `1667` — a null test.

`g_puppetWorldId` (`phase1.cpp:64`) exists for exactly this purpose and is **written and cleared but
never compared**:

```cpp
64:  uint64_t g_puppetWorldId = 0;// worldId the puppet was spawned in (informational)
8678:                        g_puppetWorldId = local.worldId;
8642:                g_puppet = nullptr; g_blockReg = nullptr; g_puppetWorldId = 0; g_puppetVtbl = nullptr;
```

### A2. What a ship-only peer should do

**What the code does today.** The puppet is spawned on peer presence alone; nothing in the spawn gate
or the lifecycle reads a character record:

```cpp
8664:        if (localOk && peerPresent && stable > 60 && !loading) {
8665:            if (!g_puppet) {
...
8676:                    Phase1::TrySpawnPuppet();
8677:                    if (g_puppet) {                       // record identity for the liveness check
8678:                        g_puppetWorldId = local.worldId;
```

`peerPresent` is derived **entirely from the player lane** — it never consults the entity lane:

```cpp
8543:        bool sameScene  = (s_sceneAware == 0) || !sceneKnown || (raw.sceneKey == local.sceneKey);
8545:        bool rawSameWorld = gotRaw && localOk && raw.worldId == local.worldId && protoOk && sameScene;
8560:        bool timerOk = (s_netStrictPeer == 0) || (Net::MillisSinceRecv() < 2000);
8561:        bool peerPresent = rawSameWorld && (now - lastFreshMs) < 2000 && timerOk;
```

So for a **ship-only peer** (present on the wire, sending no character records — e.g. the peer is at
the helm and never appears in `CaptureGuards`): the puppet *is* built at `8676`, is never driven (no
`es.kind == 2` record reaches `ApplyGuards`), and sits at the spawn transform.

**The rule that culls it** is the peer-absence grace at `8654` (`++despawnGrace > 180`, ~3 s at 60 fps),
fed only by `peerPresent`. The fields that control it are, in order:

| field | where | effect |
|---|---|---|
| `lastFreshMs` | `8548` (`rawSameWorld` refreshes it), `8561` | must be < 2000 ms old |
| `raw.worldId` vs `local.worldId` | `8545` | equality required; comes from `World::GetObjectID()` (`1067`) |
| `raw.sceneKey` vs `local.sceneKey` | `8542-8543` | equality required unless either is 0 or `SceneAware=0` |
| `protoOk` | `8545` | protocol version match |
| `s_netStrictPeer` → `timerOk` | `8560` | `Net::MillisSinceRecv() < 2000` |
| `s_sceneAware` | `8542` | `0` disables the scene arm |

**Nothing culls it for having no body.** There is no rule of the form "no character record for N ms →
hide/despawn the puppet"; `g_haveSnapSeq` and the interp buffer (`g_snapCount/Head`) govern
*interpolation*, not existence. The only other cull is `puppetAlive == false` at `8636` (address freed
or vtable changed).

The entity lane's own staleness rule is a different mechanism and does **not** touch `g_puppet`:
`NET_ENTITIES_TTL_MS = 3000` (`net.cpp:25`), applied in `Net::GetEntities` (`net.cpp:607-615`) to the
whole `EntityPacket`. It stops guards/ships being driven; it cannot despawn the puppet.

**What it should do** (proposal, not implemented): the puppet is a *body* resource, so its lifetime
should be keyed on the presence of a character record, not on player-lane presence. Concretely —
treat "ship-only peer" as a normal state: keep the ref, mark it hidden/non-driven (skip
`ApplyGuards`), and do **not** count body-silence as peer-absence. Body-silence should only *stop the
drive*, never queue a `RemoveEntity`. Removing a body the engine still owns and the peer may re-enter
costs a respawn and (see A4) can remove the wrong entity.

### A3. The safe validity predicate (proposed)

Semantic order as specified — still-in-world, id unchanged, world id unchanged, type/vtable unchanged —
with a cost ladder that makes every later check safe. `readable()` must come first because every other
check dereferences.

| # | check | cost | new state needed |
|---|---|---|---|
| 0 | `g_puppet != nullptr` | register test | — |
| 1 | `readable(g_puppet, 8)` | 1 SEH probe, no engine call | already done (`8636`) |
| 2 | `*(void**)g_puppet == g_puppetVtbl` | 1 deref | already done (`8636`) |
| 3 | `g_puppetWorldId == World::GetCurrentWorld()->GetObjectID()` | 2 loads + `GetCurrentWorld` | **`g_puppetWorldId` already stored at `8678`, never read** |
| 4 | `g_puppetObjId != 0 && ResolveEntityById(g_puppetObjId) == g_puppet` | one registry lookup | **`g_puppetObjId` does not exist — must be captured at spawn** |
| 5 | (only then) `world->RemoveEntity(dead)` | — | — |

Check 4 is the only one that proves **world membership and id identity in one probe**: the engine's
registry is keyed by object id, and `ResolveEntityById` is already the proven resolver
(`phase1.cpp:4397`, defined next to `4244`). Checks 3 and 4 together give the four guarantees; 1-2
alone (today's rule) give none of them — a same-vtable reuse passes all of `1-2`.

Helpers already available (no new engine RE needed):

| helper | where | what it gives |
|---|---|---|
| `readable(p, n)` | used throughout, e.g. `8636`, `2229`, `2873` | page-mapped test under SEH |
| `ResolveEntityById(objId)` | `4397`; decl. `4244` | engine registry: id → entity, validated by the same predicates `ApplyGuards` uses |
| `handleResolve(h)` | `2252` | handle → object |
| `FindLocalShipByObjId(mgr, n, objId)` | `2530` | linear id scan of the naval list (re-resolved per call — the model to copy) |
| `HandleContainer::GetObjectID()` | `2518`, `3409`; `BaseTypes.h:38`; anatomy in `entity-id.md:18,53,94` | 32-bit id read at `hc+0x0C`, **no call, no vtable** |
| `GuestObjEntGone(ent)` | `2870-2878` | the existing "is this address still the object I think it is" pattern (readable + vtable) |
| `MirrorCandidateBhv(ent, player)` | `4384`, `4398` | still a valid mirror candidate (skeleton + behaviour + health) |
| `World::GetCurrentWorld()`, `World::GetObjectID()` | `1677`, `1067` | world identity |
| `ManagedObject::GetObjectID()` | `entity-id.md:94` (`__thiscall`, `this` only) | entity's own id |

Note on the id's lifetime — `entity-id.md:177`: *"Stable across a respawn: **NO**. The id is bound to
the object pointer as a map key and is minted ..."*. The id is a 32-bit counter
(`HandleManager+0x8`, `entity-id.md:75`), so it can be recycled after a long session; a stored
`g_puppetObjId` is therefore not proof forever, which is why check 4 must compare **resolver result ==
g_puppet pointer**, not merely "id non-zero".

### A4. Risk: `RemoveEntity` can remove an innocent entity

**The path, quoted.** Decision at `8636` (vtable only) → `DespawnPuppet()` at `8655` →
`world->RemoveEntity(dead)` at `1681`, with `dead` taken from the stale register at `1668` and no
re-validation in between. Full chain:

```cpp
8636:  __try { puppetAlive = readable(g_puppet, 8) && (*(void**)g_puppet == g_puppetVtbl); }
...
8654:            } else if (++despawnGrace > 180) {
8655:                Phase1::DespawnPuppet();
...
1668:    Entity* dead = g_puppet;
1681:        world->RemoveEntity(dead);
```

**Why it is a real risk, not a theoretical one:**

1. The vtable test passes for *any* entity built by the same builder — and the mod builds the puppet
   with the crowd/free-roam builder (`phase1.cpp:592-686`, builder vtable family), so every human
   spawned by that path shares the vtable. A freed address reused by another human is
   **indistinguishable** from the puppet at `8636`.
2. The removal is **deferred**: the code's own comment at `1663-1665` says *"`World::RemoveEntity` is
   the deferred counterpart to `World::AddEntity` (processes next frame)"*. So even a predicate that is
   perfectly correct at the moment of the decision can be wrong one frame later — the address can be
   freed and reused inside that window. Any fix must therefore re-validate **inside** the deferred
   operation (or remove by id), not just before queueing it.
3. `world` is fetched fresh (`1677`) but never compared against the world the puppet was made in, even
   though `g_puppetWorldId` holds it (`64`, `8678`).

Consequence if hit: an innocent NPC (or a second instance's body) is removed from the world and the
engine's AI/nav mesh keeps a handle to it; `world-transitions.md` §3.2 already records this exact
failure ("an innocent entity in the new world can be removed") and lists it as gap 6.

---

## PART B — D4: index-keyed state audit

Ground truth on why indices are invalid in the naval list
(`ops/evidence/ship-despawn-and-damage-event.md`):

```text
37:  * `a1 + 0x3E8` (`+1000`) = data pointer, `a1 + 0x3EE` (`+1006`) = `u16` count, `0xD0` stride.
164: **So the removal is swap-and-pop, not shift-down**: the *last* entry is copied into the hole
168: reordered" observations in `hull-hp-found.md` 193/285. Any index-keyed bookkeeping is invalid.
238: 4. Never trust an index: swap-and-pop (3) scrambles order at every removal.
```

### B1. Every index used as identity

| # | site (file:line) | the index | what it keys | survives a swap-and-pop? |
|---|---|---|---|---|
| I1 | `phase1.cpp:3412` `es.key = (slot != SYNC_SLOT_NONE) ? slot : (uint32_t)idx;` | `idx` = enumeration order of the guard scan | the wire `key` for a **character**, consumed as a **slot number** by the guest at `4373-4375` | **No** — and worse: the fallback index is written into the *same field* as a slot id, so index 7 and slot 7 are the same number |
| I2 | `phase1.cpp:2520` `fillShipState(pkt.ents[count], ent, (uint32_t)i, objId);` | `i` = index into `mgr+0x3E8` (`2273-2280`, count from `+0x3EE`) | the wire `key` for a **ship** | **No** — swap-and-pop reorders at every removal; the same `i` is a different hull afterwards |
| I3 | `phase1.cpp:3368` `StageLogSlot& s = s_stageLogTbl[es.key % MAX_SYNC_ENTITIES];` (comment: *"key may be a raw idx"*) | `es.key` (slot **or** raw index) | stage-log history per record | **No** — a recycled key inherits the previous body's history until overwritten |
| I4 | `phase1.cpp:2295-2297` `for (int si = 0; si < (int)n ...) { Entity* se = GetShipEntity(mgr, si); ...` | `si` | the F9/F10 test harness' target set | **Safe** — the index is used only inside one frame, re-resolved each iteration, and the ship is acted on through its pointer |
| I5 | `phase1.cpp:3146` `s_syncSlot[SYNC_SLOT_MAX]` + `3151-3176` | table **slot** (not list index) | host: slot → `objId` | **Yes** for list reordering (keyed on `objId`, `3153-3157`) — but **No** across a world change: `SyncSlotSweep` only expires after 10 s (`3172`), so a recycled `objId` collides |
| I6 | `phase1.cpp:3147` `s_guestSlot[...]` + `4372-4391`, `4647-4653` | wire slot | guest: slot → sticky local body (`ent`) | **Yes** for reordering; **No** when the slot was actually I1's raw index, and **No** across a world (eviction only at `4377`, `4387`, `4650`) |
| I7 | `phase1.cpp:2710-2734` `s_entObjId[256]` / `s_entObjIdEnt[256]` | entity address (linear-scan key) | address → `objId` | **N/A** (not an index) — hazard is address reuse; `world-transitions.md` row 14: append-only, **no reset site** |
| I8 | `phase1.cpp:2609` `SyncTarget& t = g_syncTargets[count];` + read at `8889` | packet-local `count` | render-override entry per resolved ship | **Safe** — table is rebuilt every packet; consumers linear-scan by `ent` (`8888-8896`) |
| I9 | `phase1.cpp:4045` `s_drive[MAX_SYNC_ENTITIES]`, read at `4783-4788` | array position | cached mirror drive per entity | **Safe** — entries are keyed by `d.e` pointer, and every use re-tests `readable(d.e,4)` |
| I10 | `phase1.cpp:2575` `FindLocalShipByObjId(mgr, (int)n, es.objId)`; `2581-2593` rescan | `s` | matching a ship for a record | **Safe** — re-resolved every packet, and `ApplyShips` never reads `es.key` |

**A key structural fact.** `ApplyShips` (`2555-2623`) resolves by `es.objId` first (`2574-2576`) and
then by a 15 m position match (`2579-2595`); it never touches `es.key`. So the ship list index written
at `2520` is **currently dead weight on the wire** — it is only *dangerous* because it occupies the
field a future consumer (or a confused one) would read as identity, and because the same field is a
slot id for characters (`3404-3412`).

### B2. Ranking — wrong-entity write after a sink

Sorted by "can this write through the wrong body today".

| rank | site | why / what write it reaches | verdict |
|---|---|---|---|
| **1** | **I1 + I6** (`3412` → `4373-4385`) | `es.key` fallback is a scan index but is consumed as a slot. A record whose `objId` was 0 (or whose slot table saturated) binds `s_guestSlot[idx].ent = <body>`, and the sticky path at `4383-4385` then drives that body for up to 10 s with only `MirrorCandidateBhv` as a sanity check. After the ship sink the guard list shifts → index N is another body → **the wrong NPC is mirrored to the host's position**. This is a live wrong-entity **write** (`SetPosition`/drive). | **Unsafe today** |
| **2** | **I5** (`3146-3176`) | host slot → `objId` survives reordering, but a sunk ship's `objId` is reused in the next world (ids are a 32-bit minted counter, `entity-id.md:75,177`). 10 s of stale mapping means slot 4 = ship A on the host, ship B on the guest → `ApplyShips` writes B's transform. | **Unsafe within 10 s of a transition** |
| **3** | **I2** (`2520`) | the index is on the wire and unread by `ApplyShips` today. Becomes a wrong-entity write the moment any consumer keys on `es.key`; also feeds I3. | **Latent** |
| **4** | **I3** (`3368`) | wrong stage history per recycled key → diagnostic misattribution, no engine write. | **Harmless to the game, wrong evidence** |
| **5** | **I7** (`2710`) | address→objId cache survives the address being reused for a different guard → the recorded objId belongs to the old body. No direct transform write; it feeds matching. | **Harmless-ish, decays forever** |
| 6 | I4, I8, I9, I10 | index is frame-local, or the entry is keyed by pointer, or the list is rescanned per tick. | **Safe** |

### B3. Replacement rule, and the exact sites to change

**Rule.** Every persistent identity is a **32-bit object id** (`HandleContainer::GetObjectID()`,
`hc+0x0C`, zero-extended from the 32-bit mint at `HandleManager+0x8` — `entity-id.md:18,53,75,94`).
An index is only ever a *transient cursor* inside one enumeration, and must be re-derived on every
tick. A resolved pointer may be cached, but every use must re-prove it (world id + id + vtable), never
just "not null".

| # | site | change |
|---|---|---|
| 1 | `3404-3412` `EmitGuardEntity` | drop the `idx` fallback. If `SyncSlotFor` returns `SYNC_SLOT_NONE`, either omit the record or carry `objId` as the only identity; never let an index and a slot share the `key` field |
| 2 | `4373-4391` `ApplyGuards` sticky bind | once `key` is slot-only, keep as is; add the world id to `GuestSlotEntry` so a slot from the previous world is rejected (today only `objId` mismatch at `4377` catches it) |
| 3 | `2520` / `2258-2262` `fillShipState` | replace the `key` argument with `0` (or mint a per-ship slot from `objId` with the same `SyncSlotFor` shape) so no list index ever reaches the wire |
| 4 | `3368` stage log | index by `objId` (e.g. `objId % MAX_SYNC_ENTITIES`) instead of `es.key` |
| 5 | `3168-3176` `SyncSlotSweep` | add a world-change clear (call it from the scene block at `8603-8625`) rather than waiting 10 s |
| 6 | `2710-2734` `s_entObjId` | add a reset site, called on world/scene change (`world-transitions.md` row 14: none exists) |
| 7 | `1666-1687` `DespawnPuppet` | re-validate with the A3 predicate (or remove by id) instead of `RemoveEntity(g_puppet)` |

---

## PART C — D6: current key map (`dllmain.cpp` poll thread)

All live bindings are polled at ~20 Hz in the `PollThread` loop
(`dllmain.cpp:318-428`), edge-triggered with a `static bool prev` per key. Table verified by reading
lines `337-424`.

| key / combo | file:line | edge state | calls | purpose |
|---|---|---|---|---|
| **F9** | `355-357` | `f9prev` | `Phase1::RequestShipTest(1)` | damage every ship within `Coop:ShipTestRadiusM` by `Coop:ShipTestFracPct` of its own max |
| **F10** | `359-361` | `f10prev` | `Phase1::RequestShipTest(2)` | drive each hull to −1 → engine zero-health event → sink |
| **F11** | `344-347` | `f11prev` | `Phase1::RequestGhostDespawn()` | remove/hide the ghost ship (press before switching worlds) |
| **V** | `364-367` | `vprev` | `Phase1::ToggleVirtualPad()` | toggle the pad-1 test stick (player vs puppet movement compare) |
| **Ctrl+Alt+K** | `374-383` | `kprev` | `Phase1::RequestCombatTest()` | `[Coop] CombatTest=1` → kill nearest guard inside 25 m and watch 10 s |
| **Ctrl+Alt+J** | `389-398` | `jprev` | `Phase1::RequestWatchTarget()` | `[Coop] WatchTarget` → `[TD]` address dump |
| **Ctrl+Alt+L** | `400-409` | `lprev` | `Phase1::RequestWatchDeadBit()` | `[Coop] WatchDeadBit` → `[WB]` dead-bit write trap |
| **Ctrl+Alt+M** | `417-424` | `mprev` | `CombatObserve::Disarm()` | disarm the stage-2A observer (restores saved prologue bytes) |

Retired (declared in the code's own note, `337-341`): **F1** guard-health map, **F2** health-heap,
**F3** input-state, **F4** entity-enum, **F5** ship-drive, **F6** spawn, **F7** dump, **F8** crowd,
**F12** ship-ctor. *"Their `Phase1::Request*` functions are still compiled and callable - rebinding one
is a single block like the F11 handler below."* (`339-341`)

Modifier design note worth keeping (`369-373`): a modifier combo is never placed on an F-key because
the F-key handlers test their key **alone** (no modifier check), so it would double-fire; only free
letters are used.

### C2. Drift against the tables already in `ops/` and the repo root

| doc | what it says | status |
|---|---|---|
| `ops/evidence/ship-test-harness.md:8-9` | F9 = damage (mode 1), F10 = sink (mode 2) | **matches** (`355-361`) — the only fully correct table in the tree |
| `ops/PLAN-STATIC-WORK.md:42` | D6: *"record the current bindings (F9/F10 harness, F11 ghost)"* | **matches** — D6 is now satisfied by this document |
| `ops/evidence/world-transitions.md:117,158` | F11 = ghost despawn (`8437` → `2165-2169`) | **matches** semantically; line numbers stale |
| `ops/MODLOG.md:3951` | "Probe hotkeys F1-F10, F12 retired; F11 ..., F9/F10 remain" | **matches**, but omits `V` and the four `Ctrl+Alt+*` bindings |
| `ops/MODLOG.md:2523` | "Hotkeys: F12 = spawn ghost (ConstructGhostBody), F11 = hide ghost" | **drift** — F12 is retired (`338`); ghost spawn is automatic/ini now |
| `ops/AI-T5-G10.md:95` | *"Oracle: `[Fight]` snapshot on F4 (hotkey `VK_F4` → `Phase1::RequestEntityEnum`)"* | **drift** — F4 retired, no binding; anyone following this oracle will press a dead key |
| `SHIP-COMBAT-PLAN.md:53` | "Hotkey **F10** → `Phase1::TryShipProbe()`" | **drift** — F10 is `RequestShipTest(2)`; `TryShipProbe` is unbound |
| `SHIP-RE.md:228,231` | "F11 probe (build B3C3C65D) queued: FUN_01082810 + type 0x13" | **drift** — F11 is ghost despawn; that probe is gone |
| `ops/evidence/pad-and-input.md:127-129` | "The retired F3 hotkey now runs a ship entity ... / `// hotkey handler (F3, any thread)`" | **drift** — F3 retired and unbound; the stale source comment it quotes is exactly what causes this confusion |
| `water-height.md:29,102,215` | "single-player **F12** test", "manual F12 ghost" | **drift** — F12 retired; the code path may remain but no key triggers it |
| `SPAWN-RETHINK.md:307` | "Hotkey `]` → `spawn_builder_spawn`" | **drift (historical)** — no `]` binding in `dllmain.cpp` |
| `ops/SESSION-2026-10-28.md:36-37` | `Ctrl+Alt+K` CombatTest, `Ctrl+Alt+J` WatchTarget, `Ctrl+Alt+L` WatchDeadBit | **matches** (`374-409`), incl. the note that K was F15 originally because "the user's keyboard stops at F12" |

**Summary of drift:** there is **no complete, current key table anywhere in `ops/`** before this file.
The four documents that name bindings (`ship-test-harness.md`, `MODLOG.md:3951`,
`PLAN-STATIC-WORK.md:42`, `world-transitions.md`) agree on F9/F10/F11 and all omit `V` and the
`Ctrl+Alt+{J,K,L,M}` set. Four documents (`AI-T5-G10.md`, `SHIP-COMBAT-PLAN.md`,
`pad-and-input.md`, `water-height.md`) still instruct a reader to press a **retired** key.

---

## UNPROVEN

- **U1** — Whether `World::RemoveEntity` validates its argument at all. The "innocent entity removed"
  outcome in A4 assumes it does not; `world-transitions.md` records the same assumption as U5.
- **U2** — Whether a world change frees the puppet's address or reuses it with the *same* vtable. The
  comment at `8630-8633` asserts a world change frees it; no decompilation or probe of the builder's
  free path was performed in this session. If the address is reused by another human from the same
  builder, today's check silently passes (A4 point 1).
- **U3** — That the deferred `RemoveEntity` window is one frame *of the game*, not of the poll thread.
  Taken from the comment at `1663-1665`; not verified against `World::RemoveEntity`'s body.
- **U4** — The entity-lane identity of the "ship-only peer". No run was performed; the claim that the
  peer sends no `kind == 2` records while at the helm is inferred from `ApplyShips`/`ApplyGuards`
  being the only producers of entity records and `GetLocalShip()` excluding the Jackdaw (`2511`). The
  puppet *is* spawned in that state (proven by the gate at `8664` reading only `peerPresent`), but
  "what the peer's build actually sends" was not observed.
- **U5** — That `ResolveEntityById` returns null for an entity that has been queued for removal but
  not yet destroyed. `entity-id.md:177` says the id is *not* stable across a respawn, which is why the
  predicate compares the resolved pointer to `g_puppet`; the behaviour inside the deferred window is
  unmeasured.
- **U6** — `Entity::GetObjectID()` on a freed-but-mapped entity. `entity-id.md:18,53` prove the
  *handle container's* getter is a plain field read at `hc+0x0C`; that the same is safe on an `Entity`
  whose page was recycled was not verified.
- **U7** — Whether any live key queues a spawn request. `g_spawnReq` is consumed at `8811`
  (`if (g_spawnReq) { g_spawnReq = 0; Phase1::TrySpawnPuppet(); }`) but the writer was not located;
  F6 was retired, so the producer may be dead code or a debug path.
- **U8** — Line numbers quoted from `world-transitions.md` are offset by **+26 to +31** versus the
  current `phase1.cpp` (its `8610` = current `8636`). Any quote copied from that document into code
  must be re-located.
- **U9** — I3 (`3368`) history corruption was reasoned from the comment *"key may be a raw idx"* and
  the `% MAX_SYNC_ENTITIES` index; the effect on the emitted `[Stage]` evidence was not re-derived.
