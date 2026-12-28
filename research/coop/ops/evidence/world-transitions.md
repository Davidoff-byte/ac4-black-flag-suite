# X5 — World / scene transitions: what must be torn down

Scope: how the mod detects a world or scene change, what state survives one today, and what a stale
ghost or puppet actually does afterwards. Quotes are `file:line` from `ref/AC4Coop/src/`
(read-only audit; nothing changed).

**Headline gap:** the *player* lane is world-gated (`worldId` + `sceneKey` in `PlayerState`), but the
**entity lane carries no world identity at all** — `EntityPacket` / `EntityWireHeader` have magic,
protoVer, seq, epoch and count, nothing else. So a host world change does not stop entity snapshots
from being applied on the guest; they are matched against whatever bodies exist in the new world.

---

## 1. Trigger: how a transition is detected

### 1.1 Identity fields (producer side)

`CaptureLocalState` packs them (`phase1.cpp:1067`, `1074`):

```cpp
1067:        s.worldId = world->GetObjectID();
1074:        s.sceneKey    = computeSceneKey(world, player);
```

Carried on the player lane (`netstate.h:36-38`):

```cpp
36:    uint64_t worldId;               // ManagedObject::GetObjectID(world) — must match to show a puppet
37:    uint32_t sceneKey;              // packed world-cell of the player (0 = unknown) — interior/exterior gate
38:    uint32_t sceneCellId;           // engine's own last-load cell id (diagnosis only)
```

### 1.2 Gate (consumer side)

`phase1.cpp:8542-8545`:

```cpp
8542:        bool sceneKnown = gotRaw && localOk && raw.sceneKey != 0 && local.sceneKey != 0;
8543:        bool sameScene  = (s_sceneAware == 0) || !sceneKnown || (raw.sceneKey == local.sceneKey);
8545:        bool rawSameWorld = gotRaw && localOk && raw.worldId == local.worldId && protoOk && sameScene;
...
8561:        bool peerPresent = rawSameWorld && (now - lastFreshMs) < 2000 && timerOk;
```

### 1.3 The change event

`phase1.cpp:8569-8599`. The code deliberately only reacts to an **observed** key change, because a
"no packet this frame" sentinel produced 3467 false transitions in 40 s (`8564-8567`):

```cpp
8575:            const bool localChanged = localValid && (!lastLocalValid || lk != lastLocalKey);
8576:            const bool peerChanged  = gotRaw     && (!lastPkValid  || pk != lastPeerKey);
8577:            if (localChanged || peerChanged) {
...
8594:                    L("[Net] scene change: localKey=%08X peerKey=%08X%s -> puppet %s\n",
```

The invalidation performed there (`8582-8589`) is only the *diagnostic/health* caches:

```cpp
8582:                s_entHealthN = 0;
8583:                s_hostLifeN = 0;
8584:                s_pushedDeathN = 0;
8587:                s_adRingN = 0; s_adRingNext = 0; s_adLines = 0;
8589:                s_kd = 0;
```

**There is no world-change event and no scene-change handler for entities, slots, the ghost ship or the
puppet.** Everything downstream relies on indirect effects: `peerPresent` going false, `localOk` going
false during load, and the vtable liveness probe.

### 1.4 What actually tears the puppet down

Vtable liveness (`phase1.cpp:8603-8622`) — "gone" vs "paused":

```cpp
8608:        bool puppetAlive = false;
8609:        if (g_puppet) {
8610:            __try { puppetAlive = readable(g_puppet, 8) && (*(void**)g_puppet == g_puppetVtbl); }
8611:            __except (EXCEPTION_EXECUTE_HANDLER) { puppetAlive = false; }
8612:        }
8613:        if (g_puppet) {
8614:            if (!puppetAlive) {                          // entity was freed (world change / teardown)
8615:                L("[Net] puppet entity gone -> drop ref\n");
8616:                g_puppet = nullptr; g_blockReg = nullptr; g_puppetWorldId = 0; g_puppetVtbl = nullptr;
8617:                g_lastRemoteCtx = -1;
8618:                g_lastActionAlias = 0xFFFFFFFF;
8619:                g_bhvState = -1; g_switchCd = 0;
8620:                g_casActivated = false;
8621:                g_spawnTries = 0; g_spawnCd = 180;
8622:                g_snapCount = 0; g_snapHead = 0; g_haveSnapSeq = false;
```

Otherwise the only removal path is peer-absence after 180 ticks (~3 s) (`8626-8631`):

```cpp
8628:            } else if (++despawnGrace > 180) {          // ~3s peer absent while we're live -> remove
8629:                Phase1::DespawnPuppet();
8630:                despawnGrace = 0; g_spawnTries = 0; g_puppetVtbl = nullptr;
8631:                g_snapCount = 0; g_snapHead = 0; g_haveSnapSeq = false;
```

---

## 2. Invalidation table

`scene` = handled by the `[Net] scene change` block (`8569-8599`). `indirect` = cleared only as a
side-effect of the puppet/ghost lifecycle.

| # | State | Declared | Cleared on world/scene change? | Where / why not |
|---|---|---|---|---|
| 1 | `g_puppet` | `phase1.cpp:60` | **indirect, ≤3 s** | Only via vtable mismatch (`8610`) or `despawnGrace>180` (`8628`). No worldId compare. |
| 2 | `g_puppetVtbl` | `phase1.cpp:65` | indirect | `8616`, `8630` (and on respawn `8657`). |
| 3 | `g_puppetWorldId` | `phase1.cpp:64` | indirect | `8616`; set at `8652`. Commented "informational" — never compared anywhere. |
| 4 | `g_blockReg`, `g_spawnTries/Cd` | `phase1.cpp:61-63` | indirect | `8616`, `8621`, `8630`. |
| 5 | Puppet drive edges `g_lastRemoteCtx`, `g_lastActionAlias`, `g_bhvState`, `g_switchCd`, `g_casActivated` | `69-93`, `74-79` | indirect | `1671-1675` (DespawnPuppet), `8617-8620`. |
| 6 | **`g_ghostShip`** | `phase1.cpp:970` | **NO** | Only F11 (`8437` → `2165-2169`) or peer disembark (`8736-8737`). No worldId/scene check at `8733` or `8742`. |
| 7 | `g_ghostAuto` | `phase1.cpp:1051` | **NO** | Cleared only in `DespawnGhostShip` (`2169`). |
| 8 | **`g_ghostHasSync`** | `phase1.cpp:1050` | **NO (latches)** | Set `1293`, cleared `1303` — but `ApplyRemoteState` only runs behind the same-world gate (`8725`), so the last value freezes at 1. |
| 9 | `g_ghostSyncPos/Quat/HP` | `phase1.cpp:971-973` | **NO** | Written only in `ApplyRemoteState` (`1286-1297`). |
| 10 | **`g_ghostAppliedHP`** | `phase1.cpp:974` | **NO** | Reset only in `DespawnGhostShip` (`2168`). |
| 11 | **Guest bind table `s_guestSlot[256]`** | `phase1.cpp:3147` | **NO** | Per-slot eviction only: reassigned objId (`4377-4381`), body-gone (`4386-4390`), `lastPktMs` sweep (`4648`). |
| 12 | **Host slot table `s_syncSlot[256]`** | `phase1.cpp:3146` | **NO** | 10 s staleness sweep only (`3168-3176`). Recycled objIds in a new world collide with old slots. |
| 13 | Guard health cache `s_entHealth`, `s_hostLife`, `s_pushedDeath` | used at `8582-8584` | **YES — scene** | `8582-8584`. |
| 14 | **`s_entObjId[256]` (address → objId)** | `phase1.cpp:2710-2712` | **NO** | Persists for process lifetime; no reset site exists (`EntObjIdRemember` only appends, `2715-2729`). |
| 15 | Alias ring `s_adRing*`, kill budget `s_kd` | `8587`, `8589` | **YES — scene** | `8587`, `8589`. |
| 16 | `s_objMap` (objId → ent/health) | `2683` | **YES — every capture** | `ObjMapReset()` at `3541` (`s_objMapN = 0`). Correct by construction. |
| 17 | **`s_drive[128]` (guard drive state)** | `phase1.cpp:4045` | **NO** | Grep for `s_drive[` yields only the declaration and one read (`4783`); no clear loop anywhere. |
| 18 | Interp buffer `g_snapCount/Head`, `g_haveSnapSeq` | `8622`, `8631` | indirect | Cleared on puppet teardown; `lerpState` also refuses to blend across a world (`7315`). |
| 19 | **`g_peerPos` / `g_peerPosValid`** | `phase1.cpp:136-137` | **NO (stale)** | Only written from an accepted `PlayerState`; on a transition `ApplyRemoteState` stops running, so relevance keeps filtering around the *old* peer point. |
| 20 | Net shadow tables `g_txShadow` / `g_rxShadow` | `net.cpp:102-103` | **NO — epoch only** | Reset every 64 packets (`net.cpp:142-146`, `304-307`) = 3.2 s at 20 Hz. A world change should bump the epoch; nothing does. |
| 21 | Stage log `s_stageLogTbl[128]` | `phase1.cpp:3353` | no (overwritten per capture) | Indexed `es.key % MAX_SYNC_ENTITIES` (`3368`) — a recycled key inherits a stale history until overwritten. |
| 22 | **Entity lane world identity** | `netstate.h:159-165`, `196-204` | **does not exist** | `EntityPacket` = magic/protoVer/seq/count; `EntityWireHeader` = magic/protoVer/seq/epoch/count. No `worldId`, no `sceneKey`. |

---

## 3. What a stale ghost / puppet actually does after a transition

### 3.1 Ghost ship — live freed-pointer drive, every frame

The drive path has **no worldId check and no readability check on the ship pointer**
(`phase1.cpp:8742-8760`):

```cpp
8742:        if (g_ghostShip && g_ghostHasSync) {
...
8750:            if (ShipHPSyncEnabled() && g_ghostShip && g_ghostSyncHP != g_ghostAppliedHP) {
8757:                if (WriteShipHullHPRaw(g_ghostShip, g_ghostSyncHP)) g_ghostAppliedHP = g_ghostSyncHP;
8759:            __try {
8760:                ((Entity*)g_ghostShip)->SetGlobalMatrixInternal(&m, true);
```

After a world change frees the ghost, this is a freed-pointer virtual call. The `__try` at `8759` stops
it being a crash, but:

- it faults **once per frame (~60 Hz)** and burns the SEH path for as long as the pointer lives;
- `g_ghostShip` is never nulled on the failure, and the auto-spawn branch requires
  `!g_ghostShip` (`8733`), so the **ghost can never respawn** in the new world until the user presses F11
  (`8437`);
- because `g_ghostHasSync` latches (row 8), the "peer disembarked" despawn at `8736-8737` never fires
  either — the two conditions that would clean it up are both gated on state that the transition itself
  froze.

### 3.2 Puppet — wrong-body removal, then wrong-world binding

The liveness probe (`8610`) compares only the vtable pointer. A world change that reuses the puppet's
memory for **another human built from the same builder** yields the *same* vtable, so `puppetAlive` is
true and the stale pointer is kept. Two consequences:

1. `DespawnPuppet()` then hands that address to the engine
   (`phase1.cpp:1666-1681`):

   ```cpp
   1668:    Entity* dead = g_puppet;
   1669:    g_puppet = nullptr;      // stop driving it right away, before the deferred removal runs
   ...
   1681:        world->RemoveEntity(dead);
   ```

   No re-validation between the liveness decision and the removal — **an innocent entity in the new world
   can be removed.**

2. `g_puppetWorldId` is recorded but never compared (row 3), so nothing catches the mismatch.

The drive itself *is* world-gated (`8673`: `remote.worldId == local.worldId && ... remoteSceneOk`), so a
stale puppet is not dragged to old-world coordinates while the worlds differ — the damage is the
removal path and the slot/health caches, not the transform.

### 3.3 Entity lane — the transition is invisible to the receiver

`EntityPacket` has no world identity (`netstate.h:159-165`), and the decoder validates only
magic/proto/epoch/count (`net.cpp:300-302`). `ApplyShips`/`ApplyGuards` (`phase1.cpp:2555`, `4346`) bind
records to local bodies by (in order) sticky guest slot, engine id resolver, then a **1.5 m position
match** (`4364`, `4371-4407`).

After the host changes world:

- snapshots keep arriving and are applied to the guest's *new* world;
- sticky slots point at old addresses — if the memory was reused by a valid NPC with the same
  skeleton/BhvGenericNPC/health shape and matching `arch` (`4437`), the binding **silently succeeds onto
  the wrong body** and that NPC is driven to the host's old-world coordinates (a wrong-world ghost that
  teleports across the map);
- the host's slot table still holds the previous world's objIds for up to 10 s (`3168-3176`), so the same
  slot numbers are reused for different bodies on both ends.

`DEC_COUNT` / epoch give no protection here: an epoch bump only clears the delta base
(`net.cpp:304-307`), it does not identify the world.

### 3.4 Relevance filter drift

`g_peerPos` (row 19) stops updating when the peer's packets are gated out, so `IsRelevantToPeer`
(`141-147`) and the `refX/refY/refZ` scope origin (`3554-3555`) keep using a pre-transition point. On a
return to that world the first snapshots are filtered around the wrong place, and because the filter
fails *open* only when `!g_peerPosValid`, a stale-but-valid point is worse than none.

---

## 4. Gaps, ranked

1. **No world identity on the entity lane** (row 22). Add `worldId` (u64) to `EntityWireHeader` and
   reject mismatched packets in `DecodeEntityPacket` — the player lane already does exactly this
   (`8545`). This is a wire change and needs a `NET_PROTO_VER` bump (`netstate.h:119`).
2. **Ghost ship is never invalidated** (rows 6-10). Needs the same treatment the puppet gets, plus a
   worldId/scene compare in the auto-spawn branch (`8733`) and a liveness probe before `8760`.
3. **`g_ghostHasSync` latches at 1** (row 8) because its only clear site (`1303`) sits behind the gate it
   depends on. Clear it in the scene-change block.
4. **`s_entObjId` is never reset** (row 14) — stale address→objId survives the transition; addresses are
   exactly what a new world reuses.
5. **Slot tables are only time-expired** (rows 11-12) — 10 s of cross-world slot reuse; also
   `s_drive` (row 17) and the stage log (row 21) have no clear site.
6. **`g_puppetVtbl` is a weak liveness oracle** (row 1) — same-vtable reuse passes. Compare the worldId
   the puppet was made in (`g_puppetWorldId`, currently unused) *and* re-validate before
   `RemoveEntity` (`1681`).
7. **Shadow epoch is time-based, not event-based** (row 20) — bump `g_txEpoch` on world change so the
   delta base cannot survive it.
8. **`g_peerPos` is never invalidated** (row 19).

A single `OnWorldOrSceneChanged()` called from the block at `8577` should perform all of the above
(ghost despawn + reset, slot/bind table clear, `s_entObjId` clear, `s_drive` clear, `g_peerPosValid =
false`, epoch bump), and the scene-change block should also fire on a `worldId` change — today it only
looks at `sceneKey` (`8575-8576`).

---

## 5. UNPROVEN

- **U1** — `computeSceneKey`'s body was not read. That `sceneKey` changes on every cell transition (and
  therefore that `localChanged` at `8575` fires on a real transition) is inferred from the comment at
  `netstate.h:37`, not verified.
- **U2** — No run was performed. The freed-pointer behaviour in §3.1 is read from the code
  (`8742-8760`); the claim "faults once per frame" assumes the freed page is unmapped rather than reused.
  If the address is reused by another ship, it silently drives the wrong ship instead of faulting.
- **U3** — `ApplyShips`'s own binding/cleanup path (`phase1.cpp:2555-2610`, incl. `g_ghostShip`
  exclusions at `2583`/`2600`) was only partially read; a world-change clear there cannot be fully
  excluded.
- **U4** — Row 17 (`s_drive` never cleared) rests on a grep for `s_drive[` returning only the
  declaration and one read. A clear written as `memset(s_drive, ...)` would not match that pattern.
- **U5** — Whether the engine's `World::RemoveEntity` (`1681`) validates its argument is unknown; the
  "innocent entity removed" outcome in §3.2 assumes it does not.
- **U6** — `NET_ENTITIES_TTL_MS` expiry in `GetEntities` (`net.cpp:611-615`) was seen but its value was
  not read, so the "stale snapshot is re-applied forever" bound is not stated here.
