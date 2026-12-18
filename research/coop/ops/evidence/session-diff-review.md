# Session diff review — AC4 Black Flag co-op

Reviewed range: `bfc5423^..HEAD` (9 commits: `bfc5423`, `6d57be3`, `fa93025`, `c2fdacc`, `472ef95`, `67d039a`, `3d8be76`, `172a078`, `5f4b1a5`). Read the *diffs* (`git show`), not just final files. No test suite exists; this review is the only defence.

**Oracle**: `ops/tools/wire_model_test.py` was **executed** and **PASSES** — netstate.h, net.cpp, and peer9.py agree on PlayerState (49 fields, 576 B, `shipMaxHP` @556, `valid` @560), EntityState (52 B), EntityPacket (6672 B), the 32 B wire header, the mask set (`EF_ALL=0x01F7`, legal wire mask `0x00F7`, bit 3 retired), and the encode order (`POS, QUAT, ACTION, HP, ARCH, DEAD, STAGE` — no `EF_HULLHP`). So the *static* wire contract is consistent; the findings below are all **runtime** concerns the oracle does not exercise.

---

## Verdict

**BLOCKER=0  MAJOR=1  MINOR=5  NIT=4**

---

## MAJOR

### M1 — Chunk reassembly resets on *any* `seq` change, so an out-of-order chunk from an older snapshot clobbers a newer one (starvation)

`src/net.cpp` → `DecodeEntityChunk` (anonymous namespace), the guard at ~line 404:

```cpp
if (g_asm.active && (h.seq != g_asm.seq || (now - g_asm.firstMs) > ENTITY_CHUNK_TIMEOUT_MS)) {
    std::memset(&g_asm, 0, sizeof(g_asm));
}
```

The assembler is a **single slot keyed on `seq`** and it resets on `seq !=`, i.e. on both *newer* and *older* seq. A late/duplicated chunk from snapshot N (seq N) arriving while snapshot N+1 is mid-assembly resets the assembler back to N, discarding N+1's buffered chunks. When N's remaining chunk arrives it resets back to N+1, discarding N's bytes again. Under UDP reordering where one chunk is delayed by ~one snapshot interval, the assembler ping-pongs and the entity lane **never completes a snapshot**, so ships/guards stop updating on the guest even though packets are flowing.

Trigger: any multi-chunk snapshot (`recordBytes > 1368`, i.e. 5+ chunks at full density) plus one reordered/lost chunk per interval. The chunking was introduced precisely to survive a lost fragment, so this is in the path it claims to protect.

Minimal fix: treat `seq` as monotonic (it is a frame counter). On `h.seq > g_asm.seq` → reset; on `h.seq < g_asm.seq` → drop the stale chunk *without* resetting (it belongs to an already-consumed snapshot); on `h.seq == g_asm.seq` → continue. (Or key the assembler on `seq` with a small recent-seq window.)

Also note the compounding effect: a `DEC_PENDING` chunk does **not** refresh `g_lastRecvMs` (liveness is `if (accepted && !heartbeatOnly)`, and `accepted` is false for `DEC_PENDING`). If the thrash above persists, presence decays and the peer is declared absent, despawn the puppet. Same root cause; fixing the seq logic removes the symptom.

---

## MINOR

### m1 — `g_ghostAppliedHP` not reset on the two exception-clearing paths → fresh ghost can skip its initial HP apply

`src/phase1.cpp`. `DespawnGhostShip` (line ~2335) and the liveness-drop path (line ~9009) correctly reset `g_ghostAppliedHP = -1.0f`. Two other paths null `g_ghostShip` **without** resetting it:

```cpp
// liveness EXCEPTION path (~9012)
} __except (EXCEPTION_EXECUTE_HANDLER) {
    L("[ShipSync] ghost liveness EXCEPTION code=0x%08X\n", GetExceptionCode());
    g_ghostShip = nullptr; g_ghostObjId = 0;
}
// drive EXCEPTION path (~9050)
} __except (EXCEPTION_EXECUTE_HANDLER) {
    L("[ShipSync] drive EXCEPTION code=0x%08X\n", GetExceptionCode());
    g_ghostShip = nullptr;
}
```

If the peer's hull HP is unchanged, the next auto-respawn (`g_ghostSyncHP == g_ghostAppliedHP`, still the old value) skips `WriteShipHullHPRaw`, so the fresh ghost renders with a stale/default hull until the peer's HP *changes*. Only reachable with `ShipHPSync=1` (default off) and only after a drive/liveness exception. Fix: reset `g_ghostAppliedHP = -1.0f` in both handlers (or factor a single `ClearGhostRef()` used everywhere).

### m2 — `Coop:Diag` default-0 silences the `[Ident]` walk and `[Sync]` histograms a probe job may still need

`src/phase1.cpp` (`fa93025`): `DiagEnabled()` (default 0) now gates the per-world `[Ident]` one-shot probe (was unconditional) and the `[Sync]` comps/ai histograms. This is a real behaviour change for any tester/probe session that consumed those lines. The `[Health]` line (6d57be3) covers net/peer/proto/bind/ship/reject counts but **not** the identity/archetype data `[Ident]`/`[Sync]` produced. Verify `ops/release.ini` / the tester runbook sets `Coop:Diag=1` for identity/archetype probe runs; otherwise those probes now print nothing by default.

### m3 — `GhostMarkerSuppress` "shared" fallback skips `MARKER_REMOVE` entirely (incomplete suppression)

`src/phase1.cpp` → `GhostMarkerDeactivate` (c2fdacc):

```cpp
if (shared) {
    L("[GhostMarker] teardown skipped: +0x3C=%08X (shared) — clearing registration only\n", shared);
    *(uint8_t*)((char*)comp + 0x44) &= (uint8_t)~1u;
    *(uint32_t*)((char*)comp + 0x30) = 0;
    return 0;
}
```

When the clone's marker `+0x3C` sub-object is non-null (deep-copy copied it by reference), the engine-side `MARKER_REMOVE` is never emitted — only the local registration fields are cleared. If the icon is registered engine-side (the activate path "re-sends PLAYER_MARKER_ADD"), clearing `+0x44`/`+0x30` may not remove the second minimap icon, so suppression silently fails (plus the sub-object leaks). The commit comment claims "on a fresh clone it is normally NULL"; **this is unverified against the FUN_00503600 deep-copy** — if the deep copy *does* copy `+0x3C`, this is the common path and suppression is a no-op. Note also: `comp` here is the clone's own component (its subject key is the clone's `+0x48`), so the player's marker is *not* touched; the risk is under-suppression, not collateral damage. Verify the deep-copy, or treat "shared" as "respawn without marker" rather than "clear registration".

### m4 — `worldId == 0` "unknown" carve-out can transiently accept cross-world entity state

`src/net.cpp` → `DecodeEntityPacket` (X5 check):

```cpp
const uint64_t localWorld = ReadLocalWorldId();
if (localWorld != 0 && h.worldId != 0 && h.worldId != localWorld) return fail(DEC_WORLD);
```

`0` on either side is accepted as "unknown yet" (first frame / not loaded). During the first frames after a load, the sender may emit `worldId=0` while the guest's `localOk` is already true, so the entity lane applies host-enumerated records whose world is unverified. Mitigated by the epoch reset on world change (shadow base dropped) but the window is real. Low probability; flagging rather than fixing — a world-transition capture race the code comments already acknowledge ("the apply path still needs a matching local world"). *Reachability unverified without a live world-change run.*

### m5 — `ENTITY_CHUNK_MAX_TOTAL = 16` vs `g_asm.data[16384]`: only ~12 chunks fit, and the bound is a silent coupling

`src/net.cpp`: `g_txBuf[16384]` and `RxAssembly::data[16384]`, with `ENTITY_CHUNK_DATA = 1368`. `16 * 1368 = 21888 > 16384`, so chunk indices 12–15 would hit `DEC_TRUNC`. It happens to be safe today only because `g_txBuf` is also 16384, so a legitimate sender caps at 12 chunks (the bounds check `off + chunkBytes > sizeof(g_asm.data) - hdr` then never fires for a valid peer). There is no `static_assert` tying `g_txBuf` size, `g_asm.data` size, and `ENTITY_CHUNK_MAX_TOTAL`; if `g_txBuf` grows, legit snapshots silently drop. Add a `static_assert(sizeof(g_txBuf) == sizeof(g_asm.data))` and derive `ENTITY_CHUNK_MAX_TOTAL` from it.

---

## NIT

- **n1** `src/net.cpp:502` stale comment: *"a player datagram is 560 B"* — now 576. Harmless (prose) but misleading.
- **n2** `src/netstate.h` prose still documents a "7-byte record header" while the encoder writes 16; `wire_model_test.py` already flags this ("Prose is stale"). Update or delete the stale sentence.
- **n3** `src/phase1.cpp` `lerpState`: `o.shipPos[2] = b.shipPos[2];` is dead — the drive site overrides `m.M43 = g_localShipZ` regardless. Correct-by-construction but worth a comment so it isn't "fixed" later into using the peer Z.
- **n4** `GhostTrack` with `g_ghostObjId == 0` (GetObjectID threw) leaves `g_ghostShip` set but the liveness probe disabled (`if (g_ghostShip && g_ghostObjId)`), so a dangling ref is only caught by the later drive exception. Acceptable fallback; note it.

---

## Clean (verified, no action)

- **Wire layout / sizes / masks**: the machine oracle passes; no hardcoded `560` survives in code (only in two stale comments and XInput-record code that is unrelated to PlayerState). The receive path uses `n == sizeof(PlayerState)` (now 576), so a proto-10/560-byte peer is rejected by *both* the length check and the `peerProto == NET_PROTO_VER` check — belt and suspenders. The `shipMaxHP` sanity check `!(v > 0.0f) || !(v <= 1.0e7f)` correctly rejects 0/NaN/absurd.
- **Partial chunk set cannot leak a stale `worldId`**: `worldId` is checked only in `DecodeEntityPacket`, which runs on a *complete* reassembled (or single) chunk; `DEC_PENDING` is never applied. All chunks carry the identical header (`memcpy` from the one `g_txBuf` header in the sender), so the "canonical" header is world-correct regardless of arrival order. The reassembled buffer layout is byte-identical to the sender's record region (fixed 1368 B chunks + short tail), so `DecodeEntityPacket(g_asm.data, hdr + receivedBytes)` is correct.
- **Chunk bounds/timeout**: `receivedMask` dedupes duplicate chunks; `uint16_t` mask fits 16 chunks; timeout uses 64-bit `GetTickCount64` (no wraparound); `receivedBytes` sums to exactly `recordBytes` on completion.
- **Damage relay idempotence** (`ApplyRelayedHealth`): guarded by `es.dead`, `MirrorKilledLocally(e)`, `relayed == 0`, local `cur < 0`, engine dead flag, and `want == cur` (one write per real change). No revive-a-corpse path: `cur < 0` and `want <= 0` both return. No double-kill: when `es.dead` is set, the function returns before the relayed-death branch, and the snapshot death lane's own `!MirrorKilledLocally(best)` guard prevents a second kill. `GktAlreadyPushed`/`DeathAppliedRecently` prevent re-entry. Clean.
- **Ghost liveness** (`GhostTrack`/`ResolveEntityById`): `ResolveEntityById` verifies the returned object's own id reads back (`GetObjectID() != id → nullptr`), so an id re-issued by the registry (the "swap-and-pop" reuse the resolver comment warns about) degrades to a miss and drops the ref — no dangling. The auto-respawn then re-spawns. Clean.
- **Concurrency**: `g_asm`, `g_rxShadow`, `g_rxEpoch` are touched only in `RecvThread`; `g_remoteEntities` is written under `g_lock` (recv) and read under `g_lock` (`DrainRemote`); `g_localWorldId` is written on the frame thread and read on the recv thread, correctly `InterlockedExchange64`/`InterlockedCompareExchange64` (x86 tear concern handled); the `watchBlock` hash table (`s_watch`/`s_hash`, open addressing, `kHashCap=512`) runs only on the frame thread via `EntitySyncTick` and is append-only — no race, and the probe loop always terminates (≤320 slots < 512 buckets). Clean.
- **`watchBlock` hash correctness**: keyed on the watched pointer (4-byte aligned, `hashOf` uses `>>4`); entries never removed, matching `s_watch`'s append-only invariant; a freed ship's address reused by a new ship yields a CRC mismatch → full re-send, which is correct behaviour.
- **Ini defaults**: `DamageRelay`=0 (inert), `Diag`=0 (inert, see m2), `ShipHPSync`=0, `GhostMarkerSuppress`=1 (intentional default-on, scoped to the ghost clone only).
- **build stamp / `ship_sync.cpp` deletion**: `ship_sync.cpp` was a non-compiled reference file whose hull-HP claim was disproved; deletion is correct. The `[AC4Coop] build commit=... tree=...` line depends on `build_info.h` being generated at build time (`make_build_info.ps1`); stale/absent header is a build failure, not a runtime bug.

## Out of scope

`472ef95`, `67d039a`, `3d8be76` (spine-gate rules + RE unit rename/receipts) are build-time checker tooling and decomp receipts, not runtime mod code; they do not affect wire/lifetime/idempotence/gating/concurrency and were not deep-reviewed. `5f4b1a5`'s decision to *not* bump `NET_PROTO_VER` past 11 (no deployed proto-11 peer) is sound: the receive-side length check already structurally rejects a 560-byte stale build.

## Not verifiable without a live run

- M1's real-world frequency (needs a two-machine run with >1400 B snapshots and induced loss/reordering).
- m3's "shared `+0x3C`" frequency (needs the FUN_00503600 deep-copy semantics, i.e. an IDA look at the copy, or a live marker-icon observation).
- m4's cross-world acceptance window (needs a world-transition run).
- The uncommitted **proxy implementation** was **not reviewed** (nothing committed yet; only `shipMaxHP` plumbing that it will consume landed).
