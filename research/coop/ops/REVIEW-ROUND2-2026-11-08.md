# Adversarial code review — round 2 (commits f0128e8..9f73ac5)

Scope: `ref/AC4Coop`, committed code only. Reviewed diffs, not final files.
Commits: `590f68f` (A28), `f0128e8` (M1), `cb78403` (GhostProxy), `b120cfc` (review minors),
`c3ca579` (size-mismatch naming), `9f73ac5` (ghost sync latch).

## Verdict

**BLOCKER=0 MAJOR=1 MINOR=1 NIT=5**

---

## 1. Ghost sync latch (`9f73ac5`) — NIT

`kPeerLiveMs = 2000`, latch cleared in `OnFrameInner` when `!(now - g_ghostSyncMs) < 2000` or world
mismatch.

- **Lag spike / 20 Hz**: 2 s = 40 packet intervals at 20 Hz. A >2 s stall freezes the ghost in place
  (drive block `if (g_ghostShip && g_ghostHasSync)` is skipped) but does **not** despawn it — the
  despawn branch now requires `g_ghostPeerNoShip` ("Only an explicit 'peer not aboard' hides the auto
  ghost"). On resume, the next `ApplyRemoteState` re-sets the latch and teleports the ghost. Correct
  behaviour; the window is generous. Clean.
- **Hull-write skip**: the drive-path hull write *is* gated behind `g_ghostHasSync`, so a cleared latch
  skips it. This is **not** a stale-hull bug: the receive-path write in `ApplyRemoteState`
  (`g_ghostSyncHP != g_ghostAppliedHP` change-guard) runs on *every* fresh ship-valid packet and re-sets
  the latch first. During a stall there is no new HP to write, so "frozen with last hull" is the intended
  state. Clean.
- **Flap**: no per-frame flap. `ApplyRemoteState` stamps `g_ghostSyncMs` every 50 ms; `(now - ms) < 2000`
  is therefore always true while the peer talks. The latch clears once on >2 s silence and stays cleared
  (only `ApplyRemoteState` can re-set it), and it cannot re-arm with a mismatched world because
  `ApplyRemoteState` is itself inside the `rawSameWorld` gate. Clean.
- **NIT (doc)**: commit message and the `kPeerLiveMs` comment say "EntitySyncTick clears the latch", but
  the code runs in `OnFrameInner` (the frame hook), not `EntitySyncTick`. No functional impact; the
  statement is inaccurate.

  > **R2-NIT-1 — resolved 2026-11-08 (doc side).** This section already states the correct location
  > (`OnFrameInner`, line 15 above). The stale wording survives in exactly two places, both verified by
  > read at HEAD `fb82566` and both **inside `ref/AC4Coop/src/phase1.cpp`, not in this review**:
  > `:1248` "`EntitySyncTick` clears the latch when either no longer matches (see `kPeerLiveMs`)"
  > and `:1511` "liveness stamp: `EntitySyncTick` clears the latch when stale". The executable fact is
  > `:9660` `bool fresh = g_ghostSyncMs && (now - g_ghostSyncMs) < kPeerLiveMs;`, reached in the
  > frame-hook path (`:9655` "here, OUTSIDE that gate") — not in `EntitySyncTick`. Those two comments
  > are a **code-comment residue**, not a defect in this document; they are recorded here so the next
  > code session fixes them at the source (`9f73ac5`'s commit message cannot be edited).

## 2. `HostilityToPlayer` (`590f68f`) — CLEAN (one verification note)

- **Fast path safety**: `if (((BOOL(__cdecl*)(void*,void*))0x017114C0)(player, e)) return HOST_YES;`.
  The earlier finding is that a *failed* resolution returns **0**, not 1. That is exactly what makes the
  fast path safe: a `1` is only produced when the predicate resolved the relationship (genuine enemy), so
  trusting it is correct; the ambiguous `0` is the only value that needs the slow path (resolve both
  factions, else `HOST_UNKNOWN`). Consistent, fail-safe (`HOST_UNKNOWN == 0` so zero-init can never read
  as `HOST_NO`). **Note (NIT):** the load-bearing claim "0x17114C0 returns 1 only when it resolved BOTH
  factions" is a RE claim; if it were wrong (a spurious 1 on partial resolution) the fast path would
  misclassify. The slow path cannot catch that, since it only runs on 0. A one-line live probe
  (call with an unresolvable candidate, assert 0) would close this. Flagged as unverified-but-reasonable.
- **Local player / horse / corpse**: the local player's own body is skipped before the predicate
  (`if (e == player) continue;` in `CaptureGuards`), so it never reaches `HostilityToPlayer`. The player's
  horse resolves to the player's (allied) faction → `HOST_NO`; the corpse either resolves to the player's
  faction (`HOST_NO`) or is unresolvable (`HOST_UNKNOWN`). Neither can be `HOST_YES`. Clean.
- **NIT**: if `world->GetPlayer()` returns null transiently (respawn/load) and `HostileOnly=1`, every
  candidate classifies `HOST_UNKNOWN` and is rejected — an empty capture, not a crash (null-guarded).
  Default-off gate, so negligible.

## 3. Proxy id ring (`cb78403`) — MINOR

- **Oldest-overwrite eviction → duplicate a live source twice (MINOR).** `ProxySrcRemember` overwrites
  `g_proxySrcRing[g_proxySrcNext % 8]`. With ≥8 distinct source/ghost pairs and a 9th successful spawn,
  the oldest pair is evicted. On a later spawn the evicted source id no longer matches `ProxySrcUsed()`
  and can be re-selected and re-duplicated **while its earlier (hidden, not destroyed) duplicate still
  lives**. Consequence: an orphaned hidden ghost entity (memory leak, invisible) and a broken
  "one-duplicate-per-source" invariant. The code documents this as an accepted trade-off ("a source can
  become selectable again after an eviction - bounded, never a permanent blacklist"), so it is
  intentional, but it is a real bounded leak + semantic violation in a busy scene. A related, sharper
  case: `g_proxyGhostIds` (also 8 entries) is **never pruned**, so if a hidden ghost's id is evicted *and*
  the ghost is still present in `[mgr+0x3E8]`, it would win on tier (log-ratio ≈ 0 after hull re-match)
  and be re-duplicated (ghost-of-ghost). Whether a duplicate is even registered in `[mgr+0x3E8]` is
  exactly what the one-shot `ghostInList` log probes — unverified without a live run. Mitigation: prune
  `g_proxyGhostIds` in `ProxySrcPrune` (drop ids that no longer resolve) and/or raise the ring size, and
  treat "no candidate" as a reason to stop auto-spawning rather than re-selecting.
- **Backoff retry forever at 2 s (NIT).** `s_proxyDupFailUntil = nowMs + (250 << (sh-1))` caps at 2000 ms
  and resets only on success. A proxy that keeps failing (dup/hull-write) retries once per ghost lifetime
  indefinitely, and `s_proxyDupFails` grows without bound (`unsigned`, ~2^32 failures to wrap — years at
  2 s each). Harmless in practice. Note the two *other* failure modes (`no-candidate`, `no-peer-max`) do
  **not** set the backoff at all — but this does not cause a per-frame retry loop, because
  `SpawnGhostShip` always falls through to the Jackdaw fallback and returns a ghost, so the proxy path is
  entered once per ghost lifetime, not per frame.

## 4. Marker fallback (`b120cfc`) — CLEAN (effectiveness unverified)

- The fallback clears `+0x44` bit 0, `+0x30` (handle) and — new — `+0x26` (kind). All three are fields of
  the component **header** (offsets < `0x3C`). The shared sub-object is the *pointer at* `+0x3C`
  (`uint32_t shared = *(uint32_t*)(comp + 0x3C)`), a separately-allocated object referenced by value.
  Clearing the header bytes writes only the clone's own component; the shared sub-object is never written
  and never freed (the deactivate virtual, which would `free` it, is skipped on purpose). The source
  ship's marker is therefore untouched. Clean.
- **Note (NIT):** `if (shared)` is a *non-null* test, not a true "is this pointer shared with the
  source" test — pre-existing, not introduced here. And whether zeroing `+0x26` actually suppresses the
  draw (vs. the engine re-reading the kind from the still-intact shared sub-object) is unverified;
  the change is safe but its *effectiveness* for the shared case is not proven. Returning 1 instead of 0
  only changes the `suppressed` count in the log (the single caller `GhostMarkerScanArray` just does
  `++n`).

## 5. Size-mismatch naming (`c3ca579`) — CLEAN

- `sizeof(PlayerState)` is a compile-time constant; it cannot change mid-session. A correct (same-build,
  same-packing) peer sends exactly `sizeof(PlayerState)` bytes, so `n != sizeof(PlayerState)` never fires
  for it — no misreport. The check is gated `(!g_strictPeer || from.sin_addr.s_addr == g_peer...)`, so
  foreign traffic cannot trip the one-shot log or the counter under strict-peer. The receive buffer is
  16384 ≫ 576, so no truncation can fake a short datagram. Clean. The ledger already documents this
  correction (PROTOCOL-LEDGER.md line 190/196/201) and it matches the code.

## 6. `DEC_STALE` inflates `rejects` (`f0128e8`) — MAJOR (diagnostic semantics)

Confirmed by reading the receive dispatch (`net.cpp`):

```c
const bool entityPending = entityPkt && !entityOk && why == DEC_PENDING;
const bool accepted = playerPkt ? playerOk : entityOk;
...
if (!accepted && !entityPending) { const LONG rejects = InterlockedIncrement(&g_rxRejects); ... }
```

`DecodeEntityChunk` returns `fail(DEC_STALE)` for `dseq < 0` (a late chunk of a superseded snapshot).
`why == DEC_STALE` is **not** `DEC_PENDING`, so `entityPending == false`, `accepted == false`, and the
`g_rxRejects` increment runs. **Every benign out-of-order chunk is counted as a reject.**

- A late chunk is a normal UDP reordering artifact (the chunk's snapshot was superseded before the chunk
  arrived). With multi-chunk snapshots in a busy scene, this is the *only* way a dropped-but-harmless
  datagram reaches the counter, and it contradicts the `net.h` invariant added in the same commit range:
  "All of them are 0 on a well-formed link."
- The runbook/ledger treats the reject path as load-bearing ("The reject path is the safety net, so it is
  a test obligation" — PROTOCOL-LEDGER.md:32; "No 'R' cell is silent … the same counter" — :269). An
  unaccounted reject source makes a non-zero `rejects` ambiguous: operator cannot distinguish "peer build
  differs / malformed" from "network reordered a chunk". This is the same class of issue the project has
  already corrected twice (`c3ca579` size-mismatch, `1979075` ledger reject claim), so it is in-scope for
  correctness.
- Severity is MAJOR-not-BLOCKER because it corrupts a diagnostic, not state: nothing is misapplied (the
  drop is the correct M1 fix), and on a clean LAN reordering is rare, so practical frequency is low.
- **Fix:** exclude `DEC_STALE` from the reject count exactly like `DEC_PENDING` (a reordering deferral,
  not an error), or add a dedicated `g_rxStale` counter surfaced on the `[Net]` line, so `rejects`
  retains its "protocol error" meaning. One-line change in the `!accepted && !entityPending` gate.

## 7. Other findings from the diffs

- **NIT — `s_worldConfirmed` is one-shot and never resets (`b120cfc`).** After the first
  sender↔local non-zero world match, `s_worldConfirmed` stays true forever. On a *later* world
  transition, if the local side loads before the peer, the peer's `worldId == 0` entity datagrams become
  `DEC_WORLD` ("a sender that still reports 0 cannot prove it is looking at the same world as us"). The
  effect is a brief self-healing desync during the peer's load screen, and the comment documents the
  trade-off explicitly. No crash, no wrong apply. Acceptable, but worth noting it is a *regression* vs.
  the pre-`b120cfc` "0 always tolerated" behaviour, not a pure hardening.
- **NIT — `s_scopeCaps` under-counted on early return (`590f68f`).** `++s_scopeCaps` sits after the
  candidate loop, but `CaptureGuards` has `if (!world) return;` before it, so a null-world frame skips
  the increment and `sentPerCap` (`s_scopeSent / s_scopeCaps`) is slightly inflated that frame.
  Diagnostic-only; `s_scopeCaps ? … : 0.0` guards the division.
- **Checked clean:** no double hull writes (receive path and drive path are both change-guarded on
  `g_ghostAppliedHP`); no unguarded deref in the new code (all new reads are inside `__try`/`readable`
  or null-guarded — `HostilityToPlayer` guards `player`/`e`, the proxy selector guards `se`/`hc`/vt,
  `SeqDiff`/chunk placement are bounds-checked by `off + chunkBytes > sizeof(g_asm.data) - hdr`); no
  unbounded growth beyond the two `static unsigned` failure counters above; the removed `IsEnemyOfOwner`
  has no dangling references. The `ENTITY_CHUNK_MAX_TOTAL = 12` static_asserts are self-consistent
  (ceil(16352/1368)=12; 11·1368=15048 < 16352) and the RFC-1982 `SeqDiff` is correct for |Δ|<2^31.

---

*Note on unverified items:* the `ghostInList` premise (whether a duplicate appears in
`[mgr+0x3E8]`), the `0x17114C0` "1 ⇒ both factions resolved" claim, and the effectiveness of the
`+0x26` kind-byte clear in the shared-sub-object case all require a live probe; each is called out above
and none is asserted as fact.
