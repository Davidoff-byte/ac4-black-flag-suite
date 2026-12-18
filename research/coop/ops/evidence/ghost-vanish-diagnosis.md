# Ghost ship: "spawns and then disappears" — mechanism table, log signatures, decision tree

Symptom under investigation: **the ghost ship appears, then stops being visible / stops being driven.**
Scope: diagnosis only. No IDA, no build, no run. Every row below is grounded in the evidence files named
at the end plus the **current** source in `ref/AC4Coop/src/phase1.cpp`, read this session.

**Line-number drift.** `ghost-liveness-r4.md` warns that its `:NNNN` values moved ~+227 lines during its
own session, and `world-transitions.md` is +26…+31 behind the current tree. **Every line number in this
document was read directly from the tree on disk this session** and is current as of this writing; the
older documents' numbers are not reused.

**Status vocabulary**

| status | meaning |
|---|---|
| **ELIMINATED** | the evidence proves this mechanism cannot fire |
| **LATENT** | the mechanism is real in the code but needs an abnormal/unproven state to arm |
| **CANDIDATE** | it can fire in a normal co-op session (with the ghost feature enabled) |

---

## 0. Preconditions — check these before anything else

The ghost only exists at all when **all** of the following hold (`phase1.cpp:9159`, `8876`, `8884`,
`9453`):

1. `Net::Enabled()` — the whole block including the ghost is inside `if (Net::Enabled()) {` at `:9159`.
2. `s_shipGhost != 0` — `static int s_shipGhost = 0;   // ini [Coop] ShipGhost - ghost-ship clone
   (default OFF; fragile on world travel)` (`:8876`); read once from the ini at `:8884`.
3. `g_ghostHasSync != 0` — set only in `ApplyRemoteState` when the peer packet has a valid ship
   (`:1471`, `:1479`).
4. `!g_ghostShip` — nothing is spawned while a ref already exists (`:9453`).

**Measured config fact:** every shipped ini inspected contains `ShipGhost=0` (`ops/release.ini:92`,
`dist/2pc-kit-2026-10-31/*.ini` has no key → default 0, `dist/*/AC4Coop*.ini:20-24`), and
`ref/AC4Coop/AC4Coop.ini` has **no `ShipGhost` key at all** (only `Enabled=1` at `:185`) → default 0.
`STATUS-TRUTH.md` §3 likewise records "`[Net] Enabled=0` in the live ini (`COOP-FEATURES.md` headline),
so none of these has been exercised in the deployed configuration." **A run that shows a ghost at all
therefore has a hand-edited ini.** Confirm `ShipGhost=1` and `[Net] Enabled=1` in the *live* ini before
reading any of the mechanisms below; with `ShipGhost=0` there is no ghost to vanish (M6).

---

## 1. Mechanism table

Every path in the current code that can stop the ghost being rendered or being driven.

| ID | mechanism | exact condition (code) | log line it produces | status |
|---|---|---|---|---|
| **M1** | Liveness null-out, **mint-band / id-namespace** cause | `g_ghostShip && g_ghostObjId` → `ResolveEntityById(g_ghostObjId) != (Entity*)g_ghostShip` (`:9439-9441`), *because a minted id is not in the registry* | `[ShipSync] ghost entity gone (id=%016llX) -> drop ref` (`:9442`) | **ELIMINATED** |
| **M2** | Liveness null-out, **sentinel short-circuit** cause | same site; `0x00A1F160` source 1 returns `entry+8 == 0` as a *hit* because `arg1 = 0`, so sources 2/3 are never reached | same as M1 | **LATENT** |
| **M3** | Liveness null-out, **registry service down** | `ResolveEntityByIdRaw` returns `nullptr` when `*(void**)0x04DD601C == nullptr` (`resolve` quoted in `ghost-liveness-r4.md` §3.1) | same as M1 | **LATENT** |
| **M4** | Liveness **SEH exception** | fault inside `ResolveEntityById` / `readable(obj,8)` / `GetObjectID()`, caught by `__except` (`:9446`) | `[ShipSync] ghost liveness EXCEPTION code=0x%08X` (`:9447`) | **LATENT** |
| **M5** | Liveness null-out, **id now names a different object** | same site; after a world change the id is re-resolved to a *different* entity (ids are a minted 32-bit counter, "Stable across a respawn: **NO**" — `entity-id.md:177`) | same as M1 | **CANDIDATE** |
| **M6** | Auto-spawn never armed | `s_shipGhost == 0` (ini `ShipGhost=0`, default) or `Net::Enabled() == 0` → `:9453` never runs | none (no `[ShipSync]` line at all) | **CANDIDATE** |
| **M7** | Auto-spawn **fails silently** | `GhostTrack(SpawnGhostShip())` with a null result (`:9454`); only *manual* spawn logs failure (`[ShipDup] spawn failed` `:2559`); the auto branch's success log is inside `if (g_ghostShip)` (`:9455`) | none — silent; retried **every frame**, no throttle | **CANDIDATE** |
| **M8** | **World gate does not cover the ghost** | no `worldId`/`sceneKey` test anywhere in `:9439-9458`; `g_ghostHasSync` clears only at `:1490`, inside `ApplyRemoteState`, which is called only at `:9408`/`:9427` under `if (localOk && peerPresent && stable > 60 && !loading)` (`:9340`) **and** `if (g_puppet)` (`:9366`) **and** same-world/`remoteSceneOk` (`:9375-9376`) | none directly; `[Net] scene change: … -> puppet %s` (`:9280`) and `[Net] puppet world changed … -> despawn` (`:9318`) mark the transition, but nothing logs for the ghost | **CANDIDATE** |
| **M9** | `DespawnGhostShip` from **peer disembark** | `!g_ghostHasSync && g_ghostAuto && g_ghostShip` (`:9456`) → `DespawnGhostShip()` (`:9457`) → ghost moved to `(0, -100000, 0)` (`:2575-2577`) | `[ShipSync] ghost ship hidden (%p) [no RemoveEntity]` (`:2578`) | **CANDIDATE** |
| **M10** | `DespawnGhostShip` from **F11** | `g_ghostDespawnReq` consumed each tick (`:9097`); F11 is the only bound key for it (`puppet-validity-and-keys.md` §C6 table) | `[ShipSync] ghost ship hidden (%p) [no RemoveEntity]` (`:2578`) | **CANDIDATE** |
| **M11** | **Drive-loop SEH** | `((Entity*)g_ghostShip)->SetGlobalMatrixInternal(&m, true)` (`:9484`) faults → ref dropped but **`g_ghostObjId`/`g_ghostAuto` are not cleared** (`:9490`) | `[ShipSync] drive EXCEPTION code=0x%08X` (`:9488`), up to 60 Hz | **LATENT** |
| **M12** | **Proxy hull-identity failure hides a fresh clone** | `GhostProxy=1`, `SelectProxySource` returns a ship, `DuplicateShip` succeeds, `GhostSetHullIdentity` returns false → clone moved to `(0,-100000,0)` and **not returned** (`:2263-2286`) | `[GhostProxy] pick …` (`:2255`) then `[GhostProxy] fallback reason=hull-write-failed` (`:2285`, throttled 1 s); plus `[GhostProxy] hull-readback FAIL …` (`:1207`/`:1217`) and `[GhostProxy] hull-prewrite …` (`:1205`) | **CANDIDATE** |
| **M13** | **Marker-suppression side effect** | `GhostSuppressPlayerMarker(dup)` (`:2212`) walks components and clears marker fields only (`:2118-2134`) | `[GhostMarker] suppressed=%d kind=%d handle=%08X` (`:2134`); `[GhostMarker] walk EXCEPTION 0x%08X` (`:2132`) | **ELIMINATED** (as a *mesh* disappear) |
| **M14** | **Hull-HP write → zero-health destroy** | `WriteShipHullHPRaw(g_ghostShip, g_ghostSyncHP)` (`:9481`) is a **raw field write** at `GcLShip+0xD0`; the proxy path clamps `current` to `[1.0, peerMax]` "so the write can never fire the zero-health destroy" (`:1193-1194`) | `[ShipHPSync] want=%.1f applied=%.1f ghost=%08X gcL=%08X` (`:9478`, every 30th frame) | **ELIMINATED** |
| **M15** | **Engine streamer reclaims the clone** | the comment at `:9435` asserts "the engine/streamer can free the clone on a world change"; nothing in the mod performs it | (feeds M5; no direct line) | **LATENT** |

Totals: **CANDIDATE = 7, LATENT = 5, ELIMINATED = 3.**

---

## 2. Why each status — the quoted reason

**M1 — ELIMINATED.** `ghost-liveness-r4.md` verdict: *"R4 is not real. A minted id (`hi == 0`) is
registered in the id→object map by the mint path itself and resolves through `0x00A1F160`, the function
the mod actually calls. `ResolveEntityById` therefore cannot return `nullptr` for a live minted ghost,
and the per-frame null-out … cannot fire for that reason."* Proof: `sub_A1F2F0` → `sub_A1EAE0` writes
`(lo,0) → object` unconditionally ("**mint → `0x00A1F2F0` → `0x00A1EAE0`, unconditional**"), and
`0x00A1F160` source 3 reads that same map (`a1dc06 mov ecx,[ecx]`). §3.3: *"there is **no** input for
which a live minted ghost makes `ResolveEntityById` return `nullptr`."*

**M2 — LATENT.** `resolver-shortcircuit.md` one-liner: *"the scan is **per-entry** … but `0xA1F160`
passes the *owner selector* `0` — so the first entry whose `+8 == 0` is returned as a **hit** … That is
a real structural short-circuit. It needs an array entry with a null `+8` to fire, and the only writer
that can produce one is the null-object path of `sub_A20230` … reached only when its sole caller's
wrapper allocation returns 0."* Verdict §4: *"a **latent, wide-blast-radius defect that requires an
allocator failure to arm**, not a live cause of resolution loss on its own."*

**M3 — LATENT.** The guard is in the mod's own wrapper: `if (*(void**)0x04DD601C == nullptr) return
nullptr;` (`ghost-liveness-r4.md` §3.1). No evidence file establishes that this pointer is ever null
while a ghost exists — `ghost-liveness-r4.md` UNPROVEN 3 covers only `byte_27F4AC6`, and concludes
self-consistency (if the id system is off, `GetObjectID` returns 0 and the probe is skipped). The
*service pointer* case is not covered by any probe.

**M4 — LATENT.** The site is SEH-guarded and clears the ref on any fault (`:9446-9451`). Nothing in the
evidence shows a fault occurring on a live, still-valid clone; it would need a partially-torn object.

**M5 — CANDIDATE.** The probe is an *equality* test against a recycled key. `entity-id.md:177`
(quoted in `puppet-validity-and-keys.md` §A3): *"Stable across a respawn: **NO**. The id is bound to the
object pointer as a map key and is minted…"*, and it is a 32-bit counter (`HandleManager+0x8`). A world
change is a normal event (`world-transitions.md` headline: *"No world-change event and no scene-change
handler for entities, slots, the ghost ship or the puppet"*), so the id→object map can name a different
object by the time the probe runs. Note the consequence is not merely "drop": `:9453` respawns in the
**same tick**, which is the visible spawn/drop loop.

**M6 — CANDIDATE.** `ShipGhost=0` is the default and the shipped value (see §0). `Net::Enabled()` gates
the entire block. Both are normal configurations; the symptom "it appears" only excludes this row if
the user has actually edited the ini.

**M7 — CANDIDATE.** There is **no log** on the auto-spawn failure path — the manual path has
`[ShipDup] spawn failed (not aboard?)` (`:2559`) but the auto path only logs on success (`:9455`).
`SpawnGhostShip` can return `nullptr` from four ordinary states: no world / no player / no
`GetHuman` (`:2232-2235`), and the outer `__except` (`:2306-2308`). Because the branch is not gated on
`localOk`/`loading`, it runs during loads; the retry is unthrottled (`:9453-9454`).

**M8 — CANDIDATE.** Verified by reading the enclosure: the ghost block at `:9433-9458` is inside
`if (Net::Enabled())` only — the `if (localOk && peerPresent && stable > 60 && !loading)` block closes
at `:9432`. So the ghost is spawned and driven with **no** peer-presence, world, or scene test. Two
consequences, both evidence-backed:
 * `g_ghostHasSync` is cleared **only** at `:1490`, inside `ApplyRemoteState`, which (above) runs only
   while a puppet exists and the peer is present/same-world. `world-transitions.md` row 8: *"`g_ghostHasSync` …
   **NO (latches)** … the last value freezes at 1."* The peer-disembark despawn at `:9456` therefore
   cannot fire after a gate-out, and the ghost keeps being spawned/driven.
 * `g_ghostSyncPos/Quat` are written only at `:1472-1478`. After the gate closes they are **stale**, and
   `:9471` drives the ghost to them every frame. A ghost spawned at the local Jackdaw and then driven to
   a stale (old-world / pre-teleport) coordinate reads on screen as "appeared, then gone".
 `world-transitions.md` §4 gap 2 states the same: *"Ghost ship is never invalidated (rows 6-10). Needs
 the same treatment the puppet gets, plus a worldId/scene compare in the auto-spawn branch."*

**M9 — CANDIDATE.** The only non-input despawn. It requires `!g_ghostHasSync` **and** `g_ghostAuto` —
i.e. the peer's latest applied packet said "not on a ship" while the peer was present with a puppet.
`DespawnGhostShip` does not destroy: *"We do NOT World::RemoveEntity the clone … Move it far away
instead and clear `g_ghostShip`"* (`:2563-2566`), which is exactly a visible vanish at `(0,-100000,0)`.

**M10 — CANDIDATE.** User input only (`:9097`, F11 per `puppet-validity-and-keys.md` §C). Included
because it produces the identical line to M9 and must be excluded explicitly.

**M11 — LATENT.** The drive is the only place a *freed* clone is called virtually, and it is SEH-guarded
(`:9483-9491`). To arm, `ResolveEntityById` must still return an equal pointer (so M1/M2/M3/M5 did not
fire) while `SetGlobalMatrixInternal` faults — a partially-torn object. Also note the state bug: `:9490`
clears `g_ghostShip` and `g_ghostAppliedHP` but **not** `g_ghostObjId`/`g_ghostAuto`, so the next tick
respawns and `g_ghostAuto` stays set.

**M12 — CANDIDATE.** Code path read in full: `:2263` fails → `:2275-2279` moves the clone to
`(0,-100000,0)` → `:2285` logs → returns nothing for the clone (falls through to
`return DuplicateShip(shipEnt)` at `:2305`, i.e. a *second* clone from the local ship). So one invisible
clone is created and hidden per attempt, throttled by `s_proxyDupFailUntil` (`:2282`). Requires
`Coop:GhostProxy=1` (default 0, `:1098-1101`).

**M13 — ELIMINATED (as a mesh disappear).** The function only touches marker-component fields; the
proven layout is `+0x26` kind, `+0x44` bit 0 "registered", `+0x30` handle, `+0x38` owner id, `+0x48`
subject, `+0x74` override (`ghost-identity.md` §2), and the mechanism is event-based:
*"the ghost gets a player icon because a duplicated component registers a `PLAYER_MARKER_ADD` marker,
not because any field makes the entity *be* the player's ship"* (`ghost-identity.md` UNPROVEN-5).
Nothing in that evidence ties any of these fields to entity render visibility. **If the user means the
HUD/minimap icon rather than the mesh, this row is the expected behaviour, not a defect** — and it has
its own line (`[GhostMarker] suppressed=%d`), emitted once per spawn.

**M14 — ELIMINATED.** The peer HP reaches the clone through `WriteShipHullHPRaw` (`:1486`, `:9481`),
which is the raw `GcLShip+0xD0` field write shipped because *"the setter faults on a duplicated
`GcLShip`"* (`STATUS-TRUTH.md` §3, row "Ghost hull HP … `be70248` (raw field …)"). A raw field write
cannot fire the setter's zero-health event. The proxy path additionally clamps: *"`>= 1.0` so the write
can never fire the zero-health destroy"* (`:1193-1194`), and refuses to register a clone whose max could
not be established (`:2263`, `:2270-2274`).

**M15 — LATENT.** Only a comment asserts it (`:9435`: *"the engine/streamer can free the clone on a world
change"*); `world-transitions.md` U2 says the same behaviour is asserted by a comment and never probed
(*"If the address is reused by another ship, it silently drives the wrong ship instead of faulting"*).
It is the *cause* behind M5, not an independently observable mechanism.

---

## 3. Log signatures — what a run would show, and what absence proves

All strings below are **verified literals** from the current tree. Tag census taken this session
(`Select-String` over `ref/AC4Coop/src/*.cpp,*.h`): `[Net]` 56, `[GhostProxy]` 15, `[ShipSync]` 13,
`[Health]` 13, `[GhostMarker]` 4, `[HB]` 1.

> **Tag correction.** The dispatch's `[Net] rx/size mismatch` is **not** a literal in the tree. The real
> ones are `[Net] player packet SIZE MISMATCH n=%d expected=%d (peer build differs; protoVer=%u)` and
> `[Net] rx rejects=%ld protoMismatch=%ld sizeMismatch=%ld (datagrams dropped without applying state)`
> (`net.cpp:506-509`, `:527`). Do not use the dispatch spelling as an oracle.

Samplers that bound the timeline without any new code:

| line | period | fields that matter here |
|---|---|---|
| `[HB] tick=%llu net=%d entSync=%d host=%d world=%p` (`:9154`, unconditional, before every gate) | 30 s | `net`, **`world=` pointer** — a change here timestamps a world transition |
| `[Health] net=%d peerMs=%u proto=%u bind(…) ents(sent=%u recv=?) ships(ghost=%d hpWant=%.1f hpApplied=%.1f) dmgRelay=%d rejects=%u protoMismatch=%u world=%08X scene=%08X` (`:9238-9245`) | 10 s | **`ships(ghost=%d)` is the single best "does the ref exist" sampler**; `world`/`scene` here are `local.worldId`/`local.sceneKey` |

Per-mechanism signature:

| ID | signature if it fired | what the **absence** of that signature proves |
|---|---|---|
| M1/M2/M3/M5 | `[ShipSync] ghost entity gone (id=…) -> drop ref` **interleaved** with `[ShipSync] auto-spawned ghost ship %p` — the pair repeating at frame rate (`:9442` + `:9455`) | If this pair never appears, the liveness probe did not drop the ref → M1/M2/M3/M5 are all out, and the vanish is M6/M7/M8/M9/M10/M11/M12. `ghost-liveness-r4.md` §5 states exactly this: *"if the user's report corresponds to this code path, the `[ShipSync] ghost entity gone` line must appear (repeatedly) … If it does not appear, the despawn is elsewhere."* |
| M4 | `[ShipSync] ghost liveness EXCEPTION code=0x…` (`:9447`) | no fault in the registry read |
| M6 | **no `[ShipSync]` line at all**, and `[Health] … ships(ghost=0)` forever; `[HB] net=1` | `[Health] ships(ghost=1)` at least once proves the ref existed → M6 out |
| M7 | also silent. Distinguish by *rate*: `[Health] ships(ghost=0)` on every 10 s line while `[HB] net=1` and no `[GhostProxy] fallback …` | see §4 step 5 — needs the probe in §5 because both M6 and M7 are silent |
| M8 | `[Net] scene change: localKey=… peerKey=… -> puppet hidden` and/or `[Net] puppet world changed (… -> …) -> despawn` (`:9280`, `:9318`) with **no** `[ShipSync]` line between them and the vanish; `[HB] world=` changing; `[Health] world=`/`scene=` changing | if `[HB] world=` never changes across the vanish, the vanish is not a transition → M8 out |
| M9 | `[ShipSync] ghost ship hidden (%p) [no RemoveEntity]` (`:2578`) | if absent, `DespawnGhostShip` did not run → M9 *and* M10 out (both funnel through the same line) |
| M10 | same line as M9; distinguishable only by correlation with an F11 keypress (no log at `:9097`) | — |
| M11 | `[ShipSync] drive EXCEPTION code=0x…` (`:9488`), high rate; `[ShipSync] driving ghost to (…, …, …)` (`:9486`, every 64th frame) present until the fault | `driving ghost to` lines continuing past the vanish proves the drive did **not** stop — a render/visibility problem, not a lifecycle one |
| M12 | `[GhostProxy] pick src=… ` then `[GhostProxy] fallback reason=hull-write-failed` (or `dup-failed` / `no-candidate` / `no-peer-max`), ≤1/s | no `[GhostProxy] fallback …` line → the proxy path is not the one failing |
| M13 | `[GhostMarker] suppressed=%d kind=%d handle=%08X` (once per spawn) | `suppressed=0` means no marker was touched at all |
| M14 | `[ShipHPSync] want=… applied=…` only when `ShipHPSync=1`; `applied` stuck ≠ `want` | — |

**Expected-vanish ordering** (M9, the well-behaved case): the peer's last applied packet reports
"not aboard" → `ApplyRemoteState` sets `g_ghostHasSync = 0` (`:1490`) → same or next tick the
`else if` at `:9456` fires → `[ShipSync] ghost ship hidden`. So a *single* hidden line followed by no
respawn is the designed behaviour; a **repeating hidden↔spawned pair** is a loop.

---

## 4. Decision tree — cause from one run

Work top-down; stop at the first branch that matches. "Vanish" = the moment the ghost stops being
visible.

```
0. Live ini: [Coop] ShipGhost=1 and [Net] Enabled=1 ?
   NO  -> M6. The ghost cannot have been spawned by this build; the "spawn" was
          a manual F12 / old build. Stop.
   YES -> 1

1. grep "ghost entity gone" : present AND paired with "auto-spawned ghost ship" ?
   YES -> liveness loop. Go to 2.
   NO  -> 4.

2. Does "ghost liveness EXCEPTION" also appear?
   YES -> M4.
   NO  -> 3.

3. Does the run also contain a world change at the same time
   ("[HB] world=" changed, or "[Net] scene change"/"puppet world changed") ?
   YES -> M5 (id recycled / clone reclaimed across the boundary; M15 is the mechanism).
   NO  -> M2 or M3. Distinguish with the probe in §5 (resolved=null vs resolved=other).
          Order of likelihood is not established by any evidence file: say "M2/M3, unresolved".

4. grep "ghost ship hidden" : present ?
   YES -> M9 or M10. Correlate the timestamp with an F11 press.
          No keypress in the window -> M9 (peer disembarked).
          Keypress             -> M10.
   NO  -> 5.

5. grep "drive EXCEPTION" : repeated ?
   YES -> M11.
   NO  -> 6.

6. Do "[ShipSync] driving ghost to (x, y, z)" lines stop at the vanish, or do
   the coordinates jump far away / to a stale position?
   STOP / far jump -> M8 (no world/scene invalidation; stale g_ghostSyncPos), corroborated by
                      "[HB] world=" or "[Health] world=/scene=" changing at that moment.
   CONTINUE at sane coords -> the ghost is still alive and driven: this is a RENDER
                      visibility problem, not a lifecycle one. Only M13 is proven
                      render-adjacent (and it is marker-only), so this outcome is
                      UNPROVEN and needs the §5 probe. Do not guess.
   NO "driving ghost to" lines at all -> 7.

7. "[GhostProxy] pick" followed by "fallback reason=…" ?
   YES -> M12 (hull-write-failed) / M7 (dup-failed, no-candidate, no-peer-max).
   NO  -> 8.

8. No [ShipSync] line ever, [Health] ships(ghost=0) on every line -> M7
   (silent auto-spawn failure). M6 was excluded at step 0.
```

Shortest path in practice: **`grep -c "ghost entity gone"` first** — it is the only mechanism with a
per-frame, unmissable signature, and its presence/absence splits the whole tree in one command
(`ghost-liveness-r4.md` §5 calls this "the cheap, no-new-code log discriminator").

---

## 5. The two causes one run cannot separate, and the probe that does

**M2 vs M3** (both produce `[ShipSync] ghost entity gone` with `resolved = nullptr`, no world change).
The evidence cannot distinguish "source 1 short-circuited on a sentinel slot" from "the registry service
pointer was null": neither was probed live (`resolver-shortcircuit.md` UNPROVEN 1/6; the `0x04DD601C`
null case is not covered anywhere).

**Probe — one line, at the existing drop site (`:9441-9444`), throttled to 1 s.** It distinguishes all
of M2 / M3 / M5 in a single run, because it prints what the resolver actually returned:

```cpp
{ static uint64_t s_lvLast = 0; uint64_t lvNow = GetTickCount64();
  if (lvNow - s_lvLast >= 1000) { s_lvLast = lvNow;
    L("[ShipSync] liveness id=%016llX resolved=%p ghost=%p objId0=%d\n",
      (unsigned long long)g_ghostObjId, (void*)ResolveEntityById(g_ghostObjId),
      g_ghostShip, g_ghostObjId ? 0 : 1); } }
```

Reading it: `resolved=(nil)` → M2 or M3 (then check `*(void**)0x04DD601C` in the same line to split
them, or add `L("… svc=%p\n", *(void**)0x04DD601C)`); `resolved=` a *non-null, non-ghost* pointer → M5.

**Second probe (only if step 6 of the tree returned "still driven").** M7 is the only fully silent
candidate. One line on the auto-spawn failure path, which today has none:

```cpp
void* g = SpawnGhostShip();
if (!g) L("[ShipSync] auto-spawn failed hasSync=%d proxy=%d peerMax=%.0f\n",
          (int)g_ghostHasSync, GhostProxyEnabled(), (double)g_ghostPeerMaxHP);
GhostTrack(g);
```

Without this line, "the ghost never spawned" and "the ghost spawned and was then removed by a mechanism
that logs nothing" are indistinguishable in the log — the same class of blind spot the `[HB]` heartbeat
was added to fix (`:9146-9148`).

---

## 6. UNPROVEN — do not build on these

1. **Which mechanism actually fired.** No mod log was reviewed in any evidence pass
   (`ghost-liveness-r4.md` §7.5: *"No mod log reviewed; the discriminator in §5 is the check to run"*).
   This document is a decision procedure, not a verdict.
2. **Whether the engine frees or reclaims the clone on a world change** (M15). Asserted by the code
   comment `:9435` and repeated in `world-transitions.md` §3.1/U2; never probed. If it does not, a
   cross-world ghost simply stays in the old world and is never rendered — same symptom, no log.
3. **Whether `*(void**)0x04DD601C` can be null while a ghost exists** (M3). The wrapper returns
   `nullptr` on it; no evidence file probes this pointer.
4. **Whether the allocator can return 0**, arming the sentinel short-circuit (M2).
   `resolver-shortcircuit.md` UNPROVEN 1: *"Whether `sub_A085B0`/`sub_4061F0` can return 0 in a live
   process … If they can never fail, the trigger is unreachable."*
5. **The id-recycle window** (M5). `entity-id.md:177` proves the id is not stable across a respawn and
   is a 32-bit mint ("ids … can be recycled after a long session" — `puppet-validity-and-keys.md` §A3);
   how quickly a recycled id can collide with the ghost's is unmeasured.
6. **Whether the shipped/live ini has `ShipGhost=1`.** §0 shows every shipped ini at 0 or absent, and
   `STATUS-TRUTH.md` §3 records the deployed ini as `Net Enabled=0`. Both must be confirmed from the
   user's live ini before interpreting any symptom.
7. **Whether the "disappearance" is the mesh or the HUD icon.** M13 shows the marker is removed by
   design; no evidence ties marker fields to mesh visibility, but equally no probe exists that watched
   the meshes of a live ghost (`ghost-identity.md` UNPROVEN-1/2/5).
8. **`byte_27F4AC6` at runtime** and whether `SpawnGhostShip`'s clone is minted or carries an authored id
   (`ghost-liveness-r4.md` §7 UNPROVEN 3/4). Both are irrelevant to M1's elimination but would change the
   `objId0` reading in the §5 probe.
9. **`[GhostProxy] ghostInList=%d n=%d g_ghostShip=%p g_ghostObjId=%u`** (`:2783`) is logged once per
   process (`static bool s_ghostInListLogged`), so its absence after a restart-and-respawn says nothing.
   Do not read it as a liveness signal.

---

## 7. Sources

`ghost-liveness-r4.md` (R4 refutation; §5 discriminator; §7), `resolver-shortcircuit.md` (§1 scan,
§2 sequencing, §3.2/§3.3 writers, §4 verdict, §5 UNPROVEN), `ghost-identity.md` (§2 marker field layout,
§3 minimal clear set, UNPROVEN-1/2/5), `puppet-validity-and-keys.md` (§A3 predicate + id lifetime,
§C key map), `world-transitions.md` (§1.3 no handler, §2 invalidation rows 6-10, §3.1 ghost drive,
§4 gap 2), `ghost-identity-by-proxy.md` (§1.2 duplicate does not carry `+0xB4`/`+0xD0`),
`selection-budget.md` (§1.1 capture/send surface), `STATUS-TRUTH.md` (§3 implemented-but-unverified,
`[Health]` and deployed-ini columns), and `ref/AC4Coop/src/phase1.cpp` as read this session.
