# Performance budget & authority model — AC4 Black Flag co-op

Plan items **X12** (performance budget) and **X17** (authority model).
Static analysis of `ref/AC4Coop/src/phase1.cpp` (9,197 lines) and `ref/AC4Coop/src/dllmain.cpp`
(584 lines). **No code was changed.** Every number below is either computed from a constant quoted
from the source, or explicitly marked *not measured*.

> Rule applied here: no inference stated as fact. Where the workload depends on a runtime quantity
> (world entity count, naval ship count) the formula is given with the constant that must be
> measured, not a guess.

---

# PART A — X12 performance budget

## A.1 Lane inventory

## Measured snapshot rate and byte cost — authoritative (2026-11-09)

Settled from code in `ops/evidence/static-closures-p2-p6.md` §4 (P3). These figures supersede any
earlier "20 Hz" assumption in this document: at 60 and 30 fps the `[Net] SnapshotHz` key **does not
bind**, and the 6-frame throttle in `EntitySyncTick` is the limiter.

Two gates in series, both enclosing `CaptureGuards` + `Net::SendEntities`:

1. frame gate — `if (++tick < 6) return;      // ~10 Hz throttle (60fps / 6)` (`phase1.cpp:5738-5740`);
2. `[Net] SnapshotHz` gate — `snapInterval = g_snapHz > 0 ? (1000u / (uint32_t)g_snapHz) : 0u` with
   `s_lastSnapMs` (`phase1.cpp:5811-5820`); `g_snapHz` default **20**, clamped 1..60.

Effective rate *(derived)*:

```
effective Hz = min( fps / 6 , g_snapHz )
```

| fps | 6 frames | effective | why |
|---|---|---|---|
| 60 | 100 ms | **10.0 Hz** | the 50 ms `SnapshotHz` interval is always already satisfied — the 20 Hz key **never binds** |
| 30 | 200 ms | **5.0 Hz** | same, slower |
| 144 | 41.7 ms | 20 Hz | the key only binds above ~120 fps (6 frames < 50 ms) |

Byte cost per snapshot *(derived from `net.cpp:255-263`, chunk constants `net.cpp:120-125`:
record = 52 B, `ENTITY_CHUNK_MAX = 1400`, `ENTITY_WIRE_HEADER_SIZE = 32`, `ENTITY_CHUNK_DATA =
1368`, one 32 B header per chunk, `chunks = ceil(50 × records / 1368)`)*:

| case | records | record bytes | chunks | wire B/snapshot | @10 Hz | @5 Hz |
|---|---|---|---|---|---|---|
| ≤128 entities @ 52 B (worst case) | 128 | 6,656 | 5 | 6,816 | **68,160 B/s** | 34,080 B/s |
| default `SyncMaxEntities=32` @ 52 B | 32 | 1,664 | 2 | 1,728 | **17,280 B/s** | 8,640 B/s |
| 128 corpses, steady state (17 B) | 128 | 2,176 | 2 | 2,240 | 22,400 B/s | 11,200 B/s |

Consequences for any budget arithmetic below:

- **65 wire epochs ≈ 6.5 s at 60 fps, ≈ 13 s at 30 fps** (65 encoded datagrams ÷ effective rate), not
  3.25 s as the "20 Hz" assumption would give.
- The worst case is **68,160 B/s** (544 kbit/s) at 10 Hz with 128 entities — roughly **4×** the
  figure an earlier 5 Hz assumption would produce for the same scene.
- The corpse row (17 B) is the steady state; it becomes 45 B/record (`+EF_POS`, `+EF_QUAT`) while the
  body is still falling. Any corpse-heavy scene must be costed from the 52 B row, not this one.

---


Rate derivation, once, so the table can use it (kept as originally written; the figures above are the
authoritative ones):

| Fact | Evidence |
|---|---|
| Frame hook = every player-update frame | `phase1.cpp:8189-8198` (`OnFrame` → `OnFrameInner`, `if (!isPlayerUpdate(...)) return;`) |
| Frame rate assumed by the code itself = 60 fps | `phase1.cpp:4875` (`// ~10 Hz throttle (60fps / 6)`), `:2620` (`// ~10 s at 60 fps`) |
| `EntitySyncTick` is called **every frame** but returns unless `++tick >= 6` | `phase1.cpp:8500`, `:4874-4876` → **~10 Hz** |
| Host snapshot send is additionally gated at `[Net] SnapshotHz` (default 20, clamped 1..60) | `phase1.cpp:4931-4934`, `:9099-9101` |
| ⇒ **effective capture/apply rate = 10 Hz** (the 6-frame throttle is the binding constraint, not 20 Hz) | 10 < 20 |
| Poll thread | `dllmain.cpp:318-321` (`Sleep(50); // ~20 Hz`) |

| Lane | File:line | Period | What it scans | Allocation |
|---|---|---|---|---|
| `OnFrame` / `OnFrameInner` | `phase1.cpp:8189-8195`, `:8197-8812` | every frame (~60 Hz) | O(1): one ship handle resolve (`:8206-8209`), interpolation buffer, then `ApplyRemoteState`. Entity walks are *not* here. | `PlayerState batch[8]` on stack (`:8519`) |
| `PollThread` | `dllmain.cpp:248-433` | 20 Hz | 12× `GetAsyncKeyState` (`:345-424`), `InstallVirtualPadHook` every pass (`:320`, ini read per the comment `:325-326`). No entity access. | none |
| `EntitySyncTick` | `phase1.cpp:4813-4952` | ~10 Hz (6-frame throttle) | 1 world gate, 1 `Net::GetEntities`, 1 `Net::GetKillEntities`, then capture **or** apply; guest also `GuestDeathScan` (`:4951`) | `EntityPacket` on stack (~7 KB, per `:4929`) |
| `CaptureShips` | `phase1.cpp:2273-2528` | 10 Hz (host) | naval list `n = *(u16*)(mgr+0x3EE)` (`:2280`), loop capped at `MAX_SYNC_ENTITIES`=**128** (`:2398`); vtable test, relevance, `GetObjectID`. With `ShipDumpFloats=1` also the watch arena (A.2). | none; **static** `s_watch[320]`, `s_prev[320][0x1000]`, `s_hits[320][0x400]` (`:2350-2352`) |
| `CaptureGuards` | `phase1.cpp:3539-3844` | 10 Hz (host) | full world entity list `offs = ents.GetSize()` (`:3548`), component walk ≤96 per entity (`:3577`), then a second walk over ≤`SCOPE_SEL_CAP`=256 survivors (`:3756`), emit ≤ `SyncMaxEntities` (default 32) | none; `ScopeSel sel[256]` on stack (`:3558`) |
| `ApplyGuards` | `phase1.cpp:4346-4654` | 10 Hz (guest) | `pkt.count` ≤128 (`:4358`); **legacy fallback scans the whole entity list per unmatched record** (`:4409`, `scanN = best ? 0 : nobj`); sticky slot table 256 (`:4647`); `s_last[MIRROR_TABLE=512]` linear search (`:4597`) | none (statics only) |
| `ApplyShips` | `phase1.cpp:2555-2623` | 10 Hz (guest) | `pkt.count` ≤128; for every unresolved entry, a nearest scan over all `n` ships (`:2581-2593`) → ≤128×`n` | `Entity* used[128]` on stack |
| `ApplyRemoteState` | `phase1.cpp:1276-1661` | every frame (~60 Hz) when a valid remote exists (`:8751`) | O(1) field writes; blend-factor loop over `s.blendCount` (≤`BLEND_MAX`) every frame (`:1621-1624`) | none |
| `watchBlock` (lambda) | `phase1.cpp:2354-2385` | 10 Hz, **only if `ShipDumpFloats`** (`:2402`) | `memcmp(s_prev[slot], cur, bytes)` per watched block; on change a 4-byte-stride diff loop | none |
| `[HBar]` / `[ShipFloat]` dumps | `phase1.cpp:2435-2442`, `:2497-2507`, `:2449-2509` | 1 Hz (`:2391-2394`) | 12 floats/ship + 32 floats/component + one `[ShipDump]` line per component ≤96/ship | `char line[512]` stack |
| `[Health]` line | `phase1.cpp:8570-8587` | **10 s** (`now - s_healthLast >= 10000`) | `Net::GetStats` struct copy + one `_snprintf_s` into `char hb[256]` | none |
| `[Net] stats` + `[Sync]` block | `phase1.cpp:8284-8431` | **5 s** | resets histograms, formats 8 lines into stack buffers | none |
| `[HB]` heartbeat | `phase1.cpp:8489-8498` | **30 s** | one `GetTickCount64` + `L()` | none |
| `ProbeIdentityOnce` | `phase1.cpp:8200` | every frame (named "Once"; guarded internally) | *not verified in this pass* | — |
| `[Ident]` probe | `phase1.cpp:4829-4872` | **once per world** (`gateWorld != s_identWorld`) | walks the entity list, logs ≤400 humans | none |
| `ProbeEntityEnum` | `phase1.cpp:8213` | once per process (`s_enumDone`) | one entity walk | — |
| `ProbeTransform` | `phase1.cpp:8267` | every 30 frames **iff** `TransformProbe` | 3 transform sources, local + puppet | — |
| `IdentityBandTick` | `phase1.cpp:8272` | 1 Hz **iff** `IdentityBand` | band log | — |
| `CombatTestTick` / `WatchTargetTick` / `WatchDeadBitTick` | `phase1.cpp:8276-8281` | per frame **iff** key on (int test when off) | — | — |
| PAGE_GUARD re-arm | `phase1.cpp:8473-8479` | every 16 frames **iff** `g_gpArmed` | one `VirtualProtect` | — |

**Allocation summary:** no heap allocation occurs in any lane above. Every table is a function-local
`static` or a stack array, sized by a compile-time constant (`MAX_SYNC_ENTITIES`=128,
`SCOPE_SEL_CAP`=256, `SYNC_SLOT_MAX`=256, `MIRROR_TABLE`=512, `kSlots`=320). The only unbounded work
is *iteration count*, not memory.

---

## A.2 The heaviest lane: the `watchBlock` arena

### Size of the arena

```
kMaxBlock = 0x1000 = 4096 B                     phase1.cpp:2346
kSlots    = 320                                 phase1.cpp:2347
arena     = 320 × 4096 = 1,310,720 B = 1.25 MiB phase1.cpp:2351 (s_prev[kSlots][0x1000])
hit table = 320 × (4096/4) = 327,680 B = 0.31 MiB
                                        phase1.cpp:2352 (s_hits[kSlots][0x1000/4])
static total = 1,638,400 B = 1.5625 MiB
```

### Per call

Each watched slot does one `memcmp(s_prev[slot], cur, w.n)` with `w.n ≤ 4096`
(`phase1.cpp:2372`). Worst case, every slot populated:

```
bytes / call  = 320 × 4096 = 1,310,720 B
bytes / second = × 10 Hz    = 13,107,200 B/s  = 12.5 MiB/s = 13.1 MB/s
```

On top of the arena, **per ship**, `CaptureShips` also watches the components:

```
ship entity block            0x1000                    = 4,096 B   :2403
component blocks  Σ kCompSize (23 class ids, :2338-2345) = 8,304 B  :2415
health object H              0x400                    = 1,024 B   :2428
health smart-pointer obj     0x700                    = 1,792 B   :2434
                                                     ---------
per ship per call                                     = 15,216 B
per ship per second (×10 Hz)                          = 152,160 B/s
```

Computed Σ`kCompSize`: `0x8C0+0xC4+0x34+0x2D0+0xA0+0xA0+0x210+0xE0+0x140+0x28+0x1C+0xB8+
0x130+0x20+0x1C+0x18+0x42C+0x14+0x58+0x540+0x128+0x80+0x78 = 8,304` bytes.

### The hidden quadratic

`watchBlock` finds its slot with a **linear scan** (`phase1.cpp:2357-2358`):

```cpp
int slot = -1;
for (int w = 0; w < s_watchN; ++w) if (s_watch[w].p == p) { slot = w; break; }
```

Watches per ship ≈ 1 (entity) + ≤23 (components) + 2 (H, obj) = **26**. At saturation
(320 slots / 26 ≈ **12.3 ships**) that is:

```
26 × 320 = 8,320 pointer compares per ship per capture
× 12 ships × 10 Hz = 998,400 compares/s
```

### Is it gated?

**Yes — `Coop:ShipDumpFloats`, default 0.** The whole block, including every `watchBlock` call, sits
inside `if (s_dumpFloats)` (`phase1.cpp:2402`), and the key is read at `:2327`:

```cpp
if (s_dumpFloats < 0) s_dumpFloats = GetPrivateProfileIntA("Coop", "ShipDumpFloats", 0, Paths::Ini());
```

**At the default 0 this lane costs exactly 0 B/s.** The 13.1 MB/s figure is what one ini key buys.

### Heaviest lane that actually ships

With `ShipDumpFloats=0` the heaviest *shipping* lane is `CaptureGuards`. Cost per capture, with
`N` = world entity count and `K` = candidates that pass the skeleton/BhvGenericNPC/health gate:

```
entity walk        N × (1 handle + 1 count + ≤96 component reads) pointer derefs
candidate gate     K × (GetEntityAI + FindHealthInAI + EntityKindRole)   :3638-3647
emit pass          ≤32 × (1 + ≤96 component reads)                        :3741-3763
sort               ≤256-element insertion sort, O(256²/4) = 16,384 compares  :3734-3739
```

`N` is **not measured in this pass.** It is logged by the code at `phase1.cpp:4839`
(`"[Ident] --- world=%p worldId=%llu entities=%d ---"`) — read one log before setting a hard cap.
Per second, this lane costs `10 × (N × ~98 + K × 3 engine calls)`.

---

## A.3 What must not run in a shipping build

| Mechanism | ini key | Default | Why it must be off |
|---|---|---|---|
| `watchBlock` arena, `[HBar]`, `[ShipFloat]`, `[ShipDelta]` | `Coop:ShipDumpFloats` | **0** | 13.1 MB/s of `memcmp` at 10 Hz + 1.56 MiB static + log spam (`:2327`, `:2402-2447`) |
| `[ShipDump]` component dump | `Coop:ShipDump` | **0** | 1 Hz × ≤96 lines per ship (`:2323`, `:2449-2509`) |
| F9/F10 ship-damage harness | `Coop:ShipTest` (+`ShipTestFracPct`, `ShipTestRadiusM`) | **0** | writes hull HP on real ships (`:2286-2316`); keys bound in `dllmain.cpp:354-361` |
| `[AD]` death-animation capture | `Coop:ActionDeathLog` | **0** | per-candidate alias bookkeeping (`:3469`, `:3498`) |
| `[Ident]` identity probe | **none — always runs** | n/a | walks the entity list, ≤400 lines, once per world (`:4829-4872`) |
| `[Sync] comps` / `[Sync] ai` histograms | **none — always run** | n/a | per-candidate histogram + 2 KB formatting every 5 s (`:3694-3701`, `:8375-8402`) |
| per-body `[KR]` rows | `Coop:KrLog`-controlled by `KrLogDue()` | — | one line per body per window (`:3670-3676`) |
| `[TD]` transform probe | `Coop:TransformProbe` | **0** | 30-frame cadence (`:8267`) |
| `[IB]` identity band | `Coop:IdentityBand` | **0** | 1 Hz (`:8272`) |
| combat kill test | `Coop:CombatTest` | **0** | Ctrl+Alt+K, 10 s window (`:8276`, `dllmain.cpp:369-383`) |
| `[TD]`/`[WB]` address probes | `Coop:WatchTarget`, `Coop:WatchDeadBit` | **0** | installs a VEH handler; PAGE_GUARD re-arm every 16 frames (`:8473-8479`) |
| bind diagnostics | `Coop:BindDiag` | **0** | (`:8364`) |
| self-test loopback | `Coop:EntitySelfTest` (+`EntitySelfTestMax`, `EntitySelfTestOffset`) | **0** | captures *and* applies in one process (`:4913-4926`) |
| ghost-ship solo test | `Coop:ShipGhostSelfTest` | **0** | drives the ghost to the local ship +50 m (`:8793-8808`) |

Two entries in that table have **no ini key at all** (`[Ident]`, the `[Sync]` histograms). They are
the only unconditionally-on diagnostic workloads and they are the first things a shipping build
should lose.

---

## A.4 Budget rules

Tied to the numbers above.

1. **Per-frame (60 Hz): O(1) only.** No entity-list walk, no `memcmp` over a block > 64 B.
   Currently satisfied: the only per-frame walks are inside `EntitySyncTick`, which is throttled
   (`:4875`). Keeps per-frame bytes touched in the low KB.
2. **Per-tick (10 Hz): at most one walk of the entity list.** `CaptureGuards` (`:3561`) and
   `GuestDeathScan` (`:4668`) each walk `nobj`; on the guest both can run on the same tick
   (`:4944-4951`) — that is **two** full walks per tick. Budget: either merge them or gate
   `GuestDeathScan` to every other tick.
3. **Bytes scanned per frame outside the tick — ceiling 0.** The arena is the only bulk-scanner and
   it is tick-scoped. If it is ever re-enabled, the ceiling must be **≤ 256 KB per call**
   (64 slots × 4,096 = 262,144 B) = **2.6 MB/s at 10 Hz**, not today's 13.1 MB/s.
4. **Entities per tick: ≤ 32 emitted, ≤ 256 candidates** — already enforced
   (`SyncMaxEntities` default 32 `:3333-3337`; `SCOPE_SEL_CAP` 256 `:3181`). Do not raise either
   without re-measuring: the emit pass re-walks every emitted body's components (`:3756`).
5. **No linear table scan on a per-tick path above 256 entries.** Today: slot lookup is O(320)
   per `watchBlock` (`:2357`) and `s_last` is O(512) per record (`:4597`). Both should be hashed or
   indexed. This is the only super-linear term in the shipping path.
6. **Per-second diagnostics are free; per-tick diagnostics are not.** 5 s / 10 s / 30 s lines are
   bounded (`:8290`, `:8572`, `:8492`). Anything new at 10 Hz must be behind a key with default 0.
7. **Per-frame vs per-second rule:** continuous quantities (transform, blend factors, time scale)
   go per-frame; discrete state (slots, bindings, kill transitions) goes per-tick; anything that
   formats a string or calls an engine getter goes per-second at most.
8. **Log budget.** `[ShipSync] driving ghost` every 64 frames (`:8787`), `[Net] apply` every 30
   frames (`:1655`), `[Net] PUP` every 30 (`:1637`), swim drive every 30 (`:1486`) — ≈ 7 lines/s
   at 60 fps from these three alone. Acceptable, but they are the ceiling, not a floor.

---

# PART B — X17 authority model

Terms used: **self-authoritative** = the machine that owns the body writes the wire value and the
receiver only mirrors it; **host-authoritative** = the host's world is the truth; **derived** = the
receiver computes the value locally and the wire value is discarded or clamped.

## B.1 Field table

| # | Synced field | Authoritative side | Enforcement point (file:line) | Conflict risk |
|---|---|---|---|---|
| 1 | Puppet transform (`PlayerState.matrix`) | **self** (each side sends its own body) | send `:8508-8509`; apply `:1319` `SetGlobalMatrixInternal(&m, phys)` | low — one writer per machine, applied unconditionally |
| 2 | Puppet ground data (speed, heading, stage, flags) | **self** | capture→`Send` `:8509`; apply `:1389-1410` | low — overwritten every frame |
| 3 | Puppet action alias / channel / layer | **self** | apply `:1514-1524` `SetTargetAction` | low — edge-triggered on alias change, guarded `:1520` |
| 4 | Puppet blend factors + time scale | **self** | apply `:1621-1632` (every frame, `ACTPERSIST_ALWAYS`) | low by design, but the caller re-asserts every frame → last writer is always the peer |
| 5 | Puppet context id | **self, masked locally** | apply `:1417-1437`, allow-mask `:1424-1425` (`g_ctxMask`) | medium — a masked context is silently replaced by ground |
| 6 | Puppet ship position / quat | **self** | `:1286-1293` → `g_ghostSyncPos/Quat`; drive `:8768-8786` | **conflict C4** (Z) |
| 7 | Puppet ship hull HP (`shipHP`) | **self**, gated `ShipHPSync` (default 0) | `:1296-1301`, `:8776-8784` `WriteShipHullHPRaw` | low — same value written from two sites, convergent |
| 8 | Guard position / quat | **host** | capture `:3416-3418`; apply `:4613-4620` `SetGlobalMatrixInternal(&m, bigJump)` | **conflict C5** |
| 9 | Guard action alias | **host** | capture `:3463`; apply `:4623-4628` `SetTargetAction` | low — applied only on change |
| 10 | Guard archetype (`es.arch`) | **host**, used as a *filter* | `:3415`; enforced `:4399`, `:4437`, `:4452-4453` | none (rejects, never writes) |
| 11 | Guard Life (`es.hp`, int16 @ `CSrvNPCHealth+0x5C`) | **dual** — host snapshot relay **and** guest's own engine | host capture `:3434`; guest write `:4338` (`0x19FB4C0` = `SetLife`); guest capture `:3997`, `:4693`; host write `:6724-6728` | **conflict C1** — both sides write the same field |
| 12 | Guard dead flag (`es.dead`) | **dual** — host flag lane **and** guest KIND_KILL lane | host capture `:3438-3439`; guest apply `:4541-4557`; guest detect `:4028-4030`, `:4728-4731`; host apply `:6711-6737` | **conflict C2** — two independent death channels |
| 13 | Ship position / quat (non-player ships) | **host** | `fillShipState :2263-2266`; apply `:2609-2613` into `g_syncTargets` | low — the player's own ship and the ghost are excluded `:2583`, `:2600` |
| 14 | Ship hull HP (`es.hullHP`, ship+0x5C→+0x84) | **captured, never applied** | capture `:2268-2270`; **no reader anywhere else in `phase1.cpp`** | **conflict C3** — dead field, duplicate of #7 |
| 15 | Kill events (KIND_KILL) | **dual** — each side reports deaths in its own world | host `SendHealthEvent :6319-6343` (host-only gate `:6320`); guest `GuestPushDeath` `:4730`, `:4765`; host apply `ApplyPeerHealth :6647-6752` | **conflict C2** |
| 16 | Ghost ship Z | **derived (local)** | `:8773` `m.M43 = g_localShipZ`, set from the local wave height at `:8205-8209` | **conflict C4** — the sender's Z is discarded |

## B.2 Conflicts — where both sides write

### C1 — Guard Life: relay write vs the guest's own combat
Two writers of `CSrvNPCHealth+0x5C` on the guest:
- host value, via the snapshot relay: `phase1.cpp:4338`
  `((int (__thiscall*)(void*, int))0x19FB4C0)((void*)svc, want);   // CSrvNPCHealth::SetLife`
- the guest's own engine damaging the same mirrored body, detected at `:3997`
  `unsigned short life = *(unsigned short*)(hp + 0x5C);` and forwarded back to the host as a kill
  (`:4030` `GuestPushDeath(...)`).

The relay is gated by `Coop:DamageRelay` (default 0, `:4296-4299`), so this is **latent by default**.
When enabled, whichever writes second wins for the rest of the tick — the guest's engine tick runs at
frame rate, the relay at 10 Hz.
Mitigation already in code: local-max clamp `:4336`, corpse refusal `:4332-4333`,
idempotence `:4337`.

### C2 — Guard death: snapshot flag vs KIND_KILL datagram
Both channels are live simultaneously and the source says so explicitly
(`phase1.cpp:4531-4536`):
> "the SNAPSHOT is the reliable death channel … The one-shot KIND_KILL datagram is not that reliable:
> it can be lost in transit or overwritten on the receive side"

Snapshot lane: `:4541` `if (es.dead && !GktAlreadyPushed(es.objId, (unsigned int)best))`.
Datagram lane: `:6711` `if (life == 0xFFFFu) { … }` → `KillGuardEntity` / `GuestKillMirrorEntity`.
Both paths are individually deduped (`GktMarkPushed :4542`, `s_pushedDeathIds :6323-6328`,
`MarkPeerApplied :6717`, `DeathAppliedRecently :4545`), so the collision is bounded — but there is
no single owner. **Last writer wins per body.**

### C3 — Ship HP: two representations, one dead
`es.hullHP` is captured (`:2268-2270`) and packed into the entity record, but `ApplyShips` copies
only `pos`/`quat` into `SyncTarget` (`:2609-2613`) — `hullHP` is never read. `grep hullHP` over
`phase1.cpp` returns exactly the two capture lines. The only working ship-HP path is #7
(`PlayerState.shipHP` → `g_ghostSyncHP` → `WriteShipHullHPRaw`).
This is a **data-model conflict**: two fields claim the same fact and only one is enforced. A future
reader of `es.hullHP` will silently desync.

### C4 — Ghost ship Z: sender vs local wave height
`:1285-1292` copies the peer's `shipPos[2]` into `g_ghostSyncPos[2]`, and then the drive overwrites
it (`:8773`):
```cpp
m.M41 = g_ghostSyncPos[0]; m.M42 = g_ghostSyncPos[1]; m.M43 = g_localShipZ;
```
`g_localShipZ` comes from the **local** ship's handle each frame (`:8205-8209`). The peer's Z is
therefore always discarded — deliberate (the two seas are at different heights), but it means the
ghost's vertical position is derived, not authoritative. Horizontal is peer-authoritative,
vertical is local.

### C5 — Guard transform: host matrix vs guest physics, and the delta gate
The host's matrix is applied at `:4620`, but only inside `if (moved)` (`:4613`), where
`moved = (dp > 0.05f*0.05f) || (dq > 1e-4f)` (`:4607`). Below that threshold the **guest's own state
wins**. The guest's engine is separately prevented from driving the body (`SetEnabled(false) :4572-4573`,
`cc->m_DriveEntity = false :4577`), so the residual conflict is small-motion drift, not a write race.

**Conflicts with a real double-write: 2 (C1, C2). Data-model conflicts: 1 (C3). Derived-override
conflicts: 2 (C4, C5). Total 5.**

## B.3 Recommendation (no code changed)

- **C1**: keep `DamageRelay` default 0, or make the guest's own damage on a *mirrored* body
  read-only locally (the guest's work on a mirror is cosmetic; the host owns the real guard).
- **C2**: declare the snapshot flag the single authority for host-owned guards and the KIND_KILL
  datagram the single authority for guest-owned bodies — i.e. direction-specific, not
  body-specific. Today both can speak about the same body.
- **C3**: delete `es.hullHP` or wire it, not both. Prefer deleting: `ShipHPSync` already works.
- **C4/C5**: document them as intended derived overrides so they are not "fixed" into desync later.

---

## Verification status of this document

| Claim class | Status |
|---|---|
| Rates (60 fps, 10 Hz, 20 Hz, 5/10/30 s) | **verified** — quoted from the constants and comments that implement them |
| Arena sizes, `kCompSize` sum, per-ship bytes, MB/s | **computed** from `phase1.cpp:2346-2352`, `:2338-2345` |
| Gating keys and defaults | **verified** — each row cites the `GetPrivateProfileIntA` call that reads it |
| World entity count `N` | **not measured** — must be read from a `[Ident] … entities=%d` log line (`:4839`) |
| `ProbeIdentityOnce` internal guard | **not verified** in this pass (body not read) |
| Authority assignments | **verified** — each row cites the capture and the apply site |
