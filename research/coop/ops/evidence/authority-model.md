# X17 — Authority model (decision document)

AC4 Black Flag co-op. **No code was changed.** Every decision below cites the behaviour that forces it.
Symbols, not line numbers: the tree drifts by up to +31 (`puppet-validity-and-keys.md`, drift warning), so
a line number here would be wrong within a week.

Sources (all read this session): `ops/evidence/perf-budget.md` Part B, `selection-budget.md`,
`interpolation-and-clock.md`, `puppet-validity-and-keys.md`, `wire-audit.md`.

This document does not restate the conflicts. It **decides them**.

---

## 1. How each decision was derived

Three questions, in this order, for every field:

1. **Who owns the body?** The machine that spawns it. `ApplyGuards`/`ApplyShips` are the guest's *mirror*
   lanes; `CaptureLocalState`/`ApplyRemoteState` are each side's *own-body* lane. Ownership is a property
   of the entity, not of the packet.
2. **Who else writes the same field?** A second writer is only legitimate if it is the owner. The guest's
   own engine writing a mirrored guard's Life (`GuestDeathScan` reads `CSrvNPCHealth+0x5C`) is not the
   owner writing — it is a *damage observation*, and must be treated as input to the owner's decision.
3. **What does the receiver do with the value?** Only three legitimate verbs: **gate** (arch, context
   mask, world id), **clamp monotonically in the safe direction** (`ApplyGuards`' min-clamp on Life,
   corpse refusal), or **replace with a locally derived term** where the value is not comparable across
   worlds (`m.M43 = g_localShipZ`). A receiver that *simulates* a value has taken authority it does not own.

Every decision below is one of those three verbs, or "no receiver at all".

---

## 2. Complete field table

| # | Field group | Authority today | Enforcement point (symbol) | Conflict | **Decision** |
|---|---|---|---|---|---|
| 1 | Puppet transform (`PlayerState.matrix`) | sender (each side sends its own body) | `CaptureLocalState` → `Net::Send`; `Phase1::ApplyRemoteState` → `SetGlobalMatrixInternal` | no | **sender-authoritative** — keep |
| 2 | Puppet ground data (`curSpeed`, `destSpeed`, `heading`, `humanGroundStage`, movement flags) | sender | same capture/apply pair | no | **sender-authoritative** — keep |
| 3 | Puppet action (`actionAlias`, `actionChannel`, `actionLayer`) | sender | `ApplyRemoteState` → `SetTargetAction`, edge-triggered on alias change | low | **sender-authoritative** — keep |
| 4 | Puppet blend (`blendFactors`, `blendCount`, `actionRatio`, `timeScale`, blend-in block) | sender | `ApplyRemoteState` blend loop, `ACTPERSIST_ALWAYS` | low | **sender-authoritative**; `timeScale == 0` must be rejected on receive (see §6 U4) |
| 5 | Puppet context (`contextId`, `ctx`) | sender, masked locally | `ApplyRemoteState` context block gated by `g_ctxMask` | medium | **sender-authoritative + receiver gate** — keep the mask; document that a masked context silently becomes ground |
| 6 | Ghost ship pose (`shipPos`, `shipQuat` → `g_ghostSyncPos`/`g_ghostSyncQuat`) | sender, Z overridden | `ApplyRemoteState` writes the globals; ghost drive in `OnFrameInner` → `HookMath::ToMatrix` → `SetGlobalMatrixInternal` | **C4** | **split by component**: X/Y + quaternion sender-authoritative; Z derived-local |
| 7 | Ghost hull HP (`shipHP` → `g_ghostSyncHP`) | sender, gated `ShipHPSync` (default 0) | `ApplyRemoteState`; `WriteShipHullHPRaw` from the ghost drive | low | **sender-authoritative** — keep |
| 8 | Guard transform (`pos`, `quat`) | host | `EmitGuardEntity`; `ApplyGuards` → `SetGlobalMatrixInternal(&m, bigJump)` behind the delta gate | **C5** | **host-authoritative + declared deadband** |
| 9 | Guard action alias | host | `EmitGuardEntity`; `ApplyGuards` → `SetTargetAction` on change | low | **host-authoritative** — keep |
| 10 | Guard archetype (`es.arch`) | host, as a filter only | `EmitGuardEntity`; `ApplyGuards`/`MirrorCandidateBhv` reject the record | none | **host-authoritative filter** — never written; keep |
| 11 | Guard Life (`CSrvNPCHealth+0x5C`, `es.hp`) | **dual** | `CaptureGuards` read; `ApplyGuards` → `CSrvNPCHealth::SetLife` with min-clamp; `GuestDeathScan` read; `ApplyPeerHealth` write | **C1** | **host-authoritative, monotone-decreasing** (guest engine = damage input, not authority) |
| 12 | Guard dead flag (`es.dead`) | **dual** | `EmitGuardEntity` sets it; `ApplyGuards` snapshot lane (`GktAlreadyPushed`, `DeathAppliedRecently`); `ProcessKillEvents` → `KillGuardEntity`/`GuestKillMirrorEntity` | **C2** | **snapshot is the single owner; `KIND_KILL` is advisory** |
| 13 | Guard death encoding (`es.hp == 0xFFFF`) | sender-side invariant only | `net.cpp` never cross-checks it against `dead` | **C2** (same fact, second spelling) | **derived from `dead` on receive** — not an independent fact |
| 14 | Non-player ship transform | host | `CaptureShips`/`fillShipState`; `ApplyShips` → `g_syncTargets` | low | **host-authoritative** — keep |
| 15 | Ship hull HP (`es.hullHP`, `EF_HULLHP`) | **nobody** — captured, transmitted, never read | `fillShipState` writes it; `ApplyShips` copies only `pos`/`quat` into `SyncTarget`; no other reader | **C3** | **dropped from the wire at the next proto bump** |
| 16 | Kill events (`KIND_KILL`) | **dual** | `SendHealthEvent` (host-only gate); `GuestPushDeath`; `ApplyPeerHealth` | **C2** | **advisory notification only** — cannot terminate a body |
| 17 | World id / scene key | each side its own; used as a gate, never applied | `rawSameWorld` / `sameScene` in `OnFrameInner`; `g_puppetWorldId` is written and **never compared** | none on the wire; enforcement gap on destroy | **sender-authoritative as a gate**, and it must gate **both** apply and destroy |
| 18 | Objectives / mission state | **not on the wire** | no field in `PlayerState` (49-field table, 576 B) and none in `EntityState` (52 B at proto 11; 56 B pre-11) | n/a | **absent today**; when added → **host-authoritative** (world state, not body state) |

Rows 1–7 are the own-body lane: the sender is the owner, so "sender-authoritative" and "the owner is
authoritative" are the same statement. Rows 8–16 are the host lane: the host owns every body on it. Row 18
is world state, which no peer owns and only the host may advance.

---

## 3. The five decisions

### C1 — Guard Life: host-authoritative, monotone-decreasing

**Decision.** The host is the only writer of a mirrored guard's Life. The guest's own engine may lower it;
that lowers a **copy**, and the observable is a damage observation forwarded to the host, never the
field's final value. `DamageRelay` stays default-off until this is enforced.

**Why the code forces this.**
- The guest's mirrored body is not simulated by the guest: `SetEnabled(false)` and `cc->m_DriveEntity =
  false` are already applied to entity-lane bodies, so the guest is not running a competing simulation —
  it is running a *copy being poked by a live engine*.
- `ApplyGuards` already refuses to raise Life: the min-clamp, the corpse refusal and the idempotence
  check together mean the relay can only ever **lower** the value. A relay that can only lower is the
  signature of an authority that has conceded the up-direction. Making that explicit costs nothing and
  removes the "who wrote second" question: the guest cannot raise it back, and the host's value is
  therefore final for every tick it is present.
- The existing write is unconditional `SetLife` on a `want` that was clamped down. That is exactly
  "host-authoritative with a monotone receiver rule" — the decision is already implemented; it is just
  not named.

**Consequence.** With the min-clamp, the maximum error is bounded by one tick of guest-side damage: the
guest's engine can take a mirror below the host's value, and the host's next snapshot will not restore it
(min-clamp), so the mirror can only ever be *ahead* of the host in damage. That is the safe direction —
a mirror showing a guard dead that the host still has alive is visually wrong but cannot corrupt host
state; the reverse (host dead, mirror alive) is prevented by C2. Do not add a raise path.

### C2 — Guard death: the snapshot is the single owner

**Decision.** `es.dead` in the `EntityPacket` snapshot is the **only** authority for a guard's death.
`KIND_KILL` is demoted from "second death channel" to **advisory pre-notification**: it may start the
death presentation early, and it must not terminate a body the snapshot has not also declared dead.

**Why the code forces this.** The source says it, in its own words, in the `ApplyGuards` comment: the
snapshot is the reliable channel; the one-shot `KIND_KILL` datagram "can be lost in transit or overwritten
on the receive side". A channel the code itself documents as lossy cannot be the owner of a terminal
state. It is also structurally weaker: the snapshot is delta-encoded against a shadow with an `epoch`
reset (`EntityWireHeader.epoch`), so a lost snapshot self-heals on the next one; a lost datagram does not
exist any more.

**Consequence for dedupe — the existing gates change meaning, not shape.**
- `GktAlreadyPushed` / `GktMarkPushed` (guest, snapshot lane) become the **authoritative** tombstone: set
  when the snapshot lane executes the kill.
- `DeathAppliedRecently` stays, but its role narrows to "this body was already presented as dead" — it
  must not be able to *block* the snapshot lane, only to suppress a duplicate presentation.
- `s_pushedDeathIds` / `MarkPeerApplied` (host, datagram lane) become **notification** dedupe: they stop
  the same kill being announced twice, and no longer gate any state change.
- `hp == 0xFFFF` must stop being an independent trigger. On receive it is **derived from `dead`** (row 13).
  Today `net.cpp` does not cross-check the two, so a sender that sets one and not the other produces two
  different answers on the two paths — that is the mechanical form of "no single owner".
- Ordering rule that falls out: **KIND_KILL-first must not prevent the snapshot from completing the
  kill.** The advisory path may only move the body to a "pending death" presentation state; the terminal
  transition (`KillGuardEntity` / `GuestKillMirrorEntity`) runs from the snapshot lane only.

### C3 — `es.hullHP`: remove it, batched with the next proto bump

**Decision.** Delete `hullHP` from `EntityState` and retire `EF_HULLHP` (bit 3, never reused for another
field). **Do not** start reading it, and **do not** keep it as a legacy field. The only working ship-HP
path is `PlayerState.shipHP` → `g_ghostSyncHP` → `WriteShipHullHPRaw`, and it already ships.

**Why the code forces this.** `ApplyShips` copies `pos`/`quat` into `SyncTarget` and nothing else;
`hullHP` has no reader anywhere in `phase1.cpp`. A captured-and-transmitted field with no reader is not a
legacy field — it is an invitation for the next reader to silently desync, because it is *also*
type-inconsistent with its twin: `PlayerState.shipHP` is a `float`, `EntityState.hullHP` is an `int`, and
both claim `GcLShip+0xD0` (`wire-audit.md` M5). That mismatch is exactly the class the size-based wire
test cannot catch. Keeping it means keeping a wrong-typed second copy of a fact that already works.

**Consequence for the wire-model test — this is the expensive part.** `EntityState` is **52 B at proto 11** (56 B pre-11, `hullHP` removed), and was 56 B only because
of `hullHP` at offset 40. Removing 4 bytes gives **52 B**, and:
- `sizeof(EntityPacket)` **7184 → 6704** (`16 + 128×52`); the model test's asserted size must change. **(As landed at proto 11 the size is 6672, not 6704 -- 16 + 128x52; see `ops/PROTOCOL-LEDGER.md` 9.2. 7184 is the proto <=10 figure.)**
- Worst-case wire record **58 → 54 B**; `ENTITY_WIRE_RECORD_MAX` 66 → 62 (it over-reserves by 8 today
  because `objId` is double-counted; fix both in one pass or leave the headroom and say so).
- The throughput lines recompute: hard ceiling stays 128 records/packet (the count cap binds, not bytes),
  but worst-case bytes/s drops from 148,480 to 138,240.
- **`offets shift`**: `objId` 44 → 40, `hp` 52 → 48, `arch` 54 → 50. Every assertion over the field list
  moves; the model test must be regenerated, not patched, and its `--self-check` must still fire.
- **`NET_PROTO_VER` must be bumped.** The entity lane's only discriminator is
  `h.protoVer != NET_PROTO_VER` — there is no length check that a 4-byte-shorter struct would trip
  (`n >= 20` only). Without the bump, a proto-10 peer's records decode into a proto-11 layout and `arch`
  reads `hp`'s bytes.
- **The player lane is unaffected** (`PlayerState` stays 560 -- **stale: it went to 576 B at proto 11**) — which is precisely why the bump must be
  applied to the entity lane check, and why a player-lane proto check (which does not exist — `net.cpp`
  never compares `protoVer` for players) is *not* a substitute.

**Interim rule until the bump ships:** the field is dead. Any new reader is a defect, and the comment on
it must say so. The 56-byte oracle stays valid in the interim; it is the removal that invalidates it.

### C4 — Ghost ship Z: the decision the in-flight fix implements

**Decision.** Authority on the ghost ship is **per component, not per field**:
**X/Y and the rotation are sender-authoritative; Z is derived-local.**
The in-flight interpolation fix implements exactly this, and must be reviewed against it:
`lerpState` gains a `shipPos` component lerp and a `shipQuat` nlerp **with renormalisation**; the
extrapolation branch extends to `shipPos[0..1]` only; `m.M43 = g_localShipZ` is **kept**.

**Why the code forces this.** The two seas are at different wave heights. `m.M43` is overwritten from the
local ship's handle every frame *after* the peer's Z was copied into `g_ghostSyncPos[2]` — a deliberate
discard, not an oversight. Any fix that "restores" the sender's Z puts the ghost under or above the local
water surface, which is a worse artefact than the one being fixed. Conversely, X/Y have no cross-world
meaning problem: both peers share a horizontal coordinate frame for the same world cell.

**What this costs, stated honestly.** The ghost ship's pitch and roll now come entirely from the peer,
while its height comes from the local sea — so a ship riding a different swell intersects the local water
visibly. That is the accepted price of the split. Also note the split introduces a timing mismatch the
puppet does not have: the Z term is *current-frame local*, the X/Y term is *100 ms delayed remote*. The
ghost therefore leads the puppet in time on the vertical axis. This is a consequence of the decision, not
a bug to fix later.

### C5 — Guard transform deadband: quantisation, not an authority transfer

**Decision.** The `moved` gate (`dp > 0.05²`, `dq > 1e-4`) is a **write deadband**, and the host remains
the sole authority for the body at every magnitude. Below the threshold the correct behaviour is **"no
write" — the body holds its last applied matrix.** It is *not* "the guest becomes authoritative for
small motion", and nothing may be added to make the guest simulate the gap.

**Why the code forces this.** The guest's engine is already removed from the equation on these bodies:
`SetEnabled(false)` and `cc->m_DriveEntity = false` are applied immediately before the matrix write. So
below threshold there is no competing simulation to defer to — there is a body that is simply not
rewritten this tick. Calling that "guest-local" describes an absence of writes as if it were a write.
The 0.05 m / 1e-4 thresholds are the same order as the wire's own position quantisation (5 cm / 0.3° in
the entity encoder), which is the actual reason they exist: writing sub-quantisation deltas would fight
float noise and produce jitter, not fidelity.

**Consequences.**
- Maximum residual error from the deadband is bounded by the deadband itself (≤ 0.05 m translation,
  ≤ ~1e-4 quaternion delta) and is corrected on the first crossing. It is not a desync.
- **Do not lower the threshold to zero as a "fix".** That converts a bounded hold into a per-tick write
  of quantisation noise, which is the same defect C4's fix is removing on the ship lane.
- A guard that stands perfectly still is never rewritten at all — intentional. A guard that creeps at
  under 0.05 m per tick will accumulate the creep in the mirror and then jump once when it crosses; at a
  10 Hz tick that is 0.5 m/s, below which the jump is ≤ 5 cm and invisible, above which it fires every
  tick. The threshold is therefore a speed floor, not a distance floor — say so wherever it is documented.

---

## 4. The rule for future fields

The dispatch offered "sender-authoritative unless the host can contradict it". That is a special case of
the real rule and it fails on C1: on a mirrored guard's Life the *sender of the damage* is the guest's own
engine, which is not the owner. Authority must be derived from **body ownership**, not from who sent the
last packet.

**RULE 1 — One writer, chosen by ownership.** The machine that spawned and owns a body is the only writer
of that body's state. Every receiver applies; no receiver simulates a body it does not own.

**RULE 2 — A receiver has exactly three verbs.** *Gate* (arch, context mask, world/scene id — reject the
record), *clamp monotonically in the safe direction* (Life: down only), or *replace one component with a
locally derived term where the value is not comparable across worlds* (ghost ship Z). Any fourth verb is
authority theft. Every use of verb 3 must be named at **component** granularity, because it makes
authority per-component rather than per-field.

**RULE 3 — One fact, one channel.** A second channel may only *accelerate* a state that the first channel
will also produce, and must be idempotent with it. A channel the code documents as lossy never owns a
terminal state (C2).

**RULE 4 — No orphan fields.** A field ships only if a reader consumes it. Captured-but-unread is removed
at the next proto bump, not kept "for compatibility" (C3).

**RULE 5 — A deadband is not an authority transfer.** A threshold that suppresses a write is
quantisation. It never transfers ownership, and it is documented as a rate floor with its physical units
(C5).

**RULE 6 — Gates must gate destruction too.** A predicate that hides a body must also be the predicate
that may destroy it. Today `rawSameWorld` / `sameScene` gate the *apply* path while `g_puppetWorldId` is
written and never compared, and `DespawnPuppet` re-validates nothing between the vtable test and
`World::RemoveEntity`. Under Rule 1, world identity is part of ownership, so it must be in the destroy
path (see `puppet-validity-and-keys.md` A3 for the predicate, and U2/U5 below for what is not proven).

---

## 5. What is deliberately NOT decided here

- **Not** adding a clock. Interpolation consumes arrival order only; the recommended policy needs no
  sender timestamp (`interpolation-and-clock.md` B.3). A clock buys remote-action latency compensation,
  which is a gameplay-authority problem with no field in the protocol yet — out of scope for X17.
- **Not** the selection budget or ranking (X3). The authority model is independent of which entities are
  chosen; a body that is not selected simply does not receive a host write that tick, which is a
  selection consequence, not an authority change.
- **Not** the interpolation delay (100 ms) or buffer depth (32). Those are policy constants with their own
  evidence; this document only fixes *what* is interpolated (X/Y, quat) and *what* is not (Z, HP).

---

## 6. UNPROVEN

Stated so no one cites this document as proving more than it does.

- **U1 — C1 was never observed live.** `DamageRelay` is default 0 and the conflict is "latent by default".
  The double-write exists in the code; whether the guest's engine damages a mirrored guard in play was not
  measured. The decision does not depend on it (it holds either way), but the *severity* does.
- **U2 — `World::RemoveEntity` validation.** Whether it checks its argument at all is unknown; the whole
  "wrong entity removed" risk, and therefore Rule 6's urgency, assumes it does not.
- **U3 — The deferred-removal window.** The comment says `RemoveEntity` processes next frame; not verified
  against the engine body. One frame is long enough for address reuse.
- **U4 — Receiver-side value guards.** `net.cpp` accepts `blendCount > 46`, negative `stalking*Count`,
  `timeScale == 0`, NaN in `matrix`/`blendFactors`, and an unnormalised `shipQuat`. What each consumer
  does with them is unverified. Rule 2's "gate" verb cannot be specified per-field until that is known.
- **U5 — `key` bounds on the apply path.** `net.cpp` never bounds `key`; whether `ApplyGuards` does is
  unverified. This is an identity hazard, adjacent to authority: an unbounded key can bind a record to
  the wrong body (`puppet-validity-and-keys.md` rank 1).
- **U6 — Ghost ship speed and packet arrival interval.** Neither is measured, so the perceptibility of the
  C4 timing mismatch (vertical leads horizontal by 100 ms) is a formula, not an observation.
- **U7 — `g_localShipZ` derivation.** Cited from the authority table and the ghost drive; the wave-height
  source itself was not re-read for this document.
- **U8 — Objectives.** No objective/mission field exists in the audited structs. Whether the game exposes
  a mission-state channel that *could* be synced is not established, so row 18's "absent" means "absent
  from the wire", not "impossible".
- **U9 — Ship-hull type conversion (M5).** `PlayerState.shipHP` is `float`; `EntityState.hullHP` is `int`;
  both claim `GcLShip+0xD0`. Which one converts, and whether the entity lane's int is a pre-proto-10
  leftover, is not determinable from `netstate.h`/`net.cpp`. It is decided by *deleting* the field (C3),
  so the question dies with it — but it is not answered.
- **U10 — Line-number drift applies to every citation carried in from the five evidence files.** The
  symbols are stable; the numbers in those documents are not. Re-locate before editing code.

## 7. Verification status of this document

| Claim class | Status |
|---|---|
| Field authority assignments (table rows 1–17) | **verified** — each row cites the capture/apply/gate symbol recorded in `perf-budget.md` Part B, re-checked against `wire-audit.md`'s field table and `interpolation-and-clock.md` A.2 |
| Row 18 (objectives absent) | **verified from the struct tables** — `PlayerState` **49 fields / 576 B**, `EntityState` **52 B** (proto 11; 56 B pre-11, `hullHP` removed); no mission field. Oracle, `py -3.14 ops/tools/wire_model_test.py`: `PlayerState -- netstate.h (pack(1), align(16) members), 49 fields` … `total: netstate.h 576 B (align 16) | peer9 576 B | sizeof(PlayerState) reported 576`, and `EntityState -- 11 fields, sizeof = 52 (align 1)`; `py -3.14 ops/tools/peer9.py --selftest`: `SELFTEST PASS: sizeof(PlayerState)=576 (expected 576), sizeof(EntityState)=52, sizeof(EntityPacket)=6672`. Absence in the game's own API: **unproven** (U8) |
| C1 root cause | **verified in code** (`SetLife` write vs `GuestDeathScan` read); live severity **unproven** (U1) |
| C2 "snapshot is the reliable channel" | **verified — quoted from the code's own comment**, corroborated structurally by delta+epoch self-healing vs a one-shot datagram |
| C3 removal consequences (52 B, 6672, offsets, proto bump) | **computed** from the declared field list; not compiled. No `static_assert` exists, so these are arithmetic, not a compiler guarantee |
| C4 axis split | **verified** — `lerpState` has no `shipPos`/`shipQuat` term; `m.M43 = g_localShipZ` overwrites the peer's Z every frame |
| C5 deadband is a write gate, not a simulation handoff | **verified** — `SetEnabled(false)` + `m_DriveEntity = false` precede the matrix write, so nothing simulates below threshold |
| Rule 1–6 | **derived** from the behaviour above; not a claim about the engine |
