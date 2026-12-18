# PROTOCOL-LEDGER — bf-coop wire protocol versions

**Purpose:** settle the `NET_PROTO_VER` collision between the in-flight entity-wire batch and the C2
death-ownership spec, and record the rule + matrix + checklist so the next collision is decided
before a constant is edited.

**Status:** documentation only. No code changed. Every claim below is cited to a file I read this
session or is explicitly marked UNPROVEN (§10). Symbols are cited, not line numbers; the line
numbers that do appear are locators in the citation column only.

---

## 1. The rule

> **R1 — One bump per shipped build.** A build that ships to another machine has exactly one
> `NET_PROTO_VER`, and that number is spent forever. You may add code to the current number only
> while that number has never left the build machine.
>
> **R2 — A bump is required whenever an old peer would *mis-decode or mis-behave* rather than
> **reject**.**
>
> R2 is deliberately semantic, not size-based. The common misreading is "same layout ⇒ no bump".
> That is false in both directions: a layout change is caught by the decoder and therefore *is*
> a bump (R2 covers it), and a pure meaning change is **not** caught by any decoder and is
> therefore *also* a bump. Size-only reasoning misses exactly the class of bug that C2 introduces
> (§3.2).
>
> **R3 — Never split the constant from the code.** The bump and the code that consumes it land in
> one commit. A constant bumped ahead of its code publishes a version number that means nothing;
> a code change shipped under an old constant is the forbidden row of §5.
>
> **R4 — The reject path is the safety net, so it is a test obligation, not a comment.** Any bump
> that is not verified by a synthetic previous-version peer on **both lanes** is unverified (§8).

Corollary used below: *"would an old peer mis-behave?"* is decided by asking **what the old peer's
decoder does with the new bytes** — accept and act, accept and ignore, or refuse. Accept-and-act
differently is the only dangerous answer, and it is invisible in logs.

---

## 2. Current state on disk (the collision is already resolved)

`ref/AC4Coop/src/netstate.h` **already declares `NET_PROTO_VER = 11`**, with the changelog comment:

```cpp
static const uint32_t NET_PROTO_VER = 11;  // 11: entity chunking + worldId, hullHP removed, shipMaxHP
                                           // (GcLShip+0xB4) + shipClass (entity+0x9C) added; 10: float shipHP (GcLShip+0xD0)
```

> **D9 — quote restored 2026-11-08** (source read at HEAD `fb82566`, `netstate.h:141-142`). The quote
> that stood here stopped after `shipMaxHP` and silently dropped `(GcLShip+0xB4) + shipClass
> (entity+0x9C) added;`. The truncated form is recorded in this note rather than retained in the
> code block: the changelog now names **two** proto-11 additions on that line, and the `shipClass`
> clause is what makes the `entity+0x9C` gate auditable.

and the proto-11 wire description is written into the header block above `EntityField`:

> "Proto 11 (X15/X5): the header now also carries `worldId` … and `chunkIndex`/`chunkTotal`, so a
> snapshot whose encoded records exceed 1400 B is split into several UDP datagrams and reassembled
> on the receive side (a partial set is never applied). Old (proto <= 10) peers are rejected by the
> protoVer check rather than mis-parsed (both lanes)."

| symbol | state on disk | source |
|---|---|---|
| `NET_PROTO_VER` | **11** | `netstate.h` (constant), comment as quoted |
| `EntityWireHeader` | `magic, protoVer, seq, epoch, count(u32), worldId(u64), chunkIndex, chunkTotal` | `netstate.h` |
| `ENTITY_WIRE_HEADER_SIZE` | **32** (not the 24 B proposed in `mtu-fragmentation.md` §4.2 — `worldId` is a u64 and `count` stayed u32) | `netstate.h` |
| `ENTITY_WIRE_RECORD_MAX` | `16 + 46` = **62**; the adjacent comment states the true worst case is `16 + 38 = 54` and that 62 is deliberate headroom | `netstate.h` |
| `EF_HULLHP` (bit 3) | retired, **never to be reused**; `EF_ALL = 0x01F7`, legal wire mask `0x00F7` | `netstate.h` |
| `EntityState` | fields sum to **52 B** (4+1+1+1+1+12+16+4+8+2+2), down from 56 | `netstate.h` |
| `EK_KILL` = 3 | documented as the **maximum legal kind**: "net.cpp rejects … any value above `EK_KILL`" with `DEC_KIND` | `netstate.h` (`enum EntityKind` comment) |
| entity-lane reject | `if (h.protoVer != NET_PROTO_VER) return fail(DEC_PROTO);` — present at two decode sites | `net.cpp`, `DecodeEntityPacket` and the per-chunk decode |
| reject log | `[Net] %s packet REJECTED protoVer=%u expected=%u (both peers must run the same build)` | `net.cpp` |
| player-lane gate | `peerProto` parsed from the shared `magic, protoVer` prefix; `playerOk = playerPkt && peerProto == NET_PROTO_VER`, and it gates the store | `net.cpp` `RecvThread` (`net.cpp:474`; gate `net.cpp:504-509`) |
| mismatch counter | `g_rxProtoMismatch` — "subset of the above: protoVer != NET_PROTO_VER on either lane" | `net.cpp`, `net.h` |

**Correction, from a HEAD re-read (`172a078`).** The player-lane row above originally named `net.cpp` `Net::Poll`; that symbol does not exist at HEAD (no `Poll` in `src/net.h` or `src/net.cpp`) — the gate is inside `static DWORD WINAPI RecvThread(LPVOID)` (`net.cpp:474`), with the counter at `net.cpp:517` and the log at `net.cpp:518`. The behaviour described was right; only the symbol name was wrong (see `ops/evidence/ledger-claim-verification.md` §1).

**Consequence 1 — the batch owns 11, and it is not negotiable.** The in-flight batch's layout is
not "planned", it is in the tree. `NET_PROTO_VER` = 11 *is* the batch. C2's §5.1 sentence
"`NET_PROTO_VER` 10 → 11 in `netstate.h`" is therefore stale on arrival; it was written against a
tree where the batch had not landed.

**Consequence 2 — the **both lanes** claim in the header comment is true in this tree.** The C2 spec
§5.1 asserts "the player lane has no proto check at all, so this must be the entity lane's [check]".
That is **contradicted by the current tree**: the player lane is gated on `peerProto ==
NET_PROTO_VER` in `RecvThread` (`net.cpp:509`), and a mismatch is counted in `g_rxProtoMismatch` and logged by the
shared reject line. The C2 spec's bump argument does not need that claim, and it should be withdrawn
rather than carried forward (a future reader who trusts it will mis-scope a compatibility test).

---

## 3. The collision, and the resolution

### 3.1 Two claims on 11

| claimant | what it puts on the wire | source |
|---|---|---|
| **In-flight entity-wire batch** | `EntityWireHeader` 20 → 32 B (`worldId`, `chunkIndex`, `chunkTotal`); `hullHP` removed (bit 3 retired); records 56 → 52 B; `ENTITY_WIRE_RECORD_MAX` 66 → 62; per-`seq` chunk reassembly at a 1400 B payload cap | `ops/evidence/mtu-fragmentation.md` §4, implemented in `netstate.h` / `net.cpp` |
| **C2 death-ownership spec** | no layout change at all: `kind == 3` becomes **non-terminal (claim)**, new **`KIND_VANISH` (kind 5)** is terminal; decoder must accept 5 and `ProcessKillEvents` must dispatch on it | `ops/evidence/c2-implementation-spec.md` §5.1, S6 |

### 3.2 Why the C2 half is the dangerous one

- **kind 5 half:** a proto-10/11 peer's `ProcessKillEvents` is documented (C2 §5.1) to skip
  `kind != KIND_KILL` → a vanish-class death produces a corpse that stands forever. **However**
  `netstate.h` documents that the decoder rejects *any* kind above `EK_KILL` with `DEC_KIND`, so the
  record should be refused before `ProcessKillEvents` sees it (scope of that refusal: §10 U2). If so,
  this half is **loud**, not silent, and the C2 spec's "with no log line" is wrong for the current
  tree.
- **kind 3 half:** byte-for-byte identical, no size oracle moves, **no decoder on earth can tell the
  difference**, and the old peer terminates on a claim — i.e. it drives the exact
  `MarkMirrorKilledLocally`-before-the-engine-call path that C2 exists to remove, on exactly the
  bodies that need it, **silently**. This half alone requires the bump.
- **Therefore:** keep the bump, but state its justification correctly. It is not "kind 5 would be
  dropped"; it is "kind 3 changed meaning and nothing on the wire says so". A ledger that repeats
  the wrong argument will be argued down by the first person who notices `DEC_KIND` exists.

### 3.3 Assignment, in landing order

**The batch lands first (it already has), so it takes 11. C2 takes 12.**

**Do not fold C2 into 11.** The fold is only defensible while *no* build carrying 11 has left the
build machine. Once it has, folding produces two distinguishable builds advertising the same
number, both accepting each other's packets, disagreeing about whether a kind-3 record ends a life —
the forbidden row of §5, which is precisely the failure mode the bump exists to prevent. The cost of
not folding is one integer; the cost of folding badly is a silent death-desync that no log reports.

Folding remains **legal** under one narrow condition, and only one: *the batch has never been run on
a second machine, and C2's S6 lands in the same build as the batch's first ship.* If that is true,
the two changes are one build and one number (11) is correct — but the changelog comment must then
name both, and this ledger's table is amended, not appended to. **Since the constant on disk is
already 11 and the layout is already implemented, the safer and assumed reading is that 11 is
spent.** Treat the fold as unavailable unless someone can show the batch never shipped (§10 U6).

**Amendment — 14 is allocated to sail sync (§4.4).** The assignments stand as written: 10 legacy, **11
spent** (batch, on disk at `netstate.h:141`), **12 = C2**, **13 = C2-R4 / N6** (reserved, unbuilt —
§3.4, §4.5), and now **14 = sail sync** (`PlayerState` tail append). In landing order that is 11 → 12
→ 13 → 14; a change that lands earlier does not inherit a later number, and 13 is still a reservation
that may be skipped if R4/N6 never land. Nothing in this ledger has been renumbered to make room for
14. Note also that the reason 14 is forced is **R1** (11 is spent), *not* R2: a `PlayerState` size
change is caught by the receive path rather than mis-decoded — though see §4.4 for *which* check
catches it, because it is not the version check an operator would expect.

### 3.4 Renumbering fallout

`c2-implementation-spec.md` §7 **R4** says the alternative (a per-packet known-dead objId list in
`EntityWireHeader`) is "the change to make, at proto 12". **12 is now C2's.** R4 moves to **13**, and
it must not be folded into 12 either — R4 adds a fixed per-packet field (+64 B at 8 entries), which
is a real layout change and would invalidate C2's own "layout unchanged" property.

---

## 4. Version table

`State` = what is on the wire. `Peer on previous version` = what a peer one version behind
experiences when it receives this version. Sizes are bytes.

### 4.1 V10 — legacy (superseded)

| | |
|---|---|
| **Contents** | `EntityWireHeader` 20 B (`magic, protoVer, seq, epoch, count`); one datagram per snapshot, no chunking; `EntityState` 56 B including `hullHP`; `ENTITY_WIRE_RECORD_MAX` 66; `EntityKind` 1/2/3, kind 3 = **terminal**. |
| **Wire size** | header 20; record max 66 (true 58); snapshot `sizeof(EntityPacket)` 7184; worst-case datagram 20 + 128×58 = 7444 → 5–6 IP fragments at MTU 1500. |
| **Peer on 9** | reject-with-log (`DEC_PROTO`, both lanes). |
| **Rollback** | N/A — retired. **Do not resurrect**: 10 is spent. |

### 4.2 V11 — entity chunking + worldId + hullHP removal (**current, landed, frozen**)

| | |
|---|---|
| **Contents** | `EntityWireHeader` 32 B: `worldId` added (a snapshot from another world is dropped), `count` now means *full snapshot* count, `chunkIndex`/`chunkTotal` added. Snapshots split into ≤1400 B payload chunks sharing one `seq`, reassembled per-`seq`; a partial set is never applied. `EF_HULLHP` (bit 3) retired and never reused; `EF_ALL = 0x01F7`, legal mask `0x00F7`. `EntityState` 56 → 52 B. `ENTITY_WIRE_RECORD_MAX` 66 → 62. |
| **Wire size** | header **+12**; record **−4**; `sizeof(EntityPacket)` 7184 → **6672 by arithmetic** (16 + 128×52, settled 2026-11-08 — see §9.2; the batch's 6704 was 6672 plus one 32 B `EntityWireHeader`); worst-case datagram now **≤ 1428 B** (1400 payload + 28 IP/UDP) → **1 fragment at MTU 1500/1492**, down from 5–6. This is the actual fix: fragmentation stops being structural, not merely rarer. |
| **Peer on 10** | **reject-with-log, both lanes.** Log `[Net] <lane> packet REJECTED protoVer=10 expected=11 (both peers must run the same build)`; `g_rxProtoMismatch` increments; **no** entity or player state reaches the apply path. Symptom is therefore total sync loss with a named cause, not a desync. |
| **Peer on 12** | reject-with-log (see V12). |
| **Rollback** | **Loud, therefore safe — but only if complete.** Reverting to 10 moves the constant, so every 11 peer is refused with a log line. A *partial* revert is forbidden: restoring `NET_PROTO_VER = 10` while leaving the 32 B header or the removed `hullHP` in place publishes a build that claims 10 and cannot parse 10 — the one genuinely unrecoverable state. The revert set is exactly: constant + `EntityWireHeader` + `EntityState::hullHP` and its wire field/bit + `ENTITY_WIRE_RECORD_MAX` + `ENTITY_WIRE_HEADER_SIZE` + `wire_model_test.py` expectations + `SelfTestWire` fixtures. |

### 4.3 V12 — C2 death ownership (**planned**)

| | |
|---|---|
| **Contents** | `EntityKind` gains **`KIND_VANISH` = 5**, terminal. `kind == 3` demoted to **non-terminal claim**. Decoder accepts 5; the receive peel skips **both** kill kinds out of the snapshot slot (`hadNonKill` not set by either); `ProcessKillEvents` dispatches on kind; `SendHealthEvent` / `PushHostDeath` / `GuestPushDeath` may emit 5. Host-side promotion emits 5 when a claim's body leaves the capture set. Steps S1–S5, S7–S10 ride inside this version but change no layout. |
| **Wire size** | **zero layout change**: header 32, record max 62, `EntityState` 52 all stand. Byte **cost** is behavioural, not structural: repeat-while-dead forces `EF_DEAD` on every snapshot for every corpse, so a previously-omitted corpse now costs its 16 B fixed part + 1 B `EF_DEAD` ≈ **17 B/snapshot/corpse** (my arithmetic from the declared record layout; C2 §2.2 quotes "≈ +1.7 KB" at 128 corpses, which does not reconcile with 128×17 = 2176 B — see §9.3). With chunking this is absorbed as extra chunks; it must still be checked against the `EntitySyncTick` budget before a full-world test. |
| **Peer on 11** | **reject-with-log, both lanes** — because the constant moves (R3). Without the bump: 11 peer **accepts** a kind-3 claim and terminates on it (silent, no log — a claim is a legal kind 3), and **`DEC_KIND`-rejects** a kind-5 record (loud at the decode layer, scope unproven, §10 U2). So the mixed pair is *partly* loud and *wholly* divergent — which is worse than uniformly loud, because the loud half looks like a decode bug while the silent half corrupts ownership. |
| **Peer on 10** | reject-with-log (`expected=12`), same as V11 vs 10. |
| **Rollback** | **Revert S6 and the constant together, or not at all.** S1–S5/S7–S10 are layout-neutral and could in principle survive at 11, but they assume claim/vanish vocabulary exists; shipping them under an 11 constant produces a build that says 11, parses 11, and disagrees with 11 on the meaning of kind 3 — the forbidden row. A full revert restores kind 3 to terminal and removes kind 5; 12 peers then get a log line. Nothing is persisted, so no data migration exists (tombstones and the claim table are process-local, C2 §3.4). |

### 4.4 V14 — sail sync: `PlayerState` tail append (**allocated here; not landed**)

Added after §4.3 by the sail increment (`ops/evidence/sail-sync-spec.md`). Nothing above is renumbered;
V13 stays a reservation with no section of its own (§3.4, §4.5 rows) because it is unbuilt.

| | |
|---|---|
| **Contents** | `PlayerState` gains two fields **inside its existing tail pad** — no field before `valid` moves, nothing is removed, and the struct size does not change: `sailMode` (`uint32_t`, at `+560`, captured from `*(a3+0x314)`, i.e. the source of the `SailManager+0xBC` mirror) and `sailScale` (`float`, at `+564`, from `*(a3+0x320)`, source of the `+0xC4` mirror); `valid` moves from `+560` to `+568`. They carry the sender's own sail **level and scale**, not the sail force (the force is a locally derived term — the ghost's wind is its own). **The entity lane is untouched**: no new `EF_*` bit, `EntityState` stays 52, `EntityWireHeader` stays 32, `EntityPacket` stays 6672, `EF_ALL` stays `0x01F7`. |
| **Wire size** | `sizeof(PlayerState)` **576 → 576 — unchanged.** The two 4-byte fields (`u32` `sailMode`, `f32` `sailScale`) land at **`+560..+567`**, inside the **15 B of tail pad** that already existed after the old `valid@+560`; `valid` moves to `+568`, the used total is 569 B, and `round_up(569, 16) = 576` because the struct's `__declspec(align(16))` members fix its alignment at 16. The append consumes padding; it adds **zero** bytes to the datagram. Compiler cross-check: a 4-byte `shipClass` was absorbed at `+560` by the same pad, which is what `static_assert(sizeof(PlayerState) == 576)` (`ref/AC4Coop/src/netstate.h:136`) certifies. **Correction (2026-11-08):** this row previously read "576 → 592 (8 B payload + 8 B tail pad)", derived as `round_up(584, 16)` by placing the fields *after* the padded size. That was an arithmetic error; 592-byte packets would have been rejected by every real 576-byte build at `net.cpp:521`. |
| **Peer on 11/12/13** | **Rejected, nothing applied — and now by the *version* gate, loudly.** With the size unchanged at 576, the equality `playerPkt = (magic == NET_MAGIC && n == (int)sizeof(PlayerState))` (`net.cpp:521`) is **true**, so the datagram reaches `const bool playerOk = playerPkt && peerProto == NET_PROTO_VER;` (`net.cpp:547`) and `if (playerPkt && !playerOk)` fires: `LogProtoMismatch("player", ...)` names the mismatch and no state is applied. **This is the opposite of what this row said before 2026-11-08**, and it holds only because the size does *not* change: the earlier length-gate analysis (and its struck-through counter note) was a consequence of the wrong 592 arithmetic. What an old peer *would* decode if the gate were absent is the R2 hazard and the reason the bump is semantics-driven: `valid` is read from `+560`, where the new build puts `sailMode`, and the real `valid@+568` is ignored. The **entity** lane is unaffected by the layout but not by the constant: `EntityWireHeader.protoVer` carries the same `NET_PROTO_VER`, so 11/12/13 peers log `protoVer=14 expected=<n>` and apply nothing. |
| **Rollback** | **Revert the two fields, the `valid` move and the constant together, or not at all.** V14 has no partial state worth keeping: the layout move plus the two fields are the whole of it. The specific trap is a *fields-in / constant-back-to-13* build: it **is** the same size (576), so a true 13 peer accepts the datagram at `net.cpp:521` and then reads `valid` from `+560` — the low byte of `sailMode` — i.e. it silently applies a puppet from the wrong byte. That is the §4.2 "publishes a number it cannot parse" failure narrowed to one lane, and it is *worse* than the pre-2026-11-08 shape because the length gate no longer stops it. Revert set: the two `PlayerState` fields and their comment; `valid` back to `+560`; `NET_PROTO_VER` back to 13; the changelog line on the constant; `peer9._PLAYER_FIELDS` (drop `sailMode`, `sailScale`, restore the pad width); `wire_model_test.py`'s `valid` offset expectation; `SelfTestWire`'s layout assertion; and the ghost-side capture/apply code if it shipped in the same commit. Nothing is persisted — no migration exists. |

> **Correction, 2026-11-08 (implementation `c3ca579` in `ref/AC4Coop`).** The two sentences struck in the
> row above are **false**, and the consequence was worse than "symptom-shaped": a player datagram with the
> right magic but `n != sizeof(PlayerState)` is dropped **before** the `if (playerPkt || entityPkt)` gate,
> so it **never incremented `rejects`** - it was invisible in every counter, not merely anonymous in the
> summary. The old text was not wrong about *safety* (no state reached the apply path) and not wrong about
> the *entity* lane. What changed at `c3ca579`: `RecvThread` emits a one-shot
> `[Net] player packet SIZE MISMATCH n=%d expected=%d (peer build differs; protoVer=%u)`, gated to the
> configured peer only, and increments a new `Net::Stats::sizeMismatch`; that counter is surfaced on
> `[Net] rx rejects=... protoMismatch=... sizeMismatch=...` and on the `[Health]` line (buffer 256 -> 288).
> So a future peer on a different build now presents as `SIZE MISMATCH`, not as silence. The entity lane
> needs no such fix: it cannot fail its length gate before its version gate
> (`n >= ENTITY_WIRE_HEADER_SIZE` is a minimum), so it always reaches the named
> `LogProtoMismatch("entity", ...)`; a sub-header entity datagram carries no build-difference signal.
**Oracle updates this version cannot land without** (the R4 obligation, narrowed):

1. `ops/tools/peer9.py` — append to `_PLAYER_FIELDS`: `("sailMode", "I")`, `("sailScale", "f")`, `("_pad8", "8x")`. The helper already treats `_pad*` as padding and `struct.calcsize("<8x") == 8`, so `py_player_layout` must produce the **same** total the C layout computes.
2. `ops/tools/wire_model_test.py` — the two `PlayerState` size asserts move **together** with the printed literal and the docstring; no assertion may be loosened to pass. **The entity-lane asserts must stay green and untouched** (`EntityState` 52, `EntityPacket` 6672, header 32, record 62, `EF_ALL 0x01F7`) — that is the machine-checkable proof that the sail change did not move the entity lane.
3. `SelfTestWire` — the `sizeof(PlayerState)` assertion to the computed total. Note the shape of the real risk: the buffer is 16384 B so there is no truncation risk, but because `RecvThread` compares **equality**, an in-mod `SelfTestWire` that encodes one size and asserts another yields 100% rejection of its own packets — the most misleading failure available. Assert against the same compiled `sizeof` the sender uses, never a literal.
4. Negative control (R4, both lanes): a synthetic 13 peer must show the entity lane's `packet REJECTED protoVer=13 expected=14` line and, on the player lane, **zero applied state** (`g_haveRemote` unchanged) — and the test must expect the *length* rejection path, not `LogProtoMismatch`, or it will fail for the right reason and be "fixed" for the wrong one.
5. `--self-check` and the selection/`GhostMarkerSuppress` expectations stay orthogonal: they must still pass **unmodified**, exactly as in §4.5's selection row.

### 4.5 Pending changes that do **not** move the version

*(numbered 4.4 before V14 was allocated; content unchanged, cross-references to "§4.4 rows" mean these.)*

| change | wire effect | verdict |
|---|---|---|
| **`Coop:GhostMarkerSuppress`** | none (render-side suppression) | no bump |
| **damage relay** | none (no wire field) | no bump |
| **selection policy** (`selection-policy-spec.md` §7) | sender-only; `key = 0` for ships is byte-compatible and `ApplyShips` never reads `key`; "`wire_model_test.py` must still exit 0 **without modification**" is the explicit guard | no bump — and the unchanged model test is the proof |
| **N6 max-HP** | **deferred; would need a bump if ever added** — a max-HP value either needs a new field (layout) or overloads `hp` (meaning). Under R2 the second case also bumps. Allocate **13** if it lands after C2, or fold into 12 only if both ship in the same build and 12 has never left the machine. | no bump while deferred |
| C2 **R4** (per-packet known-dead list) | +64 B fixed per packet at 8 entries (C2 §7 R4) | **13** if adopted (§3.4) |

---

## 5. Compatibility matrix

`A` = **accepted**, behaviour as specified. `R` = **rejected-with-log** (`[Net] <lane> packet
REJECTED protoVer=… expected=…`, `g_rxProtoMismatch++`, nothing applied). `S` = **silent /
undefined** — the forbidden state: accepted, no log, divergent behaviour. Every cell is symmetric
except where noted; the entity lane is the one that matters, but the player lane is gated the same
way in this tree (§2).

| peer A \ peer B | **10** | **11** (batch) | **12** (C2) | **13** (reserved) | **14** (sail) |
|---|---|---|---|---|---|
| **10** | **A** — legacy end-to-end, no log | **R** both lanes, no entity/player sync | **R** both lanes, no sync | — unbuilt | **R** both lanes (player lane: anonymous, see §4.4) |
| **11** (batch) | **R** both lanes | **A** — chunked, 1 fragment | **R** both lanes | — unbuilt | **R** both lanes |
| **12** (C2) | **R** both lanes | **R** both lanes | **A** — same layout as 11, new kind semantics | — unbuilt | **R** both lanes |
| **13** (reserved) | — unbuilt | — unbuilt | — unbuilt | — | — unbuilt; cell is filled from V13's own layout when it lands |
| **14** (sail) | **R** both lanes | **R** both lanes | **R** both lanes | — unbuilt | **A** — 11/12 layout + 2 sail fields; entity lane byte-identical to 11 |

Two things about the 14 row that are not visible in the letters:

- **The entity lane rejects too, even though its layout did not change.** `EntityWireHeader.protoVer`
  carries the one `NET_PROTO_VER`, so an 11/12/13 peer refuses a 14 entity packet with the normal
  `DEC_PROTO` line naming both numbers. "Entity lane untouched" describes the **bytes**, not the
  gate — a mixed pair syncs nothing on either lane.
- **The 14 player-lane cells are `R` without a version line.** `n == sizeof(PlayerState)` fails before
  `peerProto` is read (`net.cpp:521` vs `:547`), so the packet is dropped and counted, but the log
  says length/total, not `expected=14`. Safe (nothing applied), less diagnosable than a V12 reject.

Same-version rows, spelled out because that is where the real risk lives:

| pair | result | why |
|---|---|---|
| 10 ↔ 10 | A | unchanged behaviour, no chunking, 5–6 fragments on long snapshots |
| 11 ↔ 11 | A | chunked; `worldId` mismatch drops the snapshot (a *drop*, not a log — see U3) |
| 12 ↔ 12 | A | C2 semantics; this is the only pair that implements the claim/vanish split |
| **11-batch ↔ "11"+C2 (unbumped)** | **S** | **the forbidden row.** Kind 3 treated as terminal by the batch build and as a claim by the C2 build → a corpse-class death is applied twice, or the drive tick drops a live body, with **no** log distinguishing the builds. Kind 5 is refused by `DEC_KIND` on the batch build (loud) while the C2 build believes it was delivered → half-loud, wholly divergent. |
| 12 ↔ 12, one side pre-S10 | A | S10 is retention, not format; a missing vanish re-announcement degrades to C2's stated limitation R3, not a decode error |
| 14 → 14 | A | sail level + scale carried; player datagram **576 B (size unchanged)**, entity lane byte-identical to 11/12. Because the length equality cannot tell the builds apart, `peerProto` is the **only** discriminator — see §8.1 |
| **11 ↔ 14**, **12 ↔ 14** | **R** | both lanes: entity lane logs `protoVer=14 expected=<peer's own number>` (the constant moved, the layout did not); player lane was refused by the length equality and, before `c3ca579`, reached no counter at all; since `c3ca579` it logs a one-shot `SIZE MISMATCH` line and increments `Net::Stats::sizeMismatch` (see 8.1) — no state applied in either direction |
| **13 ↔ 14** | **R** | 13 does not exist yet. When it lands this cell is rewritten from its actual layout; until then "13" is a reservation, not a build, and a build claiming 13 is unauthorised |

Notes on the cells:

- **No "R" cell is silent.** Every rejection goes through the same log line and the same counter, so
  the operator sees *which* lane and *which* two numbers — this is why the ledger treats R as safe. (As of `c3ca579` a size-mismatch rejection is named on its own line and counted in its own `Net::Stats::sizeMismatch`; before it, the player lane size drop was counted nowhere - see 4.4.)
- **`worldId` mismatch is a drop, not a rejection** (V11, `world-transitions` X5): same proto, wrong
  world → snapshot discarded. That is not a version-compatibility cell, but it will look like one to
  whoever next reads a log where 11↔11 "loses sync", so it is recorded here.

---

## 6. What each pending change does to the version (decision record)

| pending change | version effect | decision |
|---|---|---|
| entity-wire batch (chunking, `worldId`, `hullHP` removal) | **11** | landed; 11 is spent |
| C2 (kind 3 → claim, kind 5 → terminal) | **12** | assigned here; not 11 §3.3 |
| C2 R4 (per-packet known-dead list) | 13 if adopted | C2's "at proto 12" is stale §3.4 |
| selection policy | none | sender-only, byte-compatible §4.4 |
| `GhostMarkerSuppress` | none | no wire |
| damage relay | none | no wire |
| N6 max-HP | deferred; 13 (or folded into 12 if same build) | §4.5 |
| **sail sync** (`sailMode`/`sailScale`, `PlayerState` tail pad) | **14** — allocated | §4.4. Forced by **R1** (11 is spent, 12 and 13 are taken) **and by R2**: the size does not change (`PlayerState` **576 → 576**; `valid` `+560` → `+568`), so an old peer passes the length equality and would mis-read `valid` — semantics, not length, is what the bump buys. Entity lane untouched. The oracle obligation (peer9 + model test + `SelfTestWire`) is an **offset** obligation, not a size one |

---

## 7. How to bump (checklist)

Run in order. Each step is a gate; do not start the next one on a red gate.

1. **Decide the number under R1/R2**, and write down *which* of the two rules forces it. If the
   answer is "layout unchanged" followed by a semantic change, the answer is R2.
2. **Edit the constant** in `ref/AC4Coop/src/netstate.h` and extend **the trailing comment on the
   constant** with a one-line changelog in the existing style — `<n>: <what changed on the wire AND
   what it means>`. The comment, as quoted at the time of writing — superseded 2026-11-08, the current line reads `… hullHP removed, shipMaxHP` — read `11: entity chunking + worldId, hullHP removed; 10:
   float shipHP (GcLShip+0xD0)`: the *number*, the *structural* change, and the *meaning* in one
   line. Keep that shape; a bare number is not a changelog.
3. **Update the detailed block** that documents the changed layout (the proto-11 paragraph above
   `EntityField`, and the `EntityWireHeader` / `EF_*` comments). If a retired thing stays retired,
   say so at the bit (`EF_HULLHP`: "bit 3 is NEVER reused"), because the next person will otherwise
   reuse it.
4. **Run `ops/tools/wire_model_test.py`.** For a *layout-neutral* bump (V12) it must exit **0
   unmodified** — that is the proof the layout did not move. For a layout change, update its
   expected sizes **in the same commit** and never loosen an assertion to make it pass.
5. **Update `SelfTestWire`** in the same commit: size assertions, `count` assertions, kind-range
   assertions, and any "second encode pass yields a header-only packet" fixture affected by the new
   semantics. If the bump grows `PlayerState` (V14), the assertion to get right is **equality with the
   compiled `sizeof(PlayerState)`**, not a bound: the receive buffer is 16384 B (`net.cpp:515`) so
   truncation is not the risk, but `RecvThread` tests `n == (int)sizeof(PlayerState)` (`net.cpp:521`),
   so a self-test that encodes one size and asserts another produces total rejection of its own
   packets. And expect that rejection to be **anonymous on the player lane** — the length test fires
   before `peerProto`, so `LogProtoMismatch` is not reached (§4.4).
6. **Widen the kind range deliberately.** `netstate.h` documents that the decoder rejects any kind
   above `EK_KILL` with `DEC_KIND`. A new kind is only legal if that check is widened in the same
   commit, and the check must stay a *range* check (0 and every unassigned value rejected) — never
   "accept anything ≤ max".
7. **Synthetic previous-version peer — both lanes.** Extend the synthetic peer (today
   `ops/tools/peer9.py`) to speak version `N−1` and drive **one entity packet and one player
   packet**. Assert, by grep on the log:
   - exactly two `packet REJECTED protoVer=<N−1> expected=<N>` lines, one per lane, with the lane
     name in the `%s`;
   - `g_rxProtoMismatch` incremented by exactly 2;
   - **zero** `[Kill]`, `[Mirror]`, `[Cap]`, `[Net] apply` lines attributable to those packets —
     nothing reached the apply path.
8. **Assert the new version accepts itself and its own chunking**: two `N` peers complete a
   snapshot, including one that spans >1400 B (force it with `Coop:SyncMaxEntities=128` in a crowd),
   and a truncated chunk set is discarded rather than applied.
9. **Commit the constant with its code** (R3) — one commit, message naming the rule (R1/R2), the
   contents, and what a previous-version peer now sees.
10. **Record the row** in §4/§5 of this ledger, with the date it first shipped. A version is
    "spent" at the moment it first runs on a second machine, and that is what the row is for.

---

## 8. Verification done for this ledger

Nothing was built, no game was run. The reject-path facts in §2 come from reading the decode and
poll sites; the layout facts from `netstate.h`; the change intent from the two specs. Everything
unverified is in §10, and the two arithmetic disagreements are in §9.

### 8.1 Sail-increment re-verification (HEAD tree, this session)

Two assumptions in `ops/evidence/sail-sync-spec.md` §8.3 were flagged as unread. Both are now settled
against source, one of them *against* the spec:

- **Buffer — verified, and it is not a blocker.** `net.cpp:512-518`, quoted:
  `char buf[16384];` … `int n = recvfrom(g_sock, buf, sizeof(buf), 0, (sockaddr*)&from, &flen);`.
  **16384 B**, i.e. 28× a 576 B `PlayerState`. The spec's fear ("a 576-byte buffer would truncate and
  then fail its own length check") does not apply — the buffer is over-provisioned for
  `EntityPacket`, and the comment above it says so: *"Read into a buffer sized for the LARGEST packet
  type (EntityPacket), then dispatch on the leading magic."*
- **The check the spec named is not the check that fires.** `net.cpp:521`:
  `bool playerPkt = (magic == NET_MAGIC && n == (int)sizeof(PlayerState));` — an **equality** on the
  datagram length, evaluated before the version gate at `net.cpp:547`
  (`const bool playerOk = playerPkt && peerProto == NET_PROTO_VER;`). A *hypothetical* 592 B packet from a 576 B peer (V14 as previously mis-derived; the corrected sail packet is 576 B, so this case does not arise)
  therefore makes `playerPkt == false`, so `playerOk` is never computed and `LogProtoMismatch` is
  never called; ~~the drop is counted only in `g_rxRejects` (`net.cpp:568-571`)~~ **(FALSE - the drop happened before the gate and incremented nothing; corrected 2026-11-08 at `c3ca579`, which adds the one-shot `SIZE MISMATCH` line and `Net::Stats::sizeMismatch` - see 4.4)**. Net effect: the
  version bump still *rejects* (safe), but it rejected **without the version-named line** the spec
  §3.3 promised. Recorded in §4.4 rather than papered over; the fix (parse `peerProto` before the
  length test) was **not** taken at c3ca579; the landed fix names the size mismatch instead of reordering the gates (see the correction note in 4.4).
- **Constant — still 11 on disk.** `netstate.h:141`:
  `static const uint32_t NET_PROTO_VER = 11;  // 11: entity chunking + worldId, hullHP removed, shipMaxHP`.
  No 12/13/14 has been written, so the allocation in §3.3/§4.4 (12 = C2, 13 = R4/N6, 14 = sail) is
  still the live one. Two side observations, both relevant to §10 U10: the changelog line now names
  `shipMaxHP`, and the inline comment once cited at `net.cpp:540-541` called a player datagram "**560 B**" (that comment is
  gone; `net.cpp:576` now states `// sizeof(PlayerState) = 576 B`) —
  two different numbers for `sizeof(PlayerState)` in two files, neither of them the 576 the spec
  assumes. Do not resolve this by arithmetic; take the base from a green `wire_model_test.py` run.

---

## 9. Open decisions (must be settled before the next bump, not after)

### 9.1 The kind-4 hole
`enum EntityKind` currently allocates 0 (reserved), 1 (ship), 2 (guard), 3 (kill) and rejects
everything else — so **kind 4 is simultaneously unallocated and illegal**. C2 proposes
`KIND_VANISH = 5`. Either **reserve 4 explicitly** in the enum (a named `EK_RESERVED_4` with a
"never publish" comment, matching the `EF_HULLHP` bit-3 precedent) or use 4. Do not leave a hole
that reads as an oversight: the next author will assume 4 was skipped for a wire reason that does
not exist.

### 9.2 `sizeof(EntityPacket)` after the batch: 6704 or 6672?
The batch is described as `7184 → 6704`. Arithmetic over the declared layout gives `16 + 128 × 52 =
**6672**` (`EntityPacket` is `#pragma pack(push,1)`; header is `magic, protoVer, seq, count` = 16 B;
`EntityState` sums to 52 B). The two figures differ by 32 B — exactly one `EntityWireHeader`, which is
**not a member** of `EntityPacket` (that struct's own header is 16 B), so 6704 double-counts it.
**Settled 2026-11-08 (§10 U1 closed): `sizeof(EntityPacket)` = 6672**, confirmed by
`py -3.14 ops/tools/wire_model_test.py` and `py -3.14 ops/tools/peer9.py --selftest`. On any later batch,
still take the number from the oracle rather than from this page.

### 9.3 The repeat-while-dead byte cost
C2 §2.2 says "≈ +17 KB/s" at 128 corpses and describes it as "+1 payload byte per dead body per
snapshot, plus the fixed part of a record that was previously omitted". The fixed part of a record is
**16 B** (`key, kind, idKind, mask, wireId`), so a previously-omitted corpse costs ≈ **17 B**, and
128 of them is ≈ **2176 B/snapshot**, not 1.7 KB. My arithmetic, from the declared record layout —
it does not change the conclusion (chunking absorbs it) but it does change the number that gets
compared against the `EntitySyncTick` budget, so reconcile it before quoting.

---

## 10. UNPROVEN

Not established this session. Do not cite as fact; each one names what would settle it.

- **U1 — CLOSED 2026-11-08 — `sizeof(EntityPacket)` = 6672.** `16 + 128 × 52` under
  `#pragma pack(push,1)`, no padding; green in `ops/tools/wire_model_test.py` and `peer9.py --selftest`.
  The batch's 6704 = 6672 + 32 is one `EntityWireHeader` counted twice: `EntityPacket`'s own header is
  16 B, the wire header is a separate 32 B struct. §9.2. No layout doubt remains.
- **U2 — the scope of the `DEC_KIND` rejection.** `netstate.h` documents that the decoder rejects a
  kind above `EK_KILL`; I read the **comment**, not the code. Whether it drops the record, the whole
  packet, or neither (leaving the record to `ProcessKillEvents`), and whether it logs, decides
  whether C2's kind-5 half is loud or silent. §3.2 depends on this; the bump decision does not.
- **U3 — mid-snapshot proto rejection.** The entity lane has two `DEC_PROTO` sites (whole-packet and
  per-chunk). What happens when chunk 0 is accepted and chunk 2 carries a wrong `protoVer` — whether
  the partial reassembly slot is left pending, discarded, or applied later — was **not traced**.
  This is the one place where "reject" might not mean "safe".
- **U4 — whether a rejected player packet still updates `g_peerPos`.** `playerOk` gates the apply;
  whether the position was already latched before the gate was not read. It matters because
  selection ranks against `g_peerPos` (§`selection-policy-spec.md` §2.1), so a stale peer position
  from a rejected packet would bend selection silently.
- **U5 — `ProcessKillEvents`' `kind != KIND_KILL → continue`.** Quoted from C2 §5.1, not read in
  this session. If U2's rejection fires first, that filter is unreachable for kind 5 and C2's
  "silent drop" argument is void (the bump still stands on the kind-3 argument — §3.2).
- **U6 — whether the batch has ever run on a second machine.** The fold in §3.3 is legal only if it
  has not. The tree shows the constant as 11; it cannot show whether an 11 build was handed to
  anyone. **Ask the operator; do not infer from the commit.**
- **U7 — the N6 max-HP shape.** Whether it needs a new field or can ride `hp` decides 13-vs-no-bump.
  No spec I read fixes it.
- **U8 — `ENTITY_WIRE_RECORD_MAX = 62` post-chunking.** The header comment claims a true worst case
  of 54 and calls 62 deliberate headroom; I did not re-derive the per-field maximum against the
  current encoder. The chunk cap (20 records / 1400 B) is quoted from `mtu-fragmentation.md` §4.1,
  which was written against a **24 B** header; the shipped header is 32 B, so the record budget
  (1400 − 32 = 1368) and the 20-record cap should be re-derived once against the real encoder.
- **U10 — CLOSED 2026-11-08 — `sizeof(PlayerState)` = 576.** Green in `ops/tools/wire_model_test.py`
  (`576 B`, align 16) and `py -3.14 ops/tools/peer9.py --selftest` (`SELFTEST PASS: sizeof(PlayerState)=576`),
  and stated as fact at `net.cpp:629`: `// sizeof(PlayerState) = 576 B, an entity one >= ENTITY_WIRE_HEADER_SIZE, so`.
  The "**560 B**" comment this entry cited is gone — the X4b size-mismatch comment now sits at
  `net.cpp:547-562` (name + two `wsprintfA` branches) and `:595-601` (the X4b one-shot note), not at
  `:540-541`. The changelog on the constant
  (`netstate.h:141`) does name `shipMaxHP`; proto 11 adds it at the struct tail, so §4.4's field list predates
  it. **Consequence — and a correction (2026-11-08):** the sail append is **absorbed by the tail
  pad** — `round_up(569, 16) = 576` — so the size does **not** move and no size assert changes;
  only the reported offset of `valid` does (`+560` → `+568`). The `round_up(584, 16) = 592` figure
  this entry used to state was wrong: it added the fields *after* the padded size rather than inside the
  15 B of pad that `shipClass` had just demonstrated. The closing rule is exactly why it was caught:
  settle size arithmetic with the compiler (`static_assert`, `cl /d1reportSingleClassLayout`) —
  never from a document, including this one.
- **U11 — the player tick rate.** Used only for the sail increment's bandwidth figure and its
  "≤ 5 ticks" latency bound. Not measured, not read from a constant. Quote bounds in milliseconds
  until it is logged. Does not affect the version number.
- **U12 — whether the player lane's version-named reject should precede the length test.** Not a
  verified defect, a decision: today `n == sizeof(PlayerState)` is tested before `peerProto`
  (`net.cpp:521` vs `:547`), so a same-build-different-size peer was rejected anonymously **before `c3ca579`**; that commit adds the one-shot `SIZE MISMATCH` line and `Net::Stats::sizeMismatch`, so the version-named line is still unreachable but the case is no longer silent. Moving the
  `peerProto` read earlier would make V14's mixed pairs diagnosable at the cost of touching the reject
  path every version depends on. Recorded so the choice is made explicitly, not by whoever next reads
  a log full of anonymous rejects.
- **U9 — `mtu-fragmentation.md` §4.2's header sketch is stale.** It proposes 24 B (`count` u16,
  `_pad`); the tree implements 32 B (`count` u32, `worldId` u64). Any budget table quoting 24 B is
  describing a design that did not ship. Recorded so the next reader does not re-derive chunk math
  from it.
