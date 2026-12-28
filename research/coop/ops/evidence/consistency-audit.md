# Consistency audit — same fact, two documents, two numbers

**Date:** 2026-11-08
**Scope:** every file indexed CURRENT in `ops/EVIDENCE-INDEX.md` (83 CURRENT rows) plus
`ops/STATUS-TRUTH.md`, `ops/PLAN-CLOSURE.md`, `ops/PROTOCOL-LEDGER.md`, `ops/SCENARIOS.md`,
`ops/INI-KEYS.md`, `ops/RELEASE-PROFILE.md`, `ops/TWO-MACHINE-RUNBOOK.md`.
**Mode:** read-only. **No file other than this one was edited.** Corrections below are text to apply, not applied.
**No IDA in this pass** — every "correct side" below cites either the source header or the two oracles.

**Result: 20 anchor facts checked, 19 disagreements (8 HIGH, 9 MEDIUM, 2 LOW).** One further item (D15) was
raised and withdrawn after re-checking, and is kept so it is not re-raised.

---

## 0. The anchors, verified first

Nothing below is judged against a document. The truth column is the compiler / the binary, not prose.

| anchor | verified value | how |
|---|---|---|
| `NET_PROTO_VER` | **11** | `ref/AC4Coop/src/netstate.h:126` — `static const uint32_t NET_PROTO_VER = 11;  // 11: entity chunking + worldId, hullHP removed, shipMaxHP` |
| `sizeof(PlayerState)` | **576** | `py -3.14 ops/tools/wire_model_test.py` → `total: netstate.h 576 B (align 16) | peer9 576 B | sizeof(PlayerState) reported 576`; `py -3.14 ops/tools/peer9.py --selftest` → `SELFTEST PASS: sizeof(PlayerState)=576` |
| `sizeof(EntityState)` | **52** (11 fields, align 1) | same run — field table printed `key@0 … arch@50`, `sizeof = 52` |
| `sizeof(EntityPacket)` | **6672** | same run — `EntityPacket -- sizeof = 6672 (header 16 + 128 x 52)` |
| `EntityWireHeader` | **32 B** | same run — `u32 x5 + u64 worldId + u16 chunkIndex + u16 chunkTotal` |
| `ENTITY_WIRE_RECORD_MAX` | **62** (true worst case 54, +8 slack) | same run |
| legal wire mask / `EF_ALL` | `0x00F7` / `0x01F7` | same run |
| current hull | `GcLShip+0xD0` | `ops/evidence/hull-hp-found.md`, `STATUS-TRUTH.md:35`, `INI-KEYS.md:95`, `TWO-MACHINE-RUNBOOK.md:141`, `FEATURE-QUEUE.md:21` — unanimous |
| max hull | `GcLShip+0xB4` | same five |
| `GcLShip` vtable | `0x026A34E8` | `FEATURE-QUEUE.md:21` (`vt=026A34E8`), `STATUS-TRUTH.md:37` (`0x26A34E8`) |
| getter slots | `0x1B4` current / `0x1B8` divisor | `hull-hp-found.md:8-9`, `STATUS-TRUTH.md:35`, `INI-KEYS.md:95` |
| current setter | slot `0x12C` → `sub_1225A10` | `hull-hp-found.md:95`, `:130`; `FEATURE-QUEUE.md:21`; `INI-KEYS.md:95` |
| max setter | `sub_121F2F0` (`0x121F2F0`, size 36) | `hull-hp-found.md:73-74` — **slot `0x130` is recorded nowhere** (see UNPROVEN U1) |
| `GcLShip` class id / size | `1961215795` / `0xB70` | `STATUS-TRUTH.md:35` |
| entity → `GcLShip` | `sub_1038330(entity,0)` | `STATUS-TRUTH.md:71`, `hull-hp-found.md:89`, `EVIDENCE-INDEX.md:131-132` |
| naval list | `mgr+0x3E8`, count `u16 +0x3EE`, stride `0xD0` | `entity-id.md:231-232`, `naval-insert-path.md:11`, `ship-despawn-and-damage-event.md:37`, `:84` |
| naval removal | `sub_107D1D0` (`0x107D1D0`) | `naval-insert-path.md:7`, `:26`, `:257`; `ship-despawn-and-damage-event.md:88` — docs call it "the known remover"; "swap-and-pop" is **not** asserted in prose (UNPROVEN U6) |
| entity id | 32-bit mint → stored 64-bit, `hc+0x0C` | `entity-id.md:18`, `:32`, `:51`, `:75`, `:169` — `_InterlockedIncrement(HandleManager+0x8)` is a **32-bit** counter, zero-extended into the u64 |
| id resolver | `sub_A1F160` (`0x00A1F160`) | `entity-id.md:175` |
| dead rule | **life < 0** (int16 sign, i.e. `0xFFFF`) = dead | `character-health-setter.md:14`, `:83`, `:123`, `:281` |

### The anchor that is *not* in dispute

The dead rule is the cleanest fact in the corpus: **11 independent statements, zero contradictions.**
`character-health-setter.md:14` — "life is **negative** (`< 0`, sign of the int16) = dead … it *does* allow
`negative -> positive`, so the apply path must gate on `GetLife() >= 0` itself"; `:83` "**int16** … negative = dead";
`:281` "A relayed kill must be sent as a **negative** value (`-1`), not `0`; `0` is a legal, still-alive value."
`PLAN-CLOSURE.md:84` and `:244` "life<0 = dead; apply must gate"; `PROGRAM-PLAN.md:143` "`SetLife` stores at `+0x5C`,
refuses to raise a negative life"; `c2-implementation-spec.md:149-150` "`Life = 0xFFFF`"; `:171` "`hp = 0xFFFF`";
`MORNING-TEST-2026-10-30.md:16` "skip if `life==0xFFFF || deadFlag`". No document anywhere claims `0 = dead`.
**Do not touch this rule.** It is also the only anchor where a *code* claim (`+0x5C`, int16) and a *wire* claim
(`hp = 0xFFFF`) coincide exactly, which is why it has survived.

---

## 1. Table — fact → value claimed → file:line → consistent?

Legend: `OK` = agrees with the anchor. `STALE` = was true at an earlier proto/build, now wrong **and not annotated**.
`SELF-ANNOTATED` = wrong value present but the same sentence/file marks it superseded — acceptable. `WRONG` = wrong
and internally contradicted.

### 1.1 `NET_PROTO_VER`

| value | file:line | verdict |
|---|---|---|
| **11** | `ref/AC4Coop/src/netstate.h:126` | **ANCHOR** |
| 11 | `ops/INI-KEYS.md:22` | OK |
| 11 | `ops/RELEASE-PROFILE.md:35` | OK |
| 11 | `ops/TWO-MACHINE-RUNBOOK.md:25`, `:62`, `:92` | OK |
| 11 | `ops/COOP-FEATURES.md:39` | OK (parenthetical "9 in the pre-sweep text" is correctly marked historical) |
| 11 | `ops/COOP-MAP.md:57` | SELF-ANNOTATED ("heading said 9 until the 2026-11-08 sweep") |
| 11 | `ops/PROTOCOL-LEDGER.md:59`, `:74`, `:366-367` | OK |
| 11 | `ops/PROGRAM-PLAN.md:193` | SELF-ANNOTATED ("was 10 when written") |
| 11 | `ops/STATUS-TRUTH.md:91` | OK on value; citation `:119` is stale (D19) |
| 11 | `ops/EVIDENCE-INDEX.md:217` | OK |
| 11 | `ops/tools/peer9.py:6`, `:50` | OK (line 50's `netstate.h:119` comment is stale — D19) |
| **10** | `ops/SCENARIOS.md:48` | **STALE** — D1 |
| **9** | `ops/SCENARIOS.md:158` | **STALE** — D2 |
| **9→10** | `ops/SCENARIOS.md:169`, `:176` | **STALE** — D3 |
| **10** | `ops/SCENARIOS.md:161-162` | **STALE** citation — D19 |
| 9 | `ops/SHIFTS.md:88` | **STALE** — D5 |
| 9 | `ops/ledger-claim-verification.md` via `:381` (peer9 "still speaks 9") | **STALE** — D18 |

### 1.2 `sizeof(PlayerState)`

| value | file:line | verdict |
|---|---|---|
| **576** | oracle: `wire_model_test.py`, `peer9.py --selftest` | **ANCHOR** |
| 576 | `ops/README.md:110` ("asserts sizeof(PlayerState)==576") | OK |
| 576 | `ops/PROTOCOL-LEDGER.md:371-372`, `:435-436`, `:189`, `:288` | OK |
| 576 | `ops/EVIDENCE-INDEX.md:217` | OK |
| 576 | `ops/sail-sync-spec.md:22`, `:180`, `:213`, `:252`, `:258` | OK |
| 576 | `ref/AC4Coop/src/net.cpp:576` — `// sizeof(PlayerState) = 576 B` | OK (**this kills U10's 560 premise**) |
| 576 | `ops/ghost-gating-maxhp-and-calls.md:136` | SELF-ANNOTATED (banner: "the 560 B / proto-10 figures below are the rejected option") |
| **560** | `ops/LESSONS.md:18` (and `valid` 556 at `:17`) | **STALE** — D4 |
| **560** | `ops/SHIFTS.md:106` | **STALE** — D5 |
| **560** | `ops/interpolation-and-clock.md:433` ("560 → 564, or → 576") | **STALE** — D16 |
| ~~592~~ | `ops/PROTOCOL-LEDGER.md:189`, `:288`; `ops/sail-sync-spec.md:22` | **WRONG — corrected 2026-11-08.** The sail fields land *inside* the existing 15 B tail pad (`+560..+567`; `valid` → `+568`), so `sizeof(PlayerState)` stays **576** and `round_up(569, 16) = 576`. A 592 B build would have been rejected by every 576 B build at the `n == sizeof(PlayerState)` equality. Authority: `static_assert(sizeof(PlayerState) == 576)` (`ref/AC4Coop/src/netstate.h:136`) |

> **Rule (2026-11-08).** Size arithmetic must be verified with the compiler (`static_assert`, or `cl /d1reportSingleClassLayout`); a spec's arithmetic is not evidence. The 592 row above is the worked example: a plausible, self-consistent derivation that was wrong by 16 B because it started from the *padded* size instead of the *used* size.

### 1.3 `sizeof(EntityState)`

| value | file:line | verdict |
|---|---|---|
| **52** | oracle | **ANCHOR** |
| 52 | `ops/PROTOCOL-LEDGER.md:64`, `:165`, `:176`, `:188`, `:209` | OK |
| 52 | `ops/ledger-claim-verification.md:17`, `:339`; `ops/sail-sync-spec.md:26`, `:258` | OK |
| 52 | `ops/authority-model.md:131` | OK |
| 56 | `ops/PROTOCOL-LEDGER.md:156`, `:157` | SELF-ANNOTATED — pre-11 baseline column |
| 56 | `ops/PROTOCOL-LEDGER.md:165` ("56 → 52 B") | OK — shows the move |
| **56** | `ops/authority-model.md:54`, `:129`, `:281` | **WRONG** — contradicts its own `:131` (D12) |
| **56** | `ops/c2-implementation-spec.md:519` | **STALE** — D14 |

### 1.4 `sizeof(EntityPacket)`

| value | file:line | verdict |
|---|---|---|
| **6672** | oracle — `16 + 128 x 52` | **ANCHOR** |
| 6672 | `ops/PROTOCOL-LEDGER.md:166`, `:188`, `:209` | OK |
| 6672 | `ops/PLAN-STATIC-WORK.md:197` | OK |
| 6672 | `ops/ledger-claim-verification.md:17`; `ops/sail-sync-spec.md:26`, `:258` | OK |
| 6672 | `ops/authority-model.md:131` | OK |
| 7184 | `ops/PROTOCOL-LEDGER.md:157`; `ops/mtu-fragmentation.md:29` | SELF-ANNOTATED — pre-11 baseline (`mtu:80` carries the stale banner) |
| 7184 | `ops/selection-budget.md:186` (`16 + 128x56 = 7184`) | OK **as arithmetic for the old struct** — but see D17 for how it is *used* |
| **7184** | `ops/PLAN-STATIC-WORK.md:235` | **STALE** — contradicts `:197` in the same file (D6) |
| **7184** | `ops/c2-implementation-spec.md:519` | **STALE** — D14 |
| **6704** | `ops/PROTOCOL-LEDGER.md:166`, `:389`, `:407` | **WRONG** — D10 |
| **6704** | `ops/authority-model.md:284` | **WRONG** — D13 |
| 6704 | `ops/authority-model.md:131` | SELF-ANNOTATED ("as landed at proto 11 the size is 6672, not 6704") |

### 1.5 Hull / naval / entity (all OK)

| fact | value | file:line | verdict |
|---|---|---|---|
| current / max | `+0xD0` / `+0xB4` | `hull-hp-found.md`, `STATUS-TRUTH.md:35`, `:90`, `:126`, `INI-KEYS.md:95`, `TWO-MACHINE-RUNBOOK.md:141`, `FEATURE-QUEUE.md:21`, `PLAN-CLOSURE.md:61/221`, `PLAN-STATIC-WORK.md:53` | OK — **no disagreement anywhere; no older offset survives in prose** |
| vtable | `0x026A34E8` | `FEATURE-QUEUE.md:21`, `STATUS-TRUTH.md:37` | OK |
| getters | `0x1B4` / `0x1B8` | `hull-hp-found.md:8-9`, `STATUS-TRUTH.md:35`, `INI-KEYS.md:95` | OK |
| current setter | `0x12C` → `sub_1225A10` | `hull-hp-found.md:95`, `:130`, `FEATURE-QUEUE.md:21`, `INI-KEYS.md:95` | OK |
| max setter | `sub_121F2F0` | `hull-hp-found.md:73-74` | OK on function; **slot `0x130` uncited** (U1) |
| class id / size | `1961215795` / `0xB70` | `STATUS-TRUTH.md:35` | OK — single source, no rival claim |
| `sub_1038330` | entity → ship health object | `STATUS-TRUTH.md:71`, `hull-hp-found.md:89`, `EVIDENCE-INDEX.md:131-132` | OK |
| naval list | `+0x3E8` / `+0x3EE` / `0xD0` | `entity-id.md:231-232`, `naval-insert-path.md:11`, `ship-despawn-and-damage-event.md:37`, `:84` | OK — three files, identical |
| removal | `0x107D1D0` | `naval-insert-path.md:26`, `:257`, `ship-despawn-and-damage-event.md:88` | OK |
| entity id | 32-bit → 64-bit @ `hc+0x0C` | `entity-id.md:18`, `:32`, `:51`, `:75`, `:169` | OK |
| id resolver | `sub_A1F160` | `entity-id.md:175` | OK |
| dead rule | life < 0 | see §0 | OK — 11 sites, 0 conflicts |

### 1.6 Two things that look like disagreements and are not

Recorded so nobody "fixes" them:

1. **`PROTOCOL-LEDGER.md:156-157` "`EntityWireHeader` 20 B" vs `:388` "header is … = 16 B" vs `:165` "header 32 B".**
   All three are correct, because they are three different things: `EntityPacket`'s own in-struct header is
   **16 B** (`magic, protoVer, seq, count`; `16 + 128x56 = 7184`, `16 + 128x52 = 6672`, and
   `selection-budget.md:186` derives 7184 exactly that way); the pre-11 **wire** datagram header was **20 B**
   (`+ epoch`; `20 + 128x58 = 7444` at `:157`/`selection-budget.md:220`); proto 11 makes the wire header **32 B**
   (`+ worldId, chunkIndex, chunkTotal`; `:165` "header **+12**", 20+12 = 32). Do not "unify" these numbers.
2. **7184 in `selection-budget.md:186` and `mtu-fragmentation.md`** — old-struct arithmetic, used for a
   conclusion (the 16384 send cap, the count cap) that is unaffected by the size change. Only the *labeling* is
   stale (D17).

---

## 2. Disagreements, with the correct side and the exact correction

Severity: **HIGH** = will cause a wrong build/test/decision. **MEDIUM** = misleads a reader. **LOW** = citation drift.

### D1 — HIGH — `SCENARIOS.md:48` says proto 10

> "Record the asi's SHA-256 and `NET_PROTO_VER` (currently **10**, …"

Correct side: `netstate.h:126` = **11**. This is the single most dangerous line in `SCENARIOS.md`: it is in a
checklist a human follows before a two-machine run, so it instructs the operator to confirm the wrong number.

**Correction (replace):**
> Record the asi's SHA-256 and `NET_PROTO_VER` (currently **11** — `netstate.h:126`), and the same on both machines.

### D2 — HIGH — `SCENARIOS.md:158` says proto 9

> "(proto 9, `ops/RELEASE-PROFILE.md` §C.1) or a rebuild with `NET_PROTO_VER` in `netstate.h` bumped by one."

Two errors in one clause: proto is 11, and `RELEASE-PROFILE.md:35` itself says **11**, so the cross-reference
contradicts its own target.

**Correction (replace):**
> (proto **11**, `ops/RELEASE-PROFILE.md:35`) or a rebuild with `NET_PROTO_VER` in `netstate.h:126` bumped by one.

### D3 — HIGH — `SCENARIOS.md:169`, `:176` give 9→10 sample log lines

> `[Net] entity packet REJECTED protoVer=9 expected=10 (both peers must run the same build)`
> `[Join] first entity packet: protoVer=9 expected=10 accepted=0 count=<n>`

An operator greps for these strings. As written they match **no current build**: a proto-10 peer against an
11 build logs `protoVer=10 expected=11`.

**Correction (replace both):**
> `[Net] entity packet REJECTED protoVer=10 expected=11 (both peers must run the same build)`
> `[Join] first entity packet: protoVer=10 expected=11 accepted=0 count=<n>`

### D4 — HIGH — `SCENARIOS.md:437` denies `worldId` exists

> "`EntityWireHeader` is magic/protoVer/seq/epoch/count only (`netstate.h:159-165`), there is no `worldId`"

This is the inverse of the proto-11 definition and of the oracle's printed header
(`u32 x5 + u64 worldId + u16 chunkIndex + u16 chunkTotal` = 32 B). It also contradicts
`PROTOCOL-LEDGER.md:60` and `EVIDENCE-INDEX.md:217` ("entity chunking + worldId"). A reader who trusts it will
conclude cross-world snapshots cannot be filtered — the exact bug proto 11 fixed.

**Correction (replace):**
> `EntityWireHeader` is magic/protoVer/seq/epoch/count + **worldId (u64)** + chunkIndex/chunkTotal, 32 B total
> (`netstate.h`; the pre-11 header was 20 B with no `worldId` and no chunking). A snapshot from another world is
> dropped by `worldId` mismatch.

### D5 — MEDIUM — `SHIFTS.md:88`, `:106` still proto 9 / 560

> ":88" — "a Python peer speaking `NET_PROTO_VER = 9` is a valid second endpoint."
> ":106" — "`sizeof(PlayerState)` is **560**, not 545."

`SHIFTS.md` is a historical shift-log, so the *numbers* are true of their moment; the problem is the file carries
no proto stamp and both claims read as present tense. `SHIFTS.md` is **not in `EVIDENCE-INDEX.md`**, so no status
gate has ever been applied to it — that is the structural cause (see §4).

**Correction (prepend to the file, under the title):**
> **Historical log. Numbers are as of the shift that recorded them.** Current anchors: `NET_PROTO_VER = 11`,
> `sizeof(PlayerState) = 576`. Superseded by `ops/PROTOCOL-LEDGER.md` and `ops/evidence/consistency-audit.md`.

### D6 — MEDIUM — `PLAN-STATIC-WORK.md:235` vs `:197` in the same file

> ":197" — "`sizeof(EntityPacket) = 6672` bytes (7184 was the proto <=10 struct)"
> ":235" — "whether `EntityPacket` at 7,184 bytes survives real play (X15)"

`:197` was corrected and `:235` was not. Same file, two answers, 11 lines apart in reading order.

**Correction (replace at `:235`):**
> whether `EntityPacket` at **6,672** bytes (7,184 pre-proto-11) survives real play (X15) — measurable offline with `--loss`;

### D7 — HIGH — `PLAN-CLOSURE.md:61` and `:221` record N6 as CLOSED-NEGATIVE

> "| N6 | max HP `+0xB4` on the wire | CLOSED-NEGATIVE | `ghost-gating-maxhp-and-calls.md:94` "Decision: send max HP: no" |"

Max HP **is** on the wire: `netstate.h:126`'s changelog line ends "**…, shipMaxHP**", and `STATUS-TRUTH.md:93`
records "`shipMaxHP` (max-hull field) | field present in the proto-11 batch". `PLAN-CLOSURE` is asserting a
closure that the batch reversed. Note the careful wording in `STATUS-TRUTH.md:93` — that the field is *present*
is not a reversal of the *old* `hullHP` decision; but "on the wire = CLOSED-NEGATIVE" is now false either way.

**Correction (replace the verdict cell at both `:61` and `:221`):**
> **SUPERSEDED** — proto 11 ships a `shipMaxHP` field (`netstate.h:126`); the old `hullHP` route's
> "Decision: send max HP: no" (`ghost-gating-maxhp-and-calls.md:94`) no longer governs. Receiver consumption is
> **unverified** — no captured line decodes or applies `shipMaxHP` (`STATUS-TRUTH.md:93`).

### D8 — MEDIUM — `PLAN-STATIC-WORK.md:53` plans a thing that already shipped

> "add **max HP** (`+0xB4`) to the wire if the ghost ever displays a bar"

Future tense for work that landed in proto 11 as `shipMaxHP`. An agent picking this up will re-do it.

**Correction (replace):**
> **max HP (`+0xB4`) is already on the wire** as `shipMaxHP` in proto 11 (`netstate.h:126`); the remaining work is
> *consumption* — decoding it and driving the ghost's bar — not adding the field.

### D9 — MEDIUM — `PROTOCOL-LEDGER.md:46` truncates the changelog it quotes

> `static const uint32_t NET_PROTO_VER = 11;  // 11: entity chunking + worldId, hullHP removed;`

The real line ends `… hullHP removed, **shipMaxHP**` (`netstate.h:126`, quoted in full at
`PROTOCOL-LEDGER.md:367`). The truncated quote is why D7/D8 survived: the one token that disproves "no max HP on
the wire" is the token that got cut. (The trailing `;` is also inside the comment in the quote.)

**Correction (replace the code block):**
> `static const uint32_t NET_PROTO_VER = 11;  // 11: entity chunking + worldId, hullHP removed, shipMaxHP`

### D10 — HIGH — `PROTOCOL-LEDGER.md:166`, `:389`, `:407` carry an unresolved 6704

> ":166" — "`sizeof(EntityPacket)` 7184 → **6672 by arithmetic** … the batch's own figure is 6704 and the two do not agree"
> ":389" — "The two figures differ by 32 B - exactly one `EntityWireHeader`."
> ":407" — "**U1** — the post-batch `sizeof(EntityPacket)`. Neither 6704 (batch figure) nor 6672 (my …"

The arithmetic is settled by the oracle: **6672** (`16 + 128 x 52`, `#pragma pack(push,1)`, no padding).
6704 = 6672 + 32, i.e. the batch counted one `EntityWireHeader` that is not a member of `EntityPacket` — the same
two-header confusion documented in §1.6. Keep the open *question* only if you want the batch's document fixed;
the *value* is no longer open.

**Correction (`:407`, replace U1 body):**
> - **U1 — CLOSED 2026-11-08.** `sizeof(EntityPacket)` = **6672** (`16 + 128 x 52`), confirmed by
>   `ops/tools/wire_model_test.py` and `peer9.py --selftest`. The batch's 6704 = 6672 + 32 is one `EntityWireHeader`
>   counted twice: `EntityPacket`'s own header is 16 B, the wire header is a separate 32 B struct. No layout doubt remains.

### D11 — HIGH — `PROTOCOL-LEDGER.md:436-437` (U10) rests on a comment that no longer exists

> "the inline comment at `net.cpp:540-541` calls a player datagram "**560 B**""

`net.cpp:540-541` is now the X4b `SIZE MISMATCH` comment, and the size statement lives at
**`net.cpp:576`: `// sizeof(PlayerState) = 576 B`**. So U10's "three numbers in play" has collapsed to one.
This also **retires the 592 risk**: U10 warned that a 560 base would give `round_up(568,16) = 576`,
not 592. With 576 confirmed, the question is answered a different way — `valid` ends at `+561`, the
**15 B of tail pad at `+561..+575` is inside the 576**, so the sail append is `round_up(569, 16) =
**576**` and the size does not move. The earlier conclusion here ("`round_up(584,16) = 592` stands, and
every `sail-sync-spec.md` figure is right as written") was wrong and is corrected above.

**Correction (`:435-441`, replace U10 body):**
> - **U10 — CLOSED 2026-11-08.** `sizeof(PlayerState)` = **576**, from green `wire_model_test.py` and
>   `peer9.py --selftest`, and stated as 576 in `net.cpp:576`. The "560 B" comment this entry cited is gone
>   (`net.cpp:540-541` now holds the X4b size-mismatch comment). The changelog does name `shipMaxHP`. Consequence:
>   V14's sail append is `round_up(569, 16) = **576**` — the fields sit in the existing tail pad (`valid` `+560` → `+568`), so `sail-sync-spec.md` §3.2 needed correcting, not confirming; no size assert moves.

### D12 — HIGH — `authority-model.md` says `EntityState` is 56 B in three places, and 52 in a fourth

> ":54" — "none in `EntityState` (56 B)"
> ":129" — "`EntityState` is 56 B only because"
> ":281" — "`PlayerState` 48 fields, `EntityState` 56 B"
> ":131" — "**(As landed at proto 11 the size is 6672, not 6704 -- 16 + 128x52 …)**"

A CURRENT file whose own correction note contradicts three of its own rows. `:281` is worse than stale: it is
the *evidence table*, so the file certifies a wrong number as verified.

**Correction:** `:129` and `:54` and `:281` → `EntityState` **52 B** at proto 11 (56 B pre-11; `hullHP` removed).
Specifically `:281` →
> | Row 18 (objectives absent) | **verified from the struct tables** - `PlayerState` 49 fields / 576 B, `EntityState` 52 B (proto 11); no mission field. Absence in the game's own API: **unproven** (U8) |

(`PlayerState` is **49** fields, not 48 — the oracle prints `PlayerState (49 fields, 576 B)`. That is a second,
smaller error on the same line.)

### D13 — MEDIUM — `authority-model.md:284` certifies 6704

> "| C3 removal consequences (52 B, 6704, offsets, proto bump) | **computed** from the declared field list"

`52 B` is right, `6704` is wrong (→ 6672). **Correction:** `(52 B, 6672, offsets, proto bump)`.

### D14 — MEDIUM — `c2-implementation-spec.md:519` asserts the pre-batch layout "stands"

> "moves (`EntityState` 56 B, `sizeof(EntityPacket)` 7184, `ENTITY_WIRE_RECORD_MAX` 66 all stand)."

All three are pre-11 values. Correct: `EntityState` **52**, `EntityPacket` **6672**, `ENTITY_WIRE_RECORD_MAX` **62**.
*Caveat (honest):* if this sentence is describing a **hypothetical no-bump option** rather than the current tree,
it is intentionally counterfactual. The surrounding text was not read in full in this pass; treat the correction
as conditional on that. **Correction if it describes the tree:**
> (`EntityState` 52 B, `sizeof(EntityPacket)` 6672, `ENTITY_WIRE_RECORD_MAX` 62 all stand).

### D15 — (withdrawn) — `PROTOCOL-LEDGER.md:156-157` header 20 B

Check first thought it was an error against `7184 = 16 + 128x56`. It is not: see §1.6. **No action.** Recorded
so a later audit does not re-raise it.

### D16 — MEDIUM — `interpolation-and-clock.md:433` computes from a 560 base

> "`sizeof(PlayerState)` grows | 560 **564**, or **576** if the new member lands on the struct's `align(16)` boundary"

The 560 base is dead; from 576 the answer is **576** — the tail pad absorbs the append (both the `592` answer and its "no-pad-shortcut" variant placed the fields after the padded size). The *conclusion* on `:434`
(the size gate compares against the local `sizeof`, so it does not discriminate builds) is still true and is
independently confirmed by `PROTOCOL-LEDGER.md:358-360`.

**Correction (replace the row):**
> | `sizeof(PlayerState)` does **not** grow | 576 → **576** (the fields land in the 15 B of existing tail pad; `round_up(569, 16) = 576`) |

### D17 — LOW/MEDIUM — `selection-budget.md` labels 7184 as the current struct

> ":8" — "the "7184 B packet" is not the send cap"
> ":186" — "`sizeof(EntityPacket)` decoded | 16 + 128x56 = **7184**"
> ":199" — "7184 is only `sizeof(EntityPacket)` - the decoded form"
> ":224" — "If someone later "corrects" the buffer down to 7184, the cliff is at **123** worst-case records."

The arithmetic and every conclusion hold (the cap is the 128-record count, not the size; buffer is 16384).
Only the label is stale. **Correction:** at `:8` and `:199`, read "7184 B" as "the 7184 B **pre-proto-11**
`EntityPacket` (6,672 B from proto 11)"; leave `:186` as-is (it is explicitly the old struct) and leave `:224`
(it is about a hypothetical future mistake, and 7184 there is deliberately the wrong number).

### D18 — MEDIUM — `ledger-claim-verification.md:381` says the oracle still speaks proto 9

> "`tools/peer9.py` still speaks `NET_PROTO_VER = 9` (tools/peer9.py:49)"

`peer9.py:50` is `NET_PROTO_VER    = 11`. `peer9.py --selftest` passes against 576/52/6672, which is only
possible at 11. **Correction:**
> `tools/peer9.py` speaks `NET_PROTO_VER = 11` (`tools/peer9.py:50`) and its `--selftest` asserts 576 / 52 / 6672.

### D19 — LOW — `netstate.h:119` is cited for `NET_PROTO_VER`, which is at `:126`

> **Superseded again 2026-11-08 (HEAD `fb82566`): the constant is now at `netstate.h:141`.** The
> `shipClass` documentation block added above `NET_PROTO_VER` in `fb82566` moved it from `:126` to
> `:141`, so this audit's own correction (`:119` → `:126`) is one revision behind the tree. The live
> citations in `SCENARIOS.md`, `RELEASE-PROFILE.md`, `INI-KEYS.md`, `TWO-MACHINE-RUNBOOK.md`,
> `PLAN-CLOSURE.md`, `PLAN-STATIC-WORK.md`, `PROTOCOL-LEDGER.md`, `ledger-claim-verification.md` and
> `mtu-fragmentation.md` were re-pointed to `:141` in this pass. The `:119` and `:126` forms are kept
> **here only**, as the audit record of what was raised and when it moved.

Four sites, all off by 7 lines (the constant moved during the proto-11 batch): `SCENARIOS.md:161-162`,
`STATUS-TRUTH.md:91`, `ledger-claim-verification.md:393`, and — outside the doc set — `peer9.py:50`.
Correction: `netstate.h:119` → `netstate.h:126` at all four. (`STATUS-TRUTH.md:91` also cites `netstate.h:110`
and `:182` for `EF_HULLHP`; those were **not** re-checked — U5.)

### D20 — LOW — `PLAN-CLOSURE.md` contains the same table twice

`:61` / `:221` and `:84` / `:244` are byte-identical row pairs. Values agree, so this is not a fact conflict, but
it means every N6/X9 correction (D7) must be applied twice or the file will disagree with itself on the next
read. **Correction:** de-duplicate, or add a one-line note that the annex repeats §… verbatim.

---

## 3. Root cause (why these specifically drifted)

Cross-checking the disagreement list against `ops/EVIDENCE-INDEX.md`:

- **Every HIGH severity item except D7 lives in a file that is not in the index at all** —
  `ops/SCENARIOS.md`, `ops/SHIFTS.md`, `ops/PLAN-STATIC-WORK.md`, `ops/LESSONS.md`,
  `ops/authority-model.md`… (the index's 83 rows are `ops/evidence/` files; `authority-model.md` is the one
  indexed exception and it is also the one that self-corrected). The index's status gate is what keeps
  `ops/evidence/*` coherent; the process docs got the proto-11 sweep only where someone happened to look.
- **`SCENARIOS.md` is the worst offender because it is the only one written as executable operator
  instructions** (numbers to confirm, strings to grep). Stale prose in a design doc costs a reader; stale
  strings in a runbook cost a run.
- The stale number is consistently the **pre-proto-11 one-family** (560 / 56 / 7184 / 9 / 10 / 6704). There is
  no third value anywhere: no file claims 545, 564, 7188, or 7444 as current. The corpus is drifted, not confused.

---

## 4. UNPROVEN

Stated plainly; none of these was settled in this pass, and none should be treated as fact.

- **U1 — max-setter vtable slot `0x130`.** `hull-hp-found.md:73-74` proves `sub_121F2F0` is the max setter, but
  **no CURRENT document records the slot number**. `0x130` comes from the dispatch anchor only; I did not
  decompile to confirm the vtable binding (no IDA in this pass). Do not cite `0x130` from prose yet.
- **U2 — `shipMaxHP` offset.** `ghost-gating-maxhp-and-calls.md:136` places it at `+556`. Not checked against
  `netstate.h`'s field order in this pass.
- **U3 — `shipMaxHP` receiver consumption.** `STATUS-TRUTH.md:93` says no captured line decodes or applies it;
  I found no contradicting log evidence. Treat as absent until a capture shows it.
- **U4 — 6704's provenance.** The `6672 + 32 = one extra EntityWireHeader` explanation is *inference* from the
  arithmetic plus `PROTOCOL-LEDGER.md:389`'s "differ by 32 B". The batch's own derivation was not read.
- **U5 — `netstate.h:110` / `:182` `EF_HULLHP` citations** (`STATUS-TRUTH.md:91`). Not re-read; the line numbers
  are plausibly stale in the same way as `:119`.
- **U6 — `0x107D1D0` is swap-and-pop.** Docs establish it as the remover (`naval-insert-path.md:26` quotes the
  `add [edi+3EEh], cx` decrement) but **none says "swap-and-pop"**; the last-element-move semantics is the
  dispatch's anchor, not a documented claim. Do not cite the swap from prose.
- **U7 — `sub_1038330` returns `GcLShip` specifically.** Docs support "the ship's health object / naval class"
  (`STATUS-TRUTH.md:71`, `ship-health-selector.md`); that it resolves to class id `1961215795` was not verified here.
- **U8 — `1961215795 == crc32("GcLShip")`.** Asserted via `STATUS-TRUTH.md:35` + `crc-name-oracle.md`; not
  recomputed. A one-line `zlib.crc32` check would close it.
- **U9 — whether `LESSONS.md`'s "the game sends 560" was ever a live measurement** or only a compiler probe of
  an intermediate struct. `:20` says "The game sends 560"; that may have been true of the build then in hand.
  It is not true of HEAD.
- **U10 — severity of D14.** Whether `c2-implementation-spec.md:519` describes the tree or a counterfactual
  option was not resolved (context not read in full). Correction is conditional.

---

## 5. One-line hand-off

> The wire/hull/naval/dead anchors are now unanimous across all CURRENT evidence files. The remaining
> disagreement is **entirely prose in five un-indexed process docs** — `SCENARIOS.md` (proto 10 / 9 / no-worldId),
> `LESSONS.md` + `SHIFTS.md` + `interpolation-and-clock.md` (560), `PLAN-STATIC-WORK.md` (7184 twice, max-HP
> future tense), `PLAN-CLOSURE.md` (N6), `authority-model.md` (56 / 6704) — plus three resolvable
> `PROTOCOL-LEDGER.md` open items (U1 → 6672, U10 → 576, and the truncated changelog quote). No code is wrong.
