# Feature queue - autonomous run (started 2026-11-08)

> **BANNER (2026-11-08):** the authoritative state of every capability is now **`STATUS-TRUTH.md`**.
> Nothing here claims a capability that document lists as impossible. Item **#6** was previously marked
> `READY - PROVEN LIVE` on a `[Sync] bind sent=51 bound=51` line that **does not exist on disk**; it is now
> **PARTIAL (local binding proven; peer round-trip unproven)** on the one real success line, and the false
> figure is preserved below as a quoted correction. Verdicts: `evidence/verdicts-from-logs.md` §1;
> `STATUS-TRUTH.md` §1 row 15 and §7. Items #5 (stealth) and #2/#10 remain consistent with
> `STATUS-TRUTH.md` §2 and §3.

Source of truth for the feature list: `COOP-FEATURES.md`. This file is the work queue; items move to
`READY` only when the acceptance line is met with evidence, not when code exists.

State: `TODO` → `ACTIVE` → `READY` / `BLOCKED(hardware)` / `BLOCKED(decision)`.

| # | feature | state | acceptance ("ready" = …) | needs |
|---|---|---|---|---|
| 1 | co-op ini profile | **READY** | `test-ini/coop-two-pc.ini` built from the live ini by `ops/tools/make_coop_profile.py`; 11 changes, each with a reason; live ini untouched | offline |
| 2 | faction L2 (allies/enemies accessor) | **READY** | PS3 property ids don't exist on PC, but the real predicate does: `sub_17114C0(A,B)` = "B ∈ enemies(A)", `sub_1711500(A,B)` = same-or-ally, `sub_1719FF0(entity)`/`sub_171A040(entity)` = enemy/ally of the owner, polarity proven by the `"Nuke Enemies"` debug handler. Faction identity = object pointer via `sub_133A4C0`; relation arrays at `Faction+0x0C` (allies) / `+0x14` (enemies), 4-byte handles + u16 count at `+6`. Follow-up: confirm the calling convention before wiring | offline |
| 3 | action-guard return path | **READY** | root cause proven: the trampoline emitted `FF 25 <resume>` = `jmp dword ptr [resume]`, and the dword at `0x679227` is `0x07E08366` — the exact crash address. Fixed to `68 imm32; C3` (push/ret, clobbers nothing), build `7377c756` deployed. A live run with the guard on is still the last check | done |
| 4 | ship hull HP | **READY (field proven; P3/P4 deferred)** | found statically then confirmed live: hull = `GcLShip+0xD0`, max = `GcLShip+0xB4`, reached through the engine's own virtual getters at slots `0x1B4`/`0x1B8` (`vt=026A34E8`); writer `sub_1225A10` has an explicit damage branch, invulnerability bit `+0x352`, and publishes current/max to `+0x32C`. Live: `hp==d0` on every ship, stable per object (P1 PASS), equal across same-max instances (P5 PASS), drops only on ships fired on. **Deferred:** P3 (two identical shots, same ship, same weapon) and P4 (forced floor); procedure in `ops/evidence/hull-hp-found.md` | deferred |
| 5 | AI / stealth perception route | **BLOCKED(game)** | `0x66F630` refuted as a perception path (entity-create tick registry, not perception); no named `AddTarget` exists — one breakpoint on the `+0x54` dispatch in `0x6608A0` decides the route | game |
| 6 | identity C14 (`[Sync] bind` / `[Slot] bind`) | **PARTIAL (local binding proven; peer round-trip unproven)** | one success line in the whole corpus: `[Sync] bind sent=12 bound=12 unmatched=0 meanErr=0.01 maxErr=0.13` (`phase1_log_28764.txt:289`, build `commit=8d4d3d0`). Narrow: that run had **no peer** — `[Net] stats tx=303 pkt, 169680 B, 0 ent  rx=0 pkt, 0 B` (`:181`) and `[Net] WARNING: 10 s of tx with rx=0 - peer not running, wrong PeerIP/port, firewall, or proto mismatch` (`:189`) — so this proves the resolver binds every record it sends **locally**; it does not prove a peer received them. **Correction — previously claimed `[Sync] bind sent=51 bound=51 unmatched=0 meanErr=0.00 maxErr=0.00`: not present on disk.** The only `sent=51` capture is a failure, `[Sync] bind sent=51 bound=0 unmatched=51 meanErr=0.00 maxErr=0.00` (`phase1_log_26972.txt:4135`); same shape at `phase1_log_2348.txt:626` (`sent=30 bound=0`), `phase1_log_28684.txt:402` (`sent=22 bound=0`), `phase1_log_26264.txt:522` (`sent=3 bound=0`). Quote + caveats: `evidence/verdicts-from-logs.md` §1 | done |
| 7 | action replication proof | **BLOCKED(peer)** | one two-machine log where the puppet's alias/blend matches the peer's; the wire fields and the drive path are already in place | peer |
| 8 | damage relay guest side | **ANALYSED / BLOCKED(peer)** | `hp` is captured (`phase1.cpp:3091`) and transmitted (`EF_HP`), but `ApplyGuards` never writes it; the only `SetLife` call is the host kill (`:6003`). Implementation = resolve the body's health service and `SetLife(hp)`, behind a gate | peer + run |
| 9 | join flow | **READY (log shipped)** | `[Join] first entity packet: protoVer/expected/accepted/count` emitted once per process (`cb40135`); a version mismatch is no longer silent. Scoring in `coop_report.py` still to add | peer |
| 10 | ships / ghost | **READY (design) - test harness live, HP on the wire behind a flag** | hull HP (#4) unblocked this. Implemented: `PlayerState::shipHP` is a float (PROTO 10), capture uses the verified getter instead of the disproved `[[ship+0x5C]+0x84]`, and the ghost is written through the real setter (slot 0x12C, `__thiscall`) behind `Coop:ShipHPSync` (default 0). Test harness shipped: F9 damages / F10 sinks every nearby ship (`ops/evidence/ship-test-harness.md`). Remaining: enable ShipGhost+ShipHPSync and confirm the ghost hull tracks the peer; ghosts must be keyed by object/entity (the list reorders, and after death the same index is a different ship) | peer run |
| 11 | objectives | **READY (design) — event route RULED OUT** | holder = `MissionManager` (singleton `dword_2AC1E8C`, accessor `0x61EDC0`). Decisive negative: `OBJECTIVE_START`/`OBJECTIVE_STOP` carry **no ids** (`0` and a small int), they are presentation notifications, so D-003's `(missionId, objectiveId)` union must be read from the manager's own state — the events are at most a timing trigger | implementation multi-day |
| 12 | HUD / markers | **READY (design + seam)** | `MARKER_ADD`/`MARKER_REMOVE`/`MARKER_FACTION_ADD`/`PLAYER_MARKER_ADD` dispatch through `sub_7FE9A0`; `0x1223790` takes another entity's marker id; `0x14DB680`→`0x14DB5A0`→`0x14D8EA0` is a positioned template. Cost class **days**; position plumbing UNPROVEN | offline + game |
| 13 | save / load | **OUT OF SCOPE (D-006)** | saves are never transferred by decision; progress syncs as events | decision |

Rule for every item: an evidence file under `ops/evidence/` plus a line in `MODLOG.md`; no claim without a
citation; a probe receipt in the spine when a function body is involved.
