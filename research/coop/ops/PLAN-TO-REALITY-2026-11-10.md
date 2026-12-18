# Plan — bringing the AC4 co-op mod to reality (2026-11-10)

Built from `HANDOFF-2026-11-10.md`, `RULES-RE.md`, `STATUS-TRUTH.md`, `PREFLIGHT-TWO-MACHINE-2026-11-09.md`,
`START-HERE.md`, `GATES.md`. No `AGENTS.md` exists anywhere in the repo (searched recursively); the nearest
equivalents are `ops/START-HERE.md`, `ops/AGENT-LOG.md`, `ops/PROTOCOL.md`. Nothing here is a new technical claim.

## Where we actually are

- 8 features observed working, 5 implemented-but-unobserved in co-op, 2 specified-unbuilt (sail sync, KIND_VANISH).
- **Single gate: D-01, the two-machine run.** Six landed fix batches, proto-11 chunking, GhostProxy, size-mismatch
  naming etc. are all code, not results, until one real run produces their log lines.
- Spawn is solved (a second Edward renders, verified 2026-10-11) but the body **glides**: no skeleton attached.
- Open rows that are NOT method-solid: stealth (row 1), boarding (row 5), shipType (row 12).

## Ground rules for every step (from RULES-RE)

1. Run `py -3.14 ops/tools/known.py <term>` before any binary search or any "not found".
2. IDA is the oracle; indexes/decomp tree are hints. "Not a function" => prologue scan, `define_func`, retry.
3. Every absence claim names its binary (SP/MP), encoding families covered, tool page size. Else `UNPROVEN`.
4. Prefer the generated tables (`class-info-map.tsv`) over prose for addresses; write byte patterns, not just hex.
5. A run passes only on its log line. A commit is not a run.

## Phase 0 — Make the run possible (no RE; hours)

1. Deploy pin `PIN-249133b5-BF64A5CD.asi` (337,408 B) over the stale 312,320 B ASI (B1). Hash-check on both machines.
2. Remove the stray `AC.BlackFlag.PatchFix.asi`; exactly one `.asi` per install.
3. Use `ops/deploy/A.ini` / `B.ini` — symmetric 47801/47801, real LAN `PeerIP`, `EntityHost` 1/0, `HostileOnly=0`,
   `GhostProxy=0`, all debug keys 0 (B2–B4).
4. `ping` + UDP 47801 firewall check; back up savegames `...\savegames\<guid>\437\`.
5. Confirm startup stamp `[AC4Coop] build commit=...` on both (preflight text says 297c862 in §4 and 249133b in §5 —
   reconcile which string the pin really prints before the run, or a correct run will look like B1).

Exit: both logs show the stamp, `peer` != 127.0.0.1.

## Phase 1 — D-01 two-machine run (the gate)

Follow `TWO-MACHINE-RUNBOOK.md`; score with `py ops/tools/triage.py <phase1_log> [net_log]`.
Must-see lines, in order: build stamp -> `rx` climbing both sides with `protoMismatch=0 sizeMismatch=0` ->
`[Health] net=1 proto=11` -> `[Sync] bind ... bound=N unmatched=0` with `rx>0` -> `[Sync] scope hostile=N unknown=M`.
Then M1 (GATES.md): rx/tx>0, apply >= 90 % of rx, `[Smooth]` clean, maxD p99 <= 1.0 m, 0 crashes / 10 min, gait sign-off.

Second run, same pair: `GhostProxy=1` (`camSrc=ship`), corpse-heavy scene (`[Cap] corpse budget`), then `HostileOnly=1`
only after `hostile=` / `unknown=` are understood (HO-4).

Exit: M1 green; each of the six batches has one captured line or an explicit FAIL entry.

## Phase 2 — Fix the glide (single-machine, can run in parallel with Phase 0/1)

Independent of D-01 (handoff §5 says no second machine needed).

1. Static: determine `Entity::addVisual` (VA `0x528300`) arguments — does it perform M1–M4 on the built body?
2. Implement behind a flag: duplicate -> (addVisual | M3 `0x45AA90`) -> M5 per-frame tick (`sub_453740`).
   Log `skel+0x20/+0x124/+0x128/+0x134` and `*(u32*)(entity+0xB0)` for ghost and player.
3. Verify with `ops/tools/memdiff.py`: `watch --addr <ghostSkel+0x134>` and two `snap --heap` 1 s apart, player skeleton as
   positive control. >= 1 changed word = rig live.
4. Then drive the pose from the wire: pair bones by `crc32(HumanIK name)` via `sub_44DB80`, never by cached index;
   address records through the u16 node-offset (`desc+0x04`), not `index*0x20`. Reconcile with `ops/evidence/ac4-bone-name-map.md` §8
   (open: the `this` of `sub_44DB80`).

Exit: ghost body locomotes with an observed changing pose buffer; evidence file written with METHOD/COVERED fields.

## Phase 3 — Re-test the not-method-solid negatives (static, parallelisable)

Each as its own evidence file in the RULES-RE rule-6 format; start every one in `AC4BFMP.exe` (rule 4) after `known.py`.

- **Stealth:** open `PerceptionHandler` / `CRLDetect` / `DetectionComponent` (never opened). `perception-route.md` is SUPERSEDED.
- **Boarding:** `ActionShipBoardable`, `BoardingCondition`, `ActionSetBoardingParams`, `SoloBoardingParams` — in no `ops/` file.
- **shipType:** resolve the contradiction between row 12 and `ship-type-entity-field.md`.
- **Guard-shaped spawn:** can the duplicate-and-build route make a non-player body with AI/faction/streaming membership?
  (`AMBIENT-NPC-SYNC-PLAN.md` L269). Check `Spawner` desc `0x0278DE00` and `RegionCellData` family via `known.py` first.
- **MP binary survey:** player slots / spawn-from-archetype / replication in `AC4BFMP.exe` (never searched per rule 4).

Exit: each row flips to a method-solid NEGATIVE or becomes a design input.

## Phase 4 — Build the remaining features, in value order (each gated on its own log line)

1. Combat: C2 implementation (proto 12), damage relay live (`DamageRelay=1`), death ownership / `applied=0` latch. Gate M2.
2. Enemy sync: HostileOnly fixed-predicate live proof, then ambient NPC sync (`AMBIENT-NPC-SYNC-PLAN.md`).
3. Ship layer: ghost hull HP consumption, sail sync (proto 14), deck placement probe, ship class hint.
4. Stealth/boarding only if Phase 3 finds a route; otherwise keep the documented scope (shared world, two visible actors,
   shared damage).

## Phase 5 — Release

`ops/RELEASE-PROFILE.md` / `release.ini` (86 keys, no debug =1), re-run `spine_gate.py`, `wire_model_test.py`, `triage.py --selftest`,
pin the final ASI hash, update `STATUS-TRUTH.md` rows with log-line quotes.

## Risks

- Everything hinges on one two-machine run; if only one machine is available, Phase 2 is the only forward motion.
- Stale/doubled ASIs silently invalidate measurements (seen on 2026-11-10).
- Counts and addresses carried across binaries or from prose (RULES-RE rule 5, 11).
- Savegame loss from sinking quest ships — back up first.

## Parallelism

Phase 0->1 is one serial lane (needs the user and a second machine). Phase 2 and Phase 3 are independent static/single-machine
lanes touching different evidence files and can run concurrently with it.
