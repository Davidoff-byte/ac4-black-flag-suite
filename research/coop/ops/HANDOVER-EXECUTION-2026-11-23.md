# EXECUTION HANDOVER — 2026-11-23

**Read this file first. Then read exactly two others.** Everything else in `ops/` is reference you consult by grep,
not by reading. There are 227 evidence documents; do not read them to get oriented, you will drown.

**Read order**
1. this file
2. `ops/BACKLOG-IMPL-2026-11-23.md` — the work queue (`I-###`)
3. `ops/BACKLOG-RE-2026-11-23.md` — every unknown, for when a task says `R-###`

**The one rule.** No inference. Every claim about code, offsets, memory or behaviour is either (a) a quoted
decompilation/disassembly with an address, (b) a captured log line, or (c) labelled `[UNPROVEN]` and marked as a
hypothesis. No "should work", no "likely", no analogy. This project has lost runs to guesses — a guessed offset
disabled the wrong AI layer, and a guessed byte (`0x88` for `0x89`) kept the crash guard from installing for a full
day while every summary claimed it was in place.

---

## 1. State of play (verified, 2026-11-23)

**Repo:** `ref/AC4Coop-sail`, branch `feat/integration-1121`, HEAD `c2e2167`.
**Deployed:** ASI `d2a3b0cd` (841,216 B). **`bin/`:** `37BF68C1`, `commit=543bf4b tree=dirty`.
**These are three different states.** First task is to make them one.

**Proven live** (do not re-derive):
```
sail sync       GcLShip+0xCC via setter sub_1220960, IC_COORD, applied=23 ok=22      (state-only; visuals impossible on a clone)
hull sync       GcLShip+0xD0 via setter 0x1225A10 + cap +0xD4 = value, chain 9625->8625, no snap-back
helm lever      sub_11FE840(ship,1|0) writes byte +0x39A; engine arbitrates by sender == ship+0xA4
boarding pred   bit 95 of *(GcLShip+0x40) mask AND byte +0x540; hull untouched
WalkNullGuard   installed on both copies 11-22 (no install FAILED), null L hit n=2
GcLBoardingBattle reachable: [CoordE] vt=026AEFD8 n=1 on both copies
ground chart    ticks on bound, behaviour-disabled guest copies: 23-30 of 32, native rate
Can->Do         CanEnterFight(75) pushes node 107; DoEnterFight(76) consumes+clears it; enter 2/2 copies + 1/1 AI-on control
crash family    0x0035a1f8 and 0x0075a1d3 are the same bug (proxy has no render/level instance L)
soaks           with ShipMirrorInstantiate: 2 x 11 min, 6 proxies, no dump, EXCEPTION 0
```

**Built, default 0, never run:** `AiOffProbe`, `BoardObjectiveSync`, `HelmSync`, `ShipTuning`, `Brain`, `PeerClock`.
**Built, default 1, contested:** `ShipMirrorInstantiate` — its PASS soaks were `tree=dirty` builds (`a3a0a12d`);
the shipped artifact `d2a3b0cd` has no soak of its own.

**Known-broken / unexplained:** the brain ignores its own sequence (`(void)seq;`); `AttackForward`'s alignment fix is
in source and never re-run (968/1086 warning posts used to fault); a **new** crash signature exists — dump `31660`,
`ExceptionAddress fcd882b0` outside the module, i.e. wild execution, not the proxy bug.
> **Claude, 2026-11-23:** the sequence check is now in (`dupDropped`, unrun), and dump `31660` is a use-after-free in `sub_76E0F0` during a fast-travel world unload (guest log `phase1_log_31660.txt`); details in `AUDIT-CLAUDE-WORK-2026-11-23.md` section 7.

**Proven NOT to exist** (stop looking): no `gamenet`/`replication` subtree in SP; no `NetObject`, `NetPlayer`,
`SteeringData`, `MoveReplicationMode`, `S2C_*` (name-level); **no culling seam** ("no per-entity cull flag, no writer,
no reader"); no `GcLNavalFort` instance at any tested position; rut/throttle not in the `ship+0x500` block.

---

## 2. Do this in order

### Phase 0 — make three states into one (static, half a day)

**0a. Fix the five crash-class review findings first (`BACKLOG-IMPL §13.1`, `CR-1`…`CR-7`).** A 2026-11-14 review of
`phase1.cpp`/`net.cpp`/`deref_guard.cpp` was never triaged: at HEAD **54 findings are still present**, five of them
crash-class — puppet-action writes racing the puppet's own update, `reloadBuilder` handing an async loader a stack
address, a watchdog re-arm race, per-call state in globals, and guards mutated from the player-update thread. Two
of the seven `deref_guard` risks are also still open. This is code we ship.

0. **Harvest the unmerged branches.** Triaged 2026-11-23 — the verdicts are in
   `BACKLOG-IMPL §12`. Six are **doc-only with zero conflict** and can be taken immediately (`I-916`…`I-921`):
   `docs/pose-sync` (a whole lane you have not seen), the two `phase1.cpp` reviews (51 findings), the guard-alert,
   guard-spawn and humanik evidence, and `shipmirror-crash` (which repairs a dangling citation HEAD already makes).
   Then three decisions (`I-927`…`I-930`): `feat/ship-coop`'s `PlayerFrameFallback` (an absent lane that addresses
   the frame confound), pose-sync scope, and `feat/ship-fields`. **`fix/shipmirror-v2` is superseded — do not merge
   it**; port its `ShipV2LogC1` and delete the branch (`I-925`).
   Do **not** merge `feat/enemy-placement` (92 commits; `GuardPlace` already landed `b76ae83`) or
   `re/conflict-gate-probe` (99 commits; its result already landed).
   `I-924` while you are in there: HEAD's README calls the build "1.05" and warns that a 1.08 install is a mismatch,
   while pinning the **1.08** binary's hash. Verified: the installed exe is md5 `2058342866688F780C8B34526A65BC35`.
1. `I-101` — decide `ShipMirrorInstantiate`. Either re-soak the committed artifact or set it to 0. Do not leave a
   default-1 flag justified by bytes that cannot be rebuilt from a commit.
   Optional and cheap (`I-931`): the same soak with `WalkNullGuard=0 ProxySkipWalk=0` proves whether the instantiate
   clone owns its render/level instance — i.e. whether the crash fix is the route or the guards.
2. Clean rebuild, deploy, and record the in-game `[Build]` line. `commit=<HEAD> tree=clean` is the only provenance.
3. `I-106` back up the saves (`ops/OPEN.md` O2; the newest is ~756 h old).
4. `I-701`, `I-702`, `I-703`, `I-704` — the four gates. `I-702` is the one that would have caught `0x88`/`0x89`:
   `verify_signatures.py` does not cover `walk_guard.cpp`'s leaf table.
5. `I-104` — analyse dump `31660` (11-22 23:56) before adding anything. Wild execution is not the proxy bug.
6. `I-107`, `I-108`, `I-110` — remove `ProxySkipWalk`, kill the dead key `NavalCountLog`, pick one tool tree.

### Phase 1 — one session, the rest of the answers (needs the owner)

Script: `ops/VERIFY-SESSION-2026-11-21.md` (already written; retarget its build line to the new artifact).
Set the flags in §0 of that file. `AiOffProbe` is once-per-process, so it must be on from launch.

In order: `I-204` helm both ways · `I-206` boarding objective persistence · `I-207` tuning block shared or not ·
`I-208` alignment fix · `I-209` the 10-min soak **on the shipped artifact** · `I-210` what a fight looks like in the
path reader · `I-211` helm lever vs the OPEN bar · `I-214` hostility in one cell with no travel.

| id | PASS |
|---|---|
| I-204 | `via=lever` on the peer within ~0.5 s; `stats ok>=2 stale=0 bad=0` |
| I-206 | `after2s == applied` for the captain slot; `bad=0` |
| I-207 | two same-archetype ships print different `cached`, or `sharedDefault=1` |
| I-208 | `[AF] post fault` count 0 |
| I-209 | both pids alive at 10 min, no dump, `EXCEPTION` 0 |
| I-214 | hostile rises on the fight and **falls** after, in one cell |

### Phase 2 — the decisions lane (the long pole)

`I-301` S0 (built) → `I-302` S2 attacks → `I-308` suppression at the 11 choke points → `I-303` counters →
`I-304` patrol → `I-305` spawn/identity → `I-306` alert → `I-307` policy B.

**Before writing any of it, close four RE items:** `R-104`/`R-105` (counter path; `DoAttackHit/Block/Parry` never
read), `R-106` (entity → `NavigatePatrolLogic`, proposed heap scan for dword0 == `0x0272BE9C` && `+0x164` == entity),
`R-101`/`R-102` (writers of `world+0x8E0` and `CharacterAI+0xA0`).

**And do `I-102` first, not last:** the brain currently ignores the sequence. That is Skyrim Together's #887
(ownership fighting → NPC duplication → crash), already documented, already fixed by them.

### Phase 3 — structure before breadth

`I-401` one epoch/ownership model (used by helm, brain commands, guard copies) · `I-402` adaptive interpolation ·
`I-403` NetID map · `I-405` `core/` + typed `IHumanGround` so `75 → 76` is enforced by the type · `I-406` reflection
bridge · `I-408` flag generator.

### Phase 4 — breadth, then the world

`I-321` six boarding slots · `I-322` helm authority on the shared model · `I-323` tuning apply · `I-324`/`I-325` the
other live `GcL*` classes · `I-326` ship parity **plus the visual check nobody has done**. Then `I-341` missions,
`I-342` forts (blocked: no instance), `I-344`/`I-345` time/weather.

### Phase 5 — two machines

`I-801` the four `release.ini` edits, `I-802` the four verified blockers (stale ASI, `PeerIP=127.0.0.1` with
`NetStrictPeer=1`, asymmetric ports, `HostileOnly=1`), `I-803` machine B, `I-804` D-01. Nothing substitutes for this.

---

## 3. Non-negotiables, each with the incident that produced it

1. **Call `CanEnterFight` (slot 75) before `DoEnterFight` (76).** 76 is valid only immediately after a 75 that
   returned true: 75 pushes node 107 into `helper+0xE0`, 76 searches for it and clears the list. Ignoring this cost
   a full run — `GuardStageForceEnter` was 55/55 refused and nobody knew why for two days.
2. **Never write a field before enumerating its writers.** `+0xD0` raw writes are undone by regen `sub_1211EE0`;
   the sail setter returns early if the field already holds the target, so writing first makes the call a no-op.
3. **Check ownership before writing settings.** A resolved `ShipAIDetectionSettings` can be the exe-image default
   (`0x04DD5F8C`) shared by every ship. Writing through it retunes the whole fleet, silently.
4. **Only the in-game `[Build] asi=… commit=… tree=clean` line is provenance.** File hashes depend on the build
   directory, and `build_info.h` is stamped at compile time — a build taken before its commit says `tree=dirty`
   against the parent.
5. **A negative needs METHOD / COVERED / NAMES and a positive control.** A name search proves a name is absent,
   nothing more. `xrefs_to` returns 0 even for names that exist in this idb.
6. **Default 0 for every new behaviour, with the PASS/FAIL bar written before the run.** `ShipMirrorInstantiate=1`
   is the one exception and it is a debt, not a precedent.
7. **One run answers many questions.** Batch. A session costs the owner; a static answer costs nothing.

## 4. Traps (all of these have bitten)

| trap | detail |
|---|---|
| String search is case-sensitive | `PlayerActor` matches, `playeractor` returns 0. Run both cases for any negative. |
| `xrefs_to` on `.rdata` names | returns 0 even for strings that exist. Use the `.data` class-info pointer + `crc32(name)` at record `+0x0C` instead. |
| `find_bytes` with wildcards | returns 0 silently. Run a positive control every time. |
| `find(type:"code_ref")` | returns 0 for **every** target including controls. Do not use it. |
| `.gamedb` index | `functions.file_id` and `edges.*` are all NULL — every graph query silently returns empty. |
| `two_copy.ps1` | restores the ini when it returns. Flags read lazily must be re-set afterwards. |
| Two copies on one PC | the unfocused copy may run slowly; measure frame time before blaming the netcode. |
| Public symbols in this exe | wrong (`iZReverb`, `ReadData+0x…`). Addresses only. |
| idb housekeeping | bogus 4-byte functions accumulate from prologue probing (e.g. `0x12ECE10`); delete them. |
| `ref/ida` vs `D:\AC4-RE\ida` | the MCP redirects into its own root; re-hash to confirm you opened the same bytes. |
| MP exe | two different copies exist on this machine (30,269,344 B vs 30,242,720 B). State which one any claim covers. |

## 5. Do not re-open

Older evidence says the hull setter, sail setter, boarding predicate and helm lever were "not found". They were
proven on 2026-11-20/21. Also settled: `GcLHealth` is a life-objective coordinator, not a health holder; the
`SI sub_11D9380` fort test is a non-null check, not a fort filter; culling has no seam; steering has no seam.

## 6. How to report

Every step gets one line in `ops/MASTER-LEDGER.md`, in the existing format:

```
- 2026-11-DD HH:MM **<step>** (`<commit>`): <what was done>. <what was measured, with numbers>.
  Evidence `path/to/evidence.md`. **AWAITING OWNER:** <only if a decision or a run is needed>.
```

Rules for the writing:
- `PASS` only with the bar quoted beside it; `FAIL` and `INCONCLUSIVE` are normal and must be written as such.
- Distinguish `build ok` from `run` from `two-machine` — they are three different verdicts.
- If you retract something, retract it in the file that says it, not only in the new one.
- Record dead ends with the address and the pattern — the next agent will otherwise repeat them.

## 7. Current definition of done

*Two players, two machines, 30+ minutes stable, with sail, hull, boarding, helm and guard/counter parity plus
enemy-ship mirroring.*

| requirement | closes with |
|---|---|
| two machines | I-803, I-804 — nothing else counts |
| 30+ min stable | I-101, I-209 (on the shipped artifact), I-104 |
| sail / hull | done |
| boarding | I-206, I-321 |
| helm | I-204, I-211, I-322 |
| guards / counters | I-303, I-306, I-308 |
| enemy ships | I-326 (movement + visual), I-327 (decisions scope decision) |

Phase 2 is the only part that is genuinely hard. Everything else is either done, blocked on the world
(forts), blocked on hardware (two machines), or a small scoped job.
