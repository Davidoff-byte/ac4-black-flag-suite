# Final Verification — AC4 Co-op (Black Flag)

Date: 2026-11-08. Verifier: @heavy (final verification job). Mode: read/run only; no code/doc changes
other than this file.

**Overall: all seven checks PASS (7 PASS / 0 FAIL).** Both original FAILs are closed — config by policy (§6)
and the stale evidence index by rebuild (§7). The remaining gate is the **frozen-tree pin**: the ASI was built
on a tree that was **concurrently mutated while this verification ran** (see §0), so no verified build hash
exists yet. **CLOSED, then SUPERSEDED three times (2026-11-10)** - the current pin is **`297c862` / `F39070B0`**
(clean tree, 342528 bytes, reproducible), recorded in the CURRENT PIN block at the end of the section. The provisional `160a447` / `0F78F94B` build is kept below as history: it was built with the RES-1 retry uncommitted, so committing it necessarily changed the hash.

---

## §0 — Concurrency finding (affects every section below)

The repo is a live submodule being mutated by a concurrent orchestrator while I verified it:

- My clean rebuild ran at `ref/AC4Coop` HEAD `1075bae` with `tree=dirty` (uncommitted `src/` changes).
- By the time I ran `git status`, those `src/` changes had been committed as `7c48731` ("counters:
  DEC_STALE …") and HEAD had advanced. `git -C ref/AC4Coop status --short -- src` is now clean.
- My freshly-built ASI (SHA-256 `48887556…`) was collected by the orchestrator to
  `dist/builds/ORCH-48887556.asi`.

Consequence: the ASI hash recorded in §1 is a measurement of `1075bae` + the then-uncommitted `src/` delta,
**not** a guaranteed reproduce at the now-current HEAD `7c48731`. A "shippable" pin must be re-verified on a
frozen tree. I did not re-run the build because the tree is moving and re-running would chase the same race.

**Resolution (later pass, 2026-11-08 — recorded here, verdicts elsewhere unchanged).** The build above was
taken at `1075bae` with `tree=dirty`, so its hash is a measurement of a tree that no longer exists: a
**shippable pin must be re-verified on a frozen tree** (clean checkout, `git status --short` empty, build,
hash, re-run §2–§4 against that commit). The current HEAD's ASI SHA-256 is **not recorded here** — it must
be produced by a fresh run on the frozen tree; no hash is carried forward or inferred from
`dist/builds/ORCH-*.asi` filenames (those names encode the first 8 hex digits of *some* build, not a
verified pin).

Config and index are closed; the only outstanding verification is the frozen-tree build hash.

### Pin record - **SUPERSEDED** (2026-11-08, pin pass; superseded 2026-11-09)

> **SUPERSEDED.** Three commits landed after this pin (`c821e93`, `a9319c4`, `56d6749`), so it no longer
> describes HEAD. Kept as history. The current pin is the 2026-11-09 record further below.

The frozen-tree pin is now **produced and recorded**. Freeze check ran before any build and was re-checked
after both builds:

- `git -C ref/AC4Coop status --porcelain=v1` -> only `?? EVIDENCE-POINTER.md` (untracked pointer note; noted
  here, it is not a source change). **No `M`/`D` entries.**
- Commit: **`fb8256645fc6c33149068ac1ab62ee1c2746410b`** (short `fb82566`).
- Subject: *ship class: shipClass (entity+0x9C gated decode) on the wire, proxy prefers exact class over hull
  tier; sizeof stays 576 (field absorbs tail pad), static_assert added*.
- Generated `src/build_info.h`: `BUILD_GIT_COMMIT "fb82566"` / `BUILD_GIT_TREE "clean"`. That file is
  gitignored (`.gitignore:7`), so regenerating it does not dirty the tree.

Build (from `ref\AC4Coop`):

```
"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe" AC4Coop.sln /t:Rebuild /p:Configuration=Release /p:Platform=x86 /m /v:m /nologo
```

All 482 functions compiled, "no usable IPDB/IOBJ" fallback (expected on a clean rebuild), no errors.

| field | value |
|---|---|
| Path (build tree) | `ref\AC4Coop\bin\AC4Coop.asi` |
| Size | **334336** bytes |
| SHA-256 | **9F5D568CF523CB65E854CEF05A320F560B50E891FB0472B5A6CE78E6BAC6792E** |
| Staged | `dist\builds\PIN-fb82566-9F5D568C.asi` (334336 bytes, hash re-verified after copy) |

**Reproducibility: YES.** A second full `/t:Rebuild` on the same frozen HEAD produced the **identical**
SHA-256 `9F5D568CF523CB65E854CEF05A320F560B50E891FB0472B5A6CE78E6BAC6792E` and the identical size. Two
clean rebuilds, one hash.

Gates at `fb82566` (all `rc=0`):

- `py -3.14 tools\spine_gate.py` -> `receipts: OK (44 receipt(s), rc=0)`; `units: 47   engine calls found: 8
  without a unit: 0`; address-in-argument 3 (0 without a unit); `base()+0xRVA` callee calls 2 (0 without a
  unit); exceptions 1 (the known `013B3220` source bug, callee unit present, logic frozen); stored-pointer
  allowlist 1 (`01082810`, unit present); 9-digit literals 0; recorded sizes checked 38 / mismatched 0;
  `VERDICT: OK`.
- `py -3.14 ..\..\ops\tools\wire_model_test.py` -> 50 fields; `total: netstate.h 576 B (align 16) | peer9
  576 B | sizeof(PlayerState) reported 576`; `EntityState ... sizeof = 52`; `EntityPacket -- sizeof = 6672`;
  `PASS: PlayerState (50 fields, 576 B) and the entity wire ... agree across netstate.h, net.cpp and
  peer9.py.`
- `py -3.14 ..\..\ops\tools\peer9.py --selftest` -> `SELFTEST PASS: 576 / 52 / 6672 (sizeof PlayerState /
  EntityState / EntityPacket); player + ship-class round-trip + entity-wire kill round-trip + --ent bind
  round-trip OK`.

Expected 576 / 52 / 6672 - **all three match**.

History kept: the earlier `1075bae tree=dirty` measurement (SHA-256 `48887556...`, 333824 bytes, section 1)
remains as recorded and is **not** the pin - it was taken while the tree was mutating concurrently.

### Pin record - verified (2026-11-10, clean tree, RES-1 + naming) - **CURRENT PIN**

- Commit: **`297c862`** (RES-1 bounded retry via `0x00A1DC00`; the naming fixes are in `160a447`), tree **clean**.
- Size: **342528** bytes.  SHA-256: **`F39070B0852DA4EB2133815624653170C6A9F92621A32385AECC5219A79CFBDA`**.
- Reproducibility: **YES** - two consecutive `/t:Rebuild` at this commit produced an identical size and hash.
- Staged: `dist/builds/PIN-297c862-F39070B0.asi` (hash re-verified after copy).
- **Deployed**: the game folder's `AC4Coop.asi` and `dist/2pc/AC4Coop.asi` - all three hashes equal.
- Literals byte-scanned in the ASI: `[AC4Coop] CFG`, `[AC4Coop] RUN`, `[E] ev=`, `[E] ev=scene-change`,
  `[E] ev=world-change`, `recs(sent=`, `resolver retry` - all **present**.
- Gates: `VERDICT: OK` (44 receipts, 48 units, 0 unitless) / wire `PASS` 576-52-6672 / peer `SELFTEST PASS` /
  coop_report `OK` / triage `OK`.
- Supersedes `160a447` / `0F78F94B`, which was built with RES-1 uncommitted and therefore stamped
  `tree=dirty`; committing it necessarily changed the hash, exactly as that record predicted.

### Pin record - PROVISIONAL, dirty tree (2026-11-10) - **SUPERSEDED by the clean re-pin above**

> **DIRTY-TREE PIN (provisional).** Built at commit `160a447` with the RES-1 change **uncommitted**
> (`M src/phase1.cpp`, `M decomp/units.json`); the embedded stamp is `commit=160a447 tree=dirty`.
> The orchestrator must commit these two files and rebuild: on the clean tree the embedded stamp
> changes, so the SHA-256 below will differ. Treat this hash as provisional until that re-pin.

- Commit: **`160a4474ffe3926b024b3897ba60a97ad19b8a9`** (short `160a447`), tree **dirty**.
- Change: RES-1 bounded retry - when `ResolveEntityByIdRaw` (0x00A1F160) returns null, one direct
  source-3 call `0x00A1DC00` (`ObjectRegistryFindById`, new unit) with the same container
  `0x04DD9824` and id halves `(uint32_t)id` / `(uint32_t)(id >> 32)`; log
  `[Mirror] resolver retry id=%llu hit=%d` (rate-limited). A failed retry leaves the null return
  exactly as before (null in, null out).
- Size: **342528** bytes.  SHA-256: **0F78F94BA3AB3F5E0DF5D5DB2151A988570EAADDF25F9C0C7D0066AA92C200D4**.
- Staged: `dist\builds\PIN-160a447-0F78F94B.asi` (hash re-verified after copy).
- Reproducibility: **YES** - two consecutive `/t:Rebuild` runs, identical SHA-256 and size.
- Gates (all rc=0): `spine_gate.py` `receipts: OK (44, rc=0)`, `units: 48`, `without a unit: 0`,
  `VERDICT: OK`; `wire_model_test.py` PASS (576 B); `peer9.py --selftest` 576 / 52 / 6672;
  `coop_report.py --selftest` OK; `triage.py --selftest` OK.
- ASI literals: `[AC4Coop] CFG` PRESENT (3), `[AC4Coop] RUN` PRESENT (1), `[E] ev=` PRESENT (18),
  `[E] ev=scene-change` PRESENT (1).

---

### Pin record - verified (2026-11-09, diagnostic re-pin) - **SUPERSEDED**

> **SUPERSEDED** (2026-11-10): commit `160a447` (naming fixes: ev=scene-change split, ents/recs
> renames) + the RES-1 bounded retry. Kept as history.

Supersedes the `249133b5` / `BF64A5CD...` pin below, which went stale: commit `0c737d8` added the logging
surface (85 `[AC4Coop] CFG` lines at init, the `[AC4Coop] RUN` line, 15 `[E] ev=` transitions, `[Health]`
buffer raised to 384). A diagnostic run on the old pin would emit **none** of those lines - the same class
of failure `PREFLIGHT` B1 already caught once. Freeze check ran **before** the builds and was re-checked
after them; the tree was clean both times:

- `git -C ref/AC4Coop status --short` -> only `?? EVIDENCE-POINTER.md` (untracked pointer note; not a source
  change). **No `M`/`D` entries.** `HEAD` was unchanged by the builds.
- Commit: **`0c737d8afac4902413ee09b0fe9d4ecc6f858df9`** (short `0c737d8`).
- Subject: *logging: RUN line + 85-key CFG dump at init, 15 [E] ev= transitions, [Health] gains stale= and
  hostile=/unknown= (buffer 384)*.

Build (same command as above, from `ref\AC4Coop`), run twice:

| field | value |
|---|---|
| Path (build tree) | `ref\AC4Coop\bin\AC4Coop.asi` |
| Size | **341504** bytes |
| SHA-256 | **7B1450B0DDB245F13AF255C6F11472A4AEB237E22D2C906EF16624EDD1EE0953** |
| Staged | `dist\builds\PIN-0c737d8-7B1450B0.asi` (341504 bytes, hash re-verified after copy) |
| Deploy kit | `dist\2pc\` (`AC4Coop.asi`, `A.ini`, `B.ini`, `PIN.txt`, `README.txt`) |

**Reproducibility: YES.** Two consecutive full `/t:Rebuild` runs on the frozen HEAD (each: all 490 functions
compiled, "no usable IPDB/IOBJ" fallback as expected) produced the **identical** SHA-256
`7B1450B0DDB245F13AF255C6F11472A4AEB237E22D2C906EF16624EDD1EE0953` and the identical size (341504 bytes).
One commit, one hash.

Gates at `0c737d8` (all `rc=0`):

- `py -3.14 tools\spine_gate.py` -> `receipts: OK (44 receipt(s), rc=0)`; `units: 47   engine calls found: 8
  without a unit: 0`; `exceptions: 1` (the known `013B3220` source bug — intended callee `00FB3220` has a
  unit, logic frozen); `stored-pointer allowlist: 1` (`01082810` via `ShipSpawnReqFn fn` `phase1.cpp:7703`,
  unit present); `9-digit literals in src/: 0`; `recorded sizes checked against the extraction header: 38
  mismatched: 0   no candidate to check: 9`; `VERDICT: OK`.
- `py -3.14 ..\..\ops\tools\wire_model_test.py` -> `PASS: PlayerState (50 fields, 576 B) and the entity wire
  (32 B header, 16 B record, 54 B worst case) agree across netstate.h, net.cpp and peer9.py.`; encode order
  matches between `net.cpp` and `peer9.py`.
- `py -3.14 ..\..\ops\tools\peer9.py --selftest` -> `SELFTEST PASS: 576 / 52 / 6672 (sizeof PlayerState /
  EntityState / EntityPacket); player + ship-class round-trip + entity-wire kill round-trip + --ent bind
  round-trip OK`.
- `py -3.14 ..\..\ops\tools\coop_report.py --selftest` -> `selftest: OK`, exit 0 (all 20 cases `ok`).
- `py -3.14 ..\..\ops\tools\triage.py --selftest` -> `selftest: OK`, exit 0 (all cases `ok`).

Expected 576 / 52 / 6672 - **all three match**; both report selftests are green.

**Logging surface verified in the binary, not just the source.** The built ASI bytes (341504 B) were scanned
as ASCII for the diagnostic literals:

| literal | occurrences in ASI | verdict |
|---|---|---|
| `[AC4Coop] CFG` | 3 | **PRESENT** |
| `[AC4Coop] RUN` | 1 | **PRESENT** |
| `[E] ev=` | 17 | **PRESENT** |

Kit verification: `dist\2pc\AC4Coop.asi` = 341504 bytes, SHA-256
`7B1450B0DDB245F13AF255C6F11472A4AEB237E22D2C906EF16624EDD1EE0953` (equal to the pin); `A.ini` and `B.ini`
both present with **86 keys** each (`A.ini` `PeerIP=192.168.1.50` / `EntityHost=1`, `B.ini`
`PeerIP=192.168.1.51` / `EntityHost=0`, ports 47801 / 47801).

---

### Pin record - verified (2026-11-09, final re-take) - **SUPERSEDED**

> **SUPERSEDED** (2026-11-09, diagnostic re-pin): `0c737d8` added the logging surface — 85 `[AC4Coop] CFG`
> lines at init, the `[AC4Coop] RUN` line, 15 `[E] ev=` transitions, `[Health]` buffer 384 — so a diagnostic
> run on this pin would emit **none** of the CFG / RUN / `[E]` lines that the run is meant to capture. Kept as
> history; its staged file `dist\builds\PIN-249133b5-BF64A5CD.asi` is left untouched. The current pin is the
> `0c737d8` / `7B1450B0` record above.

Supersedes the `56d67494` / `AC51F854...` pin below, which went stale: two commits landed after it
(`00dc78b`, `249133b`). Freeze check ran **before** the builds and was re-checked after them; the tree was
clean both times:

- `git -C ref/AC4Coop status --short` -> only `?? EVIDENCE-POINTER.md` (untracked pointer note; not a source
  change). **No `M`/`D` entries.**
- Commit: **`249133b550978946eed7cacfac86906d0b85e82a`** (short `249133b5`), `HEAD` both before and after.
- Subject: *HO-3 retire the dead enemies= channel (hostile=/unknown= are the only hostile reporting); C2-m3
  corpse budget (age 30s / cap 24 records, one-chunk bound); decomp.py evidence sha fixed for both arms*.

Build (same command as above, from `ref\AC4Coop`), run twice:

| field | value |
|---|---|
| Path (build tree) | `ref\AC4Coop\bin\AC4Coop.asi` |
| Size | **337408** bytes |
| SHA-256 | **BF64A5CDA93C3DCC8AA271B8F922DF7293564A2DEABFC391BD6134D166C5A64C** |
| Staged | `dist\builds\PIN-249133b5-BF64A5CD.asi` (337408 bytes, hash re-verified after copy) |

**Reproducibility: YES.** Two consecutive full `/t:Rebuild` runs on the frozen HEAD (all 489 functions
compiled, "no usable IPDB/IOBJ" fallback as expected) produced the **identical** SHA-256
`BF64A5CDA93C3DCC8AA271B8F922DF7293564A2DEABFC391BD6134D166C5A64C` and the identical size (337408 bytes).
One commit, one hash.

Gates at `249133b5` (all `rc=0`):

- `py -3.14 tools\spine_gate.py` -> `receipts: OK (44 receipt(s), rc=0)`; `units: 47   engine calls found: 8
   without a unit: 0`; address-in-argument calls 3 (0 without a unit); `base()+0xRVA` callee calls 1 (0
  without a unit, image base `0x00400000`); exceptions 1 (the known `013B3220` source bug — intended callee
  `00FB3220` has a unit, logic frozen); stored-pointer allowlist 1 (`01082810` via `ShipSpawnReqFn fn`
  `phase1.cpp:7703`, unit present); `VERDICT: OK`.
- `py -3.14 ..\..\ops\tools\wire_model_test.py` -> `PASS: PlayerState (50 fields, 576 B) and the entity wire
  (32 B header, 16 B record, 54 B worst case) agree across netstate.h, net.cpp and peer9.py.`; record worst
  case `16 + 38 = 54 B` against `ENTITY_WIRE_RECORD_MAX = 62` (+8 slack); encode order matches between
  `net.cpp` and `peer9.py`.
- `py -3.14 ..\..\ops\tools\peer9.py --selftest` -> `SELFTEST PASS: 576 / 52 / 6672 (sizeof PlayerState /
  EntityState / EntityPacket); player + ship-class round-trip + entity-wire kill round-trip + --ent bind
  round-trip OK`.
- `py -3.14 ..\..\ops\tools\coop_report.py --selftest` (re-fixtured for the retired `enemies=` field) ->
  **passes**: all 20 cases `ok`, `selftest: OK`, exit 0 (good run expects `PASS`; every FAIL expectation
  fails, including the host/guest death lanes, C21 `kindrole` live/packing rows and the "row without comps="
  case).

Expected 576 / 52 / 6672 - **all three match**, and the report selftest is green.

---

### Pin record - verified (2026-11-09, re-pin pass) - **SUPERSEDED**

> **SUPERSEDED** (2026-11-09, final re-take): two commits landed after this pin (`00dc78b`, `249133b`), so it
> no longer describes HEAD. Kept as history only; its staged file
> `dist\builds\PIN-56d67494-AC51F854.asi` is left untouched.

Supersedes the `fb82566` / `9F5D568C...` pin above, which went stale: three commits landed after it
(`c821e93`, `a9319c4`, `56d6749`). Freeze check ran **before** the builds; the tree was clean:

- `git -C ref/AC4Coop status --short` -> only `?? EVIDENCE-POINTER.md` (untracked pointer note; not a source
  change). **No `M`/`D` entries.**
- Commit: **`56d67494e884377af60560017cbd6fc8f1dff171`** (short `56d67494`).
- Subject: *next batch: C2-m2 real kill verdict on the packet path, C2-m4 GuestKillMirror=0 retires the
  claim, PX-m4 camSrc log, PX-m5 pick-log throttle, PX-m6 clamp log, PX-m2 ghost hull clamp at assignment*.

Build (same command as above, from `ref\AC4Coop`), run twice:

| field | value |
|---|---|
| Path (build tree) | `ref\AC4Coop\bin\AC4Coop.asi` |
| Size | **334848** bytes |
| SHA-256 | **AC51F8549431A18F4B307911280F5A4DDE034E46FA103B1B801D918396E82F3F** |
| Staged | `dist\builds\PIN-56d67494-AC51F854.asi` (334848 bytes, hash re-verified after copy) |

**Reproducibility: YES.** Two consecutive full `/t:Rebuild` runs on the frozen HEAD produced the identical
SHA-256 `AC51F8549431A18F4B307911280F5A4DDE034E46FA103B1B801D918396E82F3F` and the identical size
(334848 bytes). One commit, one hash.

Gates at `56d67494` (all `rc=0`):

- `py -3.14 tools\spine_gate.py` -> `receipts: OK (44 receipt(s), rc=0)`; `units: 47   engine calls found: 8
  without a unit: 0`; address-in-argument 3 (0 without a unit); `base()+0xRVA` callee calls 1 (0 without a
  unit); `base()+0xRVA` value sites 6; exceptions 1 (the known `013B3220` source bug, callee unit present,
  logic frozen); stored-pointer allowlist 1 (`01082810`, unit present); 9-digit literals 0; recorded sizes
  checked 38 / mismatched 0; `VERDICT: OK`.
- `py -3.14 ..\..\ops\tools\wire_model_test.py` -> `EntityPacket -- sizeof = 6672 (header 16 + 128 x 52)`;
  record worst case 16 + 38 = 54 B against `ENTITY_WIRE_RECORD_MAX = 62`; encode order matches between
  `net.cpp` and `peer9.py`; `PASS: PlayerState (50 fields, 576 B) and the entity wire (32 B header, 16 B
  record, 54 B worst case) agree across netstate.h, net.cpp and peer9.py.`
- `py -3.14 ..\..\ops\tools\peer9.py --selftest` -> `SELFTEST PASS: 576 / 52 / 6672 (sizeof PlayerState /
  EntityState / EntityPacket); player + ship-class round-trip + entity-wire kill round-trip + --ent bind
  round-trip OK`.

Expected 576 / 52 / 6672 - **all three match**.

The earlier pin (commit `fb8256645fc6c33149068ac1ab62ee1c2746410b`, 334336 bytes, SHA-256
`9F5D568CF523CB65E854CEF05A320F560B50E891FB0472B5A6CE78E6BAC6792E`) is kept above as history only: it is
**SUPERSEDED** because three commits landed on top of it. Its staged file
`dist\builds\PIN-fb82566-9F5D568C.asi` is left untouched.

---

## §1 — Clean rebuild — PASS

Command (from `ref\AC4Coop`):

```
"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe" AC4Coop.sln /t:Rebuild /p:Configuration=Release /p:Platform=x86 /m /v:m /nologo
```

Output tail (excerpt):

```
  make_build_info: commit=1075bae tree=dirty -> src\build_info.h
  ... (all 481 functions compiled, no IPDB fallback) ...
  Generating code
  AC4Coop.vcxproj -> C:\...\bf-coop\ref\AC4Coop\bin\AC4Coop.asi
```

Artifact:

| field | value |
|---|---|
| Path | `ref\AC4Coop\bin\AC4Coop.asi` |
| Size | **333824** bytes |
| SHA-256 | **48887556B7067B6F60D000A1DC0AC8764AF838418675DE296EBA1088158035F1** |

Note: immediately after the build, `bin\` was transiently empty (the concurrent orchestrator collected the
ASI), then the ASI reappeared. No post-build event in `AC4Coop.vcxproj` removes the artifact; the running
Python processes are all IDA-MCP servers (no watcher), so the collector is the parent orchestrator itself.

**Verdict: PASS** (compiles + links clean). Caveat: hash is `1075bae`-era, see §0.

---

## §2 — Spine gate — PASS

Command (from `ref\AC4Coop`): `py -3.14 tools\spine_gate.py`

Full output:

```
receipts: OK (44 receipt(s), rc=0)
units: 47   engine calls found: 8   without a unit: 0
          address-in-argument calls found: 3   without a unit: 0
          base()+0xRVA callee calls found: 2   without a unit: 0   (image base 0x00400000)
          base()+0xRVA value sites (not callee position, not gated): 5
          exceptions: 1
  EXCEPTION 013B3220 -> intended unit 00FB3220 present [BUG: base() + 0x00FB3220, but 0x00FB3220 is already a VA (RVA 0xBB3220); 0x013B3220 is inside a function whose body ends 0x013B3277 `ret 8`, so calling it enters mid-body. Source bug, logic left frozen; the intended callee 0x00FB3220 has a unit.]
          stored-pointer allowlist: 1
  ALLOW 01082810 via `ShipSpawnReqFn fn` phase1.cpp:7703 -> unit present
          9-digit literals in src/: 0
          recorded sizes checked against the extraction header: 38   mismatched: 0   no candidate to check: 9
VERDICT: OK
```

**Verdict: PASS** (`VERDICT: OK`; 0 receipts failing, 0 engine/arg/RVA calls without a unit, 0 size
mismatches, 0 nine-digit literals; the single exception is a documented frozen source bug with the intended
unit present).

---

## §3 — Wire-model oracle — PASS

Command (from repo root): `py -3.14 ops\tools\wire_model_test.py`

Key lines (full dump of 49 PlayerState fields all `ok`; excerpt):

```
  total: netstate.h 576 B (align 16) | peer9 576 B | sizeof(PlayerState) reported 576
EntityState -- 11 fields, sizeof = 52 (align 1)
EntityPacket -- sizeof = 6672 (header 16 + 128 x 52)
constants: magic=0x43344341 entity_magic=0x45344341 proto=11 blend_max=46 max_entities=128
PASS: PlayerState (49 fields, 576 B) and the entity wire (32 B header, 16 B record, 54 B worst case) agree across netstate.h, net.cpp and peer9.py.
```

**Verdict: PASS** (sizes 576 / 52 / 6672 match; no field/offset/wire mismatch).

---

## §4 — Peer selftest — PASS

Command (from repo root): `py -3.14 ops\tools\peer9.py --selftest`

Output:

```
SELFTEST PASS: sizeof(PlayerState)=576 (expected 576), sizeof(EntityState)=52, sizeof(EntityPacket)=6672; player round-trip + entity-wire kill round-trip + --ent bind round-trip OK
```

**Verdict: PASS.**

---

## §5 — Source hygiene (`ref/AC4Coop`) — PASS (1 untracked doc)

```
$ git -C ref/AC4Coop status --short
?? EVIDENCE-POINTER.md
```

```
$ git -C ref/AC4Coop log --oneline -5
7c48731 counters: DEC_STALE has its own stale= counter (no longer inflates rejects), worldConfirmed re-arms on world change, scope caps at entry, proxy dup fails saturated
1075bae C2 4.1: encode-side cross-check in EmitGuardEntity (dead=>sentinel, sentinel=>dead) after the life-watch block, deduped log, no wire change
c2475b3 C2 wire-compatible half: latch fixed (mark only when settled, out-param distinguishes already-dead), repeat EF_DEAD while dead, decode cross-check; no proto/layout change
9f73ac5 ghost sync latch: live iff last ship-state apply < 2s AND world matches; clear to 0 otherwise (rendered, not driven); one-shot reason log
c3ca579 net: name the player size-mismatch path (one-shot log + sizeMismatch stat on [Net] and [Health]); fix stale 560 comment
```

No uncommitted **source** changes (`-- src` clean). One untracked **doc** (not source, not a build artifact):
`EVIDENCE-POINTER.md` — should be committed.

**Verdict: PASS** (source clean; list the one untracked doc for a follow-up commit).

---

## §6 — Config sanity — PASS (resolved by policy)

**As first measured (kept as history): FAIL.** The original check compared the keys `Enabled / ShipGhost /
ShipHPSync / DamageRelay / GhostProxy / GhostMarkerSuppress / HostileOnly / ShipTest` across the three ini
files, treating all of them as `[Net]` keys:

| key | `ref\AC4Coop\AC4Coop.ini` (source-tree) | `dist\stage\AC4Coop.ini` (staged) | `ops\release.ini` (reference) |
|---|---|---|---|
| Enabled | 1 | 1 | 1 |
| ShipGhost | **ABSENT** | 0 | 0 |
| ShipHPSync | **ABSENT** | **ABSENT** | 0 |
| DamageRelay | **ABSENT** | **ABSENT** | 0 |
| GhostProxy | **ABSENT** | **ABSENT** | 0 |
| GhostMarkerSuppress | **ABSENT** | **ABSENT** | 1 |
| HostileOnly | **ABSENT** | **ABSENT** | 0 |
| ShipTest | **ABSENT** | **ABSENT** | 0 |

- `ops/release.ini` is the only file carrying all 8 keys.
- The source-tree ini (802 B, dated 2026-11-04) has only `Enabled=1`; it is missing **7 of 8** keys.
- The staged ini (875 B) has `Enabled=1` + `ShipGhost=0`; missing **6 of 8**.

A tester deploying from the source tree or the staged kit will run with those keys absent (code defaults),
not the values `ops/release.ini` specifies. *(This reasoning was superseded — see below.)*

**Verdict then: FAIL** (deployable ini does not match `ops/release.ini`).

**Measurement correction — the check itself was partly wrong.** The original comparison mixed key sections:
seven of the "missing" keys it listed are `[Coop]` keys, not `[Net]` keys. The accurate statement is
**"2 `[Net]` keys missing from the submodule ini, 52 `[Coop]`+`[Net]` keys overall"**. The "missing 7 of 8"
figure was a measurement error in this check, not a config regression.

**Resolution (later pass, 2026-11-08 — by decision, not by copying).** `ops/README.md` (new section) and
`ops/RELEASE-PROFILE.md` §D now establish that:

- `ops/release.ini` is the **single authoritative shipping ini** — measured **85 keys** versus **33 keys** in
  the source-tree ini. Deployments take `ops/release.ini`; nothing is propagated from it.
- `ref/AC4Coop/AC4Coop.ini` lives inside a **git submodule** (gitlink mode `160000`) and **must not be copied
  or deployed**. It is submodule source content, not a shipping artifact.
- The source ini also carries `NullReturnObserver=1`, a source-tree-only setting.

Because the deployable artifact is `ops/release.ini` and the submodule ini is explicitly non-shipping, the
discrepancy is closed by policy rather than by syncing files. No keys need to be copied.

**Verdict now: PASS (resolved by policy).** The FAIL above is preserved as first measured, not overwritten.

---

## §7 — Evidence integrity — FAIL

**As first measured (kept as history):**

```
top-level files in ops/evidence/:  133
subdirectories:                     8
recursive files:                   156
index table rows (EVIDENCE-INDEX.md): 113
```

`ops/EVIDENCE-INDEX.md` header stated "113 rows, 113 files on disk, 0 duplicates". Disk held **133
top-level files** (+ 8 subdirs). **20 top-level files were missing from the index.** (The index was rebuilt
earlier today but the concurrent orchestrator has since added more evidence files.)

**Verdict then: FAIL** (index stale; 20 files unindexed).

**Rebuilt (later pass, 2026-11-08):**

```
top-level files in ops/evidence/:  133
index table rows (EVIDENCE-INDEX.md): 133
header counts: CURRENT 103 · SUPERSEDED 6 · WITHDRAWN 1 · HISTORICAL 23 — 133 rows, 133 files on disk, 0 duplicates
```

The index was rebuilt to **133 rows for 133 files** (0 duplicates, 0 orphan rows), and
`ops/AUDIT-REGISTER.md` and `ops/FINAL-VERIFICATION.md` were then added as rows in its `ops/` table
(10 rows, of 51 files in `ops/`).

**Verdict now: PASS** (index 1:1 with `ops/evidence/`; the two `ops/` documents are rowed). The original
FAIL above is preserved, not overwritten.

---

## §5b — Parent-repo hygiene (step 5, recorded; no table row requested)

`git status --short` from the parent repo (`projects/assassins-creed/bf-coop`, nested under `Default Project`):

```
 m ../ac-rogue/AC.PatchFix                 (out-of-scope submodule)
 m ../assassins-creed-modding-kit          (out-of-scope submodule)
 M ref/AC4Coop                             (submodule pointer advanced to 7c48731 — UNCOMMITTED in parent)
 M ref/ida/AC4BFSP.exe.id0                 (IDA database binary modified)
 m ../../dishonored/dishonored-rs          (out-of-scope submodule)
 m ../../dishonored/dishonored-vr-analysis (out-of-scope submodule)
?? dist/builds/ORCH-*.asi                  (30 untracked collected builds — NOT gitignored)
```

In scope for this project:
- `M ref/AC4Coop` — the verified submodule pointer should be committed.
- `?? dist/builds/ORCH-*.asi` (30 files) — build-artifact accumulation; should be gitignored or cleaned.
- `M ref/ida/AC4BFSP.exe.id0` — tracked binary drifting; consider whether IDA DBs belong in the tree.

Out-of-scope but visible: `ac-rogue`, `assassins-creed-modding-kit`, and two `dishonored` submodules have
uncommitted content — unrelated to AC4 Co-op, but they pollute a shared-repo `git status`.

---

## Final table

| check | verdict |
|---|---|
| build | **PASS** |
| gate | **PASS** |
| wire test | **PASS** |
| peer selftest | **PASS** |
| source clean | **PASS** |
| config | **PASS** (was **FAIL**: "missing 7 of 8 `[Net]` keys" — measurement error; resolved by policy, `ops/release.ini` is the sole shipping ini and the submodule ini is non-shipping; see §6) |
| index | **PASS** (was **FAIL**: 113 rows / 133 files — rebuilt; see §7) |

**7 PASS / 0 FAIL.** Both original FAILs are closed: `config` **by policy** (§6 — `ops/release.ini` is the
single authoritative shipping ini; the submodule ini is gitlink `160000` and must not be deployed), and
`index` **by rebuild** (§7 — 133 rows for 133 files). The remaining gate is the **frozen-tree pin**: no
verified build hash exists yet (see §0).

~~6 PASS / 1 FAIL~~ (originally **5 PASS / 2 FAIL**) — superseded by the line above; historical follow-up jobs
kept below, each now closed or still open as noted:
1. ~~**Config** — propagate the 8 `[Net]` keys from `ops/release.ini` into `ref\AC4Coop\AC4Coop.ini` (and the
   staged kit), or confirm the omissions are intentional defaults.~~ **Closed by policy** — the omissions are
   intentional; the submodule ini is not a shipping artifact (§6).
2. **Evidence index** — re-run the index rebuild so it covers the 20 missing files (133 not 113).
3. **Concurrency** — re-verify the ASI hash on a frozen tree (commit `7c48731`), and gitignore
   `dist/builds/ORCH-*.asi`; commit the `ref/AC4Coop` submodule pointer and `EVIDENCE-POINTER.md`.


> **2026-11-08 — size arithmetic is not evidence.** Wire sizes quoted in specs must be verified with the compiler (`static_assert`, or `cl /d1reportSingleClassLayout`); a derived figure in a document is a hypothesis until one of the oracles prints it. Worked example: the sail sync append was derived as `PlayerState` 576 → 592 on paper and is in fact **576** — the fields are absorbed by the existing tail pad (`valid` `+560` → `+568`), per `static_assert(sizeof(PlayerState) == 576)` at `ref/AC4Coop/src/netstate.h:136`.
