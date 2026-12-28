# DECOMP-GATE - evidence standard for `AC4BFSP.exe` (2026-11-08)

This project hooks a shipped binary at runtime. It does not rebuild the exe, so the classic
matching-decomp discipline ("recompile, byte-diff, prove equivalence") cannot be applied here even
in principle: we have no matching toolchain, and nothing we write is ever compared against the
original object code. What is borrowed from that discipline is the part that actually prevents
damage: **every claim carries a grade, a grade is earned by evidence, and only the IDB + a live run
can settle a question about game internals.**

A claim that has no tag in section 2 is not a fact. It may be published as a question, never as a
reason to write bytes into the process.

---

## 1. Verified toolchain (measured, not assumed)

Target: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe`
sha256 `BC11AD7924E1ECA7363EE86AA3332C05386D0A05896C0B7370131DAEE9AB5150`.

| fact | measured value | how it was measured |
|---|---|---|
| format / arch | PE32 x86 | PE headers |
| image base | `0x00400000` | PE optional header `ImageBase` (`richhdr.py` / `dumpbin`) — **corrected 2026-11-08**: an earlier draft recorded `0x01A3A000`, which is `OptionalHeader.BaseOfData` (the `.rdata` RVA), not `ImageBase` |
| `DYNAMICBASE` | no | PE `DllCharacteristics` |
| `RELOCS_STRIPPED` | no | PE `FileHeader.Characteristics` |
| timestamp | `0x64A813D4` | PE `FileHeader` |
| linker version | 10.0 | PE optional header `MajorLinkerVersion` |
| Rich linker record | `[LNK] VS2010 SP1 build 40219` | Rich header |
| dominant C++ record | `[C++] VS2010 SP1 build 40219` x1138 | Rich header |
| dominant C record | `[ C ] VS2010 SP1 40219` x730 | Rich header |
| ASM / IMP records | `[ASM] VS2010 SP1` x71; `[IMP]` x6 at 30319; `[IMP] VS2008 SP1 30729` x35; VS2008 C/C++ x47 | Rich header |
| older toolchains present | one VS2003 3077 record, two VS2005 import records | Rich header |
| LTCG records | **none** (`[LTC]` / `[LT+]` absent) | Rich header |
| `.text` | RVA `0x1000`, vsize 27,494,898 B | section headers |

**Conclusion for codegen:** the code we are reading was produced by **MSVC 2010 SP1
(16.00.40219.01)**. Only VS2022 BuildTools is installed on this machine today.

What that licenses:

- Reading a decompiled function as MSVC-2010-shaped code, and using that shape to recognise
  idioms (vtable dispatch, `__thiscall` register use, SEH frames, `_security_cookie`). `[DECOMP]`.
- Treating function bodies as separately compiled: with no LTCG records, whole-program inlining
  across translation units is unlikely, so a call in the decomp usually corresponds to a `call`.
  **Evidence, not proof** - the Rich header shows which toolchains were *used*, not which flags.
- Treating absolute addresses as stable across runs: `DYNAMICBASE=no`, `RELOCS_STRIPPED=no`, so the
  image is not relocated at load.

What it does **not** license:

- No matching claim of any kind. "The compiler generated this", "the original source was X",
  "this is the optimal/expected codegen" are all `[INFERENCE]` at best. Byte-matching is impossible
  without MSVC 2010 SP1, and byte-matching was never needed for hooking.
- No "it works because it decompiles cleanly". A decompile is a rendering, not a proof of behaviour.
- No assumption that a function has one entry point, one caller, or is reachable at all. The
  decompilation tree contains rows that are not code (see section 5).

---

## 2. Evidence ladder

Every factual statement in a document, commit message, MODLOG entry or code comment carries
**exactly one** tag. Tags combine by taking the weakest link: a conclusion resting on one
`[INFERENCE]` is itself `[INFERENCE]`.

| tag | means | must cite | may not be used for |
|---|---|---|---|
| `[LIVE]` | observed in a running game | log path + line, and the run's own `[Build] asi=<sha256> commit=<sha> tree=<clean\|dirty>` line | anything the log does not print; any claim about a different build |
| `[DECOMP]` | read out of the decompilation tree | `C:\Users\Administrator\ac4-decomp\<ADDR>.c:<line>` (address = file stem) | asserting a runtime value, or a write target on its own |
| `[BINARY]` | read out of the exe itself | file + offset (header field, raw bytes, disassembly range), or the IDB address | claiming intent/behaviour |
| `[INFERENCE]` | reasoned from tagged facts | the tags it rests on, and the reasoning in one sentence | carrying a patch or a gate decision alone |
| `[UNVERIFIED]` | hypothesis, plan, or something we have not checked | the probe that would settle it | anything in shipped code |

Rules:

1. **No tag, no fact.** Prose that reads like a fact without a tag is a defect in the document, not
   a fact. This includes "obviously", "must be", "clearly".
2. **Grades are earned, never renewed by re-reading.** Reading a decomp file a second time does not
   upgrade it; only new evidence does (a probe, a different tool, a byte dump).
3. **Downgrade on contradiction.** When a probe disagrees with a `[DECOMP]` row, the row becomes
   `[UNVERIFIED]` immediately and the correction is appended with a date. Do not delete the old
   line: the audit trail is the point (see the `STATUS.md` correction of 2026-11-08).
4. **Build-stamped logs only.** A `[LIVE]` citation is worthless without the `[Build]` line of the
   run that produced it. `ref\AC4Coop\src\dllmain.cpp:91-170` writes that line first in every log,
   hashing the loaded module with BCrypt; a log without it predates the feature or was edited.
5. **One address, one frame.** The decomp stem (`0x0133F550`), the IDB address and any VA must be
   shown to be the same value before they are quoted together. Whether the stem is an RVA or a
   rebased VA is not established in this repo (section 5) - the IDB settles it per address.

---

## 3. Oracle rule

For any claim about an **offset, flag, vtable slot, calling convention or object layout**:

1. **Accepted** only when a `[DECOMP]` reading and a `[LIVE]` probe agree. Both citations required.
2. **`[DECOMP]`-only is a valid intermediate state**, but must be marked as such, and may not justify
   a write to game memory. Reading a field is cheap; writing it is not.
3. **A hook loading is not evidence of correctness.** "`[AG] guard installed`", "`[Net] listener
   bound`", "no crash for 60 s" prove only that a code path ran. Correctness needs a PASS/FAIL
   signal written down *before* the run - a value that changes, a counter that increments, a crash
   that stops happening under a config that previously produced it.
4. **Never weaken the checker to make a claim pass.** If the probe is flaky, fix the probe; if the
   predicate is wrong, record the failure. Editing the measurement to fit the conclusion (relaxing a
   threshold, dropping a log line, redefining PASS after seeing the result) is the failure mode this
   document exists to prevent.
5. **The thing under test must not own the test.** A probe that reports state *through the mod's own
   logging* proves the mod ran, not that the game state is as claimed. Prefer an independent reader
   (external scan, a second hook on an engine function the mod does not touch) wherever one exists.
6. **Absence needs an oracle too.** "The field did not change" is only a fact if the probe would have
   seen a change; state the control (a value known to move) with every negative result.

Worked example of the ladder in use - the kill recipe in `DECOMP-AUDIT.md` section 6: `SetLife(-1)`
is `[DECOMP]` (`19FB4C0.c`) *and* `[LIVE]` (`[KF] life 36 -> 65535`), which is why it is allowed in
shipped code; `ai+0x8C = 1` is `[DECOMP]`-only for the predicate it actually satisfies, and was
demoted from "the dead flag" once the probe disagreed.

---

## 4. Ledger usage

`data\function-ledger.csv` is the machine-readable index of the decompilation tree. It is generated,
never hand-edited:

```
py -3.14 tools\ledger.py          # -> data\function-ledger.csv, data\function-ledger.summary.md
```

Measured on 2026-11-08 (re-run to confirm, it is byte-stable):

| metric | value |
|---|---|
| ledger rows (functions) | 116,386 |
| files in the decompilation tree | 128,340 |
| files without a detected function | 11,954 |
| rows with a size upper bound | 116,385 (1 row is last, so empty) |
| duplicate-name variants | 29, covering 340 rows |
| generated in | ~1.1 s |
| csv | 14,681,453 B, sha256 `571CE80771F4FF5CFFFEF33C024DA4C41B70AEAEB609156945AC87CC4FAD0620` |
| summary | 5,044 B, sha256 `0B75887BD0F38771BF56700B910159F399BB8C4A6D90C973913E20F2225329BC` |

(Those two hashes are from the run that also produced the summary file; they are recorded here so a
future run can prove the ledger did not drift. They are the *only* volatile thing in this section.)

How to query:

- **By address:** `findstr /s "0x0133F550" *.md` to see every document that cites it, then
  `C:\Users\Administrator\ac4-decomp\133F550.c`. The CSV row for it gives `name`, `params`, `sig`.
- **By name:** `Import-Csv data\function-ledger.csv | Where-Object { $_.name -like '*ForRagdoll*' }`
  or, in Python, filter `csv.DictReader`.
- **By module:** not yet useful - `files.module` is unpopulated (section 5).

Rules for using it:

1. **The ledger proves a decomp row exists, nothing else.** It is an index, not evidence of
   behaviour. Citing an address from it is `[DECOMP]` at best.
2. **Validate against the IDB before citing.** Open `AC4BFSP.exe.i64` and confirm the address
   exists, is named as the ledger says, and that the bytes at the hook site match the decomp's
   precondition. An address that fails this check is a documentation bug; fix the document.
3. **Never quote `size_upper_bound` as a function length.** It is the gap to the next address, so it
   absorbs padding, unreferenced thunks and whole function-less files. Two rows exceed 64 KiB
   (`0x00F5B710` at 88,822 B, `0x00F426A0` at 83,536 B) - those are almost certainly merges, not
   functions. Use the IDB's own function extents when a real size matters.
4. **Duplicate names are not overloads.** `int` appears 230 times because those signature lines were
   mis-split by the decompiler's parser; treat any name not of the form `sub_<addr>` with suspicion
   until the IDB agrees.

---

## 5. Open gaps

Measured, current, and each one blocks something specific.

| # | gap | measured | what it blocks | how to close it |
|---|---|---|---|---|
| 1 | No matching toolchain | MSVC 2010 SP1 (40219) is the codegen; only VS2022 BuildTools installed | any "matches the original" claim; any codegen inference stated as fact | install VS2010 SP1, or keep such claims `[INFERENCE]` forever |
| 2 | Decompilation coverage | 128,340 files, 11,954 (9.3%) carry no function row | knowing whether a missing address is "no function" or "not decompiled" | re-run the decompiler with a lower minimum-function threshold, diff the file set |
| 3 | Sizes are upper bounds | 116,385 rows sized, 2 rows > 64 KiB, 1 row empty | any argument from "this function is small/large" | read extents from the IDB |
| 4 | Rows outside `.text` | 16,283 rows fall outside `[0x1000, 0x01A399F2)` *if* the stems are RVAs | using the CSV to pick hook sites without a section check | confirm one known address in the IDB; then filter by section |
| 5 | `module` column unpopulated | all 128,340 files report `unmapped` | per-module grouping and per-module size gaps in the ledger | populate `files.module` in the index, or group by PE section |
| 6 | No address column in the index | schema: `files(id,path,mtime,size,edges_mtime,module)`; address comes from the file stem | robustness: a renamed `.c` file changes the ledger silently | add an address column to the index, or assert stems are hex (currently 0 failures) |
| 7 | Provenance of the *deployed* build | `STATUS.md` G0 = FAIL; the only logged self-hash is `5e0f7110...` / commit `f063ea1` (`ops\evidence\RUN-2026-10-29-identity\phase1_log_24456.txt:1`), a different build from the deployed `f474422f` | tying any runtime result to the bytes on disk | ship a build whose logged `[Build] asi=` hash equals the deployed file's sha256, then re-run |
| 8 | Dump/type coverage | `files` has 128,340 paths and no per-file "structs recovered" flag | knowing which of the 16,283 out-of-`.text` rows carry usable type info | not measured yet; needs a pass over the tree |

Gap 7 is the one that decides whether a `[LIVE]` citation is allowed to support a *release*
decision, as opposed to a mechanism claim. It is why `STATUS.md` G0 stays FAIL after the 2026-11-08
correction: the mechanism exists and was exercised, but the hash that was logged is not the hash of
the deployed file.

---

## 6. Rule this gate enforces

Nothing in this project may cite an offset, flag, vtable slot or address as fact unless it carries a
tag from section 2, and nothing may justify a write to game memory on a `[DECOMP]`-only or
`[INFERENCE]` basis. The three earlier "facts" that cost days (`ai+0xB8`, `ai+0x8C`,
`ai+0x98` - see `DECOMP-AUDIT.md` section 7) were each half-right in exactly the way a missing tag
hides: a decomp read that was never probed, promoted to fact by being written down.

Related: `DECOMP-AUDIT.md` (per-claim re-grading, 2026-10-17), `HOOK-TABLE.md` (hook inventory),
`STATUS.md` (gate state).
