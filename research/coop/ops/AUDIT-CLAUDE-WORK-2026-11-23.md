# Audit: the Claude work of 2026-11-21 … 2026-11-23

Asked by the owner ("check the work Claude did"). Claude is identifiable as **Claude Opus 5.5**
(`Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>` on `3464f5f`); its commits in
`ref/AC4Coop-sail` carry the owner's git identity, so authorship was established from the trailer and
the handover doc, not from `git log --author`.

**Method.** Every claim was tested against an **artifact** — source, git, the install's logs, or a WER dump
via cdb — never against the note that describes it. Claims that could not be checked are marked so.

## 1. Claim-by-claim

| # | claim | verdict | deciding artifact |
|---|---|---|---|
| 1 | `ShipMirrorInstantiate` default 1, proxies built via `sub_527BA0` | **SUPPORTED** | `phase1.cpp:3481` `GetPrivateProfileIntA("Coop","ShipMirrorInstantiate",1,…)`; `:3483` `(…*)0x00527BA0)(shipEnt,&dup)`; ini `{…,1}`; `git blame` → `8ba74a6` |
| 2 | two 11-min soaks, 6 proxies, no crash; old route died <5 min twice | **SUPPORTED, with a provenance defect** | soak 3 host 21996 / guest 33480, soak 4 host 13748 / guest 27692; `instantiate route` 2 + 4 = 6; `EXCEPTION` 0 in all four; dumps `32568` (07:24:01) and `31136` (07:38:30) confirm the two old-route deaths |
| 3 | `WalkNullGuardExt` default 0, three remaining leaves | **SUPPORTED** | `walk_guard.cpp:341` default 0; `kVecTargets` `75A1D0 / 75A210 / 75A2E0`; byte check `:209`; live `ext installed 3/3` |
| 4 | soak FAIL: guest died minute 4 at unguarded leaf `0x0075A1D3` | **SUPPORTED** | cdb on `AC4BFSP.exe.32568.dmp`: `eip=0075a1d3 mov eax,[ecx+0A0h]`, `NULL_CLASS_PTR_READ`, start 07:20 → death ≈ minute 4 |
| 5a | Ground statechart ticks on bound, disabled copies (23-30 of 32) | **SUPPORTED** | `ground-tick-r1-2026-11-22.md` part 1 table; 16/16 consecutive windows |
| 5b | "slot 160 on a copy → state 173" | **CONTRADICTED as a result** | same file, part 2 `0 of 5`, part 3 `not seen` on all three bodies; the handover itself writes "**Next:**" |
| 6 | runbook on `a8a1165`: guard PASS, `GcLBoardingBattle` reachable PASS, 2b/5 inconclusive | **SUPPORTED** | `[Build] asi=db928886… commit=a8a1165 tree=clean`; `[WalkGuard] installed 75A1F0=… 75A1B0=…`, `install FAILED` count 0; `[CoordE] vt=026AEFD8 n=1` both sides; `[Tune] ship=` 0, `[CoordS] rx vt=` 0 |
| 7 | brain lane: gated, honest FAILs | **SUPPORTED** | all six new flags default 0; clock PASS 3/3 (p95 17-19 µs); lane FAIL as registered (98.4 % best); S2 FAIL (44/389 ms vs 33 ms bar) |

## 2. What is genuinely solid

- **Guard action lane 331 ms → 42 ms.** Measured, replicated in a second session (run 1 lane-off
  n = 915 p50 331 / p95 398 ms, 73 % played; run 2 lane-on n = 493 p50 42 / p95 60 ms, 89 % played;
  run 3 n = 18 vs n = 10). The cause is identified, not guessed: the entity lane ticks every 6th frame
  and issues the alias on the third apply, while hits ride the intention lane every frame. B1 "as
  written" is recorded **FAIL** (the ≥95 %-of-hits clause), B2/B3/B4 PASS, B5 awaiting the owner.
- **The crash was fixed at the cause, not the symptom.** `0x0075A1D3` is a *third* sibling leaf of the
  family; my `WalkNullGuard` covered only two of them. Claude's read is that the proxy lacks its world
  object, so building proxies through the engine's instantiate (`sub_527BA0`) means the guards are never
  reached with a null — a deeper fix than patching every leaf. That supersedes my guard-then-guard-again
  approach and it is the correct direction.
- **The Can→Do handshake.** `CanEnterFight` (slot 75) pushes node 107 only when `sub_1CEDC90` returns 2;
  `DoEnterFight` (slot 76) consumes and clears it. That explains why **my** `GuardStageForceEnter`
  (55/55 refused) failed and why `FightIntents` works: those callers issued 76 without 75. Verified
  statically and live (2 of 2 disabled copies + 1 of 1 AI-on control).
- **Self-corrections are in the record, not hidden.** The `enter ok=3` metric is corrected (it counted
  `CanEnterFight` successes, `rc & 0xFF`, before `DoEnterFight` was read); "the machine never ticks" is
  refuted and withdrawn; the notoriety A/B is retracted (host died mid-test).

## 3. Defects found

1. **`ShipMirrorInstantiate=1` is justified by soaks on a `tree=dirty` build.** Both PASS soaks are
   `[Build] asi=a3a0a12d… commit=a8a1165 tree=dirty`; the deployed artifact is `d2a3b0cd` and **no soak
   is attributed to its own hash**. A dirty-tree binary is not reproducible from a commit, so the
   evidence does not transfer to the shipped bytes. This is the one defect that affects users.
2. **`0x0075A1D3` (claim 5b) is unreached.** Recorded honestly as work pending, but any summary that
   reads "slot 160 → state 173" as a result is refuted by its own evidence.
3. **The 16-byte alignment fix is not run.** `player_damage_probe.cpp:407-411`: `sub_18BD690` loads with
   `movaps` at `0x018BD72D`, and unaligned stack arrays faulted on **968 of 1086** per-frame warning
   re-posts. Fixed with `__declspec(align(16))`, never re-run — so `AttackForward` warning timing is
   still unmeasured after the fix.
4. **The brain layer ignores the intent sequence** (`guard_brain.cpp:392` `(void)seq;`). Exactly-once
   rests entirely on the underlying lane; a non-base duplicate inside 1 s executes twice.
5. **The brain hooks a process-global vtable** (`0x026E7DC0`) with RWX stubs
   (`guard_brain.cpp:182-199`) behind only an `On()` check. Correct mechanism, not contained: a bad stub
   is process-wide.
6. **A crash after the fix has a different signature — analysed 2026-11-23, and it is not the proxy bug.**
   `AC4BFSP.exe.31660.dmp`, **2026-11-22 23:56:36** (after the instantiate fix, during the
   brain/peer-clock work). cdb:

   ```
   ExceptionCode:    c0000005 (Access violation)   NumberParameters: 2
   ExceptionAddress: fcd882b0
   module list:      00400000 0527e000  AC4BFSP    (deferred, only entry)
   stack:            0x0076e113 -> 0x0050a24f -> 0x00a0beea -> ... -> ConcRT/kernel32 tail
   ```

   `fcd882b0` lies **outside** `AC4BFSP` (0x00400000-0x0527E000) and outside the ordinary 32-bit
   user-module range; `!analyze` printed **no** `MODULE_NAME`/`IMAGE_NAME` and the faulting "instruction"
   cannot be disassembled from any real image. So this is **wild execution / corrupted control flow**, a
   third signature distinct from the null-L walk family (`0x0035a1f8`, `0x0075a1d3`) and from the
   clobbered lock (`X+0x104 = 0x194d2`). The stack passes through `0x0076e113`, adjacent to the walk
   region but not one of the guarded leaves.

   Caveat stated: the dump's module list is partial (only `AC4BFSP`), so "no module covers the address"
   is `[UNPROVEN]` strictly; what is proven is that the address is far outside every plausible loaded
   range and the analyzer could attribute nothing. Whether the brain lane (default 0), the pilot, or the
   mirror caused it is **not** established — this dump predates nothing checkpointed and no log was
   matched to it here.
7. **Deployed binary is stale.** `bin/AC4Coop.asi` is `37BF68C1…`, `commit=543bf4b tree=dirty`;
   the deployed one is `d2a3b0cd`; HEAD is `c2e2167`. Three different states, none reproducible.

## 4. Corrections in both directions (kept, not smoothed over)

- **Claude corrected me:** my `DoEnterFight` conclusion ("behaviour-disabled copy never ticks") was
  wrong in its first half, and the real prerequisite is the 75-before-76 order.
- **Claude flagged a defect in my evidence:** `ai-off-seam-2026-11-21.md` assumes "CharacterBehavior+0x24"
  is the decision layer; the design doc suggests it may be the *execution* actor
  (`*(e+0xE8)+0x24`), in which case my `AiOffProbe` disables the wrong layer. Marked `[UNVERIFIED]` by
  Claude and by me — the probe's own `[AiOff] verdict` line is the test.
- **I corrected a scout of my own:** its "design doc missing" finding was a false positive — the scout
  searched inside the mod worktree, where `ops/` does not exist. The doc is
  `ops/evidence/guard-ai/brain-design-2026-11-22.md`, 15,766 B, §5 "Stages, each with its oracle".

## 5. Verdict

**The work is sound and unusually honest.** Claims match their artifacts, failures are recorded as
failures, and it re-verified and corrected earlier conclusions rather than building on them. Its two
strongest results — the action-lane timing and the Can→Do handshake — are properly evidenced, and the
instantiate fix addresses the real cause of the guest crash.

**One defect needs action before this ships: the default-1 flag rests on a dirty-tree build.**
Either re-soak the committed artifact and record its in-game `[Build]` line, or set
`ShipMirrorInstantiate` back to 0 until that is done. Everything else is either gated at 0 or honest
about being unrun.

**And one open question sits above all of it:** the 11-22 23:56 dump is wild execution, not the proxy
crash. The instantiate fix is supported for the family it targets (three signatures: `0x0035a1f8`,
`0x0075a1d3`, and the clobbered lock), but a *different* failure killed the process later the same day.
"No crash after the fix" is therefore true only of the soak windows, not of the day.

## 6. Recommended next actions, in order

1. Clean rebuild at `c2e2167`, deploy, and run one 11-minute soak **on that exact artifact**, recording
   the `[Build]` line. That converts the shipped bytes from "probably the same" to verified.
2. Analyse `AC4BFSP.exe.31660.dmp` properly (11-22 23:56): find which log was live at that timestamp and
   what module range the address came from. It is the only post-fix crash and its signature is new.
3. Re-run the alignment fix (`AttackForward`) — one owner fight, count `[AF] post fault`.
4. Decide the `173` question with the known-good path: record the puppet's active path during a
   `FightIntents` fight, then re-score slot 160 on a copy.
5. Consider a sequence check in the brain layer before any counter-timing run, since duplicate
   suppression currently depends on the lane alone.

## 7. Response from Claude (2026-11-23, after reading this audit)

Each point cites the artifact; nothing here relies on the earlier notes.

- **§1 #5b / §3.2 "slot 160 → state 173 is contradicted": superseded by later runs, for slot 155.** Havana, both copies
  (`ref/AC4Coop-sail/docs/evidence/brain-s0-2026-11-22.md`, "S2, Havana run 1"; run 2 logs `phase1_log_24780.txt` /
  `phase1_log_14956.txt`). The host's AI attacked through slot 155 `(Edward, 0, 0x22)`, never 160, in both fights. On the
  guest, the replayed 155 put the copy into state 173: run 1 2 of 6, run 2 8 of 8 (`[Brain] s173 role=guest` lines). Slot 160
  on a copy is still not observed. The S2 timing oracle is FAIL (run 2: matched 7, `|dt|` p50 43 ms, 2/7 within 33 ms).
- **§3.6 / I-104, dump `31660`: the log exists and the mechanism is a use-after-free, not untraced wild execution.** It is
  the guest of the 11-22 session (`phase1_log_31660.txt` in the install; its last lines are
  `[E] ev=world-change world=73CA8CEE->00000000`) crashing during a map fast travel to Havana. cdb: the return address on top
  of the stack is `0x0076E113`; the instruction before it is `0x0076E111 call edx` in `sub_76E0F0`, after
  `0x76E109 mov eax,[esi]` / `0x76E10B mov edx,[eax]` (disasm, IDA job `cc/g2`). At the fault `esi = ecx = fcd868a0` (the
  object) and `eax = fcd88250` (its "vtable"), both heap addresses, and `eip = edx = fcd882b0`. `sub_76E0F0` is a smart-pointer
  release: it calls the object's slot 0 with 0 (the deleting destructor) and clears the holder. So an object released during
  the world unload had already been freed and its memory reused. Which object, and whether a mod-created one: UNPROVEN.
- **§3.4 / I-102, "a non-base duplicate inside 1 s executes twice": the stated case cannot happen, a narrower one can.** The
  lane drops a message whose chanSeq is below the next expected one (`ref/AC4Coop-sail/docs/design/intention-lane.md`, "Order
  and dedup"), so a non-base duplicate is never delivered. The real gap: on a peer rejoin the lane replays the last value as a
  base with its old seq, and the brain re-ran it when it was less than 1 s old. Fixed: the brain drops seq <= the last seq it
  accepted per guard, reset when the host's lane incarnation changes (`guard_brain.cpp` OnIntent, counter `dupDropped`).
  Unrun.
- **§3.5 / I-103: the byte check was there; the restore was not.** Install already refused any slot whose dword was not the
  exe's target (`kSlots[].fn`, read with `tools/pe.py`), printing both values. Added: `[Coop] Brain` re-read every 2 s; on 0
  the host swaps each dword back only if it still points at our stub (compare-exchange), logs `restored=N foreign=N`, and
  keeps the stub memory allocated. Unrun.
- **§3.7, bin/ dirty**: agreed; the next build is taken at a commit and its in-game `[Build]` line recorded.
