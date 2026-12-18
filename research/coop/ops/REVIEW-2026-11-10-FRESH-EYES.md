# Fresh-eyes review — 2026-11-10 (before the solo run)

Reviewer stance: pick the project up from the previous agent and trust nothing that is not re-checkable.
Every row says **how it was checked**. Verified = I ran or read it in this session.

## 0. Coverage — what this review is and is not

| area | coverage |
|---|---|
| `ref/AC4Coop/src/net.cpp` (989 L), `netstate.h` (241 L) | **read in full** |
| `phase1.cpp` (10,519 L) | **NOT read in full.** Targeted reads (~250 L: capture/apply of blend data, `lerpState`, `[Sync] scope`, `[HB]`) + grep sweeps (`blendCount`, finite checks, `__try`, threads) |
| `dllmain, deref_guard, build_gate, paths, action_guard, combat_observe, HookMath, pattern_scan, windowed` (~3.6 kL) | **not reviewed** (only thread-creation grep) |
| binary claims (AC4BFSP/AC4BFMP) | **not re-verified** — no IDA tool in this session. Every binary-derived row below is "as documented", with the document's own method judged, not the binary |
| live evidence | host A install hashes; solo log `phase1_log_7176.txt` (pin 297c862, 110 min, 1.87 MB) judged by the new gate |

Nobody should read "reviewed" as "phase1.cpp is clean". It is 66 % of the code and I read a few percent of it.

## 1. Contradictions inside the project record (all verified by reading both sides)

| id | contradiction | action taken |
|---|---|---|
| D1 | `START-HERE`, `LOG-GUIDE`, `PREFLIGHT` named pin `249133b5/BF64A5CD`; the installed and current pin is `297c862/F39070B0` (`FINAL-VERIFICATION` says "SUPERSEDED three times") | fixed START-HERE, LOG-GUIDE; PREFLIGHT bannered HISTORICAL; **`ops/PIN.json` created as the single source**; lint enforces it |
| D2 | `STATUS-TRUTH` §2 row 15 "Enemy/guard spawn CLOSED definitively 2026-11-10" contradicts its own row 2 and `SPAWN-RETHINK` §15 (verified in game) and quotes `0x275450C` (the class-id field; descriptor is `0x027544F8`) | row 15 marked SUPERSEDED in place |
| D3 | `BLOCKER-RE-TRIAGE.md` derives "`sub_A38120(0x275450C,0)` allocates a CharacterActor" from the wrong address | ADDRESS WARNING banner; conclusion must be re-derived before use |
| D4 | `CLAIMS.md` C14 "VERIFIED-LIVE `sent=51 bound=51`" — `STATUS-TRUTH` §7.1 proves that string is not on disk (capture reads `bound=0`) | C14 demoted to PARTIAL |
| D5 | `STATUS-TRUTH` §5 "Ship class is not transmitted" and §2 row 12 — but `netstate.h:118` ships `shipClass` (entity+0x9C, gated) in proto 11 and `phase1.cpp:1464` fills it | **not fixed** — needs a live check that `ReadShipClass` returns ≠0 on a ship (solo-checkable, O9) |
| D6 | `STATUS-TRUTH` §2 row 5 (boarding) still quotes the withdrawn *reason*; `negative-retests-3.md` §1.6 replaced it (caller IS found: vtable slot `0x26A1928`→`0x1236150`→`sub_1235600`; verdict "not forceable by state write at this seam" confirmed) | **not fixed** — row must say "seam tested; AC4 boarding class family unopened" |
| D7 | `PREFLIGHT` §4.4 expects stamp `build commit=297c862`, §5 `249133b`; the build prints `RUN build=<commit> tree=` and `[Build] asi=<sha> commit=` (verified in log) | superseded by gate check J1 |
| D8 | `RULES-RE` rule 11 itself contained the wrong descriptor `0x275450C` in the rule-7 table | corrected |

## 2. "Impossible / blocked" claims — disposition after audit

`negative-method-audit.md` (the project's own audit): **0 of 12 SOLID, 10 FRAGILE, 2 UNKNOWN**. I agree with its method and
add the following per `STATUS-TRUTH` §2 row. "Gate" = what must exist before anyone may cite it as a reason to stop.

| row | claim | verdict now | gate to close |
|---|---|---|---|
| 1 stealth | impossible (handle-keyed supply) | **UNPROVEN.** Cites a SUPERSEDED route doc; `perception-candidate-loop/-manager-step/-predicate.md` exist but row 1 does not cite them; `PerceptionHandler/CRLDetect/DetectionComponent` have 0 hits in AC4 evidence | read those 3 files first, then `xrefs_to` in AC4BFSP **and** AC4BFMP |
| 2,10,11 spawn | requalified | **STANDS as resolved** (live image `EVIDENCE-two-edwards.png`). Open: guard-shaped (non-player) body; AI/faction/streaming membership | one experiment, see OPEN O12 |
| 3 ship class by id | naive routes fail | stands for SP; **MP spawns by class name (`sub_B3B57B`), registered** (`mp-spawn-internals.md` §5: verdict (c) handle-keyed objects is the cheap path) — not yet tried for ships | OPEN O13 |
| 4 GcLShip swap | not safe | stands (workaround shipped); low value | — |
| 5 boarding | not forceable | **reason replaced, verdict only for one seam** (D6) | open the AC4 `ActionShipBoardable`/`Boarding*` family |
| 6 skeleton map | requalified (by crc32) | **STANDS**; two independent derivations agree (`ac4-bone-name-map`, `pose-capture-prior-art`) | — |
| 7 AI alert field | no flat field | **FRAGILE** (audit #3: state sub-objects `+0x1C/+0x24` unread) | — |
| 8,9 hide via flags | no usable seam | **FRAGILE** (audit #10: string-search for an offset write) | — |
| 12 shipType `+0x3C8` | unreadable | **STALE vs D5** | live check |
| 13 deck compose fn | none found | design decision (mod-side placement) is sound regardless | — |
| 14 `+0x146` class hint | unusable | stands (decremented at runtime, proven) | — |

Net: nothing in §2 may be quoted as "impossible". Quote it as "not found by METHOD X in binary Y".

## 3. Code review findings (net layer fully; rest sampled)

Severity = what happens on a real run. "Gate" = whether the solo gate can observe it.

| id | sev | where | finding | verified how |
|---|---|---|---|---|
| C1 | **MEDIUM (memory-safety)** | `phase1.cpp:8513` `lerpState`, `:1889` apply; `net.cpp` player lane | `blendCount` is a wire `uint8`. The **sender** clamps to `BLEND_MAX`(46) (`:1374`), the **receiver never validates**. `lerpState` loops `i < b.blendCount` writing `o.blendFactors[i]` → up to 208 floats (832 B) past the 46-slot array on a crafted/foreign/corrupt packet that passes magic+proto+length. Apply loop bounds only by the puppet's controller count | read both sites; grep shows no receive-side check (`blendCount` is assigned only at `:1331,:1376`) |
| C2 | LOW (UB) | `net.cpp:687` | `g_remote = *(PlayerState*)buf` — `buf` is a `char[]` on the stack, `PlayerState` is 16-byte-aligned. Works today (it has received thousands of packets) but the compiler may legally emit aligned SSE copies | read |
| C3 | LOW (race) | `net.cpp Init` | `CreateThread(RecvThread)` runs **before** `SelfTestWire()`, which memsets `g_rxShadow/g_txShadow` and resets epochs non-atomically. A peer packet in that window corrupts the rx shadow | read |
| C4 | LOW (hygiene) | `net.cpp:803` | `CreateThread` + CRT (`dbg`→`printf/_fsopen/fputs`) — the project's own rule (`dllmain.cpp:568`) says use `_beginthreadex`; it crashed `deref_guard` once. Not observed to fail in `net` (thousands of rx packets) | read + `dllmain.cpp` comment |
| C5 | INFO | `phase1.cpp:9577` | `krreject total=%u%s%s` has no separator: `total=13262/2:1122 2/4:204` means **total=1326**. Any scraper reading `13262` is wrong by 10×. Affects every existing krreject statistic | derived: 1122+204=1326; reproduced on 2 logs (pids 14868, 7176) |
| C6 | DESIGN | `net.cpp` encoder | no acknowledgements: a lost entity datagram leaves the sender believing the delta was delivered; the receiver stays stale until the next epoch reset (`EPOCH_PACKETS`=64 snapshots ≈ 3 s @20 Hz). New entities in a lost snapshot are invisible for that long. Harmless on a LAN, **will show up** in the `M2 §6 drop 20 %` scene | read; documented in the file as the self-heal bound |
| C7 | DESIGN | `net.cpp` | `ShadowId` ignores `kind`, so a kill record and a guard record for the same `objId` share one shadow slot; consistent on both sides while no packet is lost, drifts with loss. A kill whose fields equal the shadow (`mask==0`) is **omitted** | read |
| C8 | NOTE | `phase1.cpp` | the NaN guard exists (`:5139 FiniteVec`, `:1520 bit-test NaN`) — my first grep missed it; do not re-report | corrected during review |

Fixes for C1–C5 are in `ops/patches/next-build-hardening-2026-11-10.patch` (**4 hunks in 2 files, `git apply --check` OK, not compiled**).
They are **not applied**: the installed ASI is the pin and its tree stamp must stay `clean`. Applying them = new commit = new pin = re-run of the
solo gate. C6/C7 are protocol decisions, not patches.

## 4. What the solo logs actually prove (and the process around them)

- `phase1_log_7176.txt` — pin `297c862`, in-world 109.5 min, 220 heartbeats, worst gap 30.0 s, 658 `[Health]` lines with
  `rejects=protoMismatch=sizeMismatch=stale=0`, tx 392,287 pkt / rx 0, 1,314 populated scope windows, `unknown=0`, `hostile` takes 83
  distinct values (max 102 of 1,122), no crash marker, no WER event within 5 min of the log end. **Gate verdict: PASS (11/0 + 1 NOTE).**
- The build writes **no shutdown marker** (the 2026-11-09 "clean quit" log also ends mid-stream), so a missing exit line is **not** evidence
  of a crash. My first instinct (and the first draft of the gate) was to treat it as one; checking the older clean log disproved it.
- The first heartbeat gap (53 s) is the load screen (`entSync=-1` pre-world). The gate counts in-world beats only.
- **Not proven by any solo log:** hostility argument order (`HO-4` is half-answered: the predicate discriminates; a provoked fight is still needed),
  anything involving `rx>0` on a real peer, anything involving a second machine.
