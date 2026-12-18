# Handoff / compact protocol

Why: this project lost a session re-deriving things it had already written down (HANDOFF-2026-11-10 §1; five instances in RULES-RE 11).
The cause was never memory; it was that **state lived in prose**. The protocol moves state into files a machine can check.

## 1. The five state files (and nothing else is state)

| file | what | who writes | machine check |
|---|---|---|---|
| `ops/PIN.json` | which build is current (commit, ASI sha, exe sha, proto) | a human/agent, only with a new `dist/builds/PIN-*.asi` | `handoff.py lint`, `solo_gate.py` J1/P2/P3 |
| `ops/OPEN.md` | every open item, one row, with a `closes when` that is a file | anyone | `handoff.py snapshot` prints non-DONE rows |
| `ops/evidence/**` | findings, each with METHOD / COVERED / NAMES (RULES-RE 6) | whoever did the work | `known.py` indexes it |
| `ops/evidence/RUN-*/gate-*.json` | gate receipts: log sha256 + pin + per-check verdict | `solo_gate.py judge` | the receipt *is* the check |
| `ops/SNAPSHOT.md` | **generated**: git heads, pin, installed hashes, newest logs, receipts, lint, open rows | `handoff.py snapshot` | never hand-edited |

Everything else (`STATUS-TRUTH`, `PLAN-*`, `HANDOFF-*`, root `*.md`) is **prose**: useful, dated, and subordinate to the above.

Trust order when two sources disagree: **receipt > `class-info-map.tsv` / machine dump > evidence file with METHOD > STATUS-TRUTH > any other prose.**

## 2. Session start (do these, in this order, before touching anything)

```
py -3.14 ops/tools/handoff.py snapshot     # regenerate ops/SNAPSHOT.md, read it
py -3.14 ops/tools/handoff.py lint         # must be 0 errors; if not, fix the doc BEFORE doing new work
py -3.14 ops/tools/solo_gate.py preflight  # is this machine in the state the pin says?
py -3.14 ops/tools/known.py <term>         # before ANY binary search or "not found" (RULES-RE 11)
```

## 3. Before a run (solo or peer)

1. `preflight` must be PASS (UNPROVEN on P11 = back up saves first). Mode `silent` for solo, `peer` for synthetic peer / two machines.
2. Write the **experiment contract** (§4) into `OPEN.md` or the evidence file *before* launching. No contract → not an experiment.
3. Launch. Do not edit the ini mid-run (keys are read at start; editing proves nothing).

## 4. Experiment contract (template; the glide fix as the worked example)

```
HYPOTHESIS : Entity::addVisual(0x528300) on the built body performs M1-M4; M5 tick then animates it.
PIN        : PIN.json commit + a flag key (default 0) that enables it. Without a flag there is no negative control.
PRE-STATED LOG LINES (regex, added to the build before the run):
  G-GLIDE-1  [Skel] ghost skel=<ptr> +0x20=<nonzero> +0x124=<nonzero> +0x128=<nonzero> +0x134=<nonzero>     (M1-M4 happened)
  G-GLIDE-2  [Skel] player skel=...   same fields, same shape                                              (positive control)
  G-GLIDE-3  memdiff.py watch --addr <ghostSkel+0x134> : >=1 changed word over 1 s                          (rig live)
  G-GLIDE-4  same watch with the flag OFF : 0 changed words                                                  (negative control)
PASS       : G1 & G3 & not G4-changed. G2 absent => INCONCLUSIVE, not PASS.
ON FAIL    : record as NEGATIVE with METHOD/COVERED/NAMES or UNPROVEN; never "impossible".
```

A gate that cannot return FAIL is not a gate; `solo_gate.py selftest` (12 negative controls) is what shows the existing gate can.

## 5. During work

- A claim enters a doc only with a pointer to a receipt, a log line, or an evidence file. Quote the bytes, not just the hex (RULES-RE 11.2).
- Absence claims carry METHOD/COVERED/NAMES or are UNPROVEN. SILENT is not PASS and not FAIL: it is UNPROVEN.
- Counts are per-binary. Write the binary and sha beside every number.
- If you change what is current, change `PIN.json` first, then run `lint` — it lists every doc that still names the old one.

## 6. Splitting a large review (e.g. O14, `phase1.cpp` 10.5 kL)

Split by line range into pieces of ≤1,500 lines; each piece produces rows `file:range | read-in-full yes/no | findings | method`.
A piece is DONE only when the review file lists every function in the range. Two pieces never edit the same file. The merging
session reads the rows, not the transcripts.

## 7. Compaction (when the context is getting long)

```
py -3.14 ops/tools/handoff.py compact      # prints the <=60-line block: facts + lint + receipts + open rows + read order
```

Paste that block as the first message of the new context. It is generated, so it cannot contain a remembered-wrong number.
Also leave exactly one sentence in `OPEN.md`'s notes for anything that is *in flight* (RUNNING) — what was started, where its output goes.

## 8. Before ending a session

1. `handoff.py lint` = 0 errors, or each error has an OPEN row.
2. Every receipt produced is under `ops/evidence/RUN-*`.
3. `handoff.py snapshot`. Commit message names the receipts, not the intentions.
4. Never edit `ref/AC4Coop/src` without a new pin: a source edit with an unchanged `PIN.json` is exactly how docs and binary drift.

## 9. Gate catalogue (current)

| gate | tool | passes when | notes |
|---|---|---|---|
| preflight P1–P11 | `solo_gate.py preflight` | exe/ASI hashes == pin; exactly one live `.asi`; no debug keys; ini == template except PeerIP; PeerIP policy per mode; symmetric ports; no game running; saves <24 h | silent mode requires non-loopback PeerIP |
| judge J1–J11 | `solo_gate.py judge LOG` | build stamp == pin; proto 11; config as intended; in-world heartbeat gap ≤45 s; no reject/mismatch counters; tx>0 and rx==0 (silent) / rx>0 (peer); scope invariants + discriminating `hostile`; no crash text; no WER event; codec self-test PASS | exit 0 PASS, 1 FAIL, 3 INCONCLUSIVE |
| M0–M5 | `ops/GATES.md`, `gate.py` | as written | M1 and up need two machines |
