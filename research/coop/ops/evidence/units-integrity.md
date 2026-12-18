# units.json integrity audit — sizes vs extraction headers

Date: 2026-11-08
Scope: `decomp/units.json` (47 units), `decomp/candidates/*.cpp` extraction headers,
`decomp/receipts/*.json`, `tools/spine_gate.py`, `tools/decomp.py`.
Game not launched; no build performed; `src/` untouched.

## 1. The 00527BA0 correction

Trigger claim (from `enemy-spawn-parity.md`): unit `00527BA0` is named
`EntityBuilderInstantiate` with **size 464**, described as an entity builder.

What the bytes actually say, quoted from `decomp/candidates/00527BA0.cpp` as found:

```
// 0x527BA0  sub_527BA0  size=117
int __thiscall sub_527BA0(void *this, _DWORD *a2)
```

and from `decomp/receipts/00527BA0.json` as found:

```
"size": 117,
"name": "EntityBuilderInstantiate",
```

**The size part of the claim is false, and it was already false in the file.** `units.json`
recorded `"size": 117` for 00527BA0 before any edit here; 117 equals the extraction header
and equals the byte range the receipt's `original_sha` covers. **464 is the recorded size of a
different unit, `00504F60 / AddComponent`**, and IDA confirms that one exactly: `sub_504F60`
size `0x1d0` = 464. The most economical explanation is that the 464 was read from the
neighbouring record. Reported as found rather than "corrected", because there was nothing to
correct.

The **name** part of the claim was true. The body (117 bytes, `__thiscall`, `(this, out*)`):

1. `sub_A2D5A0(0, 1)` — enter a guard;
2. `(*(this + 12))(this, 0, 0)` — vtbl slot 3, result is the value of interest;
3. `sub_A2F320()` — matching leave;
4. `*out = node`, `node[20] |= 4`, `|= 8`, `|= 0x800000`; `node[21]` read and written back
   unchanged (bitfield read-modify-write);
5. `node[23] ? *(float *)(node[23] + 1832) : 1.0f`, squared, passed to `sub_522610(node, 0, .)`;
6. returns that call's result.

There is no allocation, no class name and no builder call anywhere in it: the old name asserted
behaviour the body does not show. Renamed to **`ListNodeAcquireAndTag`** — role-based, no claim
about engine intent. The residual semantics (`sub_A2D5A0`, `sub_522610`) stay **unverified**;
the comment above the function says so rather than inventing a purpose.

Record updated in `units.json` and `receipts/00527BA0.json` (re-submitted through
`tools/decomp.py submit`, so the receipt re-derived: `size 117`, `original_sha` unchanged
`c18be6f2…` — the same 117 bytes — `candidate_src_sha` `26d2fb32…`, verdict
`UNVERIFIED-EVIDENCE` probe arm). The record was not deleted.

## 2. Size audit, every unit

Mechanical comparison of `units.json` `size` against the `size=` in each candidate's extraction
header. `NR` = no candidate file, so no header to compare (counted, never failed).

| unit | name as recorded | recorded size | extraction header | result |
|---|---|---|---|---|
| `00503330` | ShipEntityCtor | 322 | - | no candidate |
| `00504F60` | AddComponent | 464 | - | no candidate |
| `005200C0` | GetComponentByType | 51 | - | no candidate |
| `00527BA0` | ListNodeAcquireAndTag | 117 | 117 | match |
| `00528200` | SetGlobalMatrixInternal | 139 | 139 | match |
| `0054EC00` | IsCivilianPredicate | 31 | 31 | match |
| `005FAC00` | BuildEntityWithSelector | 94 | 94 | match |
| `005FD520` | RowSelectorFactoryStage2 | 59 | 59 | match |
| `005FD730` | CrowdSpawnSlot39 | 95 | 95 | match |
| `00636480` | StateBitfieldSetter | 421 | 421 | match |
| `00657BE0` | FrameObserverPhase1 | 47 | 47 | match |
| `006608A0` | StrongHandleRegister | 246 | 246 | match |
| `006609A0` | StrongHandleUnregister | 173 | 173 | match |
| `0066F630` | ObserverListInsert | 246 | 246 | match |
| `00679220` | ActionGate | 84 | 84 | match |
| `00679750` | ActionNodeUpdateA | 303 | 303 | match |
| `00681980` | ActionNodeUpdateB | 693 | 693 | match |
| `006F5F70` | GetEntityAI | 29 | 29 | match |
| `0070E810` | WorldGetPlayer | 14 | 14 | match |
| `0070E860` | WorldAddEntity | 27 | 27 | match |
| `00733FB0` | NullReturnSubject | 50 | 50 | match |
| `0073B4B0` | IsSoldierPredicate | 31 | 31 | match |
| `00744CF0` | GetUnusedPadID | 192 | 192 | match |
| `0079B8D0` | SpawningRequestSpawn | 74 | 74 | match |
| `009F0B50` | GetObjectID | 16 | 16 | match |
| `00A0BDE0` | HandleManagerFindOrCreate | 108 | 108 | match |
| `00A1D0D0` | ComponentClassId | 11 | 11 | match |
| `00A1F160` | ObjectRegistryLookupOwner | 181 | - | no candidate |
| `00C4F2A0` | HavokBodyCtorFromCinfo | 759 | - | no candidate |
| `00FB3220` | SubAtVA_00FB3220 | 338 | - | no candidate |
| `01038330` | ComponentTargetFromEntity | 338 | - | no candidate |
| `0106ABF0` | DominoSpawnOp | 142 | 142 | match |
| `01082810` | SpawnRequestAlloc | 155 | - | no candidate |
| `010EF8C0` | GetComponentByCrc1588608236 | 72 | 72 | match |
| `0133A4C0` | ResolveFaction | 125 | 125 | match |
| `0133F550` | IsAliveByCrcService | 70 | 70 | match |
| `0133F630` | DamageGate | 297 | - | no candidate |
| `01371140` | GetService_CSrvNPCHealth | 80 | 80 | match |
| `01406C70` | ActionRoleNames | 457 | 457 | match |
| `017106C0` | DamageFilter | 104 | 104 | match |
| `017114C0` | EnemyOf | 64 | 64 | match |
| `01711500` | AllyOrSame | 68 | 68 | match |
| `01719FF0` | IsEnemyOfOwner | 72 | 72 | match |
| `0171A040` | IsAllyOfOwner | 76 | 76 | match |
| `018B9EA0` | DamageAmountCompute | 56 | 56 | match |
| `019FB4C0` | SetLife | 50 | 50 | match |
| `01A90920` | DeathStateMachineTick | 123 | 123 | match |

47 units, **0 mismatched**, 9 with no candidate.

**Result: 0 size mismatches among every unit that has an extraction header.** The size field is
not, on this evidence, a source of error anywhere else — the single defect found is a *name*
defect, in one unit.

### Units with no candidate (9)

These units have no candidate file, so rule 4 reports them as `no candidate to check` rather
than as failures. The list is generated from the index:

`00503330`, `00504F60`, `005200C0`, `00A1F160`, `00C4F2A0`, `00FB3220`, `01038330`, `01082810`, `0133F630` (9 units)

Three of the headerless units were verified directly in IDA (live session, `lookup_funcs`):

| unit | recorded | IDA `lookup_funcs` | verdict |
|---|---|---|---|
| 00504F60 | 464 | `sub_504F60`, `0x1d0` = 464 | match |
| 005200C0 | 51 | `sub_5200C0`, `0x33` = 51 | match |
| 0133F630 | 297 | `sub_133F630`, `0x129` = 297 | match |

### Sample check — the three largest

| unit | recorded | IDA result | reading |
|---|---|---|---|
| 00C4F2A0 `HavokBodyCtorFromCinfo` | 759 | query resolves to `sub_C4DE20`, `0x628b` (25227 B), range 0xC4DE20–0xC540AB | **suspect**: 0xC4F2A0 sits *inside* that function; the IDB defines no function starting there, so "759 bytes at 0xC4F2A0" is unconfirmed |
| 00681980 `ActionNodeUpdateB` | 693 | `Not a function` | unconfirmed: this IDB has no boundary at that address |
| 01406C70 `ActionRoleNames` | 457 | `Not a function` | unconfirmed: same |

None of these three is *contradicted* by a size, but none is confirmed either: the available IDB
(459095b5) does not define function boundaries at those addresses, and the second session
(5e308542) dropped (`Session not found`) before it could be cross-checked. Sizes in the header
therefore come from whatever run produced the extraction and cannot be re-derived right now.
Treat 00C4F2A0 as **open**: a unit that is actually a slice of a 25 KB function would make its
759-byte "evidence" range a slice too, and any hook reasoned about from it suspect.

## 3. Gate rule 4 — implemented, with a false-positive check

Rule: **a unit's recorded size must equal the size in its candidate's extraction header.** Code
is `CAND_HEAD_RE` + `check_sizes()` in `tools/spine_gate.py`; it feeds `ok`, the `--json` report
(`size_checked`, `size_mismatches`, `size_unchecked`, `size_detail`) and the human output.

False-positive analysis, done by running it rather than by argument:

- clean tree: `38 checked, 0 mismatched, 9 no candidate` → **VERDICT: OK**, exit 0. No false positives.
- deliberate corruption (`005FD520` 59 → 60 in `units.json`): `SIZE MISMATCH 005FD520
  units.json says 60, extraction header says 59` → **VERDICT: FAIL**, exit 1. Rule has teeth.
  Restored immediately; gate green again.

Why units without candidates are *skipped* rather than failed: there is no second number to
compare, and the pinned IDB is no help there — it defines no function boundary at 00A1F160, and
00C4F2A0 resolves into the interior of `sub_C4DE20`. A rule that failed on "no header" would have
produced 9 false positives on today's tree. The rule therefore only compares two numbers that
both exist.

Not covered by the rule, and not claimed: that the header's own size is *correct* (it is the
extraction run's word), and that a name matches its body. Name-vs-body needs a reader per unit;
this audit did that for one unit and sampled three.

## 4. Incident while doing this — evidence file found empty

`decomp/evidence/00527BA0.txt` was **0 bytes** in the working tree (git reported it modified
against a 879-byte HEAD blob) while `receipts/00527BA0.json` carried `evidence_sha 7b40b7…`.
Restored with `git checkout --`; the restored file is 879 bytes, sha256
`7b40b719011186f320fed460d9cea948156787c9cf25556ae37af421423cc365`, which reproduces the
receipt exactly, and `decomp.py check` then reports `ok 00527BA0` (44 receipts, 0 failing).

Root cause **not established**. What is known from reading the tools: `decomp.py submit` records
the evidence hash and then writes a copy under `ROOT/evidence/`, while the tracked evidence lives
in `decomp/evidence/`, and `check` resolves evidence under `ROOT/evidence/`. That split looks
wrong, but it is **not confirmed as the cause** — the other 43 receipts do resolve and pass, so
either the paths coincide in a way the source print did not reveal or another process was writing.
Flagged for follow-up rather than fixed: changing evidence paths mid-audit would invalidate 44
receipts. A zero-byte evidence file should also be refused on submit — an empty file hashed into
a receipt silently records nothing.

Also worth recording: `spine_gate.py` was replaced under this task by a concurrent seat
(commit `472ef95`, the `base()+0xRVA` rules). The first integration of rule 4 was lost with the
old file and re-applied to the new one; the run above is on the new file. Parallel edits to this
gate are not merge-safe.

## 5. Recommendation

1. Keep rule 4 as implemented. It is mechanical, compares two numbers that both exist, and has
   been shown to fail on a one-byte size lie while staying green on the real tree.
2. Add a candidate for `00504F60`, `005200C0`, `00A1F160`, `00C4F2A0`, `0133F630` (and the other
   headerless units) so rule 4 covers them; until then they are counted, not checked.
3. Resolve 00C4F2A0 against an IDB that actually defines its boundary. If it is a slice of
   `sub_C4DE20`, its receipt is over a slice and every claim resting on it needs re-reading.
4. Do not trust a unit *name* as evidence of behaviour. The 00527BA0 defect was a name, and rule
   4 would never have caught it. Names should state what the body does, or say `SubAt<addr>`.
5. Fix the evidence-path split in `decomp.py` (submit vs check) and add a zero-byte check: an
   evidence file of length 0 hashed into a receipt is a silent loss of the thing it names.
