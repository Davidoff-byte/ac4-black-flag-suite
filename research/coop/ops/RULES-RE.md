# RE rules — hard-won, non-negotiable

These exist because **every one of them was learned by getting it wrong**. Three "impossible" verdicts in this
project were false, and a fourth nearly changed a design, because the *method* did not fit the question. A
negative produced badly is indistinguishable from confidence.

## 1. IDA is the oracle. Indexes and trees are hints.

`ops/.gamedb/index.sqlite` has `functions.file_id` and `edges.src_id`/`dst_id` **all NULL**. Every graph query
against it silently returns empty — and empty was read as "no caller". `ops/evidence/boarding-trigger.md`
concluded "not forceable, no caller" from that: the caller was never actually queried.

- **Authoritative:** `xrefs_to`, `xrefs_to_field`, `get_bytes`, `disasm`, `decompile` against the opened `.i64`.
- **Hint only:** `ac4-decomp/<VA>.c` (missing whole bands, generated once), `class-info-map.tsv`, name filters,
  any `.sqlite` index.
- **Never** conclude absence from a tool that can fail silently. If a query returns empty, first prove the
  query *can* return non-empty — the corpus already proves `xrefs_to` can reach a function that lives in an
  address band with no function definitions (`0x109B500`).

## 2. "Not a function" is not "no function"

`lookup_funcs` returning `Not a function`, or `decompile` failing, means **the idb has no boundary**, not that
the code is absent. Undefined regions were `0x105xxxx–0x134xxxx` (the whole naval band) and `0x12xxxxx`.

Before any absence claim in such a band:
1. read bytes backwards for a prologue — `55 8B EC`, or the aligned-frame form `53 8B DC 83 EC …`;
2. `define_func` at that address;
3. retry `decompile`.

An error address **inside** the target range (e.g. `Failed at 0x106AA41` when the function starts at
`0x106AA30`) is a frame/stack mismatch that `define_func` fixes — it is not a wall. This exact mistake left
the ship property-bag owner "unproven" for a day.

## 3. Enumerate the encoding families, or say which you skipped

A sweep for `mov [reg+disp32], …` misses `lea reg,[reg+disp]` followed by a displacement-free
`inc [reg]` / `add [reg], n`. That gap is why "the naval list has exactly one increment of `+0x3EE`" was
unsafe — and that claim is what the entire ghost-proxy design rests on.

For any *"exactly one writer / one increment"* claim, list which of these you covered:

```
mov   [reg+disp32], …      movzx/movsx from [reg+disp32]
lea   reg,[reg+disp32]     + inc/dec/add/sub [reg]
add/sub/xchg  [reg+disp32]  push/pop of the count
```

Report the families covered **and** the ones not covered. "One writer" without that list is `[UNPROVEN]`.

## 4. Always search both binaries

`AC4BFSP.exe` (single-player, 43 MB) and **`AC4BFMP.exe` (multiplayer, 28.9 MB)** ship side by side, same
engine family. The MP build must contain the subsystems the SP build was repeatedly declared to lack:
**player slots, spawn-from-archetype, and state replication** — precisely what a co-op mod needs.

- Every absence claim must state **which binary it covers**.
- A claim about *the engine* requires both.
- Start any "the engine cannot spawn X / has no player N" question in `AC4BFMP.exe`, because that is where
  such code must exist if it exists at all.

Copy the exe out of the install before opening it in IDA — IDA writes side files and the install is read-only
by policy. Current pin: `AC4BFSP.exe` sha256 `bc11ad79…ab5150`.

## 5. Name filters are not evidence

Named-function coverage is low on every binary in this project, and **the counts are per-binary — never carry one
across**. Measured: Prototype `prototypeenginef.dll` 6,109 of 133,759 named; AC4 `AC4BFSP.exe` 131,573 functions
after band definition (2026-11-10), named count not yet measured. A grep for a symbol proves a *name* is absent,
nothing more. Use the decomp tree to find a lead, then confirm every claim in the idb. String searches are
**case-sensitive** in the tools used here: `claw` = 0 hits, `[Cc]law` = 11.

> This rule carried the **Prototype** numbers while describing AC4 for a day. A rule about "never mix methods"
> had a cross-binary statistic inside it. That is the exact failure it warns about, and it is left here rather
> than quietly corrected: when a number matters, write down which binary measured it.

## 6. Every negative carries its method

A negative is a first-class result and must be recorded like one:

```
CLAIM: <the absence>
METHOD: <tool + exact query>
COVERED: <encoding families / address bands defined / binaries searched>
NAMES: <n of 133,761 named — if the claim rests on a name or xref>
VERDICT: NEGATIVE | UNPROVEN
```

A negative missing any of those fields is **UNPROVEN**, not **NEGATIVE**, and may not be cited as a reason to
stop. In the 2026-11-10 audit, **0 of 12 negatives were method-solid** and 3 were outright defective.

## 7. Re-test a negative before building on it

Re-read the **block**, not the verdict. Three were wrong for exactly this reason:

| verdict | what it actually tested |
|---|---|
| "no spawn — no stored pointer to `CharacterActor`'s class-info" | a *pointer* search, when the descriptor (`0x027544F8`; `0x275450C` was the class-id field, rule 11) was enumerable all along |
| "pose indices unstable" | stability **across** archetypes, when the case needed is **within** one |
| "damage source unmappable" | IDA **without** `define_func` in that band |

If a negative gates a design decision, an hour of re-test is cheaper than the wrong architecture.

## 8. Prefer differential over static for field identification

The hull field (`GcLShip+0xD0`) was found by diffing live memory, not by reading code. Static analysis tells
you what *can* change a field; a diff tells you what *does*. With a working single-machine run, a two-state
memory snapshot is the cheapest strong evidence available — use it before a fourth decompile.

## 9. A spec is not a result, and a name is not a meaning

Restated because both bit us: `PlayerState` was specified as growing to 592 and is 576 (fields absorb the
padding — the compiler said so); and `[Net] stats … ent` counts **records**, not packets, so renaming it
`pkts=` would have created a new contradiction beside the adjacent `tx=… pkt`.

---

## Checklist to paste into any RE dispatch

```
- [ ] idb_open, database=<sid> on every call, idb_close at the end
- [ ] state which binary (SP / MP) and its sha256
- [ ] if lookup_funcs says "Not a function": prologue scan -> define_func -> retry
- [ ] for absence: list encoding families covered, bands now defined, binaries searched
- [ ] quote the instruction, not the decompiler's annotation, for any ABI claim
- [ ] a negative goes in as UNPROVEN unless METHOD/COVERED/NAMES are all filled
```

## 10. The IDA MCP tools truncate silently, and `xref_count` is capped by your limit

Measured 2026-11-10 while defining the AC4 bands:

- `find_bytes` with `limit=10000` **silently returns 10 matches**. Reliable operating point: `limit<=1000`.
- `entity_query` truncates by output size; `count<=500` is the only non-truncating page size.
- `xrefs_to.xref_count` is **capped at `limit`** - proved on `sub_A094D0`: 1 at limit 1, 1000 at limit 1000.
  So a count of "1" may mean "I asked for 1".
- `lookup_funcs` truncates large batches.

Never read a batch result as complete. Page it, and state the page size. A "not found" produced by a truncated
batch is the same failure as the gamedb NULL edges: the tool answered a different question than the one asked.

## 11. Query what you already extracted, before commissioning RE or writing a negative

**The cheapest RE is the RE we already did.** This project produced a 5,627-row named class table
(`ops/evidence/class-info-map.tsv`), a 113-row evidence index, a 128k-file decomp tree and a units file — and
then reached three separate conclusions ("no character factory", "no manager/spawner", "no population system")
by searching the binary for a *shape*, without once querying those artifacts for the *concept*.

The worst instance: `ops/evidence/enemy-spawn-parity.md` **already contained a row for `Spawner`**
(vtable `0x01E609E8`, descriptor `0x0278DE00`) while a later note concluded no spawner existed. The data was
written down and never re-read.

Run this before writing "not found", and before dispatching a job:

```
py -3.14 ops/tools/known.py Spawner
py -3.14 ops/tools/known.py population --decomp
```

It searches the class map (name -> vtable/descriptor/id/size), the evidence index, every evidence file
(hit counts + first matching line), and `decomp/units.json`. `--decomp` greps the decompiled bodies (slow).

What this catches, concretely, in this project: `Spawner`, `AbstractSceneSpawner`, `SceneSpawner`,
`SpawnerComponent`, `AbstractSceneSpawnerSource`, `SceneSpawningSource`, `SceneActorSource(List)`,
`SpawnPositionParams`, `SpawnPositionBlobParams`, `SpawnShipVehicleParams`, `SpawnedTargetEntity`,
`ActionUnspawn`, and the `RegionCellData` / `WorldPortalManager` streaming family — **all present in the class
map the whole time**, all previously reported as absent.

The general rule: an extracted artifact is a *searchable index of the subject*, not a lookup table for names
you already have. If a negative conclusion was reached without querying it, the conclusion is `[UNPROVEN]`
(rule 6) no matter how careful the binary search was.

**The fourth instance (2026-11-10).** `SPAWN-RETHINK.md` §15 (repo root) recorded "**The spawn is possible and
now implemented**" with a live in-game verification (2026-10-11, `dist/spawnbody-v1/EVIDENCE-two-edwards.png`:
`rc=0 entity=… added=1` → a second rendered Edward), while `ops/STATUS-TRUTH.md` rows 2/10/11 later asserted
spawn was impossible. The document recording the resolution sat at the repo **root**, never in any index: the
`ops/` documents cross-reference each other, but root-level field notes were never searched — `known.py` walked
only `ops/evidence`. **Fixed**: `known.py` now also searches `ROOT.glob("*.md")`, so
`py -3.14 ops/tools/known.py spawn` returns `SPAWN-RETHINK.md` alongside the `ops/` hits. The asymmetry was
structural: an index of *extracted artifacts* is only as complete as the globs that feed it.

**The fifth instance (2026-11-10, and the sharpest one).** While correcting the spawn verdict, the orchestrator
session quoted an address from memory of an older note — "`CharacterActor` descriptor `0x0275450C` appears **0
times** as a dword, therefore descriptors must be resolved at runtime" — and used it as the argument that
reopened the spawn question. `0x0275450C` is `0x027544F8 + 0x14`, the **class-id field**. Measured against the
45,056,040-byte image:

```
0x027544F8  (class-info-map.tsv's CharacterActor descriptor)  -> 1 occurrence
0x0275450C  (the value quoted)                                -> 0 occurrences
0x02744B30  (the real factory descriptor arg, off_27433D0)     -> 1 occurrence
```

The correct address had been in `class-info-map.tsv` the whole time — the table this rule was written for —
and the wrong one came from prose in another file. Two lessons, both new:

1. **Prefer the machine-generated table over prose for any address.** A hand-written note is a snapshot of
   someone's reasoning; the class map is a dump. When they disagree, the map wins until re-verified.
2. **A "0 occurrences" result is a claim about a specific byte pattern, and it is worthless without the
   pattern written next to it.** State the bytes (`F8 44 75 02`), not the address in hex alone: the address in
   dec is ambiguous by ±displacement, the bytes are not.

This instance is recorded rather than quietly fixed because it happened in the same session that wrote rule
11 — the rule is not a vaccine, it is a checklist that has to be executed.

## 12. Static first. A live run is the last resort.

A game session is the scarcest resource here: it needs the owner, a build, a deployment and luck. Static work costs
only time and can be repeated. So the order is fixed: decompile and read bytes first, live second.

- Static means: the IDB (decompile, disasm, get_bytes, xrefs_to, ind_bytes), the exe's own bytes, the
  receipts, and known.py. A run means the game.
- **Do not open a live session to find out something the IDB can tell you.** Trace the dispatch, the writer, the
  guard condition, the class lookup. Only when static leaves a genuine fork do you run.
- When static genuinely cannot answer, say which fact is runtime-only (a resolved id, a flag's value at the moment
  of the hit, a component's presence on a live object) and let the run test **that** fact.
- A run scheduled from static work carries a PASS/FAIL written down before it starts, plus the control that proves
  the instrument moves. A run without both is fishing.
- Static can also *retire* a run: if the trace shows the branch is unreachable for the object in question, that is a
  result, and better than a PASS/FAIL on something that never happened.
- **Every static result gets written down**, including dead ends and negative finds: address or byte pattern,
  what was read, and the verdict with its tag ([DECOMP], [BINARY], [UNVERIFIED]). A trace that lives only in
  a transcript is a trace the next session pays for again.

## 13. Any hash or CRC gets resolved with the AC4Tweaker dictionary before it is called unknown.

The engine keys component/service classes, property ids, bone names and material params by crc32(name)
(proven: crc32("CSrvNPCHealth") == 1475276487, the literal in sub_1371140). The mod prints these ids
constantly (BindDiag, ShipDump, health tables), and the IDB is full of them. An unresolved id is a dead end
only if the dictionary has been asked.

- Resolve with py -3.14 ops/tools/known.py <hash> (--limit, --json, --decomp). It searches the AC4Tweaker
  dictionary (820,037 crc32 -> name entries), the class map, the evidence index and every evidence file.
- Cross-check with py -3.14 tools/crc_names.py <hash> (enemy repo), which hashes the printable strings inside the
  pinned exe itself. Trust a crc_names hit only when exactly one string produces the value.
- **On disagreement the class-info name pointer wins.** The Tweaker bundle has real collisions (~78 pairs, e.g.
   xE503E276), so a dictionary hit is evidence of a name, never proof of which object an address is.
- A name is still only a lead (rule 5). Use it to pick the block to read, then prove the behaviour by decompile and,
  where it matters, a live probe.
- The bundle is kept outside the repo at D:\AC4-RE\ac4tweaker\ (not committed). If the path is missing, say so
  rather than reporting the id as unknown. Source of truth for how it was verified:
  ops/evidence/ac4tweaker-bundle-2026-11-16.md.
- It is a **namer, not a function namer** (41 named functions in it). Do not cite it for control flow.

### 10a. `find_bytes` wildcards return zero silently (added 2026-11-20)

Measured by the helm-field sweep: a pattern containing a wildcard returns **0 hits**, not an error, in
this MCP build.

```
find_bytes "88 8? 99 03 00 00"  -> 0        <- wildcard
find_bytes "88 8F 99 03 00 00"  -> 0x876140 <- literal, same site
```

A zero from a wildcard pattern is a property of the tool, not of the binary. Two consequences:

- **Never write a negative on a wildcard pattern.** Expand the alternatives and search each literal, or
  say the family was skipped (rule 3).
- Any sweep that used `?` must be re-run literally before its result is quoted. The helm job avoided the
  trap by expanding its ModRM variants; that is the pattern to copy.

Same class as the other MCP truncations in rule 10: the tool answers a narrower question than the one
asked, and the answer looks like "no".

### 10b. MCP `find(type:"code_ref")` returns 0 for everything (added 2026-11-21)

Measured during the classes-vs-instances sweep: `find(type:"code_ref")` returned **0 results for every target,
including known-good positive controls**. The zero is the tool, not the binary. Use `xrefs_to` instead, and
always run a positive control before trusting a zero from any MCP search type.

Same family as rule 10/10a: the tool answers a narrower question than the one asked, and the answer looks
like "no".
