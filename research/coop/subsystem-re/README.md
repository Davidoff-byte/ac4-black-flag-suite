# AC4BFSP subsystem RE fleet

One dedicated agent per subsystem named in [`../CODE-MAP.md`](../CODE-MAP.md). Each agent owns one
bucket of the vtable class registry, reverse-engineers it thoroughly (names every class, every vtable
slot function, every field it can prove), and journals the result in its own file.

Built from the **only** authoritative source we have for the subsystem split:

- `bf-coop/logs/ai/vt_class_map.txt` -- 3,246 vtables -> 2,380 named classes (866 unresolved `name=?`).
- Classification rules: **verbatim** from `bf-coop/tools/classify_subsystems.py` (copied into
  `tools/gen_fleet.py`, not re-invented).

## Scope: 27 buckets, 6,342 classes

`tools/records.py` enumerates **6,342 class records** straight from the exe (every one crc32-validated) and
writes `data/id_names.tsv`. The vtable registry names **2,272** of them, so the fleet's buckets cover the
*named-vtable* layer -- about **36%** of the class universe. The remaining **4,070** record-only classes
(Mission 200, Fight 191, Animal 119, Naval 115, Map 100, ...) have no vtable in the registry and are not
assigned to any bucket yet.

> **Honest caveat.** The registry gives class *names and vtable addresses*; it does not give slot
> contents. Nothing in this folder is a finding -- every `journal/*.md` starts as an empty,
> machine-generated queue plus a claim table. Findings only exist once an agent has read the code
> and anchored the claim to a `FUN_` address. Empty journal = nothing verified yet.

## Layout

```
bf-coop/subsystem-re/
  SUBSYSTEMS.json          machine-readable registry: per subsystem classes[], vtables{}, paths
  JOURNAL-INDEX.md         the fleet tracker (status column synced from the journals)
  README.md                this file
  journal/<nn>-<slug>.md   ONE journal per subsystem - the deliverable
  data/<slug>.classes.txt  full class list for that bucket
  data/<slug>.vtables.tsv  vtable, classid, class name, string offset/value
  tools/gen_fleet.py       regenerates everything above from the registry + classifier rules
  tools/vt.py              STATIC vtable reader (exe from disk -> slots -> gamedb signatures)
  tools/re_subsystem.py    queue/status/claim/note helper, journal editor
.opencode/agents/ac4bf-<slug>.md   the 22 agents (mode: subagent)
```

## The fleet

| # | Agent | Subsystem | classes | vtables |
|---|---|---|--:|--:|
| 01 | `@ac4bf-action-anim` | Action/Anim | 180 | 180 |
| 02 | `@ac4bf-ui-hud` | UI/HUD | 138 | 138 |
| 03 | `@ac4bf-mission-domino` | Mission/Domino | 89 | 89 |
| 04 | `@ac4bf-gameplay-fsm` | Gameplay/FSM | 17 names | 89 |
| 05 | `@ac4bf-ai-navigation` | AI/Navigation | 55 | 55 |
| 06 | `@ac4bf-animation-skeleton` | Animation/Skeleton | 52 | 52 |
| 07 | `@ac4bf-naval` | Naval | 47 | 47 |
| 08 | `@ac4bf-graphics-render` | Graphics/Render | 29 | 29 |
| 09 | `@ac4bf-world` | World | 26 | 26 |
| 10 | `@ac4bf-ship` | Ship | 25 | 25 |
| 11 | `@ac4bf-audio` | Audio | 24 | 24 |
| 12 | `@ac4bf-crowd` | Crowd | 17 | 17 |
| 13 | `@ac4bf-entity` | Entity | 15 | 15 |
| 14 | `@ac4bf-behavior-ai` | Behavior/AI | 15 | 15 |
| 15 | `@ac4bf-fx-particles` | FX/Particles | 14 | 14 |
| 16 | `@ac4bf-human` | Human | 14 | 14 |
| 17 | `@ac4bf-physics-collision` | Physics/Collision | 9 | 9 |
| 18 | `@ac4bf-character` | Character | 9 | 9 |
| 19 | `@ac4bf-net-mp` | Net/MP | 8 | 8 |
| 20 | `@ac4bf-forge-streaming` | Forge/Streaming | 5 | 5 |
| 21 | `@ac4bf-other` | Other (catch-all) | 1,483 | 1,519 (866 unresolved) |
| 22 | `@ac4bf-component` | Component | 1 | 1 |

Two deliberate deviations from the `CODE-MAP.md` table, both flagged rather than hidden:

- **Gameplay/FSM** shows 89 in `CODE-MAP.md` but only **17 distinct class names** -- the rest are
  repeated `Statechart`/`StatechartState` names at different vtables (templates/instantiations). The
  agent is told to dump **all 89** vtables.
- **Component** is not a row in the `CODE-MAP.md` table, but the classifier emits it (`Component*`
  prefix) and it holds 1 class (`ComponentCondition`). Kept so no class falls outside the fleet.
- **Other** is not a subsystem -- it is the classifier's fallback. Its agent is a **triage** agent: the
  job is to split 1,483 classes into emergent clusters and say which existing agent should absorb each,
  not to study them one by one.

## Ground rules baked into every agent

Every generated agent prompt carries, verbatim, the project's rule: **no inferring, no guessing** --
a claim is either anchored to a decompiled `FUN_` (with file:line) or to a live probe, or it is
labelled `UNVERIFIED` and carries a "how to check" line. Claim rows are fixed-format:

| grade | meaning |
|---|---|
| `VERIFIED-DECOMP` | read in the binary; cite function + corpus line range |
| `VERIFIED-PROBE` | observed in a live run; cite probe + when |
| `UNVERIFIED` | hypothesis; must carry the check that would settle it |

Agents may only edit their **own** journal and their **own** data files (`bf-coop/subsystem-re/**`);
everything else is read-only by permission config. That keeps 22 parallel agents from fighting over
files.

## Where it stands (2026-10-27)

* 23 agents: the 22 classifier buckets + **Camera / Cinematic** (derived from the Other census).
* **248 classes journaled, 629 anchored claims** (see JOURNAL-INDEX.md, 
e_subsystem.py status).
* Buckets complete: Character, Net/MP, Forge/Streaming, FX/Particles, Physics/Collision, Component.
* Other triaged: 41 clusters (27 with >=15 classes) with a routing table in journal/21-other.md.
* Cross-bucket facts live in **ENGINE-FACTS.md** (creation model, vtable-length rules, corpus gaps,
  section/RVA layout, Entity<->AI handles, Havok workspace). Claims proven wrong live in **CORRECTIONS.md**.
* Per-bucket run history: **RUN-LOG.md**.

## Running the fleet

One subsystem:

```
Use @ac4bf-entity to work its queue for 20 classes and journal the findings.
```

Many at once -- they are independent (own journal, own data), so they parallelise:

```
Use @ac4bf-entity, @ac4bf-ship and @ac4bf-crowd in parallel, 15 classes each.
```

**Serial resource:** IDA (`ida` MCP) is a single shared session. Agents are told to prefer the
pre-built decompiled corpus (`gamedb.py`, read-only, parallel-safe) and only open IDA when the stored
decompile is missing/noisy, closing it afterwards. If several agents need IDA at once, run them in
sequence.

**Concurrency:** keep it at ~4 concurrent sessions. 22 at once exhausted the free-tier budget on
startup (see run log) and did not make the fleet faster.

**Suggested order** (modding value, cheapest first): Entity -> Ship -> Audio -> Crowd -> Human ->
Character -> Naval -> AI/Navigation -> Gameplay/FSM -> Mission/Domino -> Action/Anim -> the rest.
`@ac4bf-other` is a triage pass, best run last so it can route its clusters into the agents that by
then have real content.

## Checking on progress

```powershell
py "bf-coop\subsystem-re\tools\re_subsystem.py" status            # every subsystem: counts + status
py "bf-coop\subsystem-re\tools\re_subsystem.py" info ship         # scope, seed questions, progress
py "bf-coop\subsystem-re\tools\re_subsystem.py" queue ship 15     # next 15 unread classes
py "bf-coop\subsystem-re\tools\re_subsystem.py" fn 0x0052a4a0     # decompile any VA, with file:line
py "bf-coop\subsystem-re\tools\re_subsystem.py" sync              # refresh JOURNAL-INDEX.md statuses
```

`fn` exists because `gamedb.py func` matches names by substring only; `fn` takes an address straight
out of a vtable dump and prints the body from the corpus.

## Pilot

Subsystem 13 (Entity) has been run as a pilot to validate the whole loop: 3 of 15 classes read
(`Entity`, `EntityAIProcess`, `EntityActor`), claims `ENTITY-001..011` anchored to
`FUN_` addresses + corpus line ranges in
[`journal/13-entity.md`](journal/13-entity.md). That pilot exposed and fixed three tooling defects
(claim-table insert, `queue` vtable lookup, address->body resolution); everything above is the
post-fix state.

Status is read from each journal's `> **STATUS: ...**` line; per-class progress is read from
`### Class <Name>` blocks, so the tracker cannot drift from the journal.

## Tools

**`tools/vt.py`** -- static vtable reader. The existing `bf-coop/tools/vt_dump.py`, `vt_find.py` and
`vt_instances.py` all require a **live process PID** (`ReadProcessMemory`), and `vtable_dump.py` /
`vtable2.py` / `vtc.py` are hard-coded one-off scratch scripts for a single vtable. So `vt.py` was
written for this fleet: it parses `AC4BFSP.exe` from disk, walks a vtable until the first non-code
pointer, and resolves every slot through the gamedb index.

```powershell
py "bf-coop\subsystem-re\tools\vt.py" --class ShipHealthData
# vtable 0x026A855C  class=ShipHealthData  classid=4B426FC9  slots=36
#   [00] 0x01286C30  part_00143.c:4914-4925   void FUN_01286c30(byte param_1)  {
```

Exe path is `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe`
(45,056,040 bytes); override with `AC4BFSP_EXE`. A slot printed as `?:?-?` is not a function start in
the index (thunk/import) -- reported as-is, never guessed.

**Corpus/index** (`bf-coop/tools/gamedb.py`): `func`, `callers`, `callees`, `str` over
`C:\Users\Administrator\bf4_re\sp_src\` (271 .c files, 134,020 functions, 361,841 call edges).

**`tools/who.py`** -- owner/instantiator finder. `gamedb.py callers` is empty for vtable-dispatched
slots (there is no call edge for `[reg+0xNN]`), so this scans the corpus for the vtable symbol
(`&PTR_FUN_<addr>`) and names the enclosing function.

```powershell
py "bf-coop\subsystem-re\tools\who.py" --class Entity
# 0x01E4CE90 Entity -> part_00013.c:12216 FUN_00526d90 / part_00013.c:15193 FUN_0052a4a0
```

The second hit is the Entity ctor proven in the pilot, so the tool is checked against a known answer.
See [`RUN-LOG.md`](RUN-LOG.md) for the wave history.

**`tools/spotcheck.py`** -- the fleet's oracle. Samples `VERIFIED` claims and re-resolves their anchors
from scratch against the corpus: every `FUN_xxxxxxxx` must exist in the index, every `part_N.c:start-end`
must lie inside a real function (a whole-function or an inner call-site range), and any `+0xNN` named in
the claim should appear in the cited bodies (heuristic, reported as a warning). Claims are written by the
agents being audited, so this is deliberately not theirs to run or edit.

```powershell
py "bf-coop\subsystem-re\tools\spotcheck.py" --n 40        # sample 40 across all journals
py "bf-coop\subsystem-re\tools\spotcheck.py" --n 20 --slug ship
```
Last run: **0 hard failures in 40 sampled claims** (2026-10-27).


## Regenerating

```powershell
py "bf-coop\subsystem-re\tools\gen_fleet.py"           # seed anything missing, keep journals
py "bf-coop\subsystem-re\tools\gen_fleet.py" --force   # re-seed journals too (DESTROYS findings)
```

Regenerate agents/data after the registry changes (e.g. after `symbolize_vtables_v2.py` resolves more
`name=?` vtables). Journals are sticky by default so findings survive.
