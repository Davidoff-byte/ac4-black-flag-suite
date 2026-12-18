# Fleet run log

Chronological. Corrections flagged inline. Per-subsystem truth lives in the journals, not here.

## 2026-10-27 — fleet built, pilot, wave 1

**Built**: 22 agents (`.opencode/agents/ac4bf-<slug>.md`, one per subsystem in `CODE-MAP.md` + the
classifier's `Component` bucket), 22 seeded journals, registry (`SUBSYSTEMS.json`), tracker
(`JOURNAL-INDEX.md`), data files per bucket, and three tools: `vt.py` (static vtable reader), `who.py`
(owner/instantiator finder), `re_subsystem.py` (queue/claim/note/status/sync/reconcile/fn).

**Pilot** — `@ac4bf-entity`, 3 classes (`Entity`, `EntityAIProcess`, `EntityActor`): 11 claims. Exposed
3 tooling defects, all fixed: `claim` could not find the template table; `queue` mis-resolved vtables
(JSON dict bug); no address->body path existed (`fn` added).

**Wave 1** — all 22 dispatched concurrently, 6 classes each (whole bucket for Component 1, Physics 9,
Character 9, Net/MP 8, Forge 5; `Other` = triage only).

Result: **provider free-usage limit hit**; 21 of 22 child sessions terminated with
`Free usage limit reached`. Work already written to disk survived — this is why the journals are the
state and not the sessions.

Landed before the cutoff: **70 classes journaled, 155 claims** across 19 journals. Full-sentence pass:
`09-world` (6/26, 18 claims — the only session that reached its own `setstatus`).

Incomplete but real: action-anim 6, gameplay-fsm 6, naval 6, ship 6, mission-domino 5,
animation-skeleton 4, fx-particles 4, ui-hud 3, graphics-render 3, audio 3, human 3, forge-streaming 3,
physics-collision 3, entity 7, ai-navigation 1, component 1, crowd 0, behavior-ai 0, character 0,
net-mp 0, other 0.

**Correction**: several journals were left at `not started` because the session died before its
`setstatus` call, even though classes were journaled. Status is now derived from content
(`re_subsystem.py reconcile`): 0 `### Class` blocks -> `not started`, otherwise `in progress <date>`.
The tracker cannot claim more than the journal contains.

### Systemic finding from `09-world` (applies to every bucket)

`gamedb.py callers` returns **0 for every vtable-dispatched slot** — the call graph has no edge for
`[reg+0xNN]` dispatch. So "who instantiates/ticks this class" cannot be answered with `callers`.
Workaround added and validated: the corpus prints a vtable as `&PTR_FUN_<8 hex digits>`, so
`who.py --class <Name>` scans for that symbol and names the enclosing function.

Validation: `who.py 0x01E4CE90` -> `FUN_0052a4a0` (Entity ctor) **and** `FUN_00526d90`, matching the
ctor/vtable store that the Entity pilot had proven independently. Also confirmed the corpus does *not*
write vtable addresses as `0x...` literals — the first version of `who.py` (0x-prefix only) returned 0
hits and was wrong; fixed to match the symbol form.

#### 2026-10-27 — wave 2 tooling defects (found by agents, both real, both fixed)

`@ac4bf-ship` found that `vt.py` computed the `.text` end from the section's **RVA** instead of rebasing
by the image base, so `is_code()` rejected every function above VA `0x01A39A00` -- whole vtable families
printed `slots=0` (`ShipDeathCondition`, `ShipLeash`, `ShipCannonBankComponent` were all reported
slotless). Fixed (`PE.text_end = BASE + rva_end`); re-checked: those three now dump 40/30/40 slots
before the boundary rule applies.

Building on that, the "vtable bleed" both `09-world` and `10-ship` logged as UNVERIFIED is now a rule in
`vt.py`: a vtable has no terminator, so stop at the next **registered vtable head** (compare the slot's
address, not its value -- the first version of this check compared values, i.e. code pointers against
`.rdata` addresses, and never fired).

**Vtable length: no reliable automatic rule (verified the hard way).** `10-ship` and `11-audio` derived
lengths from neighbouring-vtable spacing in the registry; measured against a walk, spacing is only an
upper bound (padding dword after the last slot: `SoundRTPC` 80 not 81, `SoundPlayClip` 49 not 50;
132-byte gap: `SoundWeaponsEvent` 120 not 153).

Three rules were implemented and all failed:
1. spacing arithmetic -- upper bound only (padding/gaps);
2. stop at any corpus-referenced `PTR_FUN_<addr>` -- false positives (tables contain descriptor pointers);
   `CrowdEntitySelector` collapsed 22 -> 8.
3. stop only if that address's slot-0 function is one of its referencers -- right 4 of 11 cases
   (right: `ShipHealthData` 14, `ShipLeash` 13, `EntityAttributesComponent` 44; wrong:
   `ShipCannonBankComponent` 26 vs 81, `EntityLabelComponent` 44 vs 58, `SoundWeaponsEvent` 153 vs 120).

Conclusion: `vt.py` now reports an **upper bound plus boundary candidates** and never a single "true"
length; the length is only settled by reading the terminating dtor (the one that installs the next head)
or the zero dword, and the journal must carry that evidence. `data/vt_slots.tsv` has
`slots_upper, first_candidate, candidate_count, next_head` for all 3,246 vtables -- hints, not verdicts.

**Concurrency defect**: `@ac4bf-crowd` hit a `note` race (two parallel `note` calls dropped a block and
left a stray line). Corrected in that journal; agents are now told to call `note`/`claim` serially.

### 2026-10-27 — operational lesson: do not mutate shared tools mid-fleet

Fixing `vt.py` while 20 agents were running left two intermediate states visible to them:
`refs()` briefly raised `NameError: re` (import not yet added), and an obsolete cache
`data/vt_refs.txt` sat next to the new `vt_refs.tsv`, so `@ac4bf-character` read a stale file and
concluded the walks were unusable. It did the right thing -- verified lengths by hand -- and its numbers
are the authority for that bucket (`CharacterBehavior` 60, `CharacterController` 100, `CharacterTask` 25).

Rules now: (1) stale cache deleted, one format only; (2) run `vt.py` + `vt_index.py` smoke checks before
a wave; (3) if a shared tool must change mid-run, write the new file under a new name and point the
agents at it, never edit in place under a running fleet.

### 2026-10-27 -- the corpus has holes (verified, quantified)

`06-animation-skeleton` found two callable functions referenced by a vtable -- `FUN_006D3750` (quat
slerp sampler) and `FUN_006D3870` -- that are absent from the gamedb index, and recovered them from the
PE with capstone. Verified independently with a new tool, `tools/gaps.py`:

| metric | value |
|---|--:|
| unique vtable slot targets | 36,036 |
| known to the index | 25,419 |
| missing from the index | **10,617** |
| of those, real functions (MSVC prologue) | **1,704** |
| of those, referenced by 2+ vtables | 680 |

`0x006D3750` and `0x006D3870` are both in the table with verdict `real-function (prologue)`
(bytes `53 8B DC 83 EC 08 83 E4`), so that agent's claim is confirmed, not just plausible.

Consequence: "not in corpus" must never be written as "thunk/import". `data/vt_gap_functions.tsv` lists
every missing address with its first bytes and a verdict. Real ones get recovered via a single IDA
decompile or a capstone disassembly.

### 2026-10-27 -- two environment hiccups (not RE findings)

* \py\ briefly failed to launch mid-session (\disk or diskette cannot be accessed\) for \@ac4bf-physics-collision\; re-checked afterwards, \py -c\ and all tools run fine. Transient -- if it recurs during a wave, the affected agent will report it and its journal keeps whatever landed.
* Three agents hit the in-place \t.py\ edit (C-002) and one (\@ac4bf-human\) wrote its own reader as a workaround. Both are now historical: \t.py\ is stable and smoke-tested before each wave.

### 2026-10-27 -- `py` instability (3 reports, machine-side)

Three agents (`physics-collision`, `human`, `ui-hud`) reported `py` failing to launch -- "disk or diskette
cannot be accessed" -- for a few minutes mid-run, then recovering. `py -c "print('py ok')"` works between
waves, so this is the machine (disk/AV), not the tooling or the fleet.

Behaviour that worked: read the function bodies directly out of `part_*.c`, keep journaling, note the
failure in the verification log. That is now written into the agent template so the next agent does not
have to improvise it. No claims were lost.

### 2026-10-27 -- permissions opened (owner decision)

All 23 agents now carry a single rule, `action: "*" / resource: "*" / effect: allow` -- no approval
prompts, no write scoping. The `py *`-only shell rule and the edit-deny are gone.

Kept as *instructions* (not enforced): edit only your own journal + data, because 20+ agents write
concurrently and a cross-edit corrupts another bucket's findings. This is now discipline the prompt asks
for, not a permission the harness enforces -- worth remembering if a journal ever looks mangled.

### 2026-10-27 -- two orchestration mistakes (mine), and one agent pushback that was correct

**1. I diagnosed a journal while it was being written.** I read `04-gameplay-fsm.md`, counted 14 `### Class`
blocks against 17 class names, called it an over-claim and re-dispatched the agent. The blocks were
already there / landed moments later; the real defect was a **malformed claim row**: `GAMEPLAY_FSM-043`
contained the literal `|=` operator (`flags +0x28 |= 0xc000`), whose pipe made the row 6 cells and shifted
the grade. The agent found it, rewrote the claim in words, and my `audit` malformed counter had already
flagged exactly that. Lesson: take a journal snapshot only when the owning session has reported
completion, or treat the count as provisional.

**2. I re-dispatched an agent whose previous session had not finished.** That produced two sessions writing
the same journal: the second run found claim id `053` already taken by the first and renumbered itself
(055), then deduped. No damage, but it was luck plus care on the agent's part. Rule: a re-dispatch needs
the prior session's completion, not a quiet file.

**Corrected by the agent, not by me:** `TestStatechart01Base` is **13 slots**, not 19 -- the 6 dwords at
`0x025A5E5C..0x025A5E70` are a complete 6-slot sub-object table installed by `FUN_00a106f0` (+0x90) and
`FUN_00a10790` (+0x70), whose primaries are `0x025A5F7C`/`0x025A5F88`; `0x025A5E6C` has zero dword
occurrences in the image. GAMEPLAY_FSM-054.

## Next wave, when quota is back

1. Resume every bucket from its journal (`queue <slug>` skips `### Class` blocks already written).
2. Use `who.py` for owner questions; stop logging "0 callers" as a blocker.
3. Cap concurrency at ~4 sessions — 22 parallel sessions burned the free-tier budget on startup.
