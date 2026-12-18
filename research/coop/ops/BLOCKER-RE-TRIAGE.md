# Blocker triage — what RE can actually unlock

> **ADDRESS WARNING (2026-11-10):** this note quotes `0x275450C` as the `CharacterActor` descriptor. That is the
> class-id FIELD (`0x027544F8 + 0x14`); the descriptor is `0x027544F8` (`class-info-map.tsv`). Re-derive any
> conclusion below that depends on the address before citing it (RULES-RE rule 11, fifth instance).

Written 2026-11-10, after the register reached 5 open. The question is not "is this hard" but
**"what exactly is the block, and is it a knowledge gap or an engine fact?"** A knowledge gap is
unlockable. An engine fact is only confirmable — and confirming it is still worth doing, because it
stops the search.

Each entry states the block as it was *recorded*, then what re-reading the evidence says now.

---

## 1. Enemy / guard spawn — **PARTIALLY UNLOCKED, premise was false**

**Recorded block:** *"No code path constructs a character from a caller-supplied class. Every character
descriptor has exactly one data xref — a type-registration slot, never a call site. `find_bytes "F8 44 75 00"`
â†’ 0, so no stored pointer to `CharacterActor`'s class-info exists anywhere in the image."*

**What is actually true now.** That search looked for a *stored pointer*. We later built
`ops/evidence/class-info-map.tsv` — 5,627 vtables enumerated exhaustively — and `CharacterActor` is there:

```
vtable 0x01E47070   class 34170278   CharacterActor
descriptor 0x275450C   size 0x4C (76)   base 0x16C13F1A      (tools/class_size.py)
```

And `sub_A38120` is a real constructor-from-descriptor (`0xA38120`, 65 bytes, quoted):

```c
v3 = *(_DWORD *)(a1 + 24);            // size
v4 = sub_A085B0(v3, *(_BYTE *)(a1 + 88) & 0x7F, dword_4DD5EE0);
v5 = sub_4061F0(v3, 1u, v4);
(*(void (__cdecl **)(int))(a1 + 48))(v5);   // ctor at descriptor+0x30
```

So `sub_A38120(0x275450C, 0)` **does** allocate and construct a `CharacterActor`. The route was declared
impossible on the strength of a negative that our own later work invalidated.

**But 76 bytes is not a body.** It is a component-sized record, not an entity with a handle, mesh, AI and
faction. So the block moves one level down to four specific unknowns:

1. **What owns a `CharacterActor`?** Its base id is `0x16C13F1A`; resolve it and see whether it is a
   component attached to an entity's component array.
2. **Who else must exist** for a body: the entity group, the 0x140-style child array (that is the visual),
   the AI/behaviour component, the faction binding.
3. **Registration.** A handle (`HandleManager`), population/streaming, and the AI tick. This was and remains
   the hardest part — it is what makes a spawned object *live*.
4. Whether the world's own spawner is easier than composing by hand.

**Verdict: RE can unlock the construction half (verified) and should be given one more pass on the
composition/registration half. Do not call this impossible again without reading (1)–(3).**

**Registration half resolved (2026-11-10, `ops/evidence/registration-driver.md`):** the only "register id +
attach components" driver in SP is `sub_12350A0` and it is **naval-only** (a `GcLShip` vtable method that
*reads* an entity from `this+3` rather than building one, hardcodes 5+2 components, and is the sole caller of
the `+0x3EE` insert `sub_109B500`). The generic reusable primitive is the component-attach gate
`sub_507020`/`sub_506570` (214 callers) — but there is **no character-side manager/insert** in SP, so a
co-op body must supply its own manager, not reuse `sub_12350A0`.

### 1.1 The `PlayerActor` / puppet avenue is CLOSED (2026-11-10, `ops/evidence/playeractor-in-sp.md`)

The most promising lead — "the engine already has a first-class actor driven by puppet events compiled
into SP; use it as the mirror and as a body the host's AI can perceive" — was run down in the SP idb.
**Result: no. The types are warehouse.**

| | finding |
|---|---|
| `PlayerActor` (desc `0x028F25B8`, vtable `0x026A2C10`, size `0x74`) | Real, well-formed class: `desc+0x18` = `0x74`, `desc+0x30` = `0x01216E90` → thunk → ctor `0x0120D250`, which installs the vtable (`0x120d25d`) and the `CharacterActor` base (`off_1E47070`). **But zero call sites:** the ctor pointer has exactly 1 reference (its own descriptor slot), the descriptor exactly 1 (its own type record at `0x028EE398`), and `xrefs_to` the ctor returns 0 code refs. Nothing in SP ever constructs one. |
| What it *is* | a **controller**, not a body: 116 bytes, no transform/mesh/component array; an event dispatcher at `+0x4C`, two delegate adapters at `+0x5C`/`+0x68`, and a ref slot at `+0x0C` that the delegates assign/drop. It holds a ref to the thing it drives. |
| `ActionSetPlayerEntityBuilder` (desc `0x028E0958`, size `0x30`) | **Live** (5 code refs to its ctor, 6 to its dtor; owned twice inside a player-side object, `sub_10EC500`). But its work method `sub_11B76C0` only *assigns* a ref into `a2+0xB4` / routes it through `sub_130B400`. No descriptor-keyed allocation, no `HandleManager`, no registry insert. It is the "attach the player's entity reference" step, and it presupposes a body that already exists. |
| `PuppetControlEvent` (vtable `0x02697180`) / `PuppetActionData` (`0x0271E858`) | Ctors and dtors are compiled (`0x112E5D0`, `0x1115C80`, `0x1B31490`) but `xrefs_to 0x112E5D0` returns **exactly one data ref — its own vtable slot 8** (`0x026971A0`). The only way to get an instance is to clone one from an instance. **No sender, no reachable receiver.** |

Consequence: construct-call-site, drive, register and perceive are **all unproven**; only
"the class is constructible in principle" is proven. This avenue cannot be the mirror *or* the body, and
reaching it would mean re-implementing from outside everything this triage already scopes — plus a
116-byte middleman. **Do not re-open it without new evidence.**

The one transferable hint: `ActionSetPlayerEntityBuilder`'s shape — a *slot on an existing player object
that holds a ref to the body* (here `+0xB4`) — is the pattern the hand-rolled mirror wants, not a new
actor class.

---

## 2. Co-op stealth — **downstream of #1, not independently blocked**

**Recorded block:** *"Perception is handle-keyed end to end; a mirror has no handle, so host AI can never
perceive the guest."*

That is true and remains true. But it is not an independent blocker: it is a consequence of the guest not
having a real entity. The perception predicate itself was proven to have **no "is player/remote" gate** — it
takes factions and a radius (`0x17255D0`). So if #1 produces a real, registered, faction-bound body, the
existing predicate will see it with no further work.

**Verdict: not separately unlockable. Unlocked automatically if #1 completes.**

---

## 3. Skeleton / pose parity — **recorded negative was over-broad**

**Recorded block:** *"Indices are not stable across rigs (233 vs 217 parents match 27 %); there is no
name/hash table in the runtime skeleton (7-byte entries: parent, count-1, index, depth)."*

Both statements are measured and correct. But the measurement compared **different archetypes**. The common
co-op case is two bodies of the **same** archetype — two Jackdaws, two Spanish soldiers, two brutes. For
those, the rig is the same asset, so the bone count and order are the same asset too.

If that holds, pose sync needs **no mapping at all**: when `boneCount` matches, copy the per-bone array
wholesale; when it does not, fall back to no pose (current behaviour).

**Verdict: unlockable, and cheaply — one probe comparing two same-archetype bodies' bone counts and orders.
The earlier verdict answered a harder question than we needed.**

---

## 4. `GcLShip` substitution — **the block may be a missing field, not a broken object**

**Recorded block:** *"Swapping the clone's `GcLShip` is unsafe: swap-and-free is a double free (holders are
not enumerable), swap-and-leak leaks 0xB70 + ~30 refcounted handles per respawn."*

That reasoning is sound *for swapping*. But the clone's `GcLShip` already has the right vtable; what is
missing is initialisation: `+0x444 == 0`, `+0xA4 == 0`, `+0x570/+0x578 == 0`. And the setter self-heals
`+0x444` from **vtable slot 0x90 â†’ `*(this+0xA4)`**, then `sub_163FD20` dereferences the entity at
`entity+92`. The bind routine `sub_1234CE0` derives `+0x570/+0x578/+0x580/+0x584` from `*(ship+0xA4)`.

So if `+0xA4` (the entity handle, `{-1,0}` after the ctor, set by `sub_6C7EE0`) is **bound to the ghost
entity** and `sub_1234CE0` is called, the clone may become a *properly initialised* `GcLShip` — no swap, no
double free, and the real setter works (events, clamp, HUD fraction) instead of the raw `+0xD0` store.

**Verdict: unlockable. The four things to read are: the `+0xA4` handle format, whether `sub_6C7EE0` can be
called on a clone, what `sub_1234CE0` does with a *non-player* entity, and whether the 0xB70 handle already
owns sub-objects that the bind would overwrite.**

---

## 5. Sail sync — **the hook may be avoidable**

**Recorded block:** *"`+0xBC` and `+0xC4` are mirrors rewritten every tick by `sub_FEDC50` from `a3+0x314`
and `a3+0x320`, so the receiver must write the **source**, which means detouring vtable slot `0xB8` — and a
hook cannot be flag-gated."*

The mirror reasoning is proven. The conclusion assumed `a3` is only reachable inside the detour. But `a3` is
the **third argument of the caller**, and the caller is engine code that must have obtained it somewhere — a
field, a global, or `this`-relative. If it is a field we can read and write from our own tick, then no hook
is needed: write the source before the engine's next update.

**Verdict: unlockable by reading the call site that passes `a3` to slot `0xB8`. One xref walk. If `a3` is
derived from a global we can write, sail sync drops from "needs a permanent hook" to "two field writes".**

---

## 6. Boarding — **confirmed NOT forceable** (re-tested: the gate's inputs are reads only)

**Recorded block:** *"The only `No Boarding` site tests a bit in a global gameplay-action mask and reads
enum state fields; there is no hull or distance compare. So it cannot be forced by setting hull/distance."*

Correct, and the verdict was recorded as "event/state-machine only". But the mask **is writable** and the
enum fields are data. That means boarding is forceable by **writing the state the check reads** rather than
by satisfying the physical condition — which is exactly how the transformation slot was forced in an earlier
project.

**Verdict: unlockable. Read the mask global, its index (`off_28EA4C0[33] & 0x1F`), and the required values of
`field+460` and `v5+1480`. Then a boarding prompt is a write, not a gameplay accomplishment.**

---

## 7. Damage formula source — **blocked by a tooling failure we have since fixed**

**Recorded block:** *"The 349 `mov reg,[reg+12Ch]` sites could not be mapped to functions: the IDA session
had no function definitions for `0x12xxxxx`, so `decompile` returned `Not a function` while `get_bytes` read
a valid prologue."*

We have since done exactly that fix twice — `define_func` at `0x5853B0` and `0x5863D0` opened both functions
and `decompile` worked. The `0x12xxxxx` band is the same situation.

**Verdict: unlockable, mechanically. Sweep the band for prologues, `define_func`, re-run the xref
intersection, then decompile the damage writers. The observed deltas should then be predictable from the
code, which is a testable claim.**

---

## 8. Ghost hide (F1) — **one unread path remains; everything else is exhausted**

**Recorded block:** no render seam. `SetEnabled`/`AddToScene`/`streamOut`/`dither` = zero hits; `opacity` is
water/mist; `Naval Invisible` (`entity+0x54C`) is real state with **no renderer reader** (one save/restore);
the culling path is a per-frame task-graph node whose per-entity flag field was not located.

**Verdict: RE can confirm or deny, not design.** The remaining move is to diff a streamed-in entity against a
streamed-out one and see which field differs — that finds a flag if one exists. It will not create one. Plan
on the documented mitigation (choose a distant source ship) and treat this as cosmetic.

---

## 9. AI alert state — **emergent if #1 lands, injectable otherwise**

**Recorded block:** state is delegated to three polymorphic sub-objects; no alert field; no writer found.

If #1 produces a real body, alert is emergent from the proven perception predicate. Without #1, the
tractable route is the **event** (`ActionDangerEvent`) rather than the state.

**Verdict: not independently unlockable; either emergent (#1) or event injection (needs its signature).**

---

## 10. Two-machine run / local two-instance — **not an RE problem at all**

- **Two machines:** needs a friend with their own copy and account. Nothing to reverse.
- **Two instances on one PC:** proven impossible today — the copy loads the mod (`[Build] asi=7b1450b0…`)
  then the game exits after 617 bytes, because the install carries Steam DRM plus `uplay_r1_loader.dll`.
  Getting past that means a no-DRM copy or a Steam emulator, and **that is DRM circumvention, which is off
  limits** — not an RE task we should take.

**Verdict: not solvable, and one of the two must not be solved.**

---

## 11. Missing `DONE` artifacts (prototype) — **bookkeeping, not RE**

`list-shaders-rcf.txt`, `slot_table.md`, `classmap.json`, `KEY.md`, `powers/slots.md` were never committed.
All five regenerate from the pinned database or from `cement.py list`.

**Verdict: not an RE problem. Half an hour of reruns.**

---

## Ranked by value unlocked per unit of work

| # | blocker | verdict | the single next action |
|---|---|---|---|
| 1 | enemy spawn | **partially unlocked** (descriptor found) | resolve `CharacterActor`'s base `0x16C13F1A` and what owns it |
| 2 | sail sync | **unlockable, may remove a hook** | one xref walk on the slot-`0xB8` caller to find where `a3` comes from |
| 3 | `GcLShip` | **unlockable** | read the `+0xA4` handle format and `sub_1234CE0`'s behaviour on a clone |
| 4 | pose parity | **unlockable, cheap** | one probe: two same-archetype bodies, compare bone count/order |
| 5 | boarding | **confirmed not forceable** | none — the gate's inputs are reads only; the dispatcher for vtable slot `0x26A1928` is the remaining unknown |
| 6 | damage formula | **unlockable, mechanical** | `define_func` sweep of `0x12xxxxx`, then decompile the writers |
| 7 | stealth / AI alert | downstream of #1 | — |
| 8 | ghost hide | **confirm only** | diff streamed-in vs streamed-out entity |
| 9 | two-machine / DRM | **not RE** | none |
| 10 | prototype artifacts | **not RE** | rerun five generators |

## Re-test outcomes (2026-11-10) — `ops/evidence/negative-retests-3.md`

Three of the defective negatives were re-tested with the proper method. **One of my own triage verdicts was wrong.**

| item | re-test result |
|---|---|
| **Boarding** (Â§6 above said *"forceable by state write"*) | **REFUTED — it is not forceable.** The gate's three inputs are **reads only**; the sole `+1480` assignment copies *out*. Writing the mask or the enum cannot make the routine run. The missing piece is the **dispatcher** for the vtable slot `0x26A1928` that holds the only caller (`sub_1236150`, 8 bytes: `call sub_1235600; retn 4`). Verdict stands as "event/state-machine only", but now for a proven reason instead of a broken-index one. |
| **Ship property bag** (Â§5-adjacent, "which arg is the bag") | **`sub_106AA30` is refuted as the owner.** It allocates a **20-byte event-binding record** (vtable `0x26D98B4`, deleting dtor at slot 0, 25 data xrefs across the sibling `0x64`-byte registration wrappers) — **no bag**. The bag is `a3` of `sub_1070CA0`, supplied at dispatch time. The decompile now works (the old error was a call-site SP mismatch at `0x106aa41`, inside the function — exactly the rule-2 failure). Remaining unknown: the dispatch-side bag constructor and the stored invoke thunk `sub_736010`. |
| **Naval insert** (Â§3's foundation) | **CONFIRMED: no second path.** This time every encoding family was covered — `find_bytes "EE 03 00 00"` â†’ 108 sites, sanity control `66 89 87 EE 03 00 00` â†’ 1 hit (so the tool can return non-empty); all 108 windows scanned for `lea r32,[r32+3EEh]` including SIB forms â†’ **0**, and `add/sub r32,3EEh` â†’ **0**. The two parked writers are a **clear** (`+0x3EE = 0`) and a **three-flag init** (`0x0101` into `+0x3EC/+0x3EE/+0x3F0`) in a different class sharing the offsets. **The ghost-proxy design's foundation survives.** |

**What this changes in the ranked table above:** item 5 (boarding) drops from "unlockable" to **confirmed
not forceable**; item 3 (naval insert) is **confirmed** and no longer a risk to the design. The two failures
that remain in that area are *not* method defects — they are genuine architectural facts.

**And it is the strongest argument for rule 6/7 in `RULES-RE.md`:** the boarding verdict was right and the
reason was wrong; the naval verdict was right and had never been properly tested; my own triage got boarding
wrong in the other direction. Only the re-test sorted out which.



Three of the ten "impossible" verdicts rested on a **search that was correct for what it looked for and wrong
for what it concluded**:

- spawn: searched for a *stored pointer* to a class-info; the exhaustive class map (built later) had the
  descriptor all along.
- pose: measured index stability **across** archetypes when the case we need is **within** one.
- damage: concluded "unmappable" from an IDA state that `define_func` fixes.

None of those was a lie; each answered a slightly different question than the one we needed. That is the
argument for re-reading the *block*, not the *verdict*, before accepting a negative.

## The pattern worth keeping
