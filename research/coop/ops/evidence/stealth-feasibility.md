# Co-op stealth — what it would require, and the decision

**Status:** decision document (design). Static RE only; nothing was executed, no IDB opened for this
note. Every code fact below is quoted from the seven evidence notes named at the end; nothing here is
re-derived.

**Binary:** `AC4BFSP.exe`, sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`,
image base `0x400000`, PE32 / x86. **Scope:** the question is *can a guard driven by the host's AI come
to perceive a body belonging to the guest, and can that turn into a stealth/alert outcome?*

**Short answer:** the perception predicate is not the blocker — it has no "is player / is remote" test.
The blocker is upstream of it: **the candidate supply is handle-keyed, and the guest has no path to a
handle in the host's world.** On present evidence the decision is **(iii) impossible**, and the reason is
structural, not tuning.

---

## 1. The exact condition set for "a guest body is perceived by host AI", in evaluation order

Source of truth: the full body of `sub_17255D0` in `perception-manager-step.md` §2, and the candidate
supply in `perception-candidate-loop.md` §3 / `perception-manager-step.md` §3. The predicate is installed
by `0x174AF70` at `this+56` and invoked once per record returned by a registered spatial query
(`sub_796370` / `sub_777350` on `this+48`/`this+60`); the record's handle is at `a3+0x0C`.

Legend for the third column:

* **(a)** a real, engine-spawned entity satisfies it automatically;
* **(b)** the mod must set / maintain something;
* **(c)** cannot be satisfied by anything the mod can produce.

| # | Test, as written in the code | Object / offset it reads | Class | Why |
|---|---|---|---|---|
| **C0** | **Candidate supply** — the pair is visited at all | the query object at `this+60`, registered with the broad-phase via `sub_796370(this+48)` + `sub_777350(this+60, sub_7B0BA0())`; records `a3` with a **4-byte handle at `a3+0x0C`** | **(c)** for a mirror; **(b)**/unproven for a mod-made entity | There is **no world walk**: "the candidate loop *is* the registered spatial query" (`perception-manager-step.md` §3). A record only exists if something put the body in the query's structure. The broad-phase *insertion* side is unread (UNPROVEN 7 there). A visual mirror is not in any structure and has no record. |
| **C1** | **Handle resolves** — `v5 = *(_DWORD*)*v4 & (*(int*)(*v4+8) >> 31)`; zero ⇒ nothing happens | `candidate+0x0C` → handle word, masked by the sign of its second dword | **(c)** for a mirror; **(a)** for a real entity | Every path in this family is handle-keyed: `ctx+0x64` holds handles, `sub_133FA50` validates entries, `a3+0x0C` is a handle, and the gates resolve handles to objects. A body with no handle entry has nothing to be enumerated or resolved as. |
| **C2** | **Known-set #1** — `sub_15DFF10(ctx+0x64, &candHandle)`; **true ⇒ jump to LABEL_10 (event posted), skipping C4–C6** | container at `ctx+0x64`, entry array at `+0`, `u16` count at `+0x6A` (layout proven in `faction-and-roles.md` §6) | **(a)** if the set is empty / **(b)** if the body is added to it | This is *not* a rejection: membership short-circuits **to the same success event**, i.e. "already perceived". So an entry here is a cheap way to *simulate* perception — but it presupposes C0/C1 (there is no handle to store). |
| **C3** | **Known-set #2** — `sub_15DFF10(*(*(owner+8))+48, &candHandle)` | owner object at `this+8` → `+48` | **(a)** | Second, independent memory set on the owner side (also only *read* by this predicate). |
| **C4** | **Mode gate** — `*(ctx+0x74) == 0` **and** `*(ctx+0x90) != &dword_4DD5F8C` | `ctx+0x74` (dword flag), `ctx+0x90` (handle vs the default sentinel) | **(a)** normally; **(b)** if a context leaves `+0x74` set, *every* candidate is skipped | Note the polarity: if `ctx+0x74 != 0` the whole gate block is skipped and the function returns without the event. This is a context-wide switch, not a per-body property. |
| **C5** | **Faction** — `sub_1719FF0(entity)` | `entity+0xA4` (faction ptr, proven in `faction-and-roles.md` §5), owner via `0x6F6010`, then `enemies` array at `faction(entity)+0x14` | **(a)** for a normal guard; **(b)** with **unknown** outcome for a player-owned body | The predicate is literally **"is the OWNER an enemy of the ENTITY's faction"** (`faction-and-roles.md` §3), not "is this body hostile to the player". For an engine guard the owner binding is whatever the spawner set — automatic. For a body the mod fabricates, the owner binding is the thing that must exist *and* resolve, and for a player-owned body the resulting value is **UNPROVEN**. Also: a failed faction resolution returns 0, bit-identical to "friendly" — silence, not an error. |
| **C6** | **Distance** — `|cand − observer|² < (*(float*)(ctx+0x70) + 1.0)²`; positions from `sub_413460(candidate)` and `sub_413460(*(ctx+0x5C))`; optional repeat against the entity resolved from `ctx+0x90` | `ctx+0x70` (float radius), `ctx+0x5C` (observer entity), `ctx+0x90`; positions at `(entity+0x5C)+0x888` | **(a)** | Radius-only: **no cone, no FOV, no raycast, no stance/light test in any function read** (`perception-predicate.md` §4). The mod only has to keep the body inside a sphere — which presupposes the body has a transform component at `+0x5C`. |
| **C7** | **Success action** — `sub_A014A0(ctx, dword_4E1785C, 0)` | context object | — | **One event, nothing else.** The predicate does **not** write either known-set, does **not** write a danger record, and does **not** write any per-pair field (`perception-manager-step.md` §2.2). So "perceived" is not "alerted" even in the best case. |

**Reading the table:** C5 and C6 are the only gates with any content, and both are **generic** — faction
plus radial distance. There is **no identity gate anywhere** in `0x14C3C90`, `0x1766BC0`, `0x17255D0`,
`0x17241C0`, `0x101CE90`: no "is player", no "is local", no "is remote", no network id. That is why the
predicate is *not* the blocker.

**The blocker is C0+C1, and it is a different kind of test:** not "will the AI accept this body", but
"does this body exist in the host's handle space and the query's structure at all". The three
`(c)`-class conditions are all the same fact: *a body that is not a real entity in the host's world has
no record to be tested*.

### 1.1 Alert state is a second, separate gap

Even if C0–C6 all pass, the predicate posts a message. It does not raise an alert. `ai-alert-state.md`
shows why that is not a small gap:

* the component that carries a guard's AI is `CharacterBehavior` (id 4052980060, vtable `0x01E46778`),
  an `AIComponent` subclass whose ctor is `0x55DC60` + a vtable swap (`0x49CF90`);
* its state is **delegated**: three separately-allocated polymorphic sub-objects at `+0x1C`, `+0x20`,
  `+0x24`, an enable/disable pair (`vtbl+36`, `vtbl+40`), a forward at `vtbl+56` (`0x54DFA0`), a
  `+0x34 == 1` phase gate (`0x5500F0`), and three ref-counted property objects at `+0xF0/+0xF4/+0xF8`
  with a clone contract (`0x497A00`);
* the only candidate alert dwords (`+0x18`=3, `+0x54`=5) are ctor constants with **no located reader or
  writer**; `syncable` verdict is **`c`** (object graph with invariants, not a writable enum);
* the actual `CSLineOfSight → CSFightPerception → CSDanger → alert` transition **writer was never
  located** — that is `ai-alert-state.md`'s own headline gap (§4, §5, UNPROVEN 1).

So co-op stealth needs **two** links that do not exist, not one: a body in the host's world, and a
perception→alert writer.

---

## 2. Consequence of `enemy-spawn-parity.md`: can any of this ever fire?

`enemy-spawn-parity.md` verdict: **NOT VIABLE — for a guard with AI, faction and streaming.** The
reasons, each a code fact:

1. There is exactly **one** construction primitive, `0xA38120(descriptor, reuse)` — 65 bytes, reading
   size at `+0x18`, ctor at `+0x30`, alloc flags at `+0x58 & 0x7F`. **No class, transform, owner,
   world, faction or archetype parameter.** Creating a *chosen class* has no seam in the API.
2. Character class descriptors are reachable **only** from the type-registration table: `xrefs_to` on
   `CharacterActor`'s class-info `0x027544F8`, `SceneActorSource` `0x02790FD8`, `SpawnerComponent`
   `0x027B0410`, `SceneSpawner` `0x029B4F38` returns **exactly one data xref each, never a code
   reference**. No call site in the image constructs a character from a caller-supplied class.
3. The class table consulted has **no character-body class at all** ("no Human, Guard, Npc or
   *Archetype character class"; `CharacterActor` is a 168-byte actor record, not a body). The visual and
   the AI are separate classes attached by machinery that was not located.
4. Nothing the mod can call **registers** the result into the population/streaming set. An allocated
   object is not ticked and not in the world's AI update ("the guest would see a statue, the host
   nothing").
5. `0x503600` (`EntityGroup::Duplicate`) is the only entity-producing call the project has actually
   used, and it works for ships because a ship's visuals **are** the deep-copied sub-entity array at
   `+0x140`. A human has no such array, so **nothing in the evidence says a duplicate of a guard
   renders** — and whether `0x503600` applies to a human at all is open, because `CharacterActor`'s
   parent class is unconfirmed (`enemy-spawn-parity.md` UNPROVEN 4).

**Now the part that decides the question.** A mirror/puppet is **a local object in the guest's own
world**. The host's perception runs **on the host**, over the host's handle space and the host's spatial
query. The guest's local puppet is not in the host's process at all. Concretely:

* a mirror has no handle, so C1 has nothing to resolve;
* a mirror is not in the host's broad-phase structure, so C0 never yields a record for it;
* a mirror has no transform component at `+0x5C`, so C6 has nothing to measure;
* the faction test would run against the host's faction table on an object that does not exist there.

Therefore **the question is not "would the AI accept the guest's body" — it is whether the host has an
entity for the guest at all.** On the evidence, it does not, and no path found creates one. **None of
C0–C7 can fire for a guest body.** The predicate is correct and willing; there is nothing to hand it.

---

## 3. Two models

### M1 — host-authoritative world (the host has an entity for the guest's body)

What it would mean: the host's process contains an entity (real handle, real `+0x5C`, real position pair
at `(entity+0x5C)+0x888`, a faction binding and an owner) that stands for the guest, and the guest's
input drives it.

* **Perception:** everything except C0's registration would then be **(a)**. C5 is faction +
  owner-binding (automatic once the binding exists), C6 is a radius, and no gate tests identity — the
  predicate would treat the guest body exactly like an NPC. The perception chain is **not** what blocks
  M1.
* **Stealth cost:** the remaining work is (i) getting the body into the query's structure (the
  broad-phase insertion side is unread), (ii) making it a *player-controlled* body rather than an NPC
  duplicate, and (iii) the perception→alert link — which does not exist even for host NPCs in our
  evidence (`ai-alert-state.md` §5: the transition writer was not located, `syncable: c`). So even a
  perfect M1 entity gives "AI looks at it"; it does not by itself give "AI becomes suspicious", because
  that writer is unmapped.
* **Is M1 reachable?** **No, given no spawn path.** It requires the same four things
  `enemy-spawn-parity.md` §3 lists as missing — (i) an id→descriptor character path, (ii) an
  `AIComponent`/`CharacterBehavior` attach, (iii) a population/streaming registration, (iv) a body that
  is not just a copy — and **nothing in any read evidence supplies any of them**. Duplication is not an
  escape: it copies registered properties only (`sub_5034B0 → sub_527270`), so a duplicated guard
  inherits appearance/archetype and **starts with an empty mind**, and it is unproven that it renders
  at all. Duplication also cannot invent a *player-driven* body — it makes a copy of an NPC.

### M2 — mirror-only (neither machine has a real entity of the other)

What it would mean: each client runs its own single-player world; the peer is represented only by a
cosmetic mirror bound to the nearest local body (the project's existing 1.5 m positional binding).

* **Perception:** never fires for the peer. Each player's own guards perceive **their own player's
  character**, which is native. There is no cross-machine perception and no cross-machine alert.
* **Stealth cost:** not a cost — an **absence**. "Co-op stealth" in the sense *the host's guards can
  detect the guest* cannot be built at all. What is achievable is only:
  * each client's native stealth for its own player, unchanged;
  * **mirroring** of the resulting *state* onto bodies that already exist locally (alert/health/faction
    properties on a guard both worlds can see) — which is the route `enemy-spawn-parity.md` §5 already
    recommends ("Hostility is a property problem on an entity that already exists, not a spawn problem");
  * **event-level** co-op: replicate a named decision (`ActionDangerEvent`,
    `CLTargetReactToCommotion` `0x026DDCE0`, `CLTargetInvestigate` `0x02697590` — `ai-alert-state.md`
    §4/§5) so that a detection in one world raises a scripted reaction in the other.
* **Consequence for the design brief:** under M2, "the guest is spotted by the host's AI" is a
  **scripted convention**, not a simulated perception. It can be made to *look* right (a guard in the
  host's world turns toward the guest's mirrored position because the mod told it to), but the engine's
  own perception never contributes. Any claim of "the AI detected the guest" under M2 is the mod
  asserting a fact it computed from its own mirror, not the engine's verdict.

---

## 4. Decision

**(iii) Impossible** — for co-op stealth in the sense *"host-side AI can perceive the guest's body and
act on it"*.

The reason is a chain of two independent absolutes, and the second is not a tuning problem:

1. **No entity.** The whole perception path is handle-keyed end to end: candidates are 4-byte handles
   drawn from a registered spatial query (`ctx+0x64`, `a3+0x0C`), each validated by `sub_133FA50` and
   resolved to an object before any gate runs. An entity in the host's world requires the only
   construction primitive (`0xA38120`), which takes **only a class descriptor**; character descriptors
   have **one data xref each and no code reference**, nothing attaches `AIComponent`/`CharacterBehavior`
   at runtime, and nothing registers the result into the population/streaming set. The guest therefore
   cannot have an entity in the host's world, and a mirror is a local object in the guest's world with
   no handle and no record. **C0 and C1 are (c) and stay (c).**
2. **No alert writer, even if the entity existed.** `0x17255D0` posts one event and writes no state
   (`perception-manager-step.md` §2.2); the guard's alert state is a delegated object graph with
   ref-counted property sub-objects and a clone contract, and the `CSDanger → AIComponent` transition
   writer was never located (`ai-alert-state.md` §5, verdict `syncable: c`). So even M1 would produce
   "the AI is willing to look at it", not "the AI is alerted".

Why not **(ii)** "achievable only with an engine-provided entity"? Because that route has **no candidate
mechanism in any read evidence**. Nothing found is an engine-provided entity *for a network peer*: the
class set read contains no character-body class and no remote-player actor, and — decisively — **no
function in the perception chain tests "is player"/"is local"/"is remote"**, so there is no seam at which
such a body would even be distinguished. `(ii)` and `(iii)` collapse: there is no engine-provided entity
to wait for.

Why not **(i)** "achievable now"? The only thing reachable now is M2 mirroring plus scripted/event-level
reactions — a different feature with a different contract. It must not be labelled engine stealth.

---

## 5. What would change the answer

Ordered by how cheaply each could be closed. None is proven; each is a route, not a plan.

| # | Change | Would it unblock? | Realistic? |
|---|---|---|---|
| 1 | **A duplicated guest body in the host's world** — `vtable[3]` (`0x503600`) reached on a *human* entity, the copy registered in handle space + the broad-phase, and driven by guest input | Partially: gives C0/C1 and C6 (real handle, real transform), and C5 if the copy's faction/owner binding survives the property copy. Does **not** give C7 (alert writer) and does **not** by itself give a player-controlled body | **Low.** Two proven obstacles first: `CharacterActor`'s parent class is unconfirmed (so it is unknown whether `0x503600` applies to a human at all), and nothing in the evidence says a human duplicate renders — a ship renders because its visuals are the `+0x140` sub-entity array, which a human does not have. It is an **experiment** (`vtable[3]` of a found guard), not a path. |
| 2 | **Drive the scripted spawner** — read the virtual spawn method of `SceneSpawner` (`0x029B4F38`) / `SpawnerComponent` (`0x027B0410`) / `SceneActorSource` (`0x02790FD8`), then activate a source record for a guard body | **Yes, and it is the only route that naturally supplies all three missing pieces** (construction, AI attach, population/streaming) because it is the engine's own path | **Medium.** These classes are identified **by class name only**; their spawn method was never decompiled (`enemy-spawn-parity.md` UNPROVEN 3). This is the highest-value next RE target for the whole question — but it produces *host-side NPC bodies*, i.e. it solves "a guard exists", not "the guest has a body". |
| 3 | **A handle-map insert** at `0x4DD5FA0` (the static map `0x133A4C0` falls back to, and `0x19017C0` resolves through) plus a broad-phase insert call | Would satisfy C1 and possibly C0 for a mod-made object | **Low.** No insert function was located; the map was only ever *read* in every note. Without it a constructed object "has no handle entry, so `GetObjectID()` returns garbage and any engine system that resolves it by id will fail or read freed memory" (`enemy-spawn-parity.md` §4.3). |
| 4 | **Locate the perception→alert writer** (`CSDanger`/`CSFightPerception` → `AIComponent`) | Required for *any* stealth, including for host NPCs; would also make the M2 "replicate the decision" route cheap and correct | **Medium, and independent of 1–3.** `ai-alert-state.md` §7 gives a one-breakpoint test (read `+0x18/+0x34/+0x54/+0xBC/+0xFC` and `+0xF0..+0xF8` before/after forcing a guard to notice the player). This should be run **before** any spawn work, because it decides whether "perceived" has an observable meaning at all. |
| 5 | A second player actor class / engine co-op seam | Would make M1 native | **None found.** The class table read contains no character-body class and no remote-player actor; the game is single-player. Absence of evidence, flagged as such. |

**What would *not* change the answer:** a bigger perception radius (`ctx+0x70`), clearing `ctx+0x74`,
emptying the known-sets, or writing `"FACTION"` via `0x986600`. Those adjust gates **after** a body
exists as a handle in the host's world; they cannot manufacture C0/C1, and on a mirror they adjust
nothing. They are the kind of change that produces "it looks like it should work" with no mechanism —
explicitly out of bounds.

**Recommended framing for the project:** co-op *stealth* is out of scope until an engine-provided body
route exists. Co-op *consequences of stealth* are in scope now, at the state/event level: mirror a
detection that one client's own AI computed into a named reaction in the other client's world
(`ActionDangerEvent`, `CLTargetReactToCommotion`, `CLTargetInvestigate` — names verified to exist as
classes; the reaction contract is not). That is honest, buildable from what is proven, and does not
claim an AI behaviour the engine never performed.

---

## 6. UNPROVEN — do not build on these

1. **The broad-phase insertion side of the candidate query** (`sub_796370`, `sub_777350`, `sub_78C550`,
   `sub_7B0BA0`). Unread. It decides whether any newly created entity would ever be returned as a
   candidate — i.e. exactly C0. (`perception-candidate-loop.md` UNPROVEN 5, `perception-manager-step.md`
   UNPROVEN 7.)
2. **`sub_133FA50`** — the per-entry test applied to `ctx+0x64`. Body and polarity unknown, so "a
   passing entry aborts the step" is read from control flow only, not semantics.
3. **Which object the AI engine passes as `this`** to the callback at `a1+1456`, and therefore whether
   `0x173E190` (an event delegate) or `0x174DC90 → 0x174AF70` (the step) is what runs. Two of the
   notes disagree on the mapping; the perception *predicate* is unaffected (its body is quoted in full)
   but the *cadence* is not established.
4. **`dword_4E1785C`** — the message id posted on success. Reads `0x0` in the image; unresolved to a
   name, so what the event triggers is unknown.
5. **`sub_1719FF0`'s owner binding for a player-owned body** — `sub_6F6010` was never disassembled
   (`faction-and-roles.md` UNPROVEN 1), and the predicate is "owner is an enemy of the entity's faction",
   so a fabricated body's owner binding decides C5 and is unproven.
6. **`CharacterActor`'s parent class** — decides whether `0x503600` applies to a human at all.
   (`enemy-spawn-parity.md` UNPROVEN 4.)
7. **Whether a duplicate of a guard renders** — never tested; a ship renders because of the `+0x140`
   sub-entity array, which a human lacks. Experiment, not evidence.
8. **The perception→alert transition writer** — not located; `AIComponent+0x18/=3`, `+0x34`, `+0x54/=5`
   are candidates with no located readers. `syncable: c`.
9. **Whether writing `"FACTION"` via `0x986600` on a live guard changes hostility** — not tested
   (`enemy-spawn-parity.md` UNPROVEN 7). Any "set the faction on the guest body" plan rests on this.
10. **The spawner virtual method** — `SceneSpawner` / `SpawnerComponent` / `SceneActorSource` are named
    only; "guards are created by the scene spawner from source records" is inference from the class set,
    not a read call chain.
11. **No live probe of any kind** was made for this document, and none of the seven source notes
    executed anything. Every "would fire" statement in §3 M1 is a prediction from static bodies.

---

## 7. Sources (all read this pass, quoted above)

| fact | note |
|---|---|
| predicate body, gate order, "posts one event, writes nothing" | `ops/evidence/perception-manager-step.md` §2 |
| candidate supply = registered spatial query, handle at `a3+0x0C`, no world walk | `ops/evidence/perception-candidate-loop.md` §3 |
| no FOV/cone/raycast/"is player" test in any gate read | `ops/evidence/perception-predicate.md` §4, §5 |
| `0x1719FF0` = "owner is an enemy of the entity's faction"; `entity+0xA4`; relation-list layout | `ops/evidence/faction-and-roles.md` §3, §5, §6 |
| alert state delegated / property objects / `syncable: c` / transition writer missing | `ops/evidence/ai-alert-state.md` §2, §3, §5 |
| spawn NOT VIABLE; one primitive; descriptors data-xref-only; no registration | `ops/evidence/enemy-spawn-parity.md` §1, §2, §3, §5 |
| `0x503600` generic; ships render via `+0x140`; duplicate copies properties only | `ops/evidence/ghost-identity-by-proxy.md` §2, §3.1 |
