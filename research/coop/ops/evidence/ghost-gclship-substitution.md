# Can the ghost ship be given a properly constructed + bound `GcLShip`?

Plan item follow-on to `gc-lship-construction.md` (D2). Question: **is the entity → `GcLShip` link a
writable field, and is substituting a ctor-built + bound `GcLShip` for the ghost's raw-copied one
safe?**

Binary: `AC4BFSP.exe.i64` (imagebase 0x400000).
Provenance of quotes:

* `[repo]` = quoted from a previous evidence file in this repo (`ops/evidence/*.md`). **Not
  re-decompiled in this session** — the read budget for this dispatch was spent on the prior
  evidence and was exhausted at 5/5 before IDA could be opened. Every `[repo]` quote below therefore
  inherits the UNPROVEN status of its source file.
* No `[live]` quote appears in this document. **This dispatch added no new binary evidence.** It
  reconciles and costs out what is already recorded, and it names the two IDA reads that would settle
  the open point.

---

## 0. Verdict

**LINK FOUND — yes. SWAP SAFE — no, not on today's evidence.**

* The engine reaches `GcLShip` from a ship entity through **one component instance, single-word field
  `+0x64`** (`[repo]`). It is *not* an array element inside a shared component array and it is *not*
  an entity-level field, so it is mechanically writable.
* But `GcLShip` is reached through a **lookup function**, not a stored entity field: every consumer
  calls `sub_1038330(entity, 0)` fresh. Substituting the object behind that lookup does **not**
  substitute the object for anything that already cached the old pointer, and nothing in the existing
  evidence enumerates those caches.
* And a ctor-built ship only becomes *useful* once bound, while the bind path
  (`sub_1234CE0`) depends on entity-side prerequisites on a **duplicated** entity that have never been
  checked, and on a wrapper type that was explicitly left unidentified (`gc-lship-construction.md`
  UNPROVEN #6).
* Worst case is not a crash in the ghost — it is `+0x570` resolving to the **local player's** health
  component if `EntityGroup::Duplicate` shallow-copied the `+0x5C` pointer, i.e. the ghost's hull
  writes would move the player's bar. That is a co-op-visible regression and it is currently
  unmeasured.

Recommendation: **do not adopt yet.** Run the three checks in §6 first. Keep `WriteShipHullHPRaw`
until they pass; its cost is bounded and known (§5).

---

## 1. The link: where a ship entity stores its `GcLShip`

### 1.1 `GcLShip` is not a component and not an entity field

`[repo] hull-hp-found.md` (lines 48–51):

> `GcLShip` is **not a component**. The live ship's 23 components were watched in full (65 KB per
> ship) and it is not among them. It is reached from a component's `+0x0C` attribute object:
> `sub_1038330` clones that object and returns `*(clone + 0x64)`, which is the `GcLShip` pointer. So
> the value was one indirection below everything that was being sampled.

`[repo] ghost-identity-by-proxy.md` (line 193), describing the same `sub_1038330` (`0x01038330`,
symbol `ComponentTargetFromEntity`):

> walks the entity's component array and matches a component by a **class-id range** pair (`u16` at
> component `+0x2C/+0x2E` compared against the searched class-info `+0x2C/+0x2E`), then returns
> `component+0x64`

The two records agree on the **terminal field (`+0x64`)** and differ on the intermediate (`+0x0C`
attribute object vs. component itself). That discrepancy is not resolved here (§7 UNPROVEN 1) but it
does not change the decision: in both readings the `GcLShip` pointer sits in **a single dword at
`+0x64` of an object owned by one specific component instance of that entity**.

### 1.2 Consequence: it is a lookup, not a stored reference

The form is `GcLShip* p = sub_1038330(entity, 0);` — a *function*, with 72 xrefs per
`ghost-identity-by-proxy.md`. Nothing in the evidence shows an entity-side cache of that result. That
is the decisive property:

* a swap changes what **future** lookups return;
* a swap does not change what any code that already resolved the pointer is holding;
* and this project's own ghost path is one such holder — it logged `gcL=437F4470`
  (`ship-ghost-hp.md`, line 7) by calling the same lookup once.

So substitution is only coherent if the swap happens **before** anything caches the value, or if
every cache site is enumerated. Neither is true today.

### 1.3 Why the ghost has a *copy* to begin with

`[repo] ghost-identity-by-proxy.md` (lines 51–55):

> `GcLShip`'s duplicate/allocator (vtable slot 3, referenced only from `0x26A34F4`) …
> `0x120FD80  sub_120FD80  size=490 — off_28EC0BC = GcLShip class descriptor`
> `v4 = sub_A38120((int)off_28EC0BC, a2);        // allocate a NEW GcLShip`

and the live observation (`ship-ghost-hp.md`, lines 14–22): the clone at `0x437F4470` has the correct
vtable `0x026A34E8` but

| field | value | what a ctor would have written |
|---|---|---|
| `+0xB4` | 1000 | `dword_1E3F1C0` |
| `+0xD0` | 50 | `0.0` |
| `+0x570` | 0 | 0 |
| `+0x0A4` | **0** | `{ -1, 0 }` (`sub_6C7EE0`) |
| `+0x5D0` | `0x04DD5F8C` | `&dword_4DD5F8C` (same) |

`+0xA4 == 0` rather than `0xFFFFFFFF` is the tell: **the clone never ran `sub_1224300`.** It is a
field copy over a fresh allocation from `sub_A38120`, which is exactly why every ctor-initialised
sub-object the setter needs (`+0x444`, `+0x570`, `+0x578`) is either missing or stale. That is the
same root cause `ship-ghost-hp.md` records as "those sub-objects are not initialised, so the call
raises and the `__except` swallows it".

---

## 2. If substitutable — the exact sequence

All VAs from `gc-lship-construction.md` §1/§4/§6.1 and `hull-hp-found.md` §"writer".

```c
// ---- 0. allocate -------------------------------------------------------
// same descriptor + allocator the engine's own duplicate uses
//   sub_120FD80 (0x120FD80) starts: v4 = sub_A38120((int)off_28EC0BC, a2);
//   off_28EC0BC = GcLShip class descriptor, size 0xB70 (hull-hp-found.md)
void* ship = sub_A38120((void*)0x028EC0BC, allocator_for_that_descriptor);

// ---- 1. construct in place ---------------------------------------------
// __thiscall, ecx = ship, NO stack arguments (0x1224300, size 0x91F)
sub_1224300(ship);   // writes vtable 0x026A34E8, +0xB4 = dword_1E3F1C0,
                     // +0xD0 = 0.0, +0xD8 = 3, +0x444 = 0, +0x570/+0x578 = 0,
                     // +0x5D0 = &dword_4DD5F8C, +0xA4 = {-1,0}

// ---- 2. bind the GHOST entity  (MANDATORY before any setter call) ------
// slot 0x90 of the vtable resolves to sub_840330 -> return *(this+0xA4);
// the setter lazy-inits +0x444 with sub_163FD20(that), and sub_163FD20
// dereferences a1+92 -> a {-1,0} handle faults.
*(void**)((char*)ship + 0xA4) = ghostEntity;      // dword; entity must have valid +92

// sub_1234CE0 takes a wrapper whose +0xC is the ship:
//     v3 = *(this + 3);          // this is the wrapper, so this+0xC (dword)
//     result = *(_DWORD **)(v3 + 164);   // <-- the entity at +0xA4
struct { void* pad0; void* pad1; void* pad2; void* shipPtr; } wrap = {0,0,0,ship};
sub_1234CE0(&wrap);   // fills ship+0x570 (entity->[0x5C]->[0x8F4]), +0x578 (= sub_193D8F0(entity->[0x5C])),
                      // +0x584, +0x580, and ship+0x60 (= sub_5200C0(ship+164, sub_10A9E80()))
// NOTE: this is where the two unknowns live -- the wrapper layout and the
// entity prerequisites. See ss5 and ss7.

// ---- 3. size it, THEN fill it  (max before current) ---------------------
sub_121F2F0(ship, maxHP);   // 0x121F2F0, 36 bytes: v2 = 1.0f; if (a2 > 1.0f) v2 = a2;
                            // *(this+45 dwords) = +0xB4  -- floored at 1.0
//   +0xB4 must be set BEFORE the first setter call, because the setter
//   publishes  a2 / *(this+180)  and divides by it.
sub_1225A10(ship, hp);      // 0x1225A10, vtable slot 0x12C (thunk sub_12279B0)

// ---- 4. only now swap the entity's link --------------------------------
// the word is component+0x64 of the ghost's OWN component instance.
// Resolve the component instance (the lookup returns the VALUE, not the address):
void* oldShip = sub_1038330(ghostEntity, 0);          // what the engine would use today
// find the component whose dword at +0x64 == oldShip, by walking the ghost
// entity's component array with the same class-id-range match sub_1038330 uses,
// then:
*(void**)((char*)component + 0x64) = ship;

// ---- 5. do NOT free oldShip -------------------------------------------
// ~GcLShip (sub_121E8E0) releases ~30 refcounted handles plus the +0x4B0
// sub-object (sub_127FAE0). Freeing it here is a double-free risk unless you
// also null every other reference to it (see ss3.1). Leaking it is the safer
// default and costs 0xB70 + the handles' refcounts, permanently.
```

**Where the swap must happen.** At `component + 0x64` — a plain dword store. Not an array slot, not a
handle-table entry: there is no engine bookkeeping (refcount, event registration, hash) attached to
that word per any quote in this repo, which is why the swap is cheap *and* why it is invisible to
anything that already resolved `oldShip`.

---

## 3. Safety assessment

### 3.1 Two `GcLShips` for one visual entity — what leaks or double-frees

The old clone is reachable by at least four kinds of holder, all quoted:

| holder | evidence | fate after a naive swap |
|---|---|---|
| `component+0x64` | `[repo]` §1.1 | repointed — fine |
| the plugin's own cached `gcL` (`437F4470`) | `ship-ghost-hp.md` line 7, line 37 | **stale**; `WriteShipHullHPRaw` would keep writing a dead object's `+0xD0` |
| per-instance listener registrations at `this+292` | `gc-lship-construction.md` §6.2 (`v22 = *(this+292); v23 = &v22[*(this+0x12A)]`) | old ship keeps its listener array; the new ship has none, so hits on the ghost notify **neither** correctly |
| the global event queue publication | `sub_1082810()`, `*(v19+12) = 6`, `[repo]` §6.2 | once the new ship is bound and `+0x398 != 0`, the queue starts seeing a **second** ship bound to the same entity ⇒ duplicate damage events per hit |
| ~30 refcounted handles + the `+0x4B0` sub-object | `~GcLShip = sub_121E8E0`, `[repo]` §2 | if the component's own destructor later releases `+0x64`, it releases the **new** ship; the old one's handles are never decremented ⇒ permanent refcount inflation on whatever those handles point at |

**Answer to "leaks or double-frees":** with the swap-and-leak policy, **leaks** — 0xB70 bytes plus
~30 held references per ghost respawn. With swap-and-free, **double-free / use-after-free**, because
the plugin's cached pointer and any other holder are not enumerable from the evidence we have.
Neither is acceptable as a background process that respawns ghosts.

### 3.2 The bind depends on entity state nobody has checked

`sub_1234CE0` `[repo]`:

```
v3 = *(this + 3);                    // wrapper+0xC = the GcLShip
result = *(_DWORD **)(v3 + 164);     // the ENTITY at ship+0xA4
v5 = result[23];                     // entity + 0x5C
v6 = v5 ? *(_DWORD *)(v5 + 2292) : 0;
*(_DWORD *)(v3 + 1392) = v6;         // +0x570 = entity->[0x5C]->[0x8F4]
if ( v6 ) { ... }                    // every remaining write is INSIDE this branch
```

So on a duplicated entity:

* `entity+0x5C` must be non-NULL. If it is NULL the whole bind silently does nothing — the ship stays
  half-initialised and the setter is *no safer* than the raw write.
* `+0x570` becomes `entity->0x5C->0x8F4`. **If `EntityGroup::Duplicate` shallow-copied `+0x5C`,
  that is the LOCAL player's health component**, and every ghost hull update would publish
  `hp/max` into `*(localHealthComp + 0x32C)` — the player's own bar. That is the single most
  dangerous outcome in this whole design and it is currently unmeasured.
* `+0x578 = sub_193D8F0(entity+0x5C)` is what `sub_1220B60` dereferences at `+1372/+1376`. Bound, it
  is a real object; unbound, it is NULL and the refresh faults. This is the one precondition the bind
  genuinely fixes.
* `sub_1234CE0` also writes `ship+0x60 = sub_5200C0(ship+0x164, sub_10A9E80())` — a service/registry
  handle the ctor left zero. On a duplicate that call may return a *shared* service object; not
  audited.

### 3.3 The gate at `+0x398` may make the whole exercise moot

`sub_1225A10` and `sub_1220B60` are both gated on byte `+0x398` (`920`):

* `+0x398 == 0` ⇒ `sub_1220B60` is a **no-op** (no `+0xD8` tier, no `+0xD4` threshold, no tier event),
  and the HUD publish `*(v16+812) = hp/max` is skipped.
* `+0x398 != 0` ⇒ both run, and `+0x578` must be bound or it faults.

The ctor writes `+0x398 = 0` (`0x12244C5`), and **the function that sets it to 1 has never been
located** (`gc-lship-construction.md` UNPROVEN #3). So a ctor-built ghost ship, even perfectly bound,
gets you: the damage/heal asymmetry, the `+0x352 & 8` 1.0 floor, the `+0x352 & 1` invulnerability
early-out, the `sub_A014A0(this, dword_4DEAD5C | dword_4DEADE0, 0)` event, and the `+0x520` mirror —
**but not the HUD fraction and not the damage tiers** unless you also find and call whatever sets
`+0x398`. Setting it to 1 by hand on a ship the engine did not activate is exactly the "don't guess"
case this project bans.

### 3.4 The death event is a live side effect on a fake entity

The setter fires `sub_A014A0(this, dword_4DEAD5C, 0)` whenever the value reaches zero, and
`sub_1228260` re-fires it out of band. On a *duplicated* entity, that is a real "ship destroyed"
signal carrying a GcLShip whose entity the engine may not own a destruction path for. Observed once by
accident on the **player's** ship (`hull-hp-found.md` P4): crossing zero destroyed the GcLShip and the
respawn produced a *different* object. Whether the ghost tolerates that (or whether quest/AI logic
reacts to a phantom death) is unproven, and the raw write has never produced it.

---

## 4. Risk table

| # | risk | severity | proven? | mitigation |
|---|---|---|---|---|
| R1 | `+0x570` resolves to the **local player's** health component because `Duplicate` shallow-copied `entity+0x5C` ⇒ ghost hull moves the player's bar | **high, co-op-visible** | no — unmeasured | instrument: read `*(*(ghost+0x5C)+0x8F4)` and compare against the local ship's before any swap |
| R2 | bind silently no-ops (`entity+0x5C == NULL`) ⇒ ship half-initialised, setter no better than the raw write | medium | no | check `+0x570 != 0` and `+0x578 != 0` after the call; abort if either is 0 |
| R3 | wrapper type for `sub_1234CE0` is unidentified; a wrong stride feeds it a garbage `+0xC` and it dereferences `entity+0x5C` | **high (AV)** | no (`gc-lship-construction.md` UNPROVEN 6) | resolve the real call site in IDA before synthesising a wrapper |
| R4 | `+0x398` stays 0 ⇒ no HUD fraction, no tiers — the whole point of substitution is unattained | medium (value), low (risk) | yes, ctor writes 0 at `0x12244C5`; setter of 1 unfound | treat HUD/refresh as out of scope until `+0x398`'s setter is found |
| R5 | orphaned old clone: 0xB70 + ~30 refcounted handles leaked per ghost respawn | medium (unbounded over a session) | mechanism proven, rate not | swap-and-leak only if the ghost is spawned once per world; otherwise fix lifetime first |
| R6 | orphaned old clone freed by a second owner ⇒ double-free | **high (AV)** | no, holders not enumerable | never free `oldShip` from the plugin |
| R7 | stale cached pointers (the plugin's own `gcL`, the mod's `g_ghostSyncHP` sink) keep writing the orphan | medium (silent no-op) | yes — the path caches `gcL` per apply | re-resolve `gcL` through `sub_1038330` after any swap, every time |
| R8 | duplicate global-queue publication (`*(v19+12)=6`) if two bound ships target one entity | medium | mechanism quoted, call-site audit not done | swap strictly instead of adding; never keep both bound |
| R9 | phantom "ship destroyed" event (`dword_4DEAD5C`) on a duplicated entity | medium | event firing proven, consequences not | pin HP, or set `+0x352 & 1` on the ghost so damage is ignored entirely |
| R10 | allocator descriptor/allocator pairing wrong ⇒ wrong-size block or wrong heap | **high (heap corruption)** | `sub_A38120(off_28EC0BC, a2)` proven; the *allocator argument* at our call site is not | copy the allocator argument from `sub_120FD80`'s call site exactly |

---

## 5. What the raw write costs, permanently (if substitution is not adopted)

`WriteShipHullHPRaw` = `*(float*)(hobj + 0xD0) = hp`, with only a `-1e6 .. 1e7` sanity window
(`ghost-gating-maxhp-and-calls.md`, line 100). Per the quoted setter
(`hull-hp-found.md` §"The writer", `gc-lship-construction.md` §6.3) it permanently forfeits:

* the `+0x352 & 8` floor at 1.0 and the `+0x352 & 1` invulnerability early-out;
* the `sub_11F7070` floor absorption;
* the death event `dword_4DEAD5C` and the alive event `dword_4DEADE0` via `sub_A014A0`;
* the `sub_1220B60` refresh — so `+0xD8` tier and `+0xD4` threshold never move, and **damage tiers /
  hit reactions never fire on the ghost**;
* the HUD publish `*(*(this+1392)+0x32C) = hp/max` — **the ghost's bar cannot move even if one exists**;
* the event-queue publication `*(v19+12) = 6`, `*(v19+216) = hp/max`;
* the mirror at `+0x520`.

That cost is real but it is *bounded and already paid*: `ship-ghost-hp.md` line 69 states plainly that
**nothing consumes the ghost's value today** — the duplicate is render-only. Substitution buys
events/clamp/HUD that no current consumer reads, at the price of R1/R3/R6 (all AV or player-bar
corruption). The correct sequencing is therefore: prove R1/R3 first, then substitute; do not
substitute to obtain a feature nobody has built the consumer for.

---

## 6. The three checks that would flip the verdict

All three are read-only or one-line probes and none needs the full substitution in place.

1. **R1 (the blocking one).** On a live ghost: `p = sub_1038330(ghost, 0)`;
   `h = *(void**)(*(void**)(ghost + 0x5C) + 0x8F4)`. Compare `ghost+0x5C` and `h` against the local
   ship's. **PASS** iff both differ from the local ship's. If `ghost+0x5C == local+0x5C`, the whole
   approach is dead and the raw write is the correct permanent answer.
2. **R3.** In IDA, find the call site of `0x1234CE0` and read the actual wrapper type / stride. If the
   wrapper cannot be reproduced without engine-internal construction, the bind is not callable from a
   plugin and the verdict becomes **not substitutable**.
3. **R4.** Find the writer of byte `920` (`+0x398`). If it is set only by an engine activation path a
   duplicate never enters, HUD/tiers are unreachable and substitution's value collapses to
   "clamp + zero-event", which R9 argues against wanting.

---

## 7. UNPROVEN

1. **The intermediate between entity and `component+0x64` is inconsistent between the two repo
   records.** `hull-hp-found.md` says "a component's `+0x0C` attribute object … `*(clone+0x64)`";
   `ghost-identity-by-proxy.md` says "returns `component+0x64`". Both were read this session as text;
   **neither was re-decompiled**, and `sub_1038330` was not opened in IDA. The *decision* (single
   dword, single owner) holds under both readings; the exact path does not.
2. **No binary evidence was produced in this dispatch.** The read budget was exhausted (5/5) on the
   prior evidence files before IDA was opened. Everything above is a reconciliation of existing
   `[repo]` quotes plus the allocator/ctor/bind VAs already recorded in
   `gc-lship-construction.md` and `hull-hp-found.md`. No IDB was opened, so none had to be closed.
3. **`component+0x64` has no documented refcount/handle semantics.** "It is a plain dword store" is
   inferred from the lookup returning the *value*; no destructor for that component was read to
   confirm whether it releases `+0x64` (and by what path).
4. **R1 is the crux and is entirely unmeasured.** Whether `EntityGroup::Duplicate` (`0x503600`)
   deep-copies the `+0x5C` pointer or shares it was not determined. The only live datum is that the
   ghost's `GcLShip` was a *distinct* object, which proves the `+0x64` word was re-pointed at a new
   allocation — **not** that `+0x5C` was.
5. **Holder enumeration for `oldShip` is incomplete.** Four holder classes are quoted (§3.1); 72
   xrefs to `sub_1038330` exist and were not walked, so unknown callers may cache the pointer.
6. **The wrapper layout for `sub_1234CE0` (`{pad,pad,pad,ship}`) is a hypothesis** built from
   `v3 = *(this+3)` being a dword read at `+0xC`. It was not confirmed against a call site.
7. **`sub_A38120`'s second argument** (the allocator) at the `sub_120FD80` call site was not read in
   this session; R10 depends on copying it exactly.
8. **The setter of `+0x398` remains unfound** (`gc-lship-construction.md` UNPROVEN 3, still open).
