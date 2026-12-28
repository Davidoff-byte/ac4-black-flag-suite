> **STATUS: SUPERSEDED (2026-11-08)** — see `perception-predicate.md` + `perception-manager-step.md`. This file’s verdict was INCONCLUSIVE with “perception path not located”; it was located. Its refutation of the `Universe` observer route (`0x66F630` = entity tick registry) still stands.

# Perception route — can a mod puppet be registered so guards perceive it?

**Job type:** offline RE, evidence only. No source modified, game not launched.
**Binary:** `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`,
base `0x400000`, no ASLR (established fact, re-confirmed in every `pe_probe` header).
**Decomp tree:** `C:\Users\Administrator\ac4-decomp\` (128,340 `.c` files).
**Global Universe instance:** `dword_2AC1F70` (established below by call sites).

**Verdict: INCONCLUSIVE.** The `Universe` observer route (`0x66F630`) is **refuted** as a perception
registration path — it is the entity *tick* registry, and engine-created entities enter it automatically.
The perception path itself was **not** located; the single blocking unknown is whether `CSFightPerception`
collects targets by querying entities for `VisualTargetingComponent`, or from a service-owned list.
One experiment decides it (§6).

---

## 1. Observer-list semantics — confirmed / corrected

All four functions operate on **one** object (the `Universe`, `dword_2AC1F70`) with **two** tables:

| field | meaning | proof |
|---|---|---|
| `this+8` (ptr), `this+14` (u16 count), `this+12` (capacity, masked `0x3FFF`) | **weak** array — objects ticked per frame | `66F630` grows it, `6608A0`/`6609A0`/`657BE0` iterate it |
| `this+24` (ptr), `this+30` (u16 count) | **strong** table — handle set | `6609A0` searches it, `6608A0` fills it |

Both `6609A0` and `6608A0` reach the weak array as `*(this+8) + 4*(this+14)`, i.e. the *end* pointer,
and the strong table as `this+24`/`this+30` — so the two tables are distinct members of one object.
`0x18` = 24 and `0x1E` = 30, so the strong table is at `Universe+0x18` as the project notes state.

### Dispatch-slot map (all confirmed by reading the bodies)

| slot | VA offset | dispatched by | meaning (from body) |
|---|---|---|---|
| `+0x38` | 56 | `66F630` | `(v3, Universe)` — new weak member is told its Universe |
| `+0x3C` | 60 | `657BE0` | `()` — per-frame tick |
| `+0x48` | 72 | `66F630` | `()` — registration finalise, only if `sub_45BED0()` is false |
| `+0x54` | 84 | `66F630` (backfill), `6608A0` | `(entity)` — "this entity joined" |
| `+0x58` | 88 | `6609A0` | `(entity)` — "this entity left" |

So the project note "`0x66F630` notifies entries via `vtbl+0x54`" is **correct** (0x54 = 84), and
"`0x657BE0` blind dispatch of `vtbl+0x3C`" is **correct** (0x3C = 60).

### `0x66F630` — insert (quoted, the decisive lines)

```c
v3 = (*(int *)(*(_DWORD *)a2 + 8) >> 31) & **(_DWORD **)a2;   // resolve weak handle -> object
(*(void (__thiscall **)(int, int))(*(_DWORD *)v3 + 56))(v3, this);   // +0x38: on-set-universe
...
v7 = *(unsigned __int16 *)(this + 14) + 1;                     // grow weak count
*(_WORD *)(this + 14) = v7;
v8 = (_DWORD *)(v6 + 4 * v7 - 4);                              // slot = base + 4*(count-1)
*v8 = *(_DWORD *)a2; _InterlockedExchangeAdd((...)(v9 + 8), 1u);  // store handle, ++refcount
sub_66D160(*(this + 8), (base + 4*count), (4*count)>>2, 0);     // re-sort the weak array
v10 = sub_554FA0();
for ( i = sub_554FB0(); v10 != i; v10 += 4 )                    // backfill
  (*(...)(*(_DWORD *)v3 + 84))(v3, resolved_element);           // +0x54 for every existing item
...
return (*(...)(*(_DWORD *)v3 + 72))(v3);                        // +0x48 finalise
```

Two facts that matter and were **not** in the project notes:

1. **The backfill source is a different global.** `sub_554FA0`/`sub_554FB0` are
   `*(dword_2AC1630 + 60)` and `... + 4* (*(u16*)(dword_2AC1630+66))` — i.e. a list at
   `[0x2AC1630]+0x3C` (count at `+0x42`). That is **not** `dword_2AC1F70` (the Universe).
   Verbatim:

```c
// 0x554FA0
return *(_DWORD *)(dword_2AC1630 + 60);
// 0x554FB0
return *(_DWORD *)(dword_2AC1630 + 60) + 4 * *(unsigned __int16 *)(dword_2AC1630 + 66);
```

2. **`0x66F630` has exactly one caller, and it is the entity-creation path.** A whole-tree scan for
   `sub_66F630` finds the definition plus one call:

```c
// 0x6DED70  (a __cdecl free function, not a method)
v4 = sub_A0BE50(a1, a2, 0);              // build handle from (a1, a2)
sub_66F630(dword_2AC1F70, (int)&v4);     // <-- the only insertion into Universe+0x08
```

and `0x6DED70` is in turn **not called directly** — its address is stored into a deferred-work
descriptor and consumed by `sub_5A8A60`:

```c
// 0x6E6BB0  (entity creation)
LODWORD(v8) = sub_6E6B40;  v10 = sub_97CE30;
sub_5A8A60(&v8, a1, a2, 0);              // stage 1
...
LODWORD(v8) = sub_6DED70;  v10 = sub_97CE30;
sub_5A8A60(&v8, a1, a2, 0);              // stage 2 -> Universe weak register
```

⇒ **An entity created through the normal engine path is inserted into `Universe+0x08` automatically.**
`0x66F630` is therefore an *entity registration* routine (create → tick registry), **not** a perception
registration routine. Hand-calling it on a puppet would at best be a no-op double-insert.

### `0x6608A0` — the "ticks nothing" note: half right, and the correction is precise

```c
if ( a2 && *(_DWORD *)(a2 + 2176) <= 1u )          // only while entity state <= 1
{
  v4 = sub_A0BDE0(0, 0, a2); result = sub_15DFF10(&v10); v5 = (result == 0);   // "already known?"
  ...
  if ( v5 )                                        // only if newly added
  {
    v7 = sub_A0BDE0(0, 0, a2); a2 = v7;
    sub_1401BB0(&a2, 0);                           // <-- insert into STRONG table
    ...
    for ( i = v8 + 4 * count; v8 != i; v8 += 4 )   // iterate WEAK array
      if ( resolved )
        (*(...)(resolved + 84))(resolved, v6);     // <-- +0x54 notify each weak observer
  }
}
```

**Refuted as stated, confirmed in substance:**
- It does **not** insert into the weak array, and it never dispatches `+0x3C` — so it does not *tick*
  anything. ✔ the project's correction is right about ticking.
- But it is **not inert**: it writes the entity flag `*(entity+0x880) = 1`, inserts the entity into the
  **strong** table at `Universe+0x18` (`sub_1401BB0`), and dispatches `+0x54` — i.e. **each weak
  observer is explicitly told "this entity now exists"**. That is a broadcast, and it is the single most
  useful hook if a perception service turns out to be a weak observer.
- Its only caller is `0x7224F0`, an entity *activation* function (`*(a1+2056)`, `*(a1+2176)=1`,
  `sub_5DA910`, `sub_678D40`, `sub_9F9460`), which passes the entity `a1` — consistent with the
  `a2+2176` guard above.

### `0x6609A0` — removal (strong-table lookup, then `+0x58`)

```c
result = sub_A0BDE0(0, 0, a2);
v4 = *(this + 24); v5 = &v4[*(u16*)(this + 30)];     // search STRONG table
... v6 = matching slot ...
if ( v6 ) {
  sub_11B44C0((v6 - *(this+24)) >> 2);               // erase from strong table
  for ( i = ...; v7 != i; v7 += 4 )                  // iterate WEAK array
    (*(...)(resolved + 88))(resolved, a2);           // +0x58 "entity left"
}
```

### `0x657BE0` — frame tick (whole body)

```c
result = *(unsigned __int16 *)(this + 14);
v2 = *(_DWORD *)(this + 8);
for ( i = v2 + 4 * result; v2 != i; v2 += 4 ) {
  result = **(_DWORD **)v2 & (*(int *)(*(_DWORD *)v2 + 8) >> 31);
  if ( result )
    result = (*(...)(*(_DWORD *)result + 60))(result);   // +0x3C per weak member
}
```

Caller `0x467CE0` brackets it, so it is one phase inside a begin/end frame sequence:

```c
sub_657CA0(dword_2AC1F70);          // begin
sub_657BE0(dword_2AC1F70);          // <-- phase: tick all weak members
...  for (v0 = sub_554FA0(); v0 != sub_554FB0(); v0 += 4) sub_7187E0(resolved);
sub_657C10(dword_2AC1F70);          // end
```

Whether there are exactly five such phases is **not** established here — I read only this bracket.

---

## 2. Vtable dumps (raw, read from `.rdata` via `pe_probe.py`)

Dumps are exactly the bytes requested: 128 bytes for `CSFightPerception`, 64 for the rest.
`0x01243A70` / `0x01426100` / `0x006C7780` / `0x017591A0` / `0x0169EB60` recur as *stub / purecall /
RTTI-ish* constants across unrelated classes and carry no per-class meaning.

### `CSFightPerception` @ `0x026F0AB0` (verified ctor: `0x017651A0` writes `&off_26F0AB0`)

```
+0x00 0x017651A0   +0x04 0x01243A70   +0x08 0x01758B60   +0x0C 0x0175ED40
+0x10 0x01243A70   +0x14 0x01758B90   +0x18 0x006C7780   +0x1C 0x0162AB50
+0x20 0x017703A0   +0x24 0x0162AB00   +0x28 0x01243A70   +0x2C 0x01243A70
+0x30 0x006C7780   +0x34 0x01426100   +0x38 0x01426100   +0x3C 0x017B7DF0
+0x40 0x017652F0   +0x44 0x01243A70   +0x48 0x017593C0   +0x4C 0x0175FA80
+0x50 0x01243A70   +0x54 0x017593F0   +0x58 0x006C7780   +0x5C 0x01759400
+0x60 0x01426100   +0x64 0x01426100   +0x68 0x01243A70   +0x6C 0x01243A70
+0x70 0x006C7780   +0x74 0x01426100   +0x78 0x01426100   +0x7C 0x017591A0
```

Ctor body (whole relevant part):

```c
// 0x17651A0
v3 = *((_WORD *)this + 5) == 0;
*this = (unsigned int)&off_26F0AB0;
if ( !v3 ) sub_9FDE20(this);
sub_1043260(this + 24);        // init container at this+0x60  <-- its target set
sub_608DA0(this);
```

### `CSDanger` @ `0x026DDD28`

```
+0x00 0x01639220   +0x04 0x01243A70   +0x08 0x0162AB10   +0x0C 0x0162FFD0
+0x10 0x01243A70   +0x14 0x0162AB40   +0x18 0x006C7780   +0x1C 0x0162AB50
+0x20 0x0164CAA0   +0x24 0x0162AB00   +0x28 0x01243A70   +0x2C 0x01243A70
+0x30 0x006C7780   +0x34 0x01426100   +0x38 0x01426100   +0x3C 0x017B7DF0
+0x40 0x016392C0   +0x44 0x009F0AB0   +0x48 0x0162AC70   +0x4C 0x016302B0
+0x50 0x01243A70   +0x54 0x0162AD10   +0x58 0x006C7780   +0x5C 0x016392F0
+0x60 0x01243A70   +0x64 0x01243A70   +0x68 0x0169EB60   +0x6C 0x01243A70
+0x70 0x006C7780   +0x74 0x017591A0   +0x78 0x01243A70   +0x7C 0x01243A70
```

### `CSLineOfSight` @ `0x0268D130` — **vtable is only 16 slots; strings follow**

```
+0x00 0x0103D220   +0x04 0x01243A70   +0x08 0x01002590   +0x0C 0x01002600
+0x10 0x01243A70   +0x14 0x00FFD4B0   +0x18 0x006C7780   +0x1C 0x0138E100
+0x20 0x0103EC30   +0x24 0x01038E90   +0x28 0x00FFD450   +0x2C 0x00FFD480
+0x30 0x006C7780   +0x34 0x01426100   +0x38 0x01426100   +0x3C 0x017B7DF0
+0x40 0x00650073 0x00540074 ...   <-- UTF-16, not pointers
```

Decoded UTF-16 at `+0x40`: `SetTargetCosFirePending`, `SetTargetSetCurrentPag`, `SetTargetClearFireIn…`
(reading continues past the dump). **Consequence: do not index `CSLineOfSight` past `+0x3C`** — anything
there is string data. Also note `+0x38`/`+0x3C` here (`0x01426100`, `0x017B7DF0`) are the same
purecall-ish constants seen in the other vtables, so `CSLineOfSight`'s real interface ends at `+0x2C`.

### `CSrvTargeting` @ `0x026D3840` (three embedded vtables/descriptors)

```
+0x00 0x0153C890   +0x04 0x01243A70   +0x08 0x01A65030   +0x0C 0x01530B40
+0x10 0x01243A70   +0x14 0x01529560   +0x18 0x006C7780   +0x1C 0x0138E100
+0x20 0x01426100   +0x24 0x01426100   +0x28 0x01243A70   +0x2C 0x01243A70
+0x30 0x006C7780   +0x34 0x01426100   +0x38 0x01426100   +0x3C 0x017B7DF0
+0x40 0x0153C9A0   +0x44 0x01243A70   +0x48 0x01243A70   +0x4C 0x00678550
+0x50 0x01243A70   +0x54 0x009EE670   +0x58 0x006C7780   +0x5C 0x01426100
+0x60 0x0154D140   +0x64 0x01556580   +0x68 0x01243A70   +0x6C 0x00000000
+0x70 0x0153CA40   ...  (a second near-identical block follows at +0x70)
```

The `0x01A65030` / `0x01530B40` pairs repeat at `+0x08` and `+0x78`, and `+0x6C` is a `NULL` terminator —
this is a **list of per-type vtable blocks** (one per targeting flavour), not a single flat vtable.

### `VisualTargetingComponent` @ `0x02593FB0`

```
+0x00 0x0090EF50   +0x04 0x009F0AB0   +0x08 0x0090EE30   +0x0C 0x0090F5F0
+0x10 0x01243A70   +0x14 0x0090CC60   +0x18 0x006C7780   +0x1C 0x00970E30
+0x20 0x01243A70   +0x24 0x01243A70   +0x28 0x0169EB60   +0x2C 0x01243A70
+0x30 0x006C7780   +0x34 0x017591A0   +0x38 0x01243A70   +0x3C 0x004092C0
+0x40 0x017591A0   +0x44 0x0090CC80   +0x48 0x00D1B650   +0x4C 0x01243A70
+0x50 0x01243A70   +0x54 0x0090CC70   +0x58 0x00871CE0   +0x5C 0x00871D00
+0x60 0x01426100 ... +0xC4 0x006C7780
+0xC8 "GlowTextureY"  +0xD8 "GlowTextureX"  +0xE8 "GlowTextureDownscale"
```

`0x0090EF50` is the **destructor**, not the constructor — it releases `*(this+0x98)` and calls
`sub_876870`:

```c
_DWORD *__thiscall sub_90EF50(_DWORD *this, char a2) {
  v3 = *(this + 38);                 // +0x98
  *this = &off_2593FB0;
  if ( !_InterlockedDecrement((v3 + 4)) && (((&loc_FFFFF9 + 6) & *(v3 + 8)) == 0) ) sub_A094D0(v3);
  sub_876870(this);
  if ( (a2 & 1) != 0 ) operator delete(this);
  return this;
}
```

Only `90EF50.c` in the whole tree references the literal `2593FB0`, so **the VTC constructor is
inlined into its owner** and does not appear as a separate `off_2593FB0` writer. That is why a
"who creates a VTC" scan returns nothing — see §5.

---

## 3. Perception registration path — what the search produced

Whole-tree scans (128,340 files, case-insensitive, `--no-ignore`) for the vtable literals:

| pattern | hits |
|---|---|
| `2593FB0` (`VisualTargetingComponent`) | 1 — `90EF50.c:7 *this = &off_2593FB0;` (dtor) |
| `26F0AB0` (`CSFightPerception`) | 1 — `17651A0.c:7 *this = (unsigned int)&off_26F0AB0;` (ctor) |

No function in the tree holds a second reference to either vtable, so there is **no visible
`AddTarget` / `Register` helper that names them**. The perception containers are fed from inside
service code that reaches them through its own object pointer, not through a named global — which is
exactly why a grep for `AddTarget`/`Register` is unproductive on a stripped binary.

What **is** established about the entity→world pipeline:

1. Creation: `0x6E6BB0` → deferred `0x6E6B40` then `0x6DED70` → `0x66F630(Universe, handle)` = insert
   into `Universe+0x08` (**automatic**, §1).
2. Activation: `0x7224F0` → `0x6608A0(Universe, entity)` = `*(entity+0x880)=1`, strong-table insert,
   `+0x54` broadcast to every weak observer (**automatic**).
3. Per frame: `0x467CE0` → `0x657CA0` / `0x657BE0` / `0x657C10` = tick every weak observer via `+0x3C`.
4. `0x606C70` — called from activation with `(entity_handle, ?, entity)`. It builds a **pair of functor
   structs** and a query object, stores the result at `entity+0x50`, marks entries of `entity+0x28`
   (`count` at `+0x34`) with `+0x10 = 1`, and stores `sub_7DC140(&a3+3)` at `entity+0x48`:

```c
// 0x606C70 (abridged, verbatim ordering)
v14[0] = sub_606500; v16 = sub_736010; v11[0] = sub_606380; v13 = sub_15CAC50;
v4 = sub_733E70(v11, v14);                              // build comparators/query
v5 = *(unsigned __int16 *)(a1 + 34);
for ( *(_WORD *)(a1 + 50) = v4; v6 < v5; ++v6 ) {        // a1+50 = query id, a1+28/34 = array
  v7 = *(int **)(*(_DWORD *)(a1 + 28) + 4 * v6);
  for ( i = *v7 + 20 * *((unsigned __int16 *)v7 + 3); v8 != i; v8 += 20 )
    *(_DWORD *)(v8 + 16) = 1;
}
HIBYTE(a3) = 1;
*(_BYTE *)(a1 + 48) = sub_7DC140((char *)&a3 + 3);
```

This initialises **per-entity perception state** (a query/candidate descriptor), and it runs on the
normal activation path — again, automatic, not a mod obligation.

**Conclusion for §3:** no function was found that "takes an entity and inserts it into a perception or
targeting list" by name. Every list-participation found so far is *lifecycle-driven*. That shifts the
question from "which register call do I make" to "what does the puppet have to *be*" (§4).

---

## 4. What a Human needs for perception

Three candidate shapes, each judged only on what was read:

**(a) Component attached via `AddComponent` (`0x504F60`) — NOT PROVEN, and not disproven.**
I did not get to read `0x504F60` or any caller within budget. What I *do* have: `VisualTargetingComponent`
exists as a real class with a vtable (`0x2593FB0`), a size of at least `0x9C` (`*(this+0x98)` is used by
its dtor), and its ctor is **inlined** (no `off_2593FB0` writer besides the dtor). An inlined ctor is
consistent with the component being created inside another class's constructor/factory rather than via a
public `new VTC`, which is what a mod would need. That is suggestive, **not** proof.

**(b) Service registration — NOT PROVEN.** `CSrvTargeting` (`0x26D3840`) is structured as a list of
per-type vtable blocks rather than a service with a single `Add` slot, so a direct "register with the
targeting service" call was not identified.

**(c) Observer-list insert — REFUTED as the perception mechanism.** See §1: `Universe+0x08` is the
tick registry, populated by entity creation, and `+0x54` is a generic "entity joined" broadcast. Putting
the puppet there would change *when it is ticked*, not *whether it is seen*. It is also already done for
free when the puppet is created through the normal path.

**What is actually proven to gate visibility:** nothing yet — I have not read the code that populates
`CSFightPerception`'s container at `this+0x60` (`sub_1043260` init only). Until that is read, any claim
that "the puppet is invisible because it lacks a `VisualTargetingComponent`" would be a hypothesis.

---

## 5. Verdict

**INCONCLUSIVE.** Not NOT-FEASIBLE — the puppet is auto-registered into the world tick pipeline (§3.1–
3.3) and that part needs no mod action; nor FEASIBLE — the call sequence that makes `CSFightPerception`
consider an entity was not located, and the `VisualTargetingComponent` link is unproven.

**Corrections this job establishes against the project notes:**
1. `0x6608A0` "ticks nothing" — **imprecise but directionally right.** It does not tick (`+0x3C` never
   dispatched, weak array never appended). It *does* insert into the strong table and broadcast `+0x54`.
2. `0x66F630` is **not** a perception/observer registration. It is the entity-create → tick-registry
   insert, and its backfill source is `[0x2AC1630]+0x3C`, a *different* global from the Universe.
3. `CSLineOfSight`'s vtable is only 16 slots; `+0x40` onward is UTF-16 string data.

### The one experiment that decides it

Hook **`0x6608A0`'s `+0x54` dispatch** (`mov eax,[ecx]; call [eax+0x54]` inside the `if (v5)` branch)
and log the vtable pointer of every weak observer. Then spawn the puppet and watch:
- **If an observer resolves to `0x026F0AB0` (`CSFightPerception`)**, perception already learns about the
  puppet at activation, and the defect is downstream (the service's own query rejecting it) → next step is
  `CSFightPerception`'s `this+0x60` container, not registration.
- **If no observer matches any of the five perception vtables**, perception is fed by its own world query,
  and the deciding read is the function that writes `[CSFightPerception+0x60]` → then compare which
  component/flag it tests against the puppet.
Either branch is a single breakpoint plus one log line; no game-code change needed.

---

## 6. UNPROVEN list

- Whether `CSFightPerception` collects targets by querying entities for `VisualTargetingComponent`, or
  from a service-owned list. **Not read.**
- That `0x504F60` (`AddComponent`) is the mechanism by which a `VisualTargetingComponent` is attached.
  `0x504F60` **was not read** in this job.
- Whether the puppet's `BhvAssassin` already carries a `VisualTargetingComponent`. **Not checked** — would
  require a live memory read of the puppet's component list.
- The identity/semantics of the `0x2AC1630` global and its `+0x3C` list (count `+0x42`). Only its
  accessors were read; the owning class was not resolved.
- Whether `0x467CE0` really has five observer phases. Only one bracket
  (`657CA0` → `657BE0` → entity loop → `657C10`) was read.
- Meaning of vtable slot `+0x48` on the observer interface — inferred as "finalise" from argument count
  and position, **not** from a named symbol or a decompiled body.
- `CSDanger` (`0x026DDD28`) and `CSrvTargeting` (`0x026D3840`) slot semantics: dumped, **not** read.
- Whether the `0x01243A70` / `0x01426100` / `0x006C7780` / `0x017591A0` / `0x0169EB60` constants are
  purecall stubs or shared no-ops. Assumed from repetition across unrelated classes; **not verified**.
