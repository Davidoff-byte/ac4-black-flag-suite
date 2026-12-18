# Perception candidate loop — who supplies `B` to the gates (plan item E5, follow-up)

**Job type:** static RE, read-only. Binary `AC4BFSP.exe`, base `0x400000`, IDB
`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64` (session `459095b5`, opened
and **closed** during this job). Sources: IDA MCP bytes (`get_int`, `lookup_funcs`) and the pre-decompiled
tree `C:\Users\Administrator\ac4-decomp\<VA>.c`. Every quote below is verbatim from the named file; tree
headers carry the VA and size.

**Headline:** the chain did **not** end at a candidate loop. `sub_1712270`'s `vtable[+8]` resolves to
**`sub_173E190`**, an *event / damage-reaction delegate* (it switches on the **class id of its argument**
and plays reaction animations), **not** a per-frame "iterate entities, apply gates" update. The byte-level
vtable read therefore **contradicts the premise** in `perception-predicate.md` §2.2 that this thunk is the
`PerceptionManager` step. What *was* established is the **shape of the candidate supply** for this family of
per-pair predicates: candidates are **4-byte entity handles drawn from a spatial-query result array**, and
the query object is **registered** with a broad-phase/listener before it produces any candidate.

---

## 1. The chain, step by step, and where it ended

### 1.1 `0x1712270` — thunk (`1712270.c`, size 5)

```c
// 0x1712270  sub_1712270  size=5
int __thiscall sub_1712270(void *this)
{
  return (*(int (__thiscall **)(void *))(*(_DWORD *)this + 8))(this);
}
```

Note the ABI consequence: the thunk forwards **only `this`**; any further argument the real callee reads comes
from whatever the caller left in the stack/registers. So the concrete callee depends entirely on **which
object's vtable** is at `this` — the thunk itself identifies nothing.

### 1.2 Which vtable belongs to the object that owns this callback — `0x1725460` (`1725460.c`, size 59)

```c
// 0x1725460  sub_1725460  size=59
_DWORD *__thiscall sub_1725460(_DWORD *this)
{
  *this = &off_26EE204;
  *(this + 3) = 0;
  *(this + 2) = off_26EE150;
  *(this + 4) = 0;
  sub_1B70940(this + 5);
  *(this + 1) = 0;
  *(this + 3) = this;
  *(this + 4) = sub_1712270;
  return this;
}
```

`*(this + 3) = this` is the self-pointer that the predicates read back as `*(ctx + 12)`
(`17255D0.c`: `v3 = *(_DWORD *)(a1 + 12)`), and `*(this + 4)` is the thunk — i.e. **the object built here is
exactly the kind of object whose update is `sub_1712270`**.

### 1.3 The vtable bytes (`0x26EE204`) — read from the IDB, not inferred

`ida_get_int` (`ty=u32`) at `0x26EE204`, decimal → hex, then `ida_lookup_funcs`:

| slot | bytes value | VA | function |
|---|---|---|---|
| `+0x00` | 24373184 | `0x173E7C0` | `sub_173E7C0` (size `0x3CA`) |
| `+0x04` | 24374160 | `0x173EB90` | `sub_173EB90` (size `0x16A`) |
| **`+0x08`** | **24371600** | **`0x173E190`** | **`sub_173E190` (size `0x5E9`)** |
| `+0x0C` | 24184416 | `0x1710660` | `sub_1710660` (size `0x23`) |
| `+0x10` | 24184464 | `0x1710690` | `sub_1710690` (size `0x23`) |
| `+0x14` | 24244224 | `0x171F000` | `sub_171F000` (size `0x27`) |

(The `0x26EE150` table referenced as `*(this+2)` is data, `0x1243A70`/`nullsub_25` at its first slots; not
read further.)

**So `sub_1712270(this)` → `this->vt[+8]` → `sub_173E190(this, a2)`.** That is the function the dispatch asked
to decompile. It is not a loop over entities.

---

## 2. `0x173E190` — what the callee actually is (`173E190.c`, size 1513)

### 2.1 It is an *event* handler: it class-tests its argument

```c
// 0x173E190  sub_173E190  size=1513
int __thiscall sub_173E190(int *this, int a2)
{
  ...
  if ( sub_A1D0D0((void *)a2) == 1743972456 || (result = sub_A1D0D0((void *)a2), result == -1686089828) )
  {
    result = *(this + 1);
    v4 = *(_DWORD *)(result + 8);          // the AI entity
    if ( v4 )
    {
      if ( *(_DWORD *)(v4 + 92) )          // entity+0x5C (the same chain the gates read)
      {
        if ( sub_133F550(*(_DWORD *)(result + 8)) || sub_15CFF50(v4) )
```

`sub_A1D0D0(a2)` is the class-CRC helper used all over this binary; the two constants are
`0x67F2E868` (1743972456) and `0x9B805F9C` (`-1686089828` as u32). The handler runs **only** for arguments of
those two classes — i.e. **`a2` is a message object, not an entity**. `v4 = *(*(this+1) + 8)` is the AI entity
the delegate is attached to, and `*(v4 + 92)` is `entity + 0x5C` — the same sub-object the perception gates
dereference — so this delegate lives on an AI entity.

### 2.2 It switches on the event subtype and drives *reactions*, not perception

```c
          v9 = *(_DWORD *)(a2 + 32);       // event subtype
          v35 = v9;
          sub_17106C0(v38, v4, a2);
          v39 = *(_DWORD *)(v38[1] + 28);
          switch ( v9 )
          {
            case 13:
              v11 = sub_1735B10();
              sub_F86CE0(v42, v4);
              v12 = sub_7B0BA0();
              sub_649FE0(v12);
```

```c
              if ( (*(_DWORD *)(v4 + 156) & 7) == 1 )
              {
                v24 = sub_133EFB0(v17);
                if ( v24 )
                {
                  switch ( *(_DWORD *)(v24 + 60) )
                  {
                    case 2:  sub_1135B90(v4, 729, 0); break;
                    case 3:  sub_1135B90(v4, 730, 0); break;
                    case 5:  sub_1135B90(v4, 731, 0); break;
                    case 7:  sub_1135B90(v4, 732, 0); break;
                    case 8:  sub_1135B90(v4, 733, 0); break;
```

`entity+0x9C & 7 == 1` is the same state dword the perception ladder reads (`perception-predicate.md` §2.3f,
class `8`/`1`), and the `729..733` family is an **animation/event id dispatch**. The tail calls are
`sub_1620350(v4, 9)`, `sub_15DB9F0(v4, v17)`, `sub_15DB310(...)`, `sub_16200F0(v4)` — reaction bookkeeping.

### 2.3 It dispatches *through* its own vtable — it is a base-class delegate

```c
              v15 = *(void (__thiscall **)(_DWORD *, int, int, char *, int *, bool))*v38;
              v40 = v36;
              v15(v38, a2, v4, &v43, &v40, (*(_BYTE *)(a2 + 28) & 8) != 0);
              ...
              (*(void (__thiscall **)(_DWORD *, int, int, char *, int *))(*v14 + 4))(v14, a2, v4, &v43, &v40);
```

`vt[0]` and `vt[+4]` are **overridden by the derived class** (`0x173E7C0`, `0x173EB90` are exactly those two
slots). So `0x173E190` is the **shared event body** of a delegate hierarchy whose concrete behaviour is in
`vt[0]`/`vt[4]`. There is **no container walk and no per-pair gate call** anywhere in it: no call to
`sub_14C3C90`, `sub_1766BC0`, `sub_17241C0`, `sub_17255D0`, and no loop over an entity array.

### 2.4 Consequence for the premise

`perception-predicate.md` §2.1 records `*(a1 + 1456) = sub_1712270` in the AI ctor (`0x6626C0`) and infers
that this is the `PerceptionManager` step. That inference is **not supported by the callee**: the thunk
dispatches to whatever vtable `this` carries, and for the one class whose ctor is quotable here
(`0x1725460`) that slot is an event delegate. `0x1137370` installs an object of that class at
`CSDamage + 0x5C` (`ship-health-write-site.md` §3.2), which fits the event-handler reading, and **not** a
per-frame perception sweep. Whether the AI engine passes *itself* as `this` (making `vt[+8]` the engine's
own step, a different function entirely) is **UNPROVEN** — see §6.

**This is the exact call chain followed, and where it ended:**
`0x6626C0` (stores `sub_1712270` at `a1+1456`) → `0x1712270` (`vt[+8]`) → vtable `0x26EE204` (bytes read from
the IDB) → `0x173E190` (level-4 event delegate body; switches on the argument's class id `0x67F2E868` /
`0x9B805F9C`; no candidate iteration).

---

## 3. What *does* supply candidates to this family of per-pair predicates

The per-pair proximity predicate `0x17255D0` is **installed as a callback** and fed from a **spatial query**,
not from a full entity walk. `0x174AF70` (`174AF70.c`, size 366) is the install/registration body; the same
thread of code that ends in `sub_1725720` (`CLCourtesanFlirt` — a flirt/scan action) shows the mechanism:

```c
// 0x174AF70  sub_174AF70  size=366
void __thiscall sub_174AF70(int this)
{
  v2 = *(_DWORD *)(this + 12);                      // ctx (the perception-filter-like object)
  *(_DWORD *)(this + 52) = this;
  *(_DWORD *)(this + 56) = sub_17255D0;             // <-- the per-pair predicate, installed
  sub_796370((void *)(this + 60), (int (__thiscall ***)(_DWORD))(this + 48));   // register with listener
  v3 = sub_7B0BA0();
  sub_777350((void *)(this + 60), v3);              // register with the global (broad-phase)
  if ( !*(_DWORD *)(v2 + 120) )                     // ctx+0x78 = mode; 0 -> nothing to do
    goto LABEL_16;
  v4 = *(_DWORD *)(v2 + 100);                       // ctx+0x64 = array of 4-byte handles
  v10 = v4 + 4 * *(unsigned __int16 *)(v2 + 106);   // ctx+0x6A = u16 count   -> end pointer
  if ( v4 != v10 )
  {
    while ( !sub_133FA50(v4) )                      // resolve/validate one handle entry
    {
      v4 += 4;
      if ( v4 == v10 )
        goto LABEL_5;
    }
    goto LABEL_16;
  }
```

and then the query sphere is placed on the predicate object and one entry is selected:

```c
  v5 = *(_DWORD *)(v2 + 92);                        // ctx+0x5C = observer entity
  if ( v5 )
    v6 = (int *)(*(_DWORD *)(v5 + 92) + 2184);      // (entity+0x5C)+0x888 = position pair
  else
    v6 = nullptr;
  *(_DWORD *)(this + 44) = v6;
  v7 = *v6;  *(_DWORD *)(this + 16) = *v6;
  v8 = v6[1]; *(_DWORD *)(this + 20) = v8;
  *(_DWORD *)(this + 24) = v7;  *(_DWORD *)(this + 28) = v8;
  sub_408D70((unsigned int *)(this + 16), *(float *)(v2 + 128));   // sphere: center + ctx+0x80 radius
  if ( *(_WORD *)(v2 + 106) )
  {
    v9 = sub_412340(0, *(unsigned __int16 *)(v2 + 106));           // rand(0, count)
    sub_1432710((volatile __int32 *)(this + 76), (__int32 *)(*(_DWORD *)(v2 + 100) + 4 * v9));
  }                                                                // # pick entry[i]
```

Read literally, the candidate supply is:

* **a handle array at `ctx+0x64`, 4-byte stride, `u16` count at `ctx+0x6A`** — the very container that
  `0x17255D0` tests as the "already known" set (`sub_15DFF10((unsigned __int16 *)(v3 + 100), (int *)(a3 + 12))`,
  i.e. `ctx+0x64` vs `candidate+0x0C`);
* each entry is a **handle**, validated/resolved by `sub_133FA50`;
* the candidate handed to the predicate is a **query-result record whose handle sits at `+0x0C`**
  (`0x17255D0`: `v4 = (int *)(a3 + 12)`);
* the search volume is a **sphere** built from the observer's position pair `(entity+0x5C)+0x888` and a
  radius, then **registered** (`sub_796370` / `sub_777350`) before it yields anything.

There is **no "for every entity in the world" walk** in any function read.

---

## 4. Verdict for a guest body

**Conditional — and the condition is spatial registration + handle identity, not faction and not "is player".**

* **(a) A true entity in the world** (a normal entity with an AI component, spawned by the mod): it is
  considered **iff** it is present in the handle array `ctx+0x64` / returned by the spatial query — i.e. it
  must exist in the game's entity/handle space and be inside whatever spatial structure the query object is
  registered against. Nothing in the gates read so far rejects it for being non-local (no "is player", no
  "is local", no network-id test appears in `0x14C3C90`, `0x1766BC0`, `0x17255D0`, `0x17241C0`, `0x101CE90`).
  Once it is a candidate, the gates are faction + radial distance + state bits, all of which a mod-spawned
  entity can satisfy.
* **(b) Our mirror/virtual body** (a body that is not a real entity in the host's handle space): **no**.
  Every path read is **handle-keyed** — `ctx+0x64` holds 4-byte handles, `sub_133FA50` validates them,
  `a3+0x0C` in the predicate is a handle, and the gates resolve handles to objects
  (`(*(int *)(*(_DWORD *)(a2 + 8) + 8) >> 31) & **(_DWORD **)(a2 + 8)`). A visual mirror with no handle has
  nothing to be enumerated as.

**(c) Insertion step:** the object that produces candidates is *registered* — `sub_796370(listener, &callbacks)`
and `sub_777350(listener, sub_7B0BA0())` in `0x174AF70` — and the sphere is set with `sub_408D70(this+16, r)`.
Whether the corresponding **perception** object needs a distinct "insert into cell/grid" call (rather than
this listener registration) is **UNPROVEN**: the perception registration body was not found (§6).

---

## 5. What this changes for the co-op design

* Do not assume a mod-spawned body is perceived just because it is an entity with a faction: the candidate
  supply is **a spatial query result set of handles**, and being in it is a prerequisite that has not been
  located.
* A mirror body will never be perceived through this path. If guest visibility is required, the guest must be
  a **real entity** in the host's world (real handle, real `+0x5C`, real position pair at
  `(entity+0x5C)+0x888`), or perception must be bypassed at the known-set/CSLineOfSight level.
* The single decisive live probe remains the one in `perception-predicate.md` §5: break at `0x17255D0`
  entry with the puppet spawned and log whether `a3+0x0C` ever resolves to the puppet. Per this job, add a
  second probe at `0x17241C0`/`0x1766BC0` entry, because the candidate may be dropped **before** the radius
  test.

---

## 6. UNPROVEN

1. **Which object the AI engine passes as `this`** to the callback stored at `a1+1456` in `0x6626C0`. If it
   passes the engine itself, `vt[+8]` is the engine's own step (unread) and `0x173E190` is irrelevant to
   perception. If it passes a node built by `0x1725460`, the "PerceptionManager" mapping in
   `perception-predicate.md` §2.1/§2.2 is **wrong** — the callee is an event delegate.
2. **The AI engine's vtable** (to resolve item 1) — not read.
3. **The perception manager's own registration/update body** — not located. The tree has no caller for
   `0x17241C0`, `0x1766BC0` or `0x17255D0` other than the flirt action `0x174AF70`; the IDA xref query for
   those addresses was attempted after the session had already been closed in the same call and returned an
   argument error, so **code xrefs were not obtained** (this is a tooling miss, recorded rather than papered
   over).
4. **Whether the handle array `ctx+0x64` is the perception known-set or a per-object candidate cache** — the
   shape matches (same offset used by `0x17255D0` as "already known"), but the two objects are different
   instances; identity not proven.
5. **The insertion call that puts a newly spawned entity into the spatial structure** the candidate query
   uses — not identified. `sub_796370`/`sub_777350` are *listener* registration, not per-entity insertion.
6. **`sub_133FA50`** (per-entry validity test, `while ( !sub_133FA50(v4) )` over 4-byte entries) — body not
   read; whether an unresolvable/stale handle is skipped or aborts the scan is unknown.
7. **Class ids** `0x67F2E868` / `0x9B805F9C` (`sub_A1D0D0` results in `0x173E190`) — not resolved to names;
   the "event delegate" reading of `0x173E190` rests on the class-id guard, the subtype `switch` on `a2+32`,
   and the `729..733` reaction dispatch, all quoted, not on a name.
8. The `0x26EE150` table (`*(this+2)` in `0x1725460`) — data table, first slot `nullsub_25`; not read.
