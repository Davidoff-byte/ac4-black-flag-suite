# Registration driver — is `sub_12350A0` generic, or naval-only?

Static RE, SP idb `ref\ida\AC4BFSP.exe.i64` (sha256 `bc11ad79…ab5150`), base `0x400000`, 131,573
functions. Session `0fa74b4c`, closed with `idb_close(save=true)`. All xrefs taken with `limit=300`
(rule 10: `xref_count` is capped at the limit; a count of "1" below was re-checked by also querying the
thunk and the data slot, so "exactly one caller" is *not* an artifact of the cap).

---

## 0. CORRECTION (2026-11-10) — the "no character path" conclusion is superseded

§4 and §5 below state that no generic character *registration* path exists. That conclusion is **superseded**
for the same reason the "no character spawn / zero call sites" verdict was method-invalid: it rests on a
pointer search that cannot find a descriptor that arrives from data.

- The construction primitive `sub_A38120(desc, 0)` has **6064** code call sites (not zero), spanning
  `0x40A730` → `0x19A9740` (`xref_query` on `0xA38120`).
- At every sampled call site the descriptor is loaded from a global pointer slot (`off_XXXXXX`), never an
  immediate `push <descriptor_addr>`. E.g. `sub_40A730: sub_A38120((int)off_27433D0, a2)` with
  `off_27433D0 = 0x2744b30` (see `streaming-spawn-path.md` §3).
- The earlier "no stored pointer to `CharacterActor`" used both the wrong address (`0x0275450C` = the
  class-id *field*; the class-info is `0x027544F8`) and wrong byte patterns (`F8 44 75 00` / `F8 44 35 02`;
  correct is `F8 44 75 02`) — see `streaming-spawn-path.md` §0.

What **still** stands: `sub_12350A0` itself is register-not-spawn, naval-only, and single-caller for the
naval table (`sub_109B500`). What falls: the inference from "no stored descriptor pointer" to "no character
path exists". The class-id → descriptor resolver and the character-side manager insert remain **UNPROVEN**,
not **NEGATIVE**. Full chain: `streaming-spawn-path.md`.

---

## 1. `sub_12350A0` in full

`int __thiscall sub_12350A0(_DWORD *this)` — 0x305 bytes. Quoted verbatim from `decompile` (address
markers elided):

```c
int __thiscall sub_12350A0(_DWORD *this)
{
  _DWORD *v2; // edi
  int v3; // eax
  int v4; // ebx
  ...
  int savedregs; // [esp+20h] [ebp+0h] BYREF

  v2 = (_DWORD *)*(this + 3);
  *(this + 4) = 0;
  sub_109B500(v2[348], (int)&savedregs, v2[41]);
  v3 = (*(int (__thiscall **)(_DWORD *, _DWORD *))(*v2 + 464))(v2, v24);
  v4 = (*(int *)(*(_DWORD *)v3 + 8) >> 31) & **(_DWORD **)v3;
  v5 = v24[0];
  if ( !_InterlockedDecrement((volatile signed __int32 *)(v24[0] + 4)) && (*(_DWORD *)(v5 + 8) & 0xFFFFFF) == 0 )
    sub_A094D0(byte_4DD5FA0, v5);
  if ( v4 )
    v6 = sub_1906210(*(_DWORD *)(dword_4DE6D48 + 928));
  else
    v6 = 1;
  v7 = *v2;
  v2[373] = v6;
  v8 = *(unsigned __int8 (__thiscall **)(_DWORD *))(v7 + 264);
  v2[51] = 0;
  if ( v8(v2) )
    sub_1220960(1, 0);
  v9 = sub_6F5F70(v2[41]);
  v23 = v9;
  sub_15442E0(&v23);
  v24[1] = *(_DWORD *)(*(this + 3) + 32);
  if ( v9 )
  {
    v15 = dword_4E04A20;
    v10 = sub_6F5F70(v2[41]);
    sub_5071A0(v2, v10, v15, 2);
  }
  v24[0] = sub_128C950();
  v16 = *(_DWORD *)(sub_191D840() + 20);
  if ( sub_507020(this, v24[0], v16) == 1 )
    sub_FC1E60(v24[0], v16);
  v24[0] = sub_128C890();
  v17 = *(_DWORD *)(sub_1046220() + 20);
  if ( sub_507020(this, v24[0], v17) == 1 )
    sub_1234440(v24[0], v17);
  v24[0] = sub_5B9CF0();
  v18 = *(_DWORD *)(sub_45B010() + 20);
  if ( sub_507020(this, v24[0], v18) == 1 )
    sub_1190B10(v24[0], v18);
  v24[0] = sub_128C8F0();
  v19 = *(_DWORD *)(sub_1390380() + 20);
  if ( sub_507020(this, v24[0], v19) == 1 )
    sub_12345B0(v24[0], v19);
  v24[0] = sub_128C8F0();
  v20 = *(_DWORD *)(sub_152AB20() + 20);
  if ( sub_507020(this, v24[0], v20) == 1 )
    sub_1234720(v24[0], v20);
  if ( *((_BYTE *)v2 + 920) || *((_BYTE *)v2 + 921) )
  {
    v24[0] = sub_128C8F0();
    v21 = *(_DWORD *)(sub_12B42F0() + 20);
    if ( sub_507020(this, v24[0], v21) == 1 )
      sub_1234890(v24[0], v21);
    v24[0] = sub_128C8F0();
    v22 = *(_DWORD *)(sub_169E200() + 20);
    if ( sub_507020(this, v24[0], v22) == 1 )
      sub_1234A00(v24[0], v22);
    if ( !*((_BYTE *)v2 + 922) )
      sub_11F7260(v2);
  }
  v25 = 1;
  sub_1211B40(&v25);
  if ( (unsigned __int8)sub_56B270(10) )
  {
    v11 = (*(int *)(v2[40] + 8) >> 31) & *(_DWORD *)v2[40];
    if ( v11 )
      v12 = (*(int (__thiscall **)(int))(*(_DWORD *)v11 + 56))(v11);
    else
      v12 = v2[39];
    if ( v12 == 11 )
    {
      v13 = sub_15357F0(67);
      if ( v13 )
        v2[84] = sub_409870(v13);
    }
  }
  return sub_A014A0(v2, dword_2ABE90C, 0);
}
```

### 1.1 What the fields are

- **`this`** is a *wrapper*; the actual entity is **`v2 = this[3]`** (offset 12). The function does **not**
  allocate or construct the entity — it reads a pre-existing entity pointer out of `this+3` and registers it.
- **`v2[41]`** = entity id, byte offset `0xA4`. Matches `GcLShip+0xA4` (BLOCKER-RE-TRIAGE §4: the entity
  handle, `{-1,0}` post-ctor, set by `sub_6C7EE0`).
- **`v2[348]`** = the manager, byte offset `0x570` = `1392`. This is the **naval registry struct** from
  band-inventory §3: array base `+0x3E8`, capacity `+0x3EC & 0x3FFF`, count `+0x3EE`, element stride `0xD0`.
  `sub_109B500(manager, &savedregs, id)` is the insert that increments `+0x3EE`.
- **The "component batch"** is **not a loop over a list**. It is a hardcoded sequence of **5 + 2 conditional**
  pairs, each: *get a lazily-constructed singleton instance* (`sub_128C950`/`sub_128C890`/`sub_5B9CF0`/
  `sub_128C8F0` — the latter two shared), *read a class id from a class-info pointer at `+20`*
  (`sub_191D840`/`sub_1046220`/`sub_45B010`/`sub_1390380`/`sub_152AB20`/`sub_12B42F0`/`sub_169E200`), then
  `sub_507020(this, instance, class_id)` as a gate, then a per-component binder `sub_1234xxx`/`sub_FC1E60`/
  `sub_1190B10`. The `+2` are gated on bytes `v2+920`/`v2+921` (`0x398`/`0x399`).
- The class-id getters are all `return off_…;` (e.g. `sub_191D840` → `off_2A36FC0`); the instance getters are
  all lazy singletons (`sub_128C8F0` → `dword_4DED348`, alloc on first call).

### 1.2 Does it take an entity pointer, or build one?

**Takes one.** `this[3]` must already hold a live entity with a valid vtable (slots `+464`/`+264` are called
on it) and an id at `+0xA4` that `sub_6F5F70` resolves. `sub_12350A0` is *registration*, not *spawn*.

---

## 2. Generic or naval? — callers

`xrefs_to 0x12350A0` (limit 300) → **exactly one** code xref: thunk `sub_1236130` (`call sub_12350A0; retn 4`).
`xrefs_to 0x1236130` → **exactly one** xref, a **data** reference at `0x26a1610` — a **vtable slot**.

So `sub_12350A0` is a **virtual method**, dispatched through a vtable, not a free function a mod can just
call. The adjacent slot `0x26a1614` holds the thunk `sub_1236140` → `sub_12353B0`, which is the **deregister
twin**:

```c
int __thiscall sub_12353B0(_DWORD *this)
{
  v2 = *(this + 3);
  sub_107D1D0(*(_DWORD *)(v2 + 1392), *(_DWORD *)(v2 + 164));   // same manager 0x570, id 0xA4
  if ( sub_6F5F70(*(_DWORD *)(v2 + 164)) )
    sub_506F30(v2, sub_6F5F70(...), dword_4E04A20);
  // ... the SAME 5+2 component batch, via sub_52BEE0 (detach gate) + sub_1190C80 (unbind)
}
```

`sub_107D1D0` is the `+0x3EE` **decrement** (deregister) from band-inventory §3. So slots `0x26a1610`/
`0x26a1614` are a **register/unregister virtual pair on one class**, and `sub_12350A0` lives inside the
naval band2 (`0x1200000–0x12A0000`, the `GcLShip` region).

Decisive xref counts:

| target | role | xrefs | caller |
|---|---|---|---|
| `sub_109B500` | naval entity→manager **insert** (`+0x3EE++`) | **1** | `sub_12350A0` only |
| `sub_107D1D0` | naval entity→manager **remove** (`+0x3EE--`) | 1 (via twin) | `sub_12353B0` |
| `sub_1234440`/`sub_12345B0`/… | per-component binders | **1 each** | `sub_12350A0` only |
| `sub_506570` | component-array **append** primitive | 2 | both from `sub_507020` |
| `sub_507020` | component **attach gate** | **214** | whole binary, `0x5EF570`→`0x1CB8C90` |

So the *entity→manager* registration (`sub_109B500`) is **naval and single-caller**: the `+0x3EE` table is
the naval entity table and only `sub_12350A0` inserts into it. There is no second registration path into that
manager.

---

## 3. The generic layer that *does* exist

The one genuinely generic primitive is the **component-attach gate**:

```c
int __stdcall sub_507020(int a1 /*entity*/, int a2 /*instance*/, int a3 /*class id*/)
{
  if ( sub_506C60(a2) )              // instance valid?
  {
    if ( sub_44F560(a3) )            // class registered?
    {
      if ( sub_15DFE50(&a1) )        // entity already has it?
        return 2;
      sub_418D20(a1);
      return 1;
    }
    sub_506570(a3, a1);              // append class id to entity's component array
    return 1;
  }
  sub_A062A0(0);
  sub_506570(a3, a1);
  ...
  return 1;
}
```

`sub_506570(class_id, entity)` appends a class id into the entity's component array (growable `&0x3FFF`
capacity + `unsigned __int16` count, the same growable-array idiom as the naval table). 214 call sites across
every subsystem (naval, `0x10A5xxx`, `0x13D7xxx`, `0x1C4Fxxx`, `0x191xx`, …). Its mirror is
`sub_52BEE0` (detach) / `sub_506F30`.

This is **component** attach, not **entity** registration. It attaches a component to an entity that already
exists; it never mints an entity id, never inserts into the `+0x3EE` entity table, and never creates the
entity. The handle registry (`sub_A1F2F0`/`sub_A1F3E0` → `sub_A1EAE0` insert, `HandleContainer_*`) is a
separate 16-byte id→object map, also not entity spawn.

**Candidate search for a character analogue of `sub_12350A0`** (id written into a manager field, then a loop
over a component list): none found. The component-walk idiom already proven for characters
(`sub_1371140`, `character-health-setter.md`) is a *read* — it walks `*(this+3)+112` (stride 12, count at
`+118`) looking for a class id, it does not register. The only "id into manager field + component batch" shape
in SP is `sub_12350A0` itself, and it is ship code (band2, `GcLShip` offsets `+0xA4`/`+0x570`).

---

## 4. Verdict

**(c) — registration is per-manager, and no generic character registration path exists.**

Specifically:

- `sub_12350A0` is **not generic**. It is a virtual method on the naval class (vtable slot `0x26a1610`), it
  reads a pre-existing entity from `this[3]`, and it attaches a **hardcoded** 5+2 component recipe. It is the
  *only* caller of the naval entity-table insert `sub_109B500`.
- The generic component-attach primitive `sub_507020`/`sub_506570` **does** exist (214 callers), but it only
  attaches components to an already-constructed, already-registered entity. It is not a spawn path.
- There is **no** generic "construct entity + register id into manager + attach components" driver. The only
  full registration driver is `sub_12350A0`, and it is ship-specific.

### Minimum hand-rolled sequence for a mod (per component/entity)

1. **Construct** the entity object (for a character: `sub_A38120(0x275450C, 0)`, the descriptor ctor — but
   note 76 B is a component-sized record, not a full body; the body-composition question in BLOCKER #1 is
   still open).
2. **Set the id** at entity `+0xA4` (the format `sub_6C7EE0` writes — BLOCKER #4) so `sub_6F5F70` resolves it.
3. **Point the manager field** at entity `+0x570` to a registry struct, and **insert** via the *manager's own*
   insert. For the naval table that is `sub_109B500(manager, &savedregs, id)` — but that table is naval; a
   character would need its own manager and its own insert, which SP does not provide.
4. **Attach each component** with `sub_507020(entity, instance, class_id)` (+ the per-component binder
   `sub_1234xxx` if it is a ship component).

### Preconditions the path itself checks (quote-backed)

- Entity must have a valid vtable — `sub_12350A0` calls `(*v2 + 464)` and `(*v2 + 264)` on it.
- The id at `+0xA4` must resolve — `sub_6F5F70(v2[41])` must return non-null before `sub_5071A0` runs.
- Component instance must be non-null — `sub_506C60(a2)` in `sub_507020`.
- Component class must be registered — `sub_44F560(a3)` in `sub_507020`.
- The two extra components are gated on `v2+920`/`v2+921` flags; a constructed entity must set these
  deliberately (or the recipe registers only 5 components).

---

## 5. What this closes

- "`sub_12350A0` = the spawn/attach entry point" (band-inventory §6) is **confirmed as register, not spawn**:
  it reads the entity, it does not build it, and it is ship-only.
- The naval insert `sub_109B500` is **confirmed single-caller** (registers only via this vtable method).
- A co-op character spawn cannot ride `sub_12350A0`; the reusable building block is `sub_507020` (component
  attach) plus a character-side manager/insert that **does not exist in SP** — that absence is the real block.
