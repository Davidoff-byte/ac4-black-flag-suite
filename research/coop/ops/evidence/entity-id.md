# Entity identity (F3) and held-pointer audit (X16)

Binary: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64`
(imagebase `0x400000`, no ASLR rebase applied to any VA below).

Method note (important): the **live** IDA decompiler fails on the two VAs that matter
(`Decompilation failed at 0x9f0b50`, `Decompilation failed at 0xa200d0`) — both are unnamed,
thunk-adjacent blocks. Everything quoted below therefore comes from **(a)** the live disassembler
(`ida.disasm`, authoritative) and **(b)** the cached decompiled tree
`C:\Users\Administrator\ac4-decomp\<VA>.c` (Hex-Rays output, used only where it agrees with the
disassembly — one place where it does *not* agree is called out in §1.2).
Xrefs from `ida.xrefs_to`. Nothing in this document is inferred from naming or analogy.

---

## 1. The identity accessors

### 1.1 The handle container's `GetObjectID()` is a **field read at `hc+0x0C`** — no call, no vtable

`HandleContainer` is a plain, non-virtual, 20-byte, byte-packed record allocated by
`HandleManager::CreateHandle`'s allocator. The id is a **cached copy** written at construction.

`sub_A0BBF0` (0xA0BBF0, size 483 — the 20-byte entry allocator; the debug string it emits is
`"::Engine::HandleManager::HandleContainer"`), both allocation branches:

```c
      v12 = *v10 + 20 * v11;
      v13 = *(_DWORD *)(v12 + 4);
      *(_DWORD *)v12 = 0;
      *(_DWORD *)(v12 + 4) = 0;
      *(_DWORD *)(v12 + 8) = 0;
      *(_QWORD *)(v12 + 12) = v7;      /* <-- the id, 8 bytes, unaligned, at entry+0x0C */
```

```c
      v15 = *v8 + 20 * v8[2];
      v16 = *(_DWORD *)(v15 + 4);
      *(_DWORD *)v15 = 0;
      *(_DWORD *)(v15 + 4) = 0;
      *(_DWORD *)(v15 + 8) = 0;
      *(_QWORD *)(v15 + 12) = v7;      /* same write, other branch */
```

Entry layout, verified by those writes plus `sub_A0BDE0`:

| off | size | field |
|-----|------|-------|
| +0x00 | 4 | `m_Object` (ManagedObject*) |
| +0x04 | 4 | soft refcount (bumped by `CreateHandle`, `_InterlockedExchangeAdd(v6+1,1)`) |
| +0x08 | 4 | hard refcount (bumped by `CreateReference`) |
| +0x0C | 8 | **u64 id** |

So `hc->GetObjectID()` in `ref/AC4Coop/src/Scimitar/BaseTypes.h:38` (used at `phase1.cpp:2518`,
`2537`, `3409`, `3673`, `3727`, `4795`, `7656`) is exactly right: a `mov rax,[ecx+0Ch]` equivalent,
no engine call, no exception risk beyond the page itself. It matches the packed 20-byte layout the
project already documented.

Where does `v7` (the id handed to CreateHandle) come from? In `sub_A0BBF0`:

```c
    v7 = v17;
    if ( !v17 )
      v7 = sub_A1C9A0(&unk_4DD9824);
```

`sub_A1C9A0` (0xA1C9A0, size **16**) is the whole mint:

```c
__int64 __thiscall sub_A1C9A0(volatile signed __int32 *this)
{
  return (unsigned int)_InterlockedIncrement(this + 2);
}
```

i.e. `_InterlockedIncrement(HandleManager+0x8)` — a **32-bit** counter, zero-extended into the u64.

`unk_4DD9824` is therefore the **global `HandleManager` singleton object itself** (not a pointer to
it). Its `+0x8` is the mint counter, `+0x4` is the object→id map, `+0xA4` is the id→container map
(see §2).

### 1.2 `0x9F0B50` — object → 64-bit id (the accessor `phase1.cpp:7829` calls)

Live disassembly (`0x9f0b50`, 16 bytes, plain `retn` — **zero stack arguments**, object in `ECX`):

```asm
9f0b50  push 1
9f0b52  push 0
9f0b54  push ecx                        ; <- the OBJECT becomes arg 2 (a2)
9f0b55  mov  ecx, offset unk_4DD9824    ; <- ECX becomes the HandleManager singleton
9f0b5a  call sub_A200D0
9f0b5f  retn
```

Signature: `uint64 __thiscall ManagedObject::GetObjectID(void)` — `this` only.
It is a forwarder to `sub_A200D0(manager@0x4DD9824, obj, /*a3 mint=*/0, /*a4 component-path=*/1)`.
Because `a3 == 0`, **this call can never mint or renumber** — a read is side-effect free apart from
the manager lock. That part of the `phase1.cpp:7816-7819` comment is confirmed.

> The cached tree renders this as `return sub_A200D0(this, 0, 1);` — a 3-argument call. That is a
> mis-render: `sub_A200D0` is a 4-argument `__thiscall` (`retn 0Ch`) and the disassembly shows the
> original `ECX` being pushed. **Trust the disassembly**: arg1 is the object, arg2/arg3 are the
> flags. Consequence for the mod, §4.3.

### 1.3 `sub_A200D0` — the lookup (0xA200D0, size 204)

```c
int __thiscall sub_A200D0(int this, int a2, char a3, char a4)   /* this=manager, a2=object */
{
  if ( a2 )
  {
    sub_D587F0(&unk_4DD601C);                 /* lock */
    if ( byte_27F4AC6 )                       /* global "identity system enabled" gate */
    {
      if ( a4 )                               /* component-slot path */
      {
        v5 = sub_A1E8D0(this, a2, 0, 0);      /* object -> {id,id_hi,obj,?} map entry (mgr+0x10) */
        if ( v5 )
        {
          v6 = *v5;                            /* low 32 bits of the map entry's id */
          goto LABEL_6;
        }
        v8 = *(_DWORD *)(a2 + 4);              /* object flags */
        if ( (v8 & 0x3FFFF) != 0 && (v8 & 0x10000000) != 0 )
        {
          v6 = sub_A076A0(byte_4DD5FA0, a2);   /* component-slot id, 32-bit (see below) */
          goto LABEL_6;
        }
      }
      LODWORD(v9) = sub_A1EC40((_DWORD *)(this + 4), a2);   /* object->id map, mgr+0x4 */
      v6 = v9;
      if ( !v9 )
      {
        if ( a3 )                              /* mint — only when the caller allows it */
        {
          v6 = _InterlockedIncrement((volatile signed __int32 *)(this + 8));
          sub_A1F2F0((_DWORD *)this, a2, (unsigned int)v6, 0, 0);
        }
      }
      goto LABEL_6;
    }
    sub_AC6580(&unk_4DD601C);                  /* unlock */
  }
  return 0;                                    /* a2==0, or identity system disabled -> id 0 */
}
```

Live disassembly confirms the 64-bit return (`mov esi,[eax]` / `mov edi,[eax+4]` … `mov edx,edi;
mov eax,esi; retn 0Ch` at `0xa20114`–`0xa2012d`) and that the mint counter is `lea edx,[ecx+8]` +
`lock xadd [edx],1` at `0xa2016b`–`0xa20173`.

Component-slot variant, `sub_A076A0` (0xA076A0, size 67) — note it returns only **32 bits**:

```c
  if ( (*(_DWORD *)(a2 + 4) & 0x3FFFF) != 0 )
    return *(_DWORD *)(*(_DWORD *)(*(this + 38) + 12 * (((*(_DWORD *)(a2 + 4) & 0x3FFFFu) - 1) >> 14))
                     + 20 * (((*(_DWORD *)(a2 + 4) & 0x3FFFF) - 1) & 0x3FFF)
                     + 12);
```

i.e. `componentIndex = objFlags & 0x3FFFF` (1-based), block table at `manager+0x98`,
slot stride 20, id at slot+0x0C — the *same* 20-byte record shape as a HandleContainer.

### 1.4 Where the id lives, width, uniqueness, stability

* **Lives in:** the 20-byte handle record at `+0x0C` (u64), mirrored into two manager maps
  (object→id at `mgr+0x4`, id→record at `mgr+0xA4`). There is no id field inside the object itself
  that any of these paths read — the object contributes only its *address* (map key) and its flags
  word at `+0x4`.
* **Width:** stored 64-bit, but every producer observed is 32-bit: the mint is
  `_InterlockedIncrement` on a dword (`0xA1C9A0`), and the component path returns a dword
  (`bit_27F4AC6` path in `0xA076A0`). Treat it as a u64 whose high half is a *namespace tag*, not a
  counter — see §2.2 for why that matters.
* **Unique:** yes, per object **instance** in a run. Mint is an interlocked increment of one
  process-wide counter, and `sub_A1F2F0` refuses to map an object twice
  (`if ( sub_A1F160(this, a3, SHIDWORD(a3)) ) return …;` = already present), so one object cannot
  hold two ids and one id is not handed to two live objects before the counter wraps at 2^32.
* **Stable across a respawn: NO.** The id is bound to the object pointer as a map key and is minted
  per instance. A ship that is destroyed and re-created is a *different* object and gets a *new*
  id. What the id *does* give you is exactly what you need for the reordering problem: it survives
  **list reorder**, it does not survive **destruction**. (Whether AC4 destroys and re-creates the
  player ship across a death is a live question — §5.)

---

## 2. Resolution recipes

### 2.1 entity → id  (safe, use this)

```
uint64_t id = ((HandleContainer*)hc)->m_ObjectID;        // hc+0x0C, no call, no lock
uint64_t id = CallClassMethod<uint64_t,void*>(0x9F0B50, entity);   // manager lookup, locks
```

Both must agree for a live ship. The first is what `phase1.cpp:2518/2537/3409` already does and is
the cheaper and safer one (no lock, no `__try` needed beyond the page).

### 2.2 id → entity

There **is** a global reverse map, inside the same singleton:

* map object at **`HandleManager+0xA4`** (`*(_DWORD*)(0x4DD9824 + 0xA4)` after the `+41` dword index
  arithmetic — `sub_A097D0` is called as `sub_A097D0((_DWORD*)mgr + 41, id_lo, id_hi, container, …)`).
  It is two-level: outer keyed by **id_hi**, inner keyed by **id_lo**, value = the 20-byte record.
* writer: **`0xA097D0`**
* reader / resolver: **`0xA07560`**, `int __thiscall sub_A07560(_DWORD* mgr, __int64* pId, int* pSavedObj)`

```c
  v8 = (_DWORD **)sub_A5B4F0(*(this + 41), v6, 0);        /* this+0xA4: map, key = id_hi */
  if ( v8 && (v9 = sub_A5B4F0(**v8, v7, 0)) != 0 )        /* inner map, key = id_lo        */
    return *(_DWORD *)v9;                                 /* -> the 20-byte handle record  */
```

So: `rec = sub_A07560(0x4DD9824, &id, &cachedObj); entity = rec ? *(void**)rec : nullptr;`

**Caveat that decides whether this works at all.** `sub_A0BBF0` only registers an id in that map
under this condition:

```c
    if ( ((unsigned int)v7 >= 0xF0000000) + HIDWORD(v7) != 1
         || (unsigned int)(v7 + 0x10000000) > 0x7FFFFFF )
      sub_A097D0((_DWORD *)v18 + 41, v7, SHIDWORD(v7), v14, dword_4DD5EF8);
```

The two clauses must hold for the insert to happen: `(lo >= 0xF0000000) + hi == 1` **and**
`lo <= 0x6FFFFFFF`. With `hi == 0` (the mint path) the first clause needs `lo >= 0xF0000000`, which
the second clause then rejects — **locally minted ids are never inserted**. Only `hi != 0`
(observed: `hi == 1`, upper bound `lo <= 0x6FFFFFFF`) gets a reverse entry.

Practical consequence: **do not build gameplay on id→entity through `0xA07560` until a live probe
shows `HIDWORD(id) != 0` for the ships you care about.** For the mod's actual needs id→entity is
unnecessary — the naval manager is already enumerable (stride 0xD0, list `mgr+0x3E8`, count u16
`+0x3EE`), so `FindLocalShipByObjId` (`phase1.cpp:2533-2543`) is the correct resolver: linear scan,
compare `hc->m_ObjectID`, no global map, no lock.

---

## 3. Held-pointer audit (`ref/AC4Coop/src/*.cpp`)

Class under audit: a **raw game pointer stored in a file-scope static and dereferenced on a later
frame**. Ranking is by "can a stale value reach a dereference", not by how often it happens.

| # | file:line | holds | later-frame deref? | invalidation source | risk |
|---|-----------|-------|--------------------|--------------------|------|
| 1 | `phase1.cpp:970` `g_ghostShip` | ghost ship **entity** (spawned clone) | **YES, writes**: `8692` `((Entity*)g_ghostShip)->SetGlobalMatrixInternal(&m,true)`; `8707` same in self-test; `8689` `WriteShipHullHPRaw`; `1298-1299` `WriteShipHullHPRaw`; compared `2511/2583/2600` | engine streamer reclaims the clone when the player leaves the area (stated in the code's own comment at `2163`), or any despawn — the pointer is never revalidated | **critical** — an unguarded vtable call + raw component write through a freed entity. Freed pages stay mapped, so this corrupts silently instead of faulting; the `__try` at `8695` only covers that one line, not `8689`/`8707`/`1299` |
| 2 | `phase1.cpp:5219` `g_holdShipEnt` | ship **entity** being held (F5 drive test) | **YES, writes**: `8413` `&((BaseEntity*)g_holdShipEnt)->m_GlobalMatrix` (guarded by `readable()`); hook path `8809` compares only | ship destroyed/sunk, player death, world travel | **high** — `readable()` catches unmapped pages only; a recycled address passes it and the per-frame write lands in a different object |
| 3 | `phase1.cpp:5220` `g_holdShipRB` | the ship's **RigidBodyComponent** (sub-object of #2) | no reader anywhere (grep over `*.cpp` returns the declaration at `5220` and nothing else) | component array realloc/grow frees the old block; entity destruction frees it independently of #2 | currently **dead code** (0 readers). Ranked high because it is the one holder that can dangle *while its parent entity is still valid* — if anyone wires it up, it is a guaranteed UAF |
| 4 | `phase1.cpp:395` `g_padGatePuppet` | pad/controllable **entity** created by the mod at `575` | **YES**: `421-422`, `437-438` (non-null test only, then `Entity* pe = (Entity*)g_padGatePuppet` at `438`), `461-462`, `7050-7051` | streamer reclaim on area change | **medium** — most sites are behind `readable()`, `437-438` is not |
| 5 | `phase1.cpp:403` `s_contEnt` | copy of `g_padGatePuppet` (`410`) | **YES**: `8388-8389` | same as #4 | **medium-low** — deref is behind `readable()`, but it is a second independent copy of a lifetime the mod does not own |
| 6 | `ship_sync.cpp:62` `g_shipSyncEnt` | ghost ship entity for network sync | **no reads** (grep: assignment at `62` + comments only) | — | **latent** — becomes risk #1-class the moment `ApplyShipState` starts using it, as the file's own comment plans |
| 7 | `phase1.cpp:4053` `s_mirroredEnt[512]` | puppet entities already mirrored | **compare-only** (`==` in a skip test) | reused addresses after free | **low for crash, real for logic** — a recycled address makes a *live* puppet be treated as already-mirrored (silently un-synced) |
| 8 | `phase1.cpp:4097` `s_mirrorDeadLocal[512]` | entities killed locally | compare-only (`MirrorKilledLocally`) | same | low/latent, same address-reuse class |
| 9 | `phase1.cpp:3525` `s_capDead[64]` | bodies already captured as dead | compare-only | same | low (skip-list false positive) |
| 10 | `phase1.cpp:4512` `s_deadSeen[64]` | bodies already announced dead | compare-only | same | low |
| 11 | `phase1.cpp:4762` `s_identWorld` | `World*` | compare-only; the deref at `4764` is on the *current* `gateWorld` | world travel frees the old world | low (worst case: the one-shot identity dump is skipped) |
| 12 | `phase1.cpp:7627` `s_lastWorld` | `World*` | compare-only | world travel | none |
| 13 | `phase1.cpp:7845` `static IBRow s_rows[33]` | Entity* scratch inside `IdentityBandTick` | filled and consumed in the same call | — | none (single-frame) |
| 14 | `phase1.cpp:1262` `s_pupCollisionEnt` | puppet whose collision filter was disabled | **usage not enumerated in this pass** | unknown | **unranked** — see §5 |

Net: **2 frames-crossing held pointers are dereferenced every frame without a handle check
(`g_ghostShip`, `g_holdShipEnt`)**, plus one latent sub-object pointer (`g_holdShipRB`) and one
non-null-only deref (`g_padGatePuppet:438`). The rest are equality compares whose failure mode is a
logic bug, not a crash.

---

## 4. Minimal change

Only the three live-deref holders need surgery. The compare-only tables can stay raw (cheapest
interpretation of "minimal"); if they are ever dereferenced, apply the same pattern.

### 4.1 Make the identity tuple the storage type

```c
struct HeldEnt {                       // replaces the bare void*
    void*    p;      // candidate address (may be stale)
    uint64_t id;     // identity captured at acquisition time
};
static HeldEnt g_ghostShip   = { nullptr, 0 };
static HeldEnt g_holdShipEnt = { nullptr, 0 };
static HeldEnt g_holdShipRB  = { nullptr, 0 };   // + the entity id it belongs to
```

### 4.2 One resolve, used at the top of every frame that touches them

```c
// Returns the live entity for `h`, or nullptr after clearing `h`.
// readable() is a necessary but NOT sufficient guard: a freed-then-reused address passes it,
// so the id is what actually decides. 0x9F0B50 never mints (its a3 is hardcoded 0).
static void* HeldResolve(HeldEnt* h) {
    if (!h->p) return nullptr;
    if (!readable(h->p, 4)) { h->p = nullptr; return nullptr; }
    uint64_t cur = 0;
    __try { cur = Hook::CallClassMethod<uint64_t, void*>(0x9F0B50, h->p); }   // NOTE arity, §4.3
    __except (EXCEPTION_EXECUTE_HANDLER) { h->p = nullptr; return nullptr; }
    if (!cur || cur != h->id) { h->p = nullptr; return nullptr; }
    return h->p;
}
```

Call it once per frame at the head of the ship-sync block and cache the result in a **local**;
never re-read `g_ghostShip.p` after that point. Acquisition sites store the id in the same
statement as the pointer:

```c
g_ghostShip.p  = dup;
g_ghostShip.id = ((HandleContainer*)hc)->m_ObjectID;   // or 0x9F0B50(dup) if no hc
```

### 4.3 Two bugs in the existing call (both proven, both cheap)

1. `phase1.cpp:7829` calls `0x9F0B50` with a **second argument** (`… , obj, 0u)`). The callee's own
   `retn` at `0x9f0b5f` is a **plain `retn`** — this accessor takes `this` only, no stack
   arguments. At best the extra push is dead; at worst, if the call stub restores ESP only for
   callee-cleaned frames, ESP drifts 4 bytes per call. Use the one-argument form above and verify
   `Hook::CallClassMethod`'s cleanup rule.
2. The comment at `7818` ("called with arg_4 = 0, which gates the minting path") is **wrong about
   the mechanism** — `a3=0`/`a4=1` are hardcoded *inside* `0x9F0B50`; the caller cannot influence
   them. The conclusion (a read never mints) is right, the reason is not.

### 4.4 What must NOT change

`FindLocalShipByObjId` (`2533-2543`) and the ship capture (`2515-2521`) already use
handle+id correctly. Leave them: list-scan by id is the resolver, not the global map.

---

## 5. UNPROVEN (do not build on these without a probe)

1. **`byte_27F4AC6`** — if it is 0 at runtime, `sub_A200D0` returns 0 for every object, so *all*
   ids are 0 and every id-based comparison silently degenerates to "no match". Not checked live.
   Cheap probe: log `hc->m_ObjectID` for the Jackdaw; non-zero ⇒ the gate is on.
2. **`HIDWORD(id)` for real ships.** The `0xA0BBF0` insert filter (§2.2) can only register ids with
   `hi == 1`; locally minted ids have `hi == 0`. Whether the naval/ship path goes through a mint or
   a pre-assigned `hi != 0` id is **not** established. Until it is, treat `0xA07560` (id→entity) as
   unusable and scan the naval list instead.
3. **Respawn semantics.** "A destroyed ship is re-created with a new id" follows from the code
   (map keyed by object pointer, one id per object) but has **not** been observed for the player
   ship across a death. Probe: sink the Jackdaw, respawn, compare ids.
4. **`s_pupCollisionEnt` (`phase1.cpp:1262`)** — usage sites were not enumerated; risk unranked.
5. **`g_holdShipRB`** — zero readers found by grep; whether it was abandoned or simply not yet
   wired is unknown (its lifetime hazard is independent of that).
6. **`0x9F0B50` is not a vtable slot** — `ida.xrefs_to` returned 100 xrefs, **all of type `code`**,
   none in the range of the ship vtable `0x01E4A128`. So the "vtable slot" wording in the plan item
   does not hold for this build: identity is reached by direct call, or by the field read at
   `hc+0x0C`. (The xref list was capped at 100, so "no data xref exists anywhere" is not proven —
   only that none appears in the returned set.)
7. **`0x27F3F90` → `0x4DD5F8C` (shared invalid container)** is from the project's own header
   comment, corroborated only in that `sub_A0BDE0`'s null branch returns `&dword_4DD5F8C`. The
   pointer slot itself was not read.
