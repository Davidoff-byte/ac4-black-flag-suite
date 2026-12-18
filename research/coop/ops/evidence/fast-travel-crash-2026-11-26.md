# Fast-travel crash: root cause found (2026-11-26)

> **Correction 2026-11-30** (`ref/AC4Coop-sail` docs/v2/evidence/ghost-lifecycle-2026-11-30.md, section C, static): the registry `*(0x02AC08A8)` is process-wide (built in Engine::Init, cleared only in its singleton dtor), not reset on a world change. The shared object is the GuidanceSystem component's `+0x30`, shared by design through that registry (sub_517270 -> sub_776950 / sub_773A40).

## Summary

The fast-travel crash (`sub_76E0F0` ← `sub_773B60` ← `sub_50A240`, wild call to a heap address)
is a **use-after-free of a shared refcounted sub-object**: the proxy ship shares a sub-entity array with
its source ship. When the world unloads, the source's release frees the sub-object, but the proxy's
registry record still points at it. The proxy's later release then calls `sub_76E0F0` on freed memory →
crash.

`ReleaseStaleGuard` (default 0) cannot fix this — skipping the destroy only moves the fault to the next
consumer (`0x0066CDD9`). The correct fix is to ensure the proxy's sub-entities are fully independent
or to prevent the proxy from being in the world during a world change.

## 1. The registry mechanism (decompiled, addresses verified)

### `sub_776840` — registry constructor (sets `dword_2AC08A8`)
```c
void __thiscall sub_776840(_DWORD *this) {
    dword_2AC08A8 = (int)this;   // global registry pointer
    *this = 0;                    // bucket array (null until first insert)
    sub_776740(0);                // init
    sub_AC70E0(this + 22);        // init lock
}
```

### `sub_773A40` — register an object into the registry
```c
void __thiscall sub_773A40(LPCRITICAL_SECTION *this, int a2, int a3) {
    // this = registry+22 (lock), a2 = entity being registered
    int v4 = *(a2 + 8);                    // some pointer from the entity
    _DWORD *v5 = *(v4 + 96);              // bucket array base
    _DWORD *v7 = &v5[count];               // end
    // search bucket array for a2
    while (*v6 != a2) { if (++v6 == v7) goto not_found; }
    // if found: update record; if not found: allocate from free list
    // record layout: +0x00 = obj pointer, +0x0C = id, +0x10 = id_hi, +0x14 = refcount
    // registers into registry+0xA4 only for ids in [0xF0000000, 0xF8000000)
}
```

### `sub_773B60` — release an object from the registry
```c
void __thiscall sub_773B60(int this, unsigned int a2) {
    lock(this + 88);
    v4 = sub_A5B4F0(*this, a2, nullptr);   // hash lookup by obj
    if (v4) {
        v5 = *v4;                           // the record
        sub_A27440(dword_4DD5EE0);
        sub_A5F7D0(this, a2, 0);            // remove from hash table
        sub_A27440(0);
        *(a2 + 48) = 0;
        v6 = refcount manipulation;
        v5[5] = v6;
        if (v6 == 0) {                      // refcount reached 0
            v8 = sub_80AC30(v5);
            sub_76E0F0(v5);                 // DESTROY through vtable
            free(v5, v8);
        }
    }
    unlock(this + 88);
}
```

### `sub_76E0F0` — destroy the record's object (the crash site)
```c
int __thiscall sub_76E0F0(_DWORD *this) {
    v2 = *this;                            // object's vtable
    if (*this) {
        v3 = sub_80AC30(v2);              // refcount
        (**v2)(v2, 0);                     // call dtor through vtable
        free(v2, v3);                      // free the object
    }
    *this = 0;                             // clear the record
    result = sub_1A3AB60(this + 3);        // release sub-objects
    if (!(*this & 0x8000)) {
        v5 = *(this + 1);
        if (v5) { v6 = sub_80AC30(v5); return free(v5, v6); }
    }
    return result;
}
```

### `sub_517270` — GcLShip constructor (registers into the registry)
```c
int __thiscall sub_517270(int this, int a2, int a3) {
    sub_776950(this);                       // registers into dword_2AC08A8
    v4 = sub_A38120(off_275E2C8[0], a2);  // alloc new object
    sub_46DDD0(v4, a3);                    // copy fields
    ...
    if (v5) { free(v5, v9); }              // release old component
    if (v6) *(_DWORD *)(v4 + 48) = v6->clone(0, a3);  // deep-copy
    else *(_DWORD *)(v4 + 48) = 0;
    *(_BYTE *)(v4 + 52) = *(_BYTE *)(this + 52);
    sub_773A40(this, v4);                  // register the new object
    return v4;
}
```

### `sub_503600` — DuplicateShip (the shallow clone, vtable[0xC])
```c
int sub_503600(int a1, int a2, int a3, int a4) {
    v5 = sub_A38120(off_275AFD0, a3);     // alloc
    memset(v7, 0, 32);
    sub_A2DBD0(v7);
    sub_A2DAE0(v5, sub_5034B0, &unk_27F6A44, v7);  // init
    sub_52A980(v5, a4);                    // deep-copy components (rigging +0x78, AI +0xE8)
    sub_616640(...);                       // copy sub-entity array +0x100..+0x13F
    *(_OWORD *)(v5 + 256) = *(_OWORD *)(a1 + 256);  // copy 64 bytes at +0x100..+0x13F
    *(_OWORD *)(v5 + 272) = *(_OWORD *)(a1 + 272);
    *(_OWORD *)(v5 + 288) = *(_OWORD *)(a1 + 288);
    *(_OWORD *)(v5 + 304) = *(_OWORD *)(a1 + 304);
    *(_BYTE *)(v5 + 328) = *(_BYTE *)(a1 + 328);
    return v5;
}
```

### `sub_527BA0` — engine instantiate (used by ShipMirrorInstantiate)
```c
int __thiscall sub_527BA0(void *this, _DWORD *a2) {
    sub_A2D5A0(0, 1);                      // allocator scope
    v3 = (*(int (__thiscall **)(void *, _DWORD, _DWORD))(*(_DWORD *)this + 12))(this, 0, 0);  // vt[3] = ctor
    sub_A2F320();                          // scope end
    *a2 = v3;
    v3[20] |= 4u | 8u | 0x800000u;       // flags: active, visible, instantiated
    v5 = v3[23];
    if (v5) return sub_522610(0, *(float *)(v5 + 1832) * *(float *)(v5 + 1832));
    else return sub_522610(0, 1.0f);
}
```

Key: `sub_527BA0` calls `vt[3]` = `sub_503330` (ctor), which calls `sub_517270` (register) + `sub_52A980`
(component swap, which also registers). So the instantiate route's clone IS registered — through the same path
as the old clone route. The difference is in the post-instantiate fixups.

## 2. The crash chain (verified across two dumps)

```
world-change (sea -> Havana):
  engine frees the source ship's entity
    -> sub_526D90 (dtor): destroys component array +0x60, releases +0x78 (rigging) and +0xE8 (AI)
       -> sub_76E0F0 frees the shared sub-objects (vtable[0] dtor + allocator free)
  proxy still in world:
    -> world-update worker calls sub_50A240 (slot 7 of class vt 0x01E4B160)
       -> sub_773B60(registry, proxy_sub_object)
          -> hash lookup by obj -> finds record
          -> refcount at record+0x14 decremented -> 0
          -> sub_76E0F0(record->obj)  // destroy through vtable
             -> vtable word is now a heap address (already freed) -> CRASH
```

The registry record's object was already destroyed — its vtable word (0xFCD38190 in dump 24860, 0xFD0B69C0
in dump 9144) is heap garbage. The record still points at the freed object. When the proxy's refcount reaches
0, `sub_76E0F0` tries to destroy it again → crash.

## 3. Why ReleaseStaleGuard only moves it

`ReleaseStaleGuard` skips the destroy when the vtable word is outside the image. But `sub_76E0F0` also releases
the record's *other* members (`sub_1A3AB60(this+3)` and the sub-object at `this+1`). Those may also be shared/freed,
so skipping the destroy leaves a dangling reference that faults on the next consumer — `0x0066CDD9` (registry
family, called from `sub_77735C`). The guard treated the symptom; the cause is the shared sub-object.

## 4. What the dumps show

| dump | time | fault | proxies | clones alive |
|---|---|---|---|---|
| 31660 | 11-22 23:56 | `fcd882b0` (wild exec, outside module) | 3 | yes |
| 24860 | 11-25 08:53 | `0x0076E113` (null-L walk, `ecx=0`) | 6 | yes |
| 11072 | 11-25 08:53 (guard on) | `0x0066CDD9` (registry family) | 6 | yes |
| 21564 | sea→sea | no crash | 7 | yes |
| 33072/25304 | Havana→sea | no crash | 8-9 | yes |
| 13852 | clones off | no crash | 0 | no |

The pattern: **crashes only when ship clones exist during sea→Havana world change.** Hosts (no clones) survive
the same transition. The proxy shares refcounted sub-arrays with its source; the source's world-unload
release frees them; the proxy's stale registry record then calls the dtor on freed memory.

## 5. The actual fix (not a guard)

The fix is to ensure the proxy's sub-entities are **fully independent** (no shared refcounted arrays) **OR**
to **prevent the proxy from being in the world during a world change** (despawn before, respawn after).

### 5a. Interim implementation (2026-11-27)

Option (a) implemented as `MirrorRetireAll()` in `ref/AC4Coop-sail/src/phase1.cpp`, called at the
world-change detection point (`haveWorldId && curWorld != lastWorldId`). It retires every live proxy
(MirrorPark → live=false, hostId=0) and clears the pool (g_mirrorN=0) BEFORE the old world unloads.
Gated by `[Coop] FastTravelCrashFix` (default 1). This stops MirrorApply from driving proxies and
removes them from the pool so the world-update walk has no proxy components to release through the
registry. The proxy entities themselves are left in the world (World::RemoveEntity crashes on clones,
SHIP-RE C11) and are cleaned up by the engine's normal world unload.

**Limitation**: this does NOT prevent the proxy entities' dtors from running on world unload, which is
where the shared sub-object double-free occurs. The complete fix requires either (b) making the
proxy's sub-entities fully independent (audit sub_52A980 for shared refcounted arrays) or (c) not
registering the proxy's sub-objects in the registry in the first place. Both require deeper RE.

**Status**: implemented and building (spine gate OK, verify_signatures OK). UNVERIFIED until a guest run
shows no crash on sea→Havana with ShipMirror=1 + FastTravelCrashFix=1.

**Option (a) — despawn proxies before world change (safer, less invasive):**
In the world-change handler (where `dword_2AC08A8` is cleared and `sub_47F7E0` runs), call `MirrorPark` /
`DespawnGhostShip` for all live proxies BEFORE the registry is torn down. Re-spawn after the new world loads.
This is the same pattern as `DespawnGhostShip` (move far away, never `World::RemoveEntity`).

**Option (b) — fully independent sub-entities (deeper):**
Audit `sub_52A980` to find which sub-arrays are shared (not deep-copied) between source and clone. The component
clone via `vt[0xC]` copies the component object, but inner arrays (e.g., `+0x100..+0x13F` sub-entity array,
`+0x146` count) are copied by value in `sub_503600`. The render/level instance at `X+0x134` is NOT copied
(deliberately, to avoid matrix-slot aliasing). So the crash is NOT from the render instance — it's from a shared
sub-array that is freed by the source but still referenced by the proxy.

**Option (c) — don't register the proxy's sub-objects in the first place:**
If `sub_527BA0` doesn't register (as the decompile suggests), then the proxy's sub-objects are only in the
registry because `sub_517270` (the constructor) or `sub_52A980` (the component swap) registered them.
Preventing registration of the proxy's sub-objects would mean the registry never holds a stale ref. But this
risks the proxy not being updated by the world-update walk at all.

## 6. What this means for the plan

The fast-travel crash is **not** a guard problem. It is a **shared refcounted sub-object** problem: the proxy
and its source share something that the registry tracks, and the source's world-unload release frees it while
the proxy's record still references it.

The instantiate route (`sub_527BA0`) is actually **better** than the old clone route precisely because it does
NOT go through `sub_503600` (DuplicateShip) — it allocates a fresh entity. But the post-instantiate fixups in
`DuplicateShip` (sharing World, deep-copying +0x78/+0xE8) may re-introduce sharing. The fix is to audit those
fixups.

**The safest interim mitigation** (already in the plan): `ShipMirror=0 + ShipGhost=0` on the guest — no clones,
no crash. This is the only guaranteed-safe state today.

## 7. The registry record in the dump

Dump 15564 (24860 guest):
- Registry record at `0xFC2270E0`: `+0x00 = 0x01E4B160` (class vtable), `+0x0C = 0xFC2270E0` (self/id),
  `+0x14 = 0x00084008` (refcount)
- Source child entity `0x3B5464E0`: vtable `0x01E7F474`, `+0x148 = 0x04DD5F8C` (shared image object),
  `+0x14C = 0xFFFFFFFF`
- The crash object's vtable word was `0xFCD38190` (heap) — already destroyed

Dump 9144 (guest):
- Registry record at `0xFC1C8E30`: `+0x00 = 0x01E4B160`, `+0x0C = 0xFC1C8E30`, `+0x14 = 0x00084008`
- Source child entity `0x38E2D200`: vtable `0x01E7F474`, `+0x148 = 0x04DD5F8C`, `+0x14C = 0xFFFFFFFF`

Both dumps show the same pattern: the same class (0x01E4B160) registered, the same shared image object
(0x04DD5F8C), and the same refcount (0x00084008). The freed object's vtable word is a heap address in both.

## 8. Open questions

1. Does `sub_527BA0` (engine instantiate) produce a proxy whose `+0x78`/`+0xE8` components share sub-arrays
   with the source? (The fixups in `DuplicateShip` deep-copy via `vt[0xC]`, but that's the component level —
   inner arrays may still be shared.)
2. Is `sub_527BA0`'s result actually registered in `dword_2AC08A8`? (It calls `sub_A2D5A0(0, 1)` and
   `sub_A2F320()` — allocator scoping, not registry. Registration happens through the ctor `sub_517270`.)
3. Which sub-object is actually shared and freed? The registry record's `+0x00` is 0x01E4B160 (a vtable),
   not an entity pointer. The source child entity is 0x01E7F474. These are different classes.
4. Does the same crash happen with `ShipMirrorInstantiate=0` (old clone route)? The soak evidence says yes
   (soaks 1-2 died at 0x75a1d3 / 0x76e113), but those used `DuplicateShip` which DOES register. So both
   routes crash, but for potentially different reasons.