# Ship spawn replay: guest asks its own SpawningManager for a ship of class C (RE + design, 2026-11-27)

Scope: static RE only. Nothing in this note was executed in the game. `src\` was not edited.
Binaries: `AC4BFSP.exe` (IDA session on `D:\AC4-RE\ida\AC4BFSP.exe.i64`, imagebase 0x400000) and `AC4BFMP.exe`
(`D:\AC4-RE\ida\AC4BFMP.exe.i64`). Tags: **[S]** = read in the decompile/disassembly of the named address in this
session; **[L-prior]** = a live result taken from project evidence and not re-run here; **UNVERIFIED** = not proven.

Prior work used (re-read; each fact I build on was re-checked in the idb unless tagged L-prior):
`ref/AC4Coop-sail/docs/evidence/spawn-manager-2026-11-25.md`, `.../naval-s0-2026-11-25.md` ("The ship spawner", s9),
`ops/evidence/guard-ai/brain-identity-spawn-rng.md` (removal queue), `ops/evidence/ship-despawn-and-damage-event.md`,
`ops/evidence/ship-spawn-path.md`, `src/spawn_census.cpp`, `src/ship_spawn_probe.cpp`, `src/phase1.cpp` 5512-5660.

---

## 0. The answer in one paragraph

A ship is **not** requested by class. A request carries a **SpawningSpecification ("spec")**; the manager takes the
spec's first SpawnParams (`spec+0x2C[0]`), which for an AI ship is a `SpawnShipParams` (vt `0x0270A538`); that params'
builder picks a template by condition list, and the template decides the class. So the route to "a ship of class C" is:
**capture, on the guest itself, the (spec, owner, ctx, id) of every natural ship request whose built entity has class
C, and re-submit that tuple through `sub_569560`**. The request carries no transform to patch for sea traffic: the
guest does not try to spawn the ship at the host's transform. It lets the manager build the ship wherever the spec puts it,
then the existing `ShipClassBind` mode-2 driver (`SetGlobalMatrixInternal`, updatePhysics=1, measured mean error 1.3-2.5 m,
L-prior C32D56E5) snaps it to the host transform on the next applied snapshot. The built entity comes back through
`sub_5BC470(client, req, ent)` (already hooked as `DetSet`).

---

## 1. The request object and what selects the ship

### 1.1 Submit: `sub_569560(item, owner, ctx, id_lo, id_hi)`, cdecl [S]
```c
// 0x569560
v5 = (*(int (__thiscall **)(int,int,int))(*(_DWORD *)dword_2AC1E88 + 132))(dword_2AC1E88, a3, a1); /*0x56957a*/  // factory vt[0x84](ctx, item)
if ( v5 ) { sub_79C6C0(a2, a4, a5); /*0x569590*/   // thiscall ecx=req: owner, id
            LOBYTE(v5) = sub_79B8D0(v6); /*0x569599*/ } // submit
return v5;
```
Naval batch twin `sub_56F8E0(array, owner, ctx, lo, hi)` loops an array of items (`*(a1)`, u16 count `a1+6`) through
the same three calls (0x56F916 / 0x56F92C / 0x56F933) [S]. Naval callers reach it through `sub_FCDB70(requester, &array,
lo, hi)`: `owner = requester+0x38`, `ctx = requester[+0x1E8]->vt[1]()` (0xFCDB7C, 0xFCDB96, 0xFCDB9E) [S]. `sub_FCDB70`
has 39 code xrefs (xrefs_to, complete list returned, `more:false`), incl. `sub_108F310`, `sub_1090580`, `sub_1120E50`.
`sub_FCDB00` is the single-item twin that calls `sub_569560` (0xFCDB2E) [S].

### 1.2 Factory `sub_F72ED0` (thiscall on `dword_2AC1E88`, `retn 8`, args ctx, item) [S]
```
f72ee0 call sub_4F32B0        ; registry lookup: entry with [0]==ctx in dword_2AC1158[u16 word_2AC115E] -> entry[1]
f72ef9 call sub_4F33A0        ; ecx=item: dword_2AC3748->vt[1](3, item+0x24)   (strategy lookup)
f72f10 call [edx+4]           ; client = entry->vt[1](strategy)
f72f15 call sub_5B06B0        ; ecx=client, push item: req = client->vt[0x28](item); req+0x10 = item; item->sub_4EDF60(req)
```
`sub_5B06B0` 0x5B06BE..0x5B06C8: `mov [esi+10h], edi` (req+0x10 = item) and `mov ecx, edi; call sub_4EDF60` with the
request as argument. `sub_4EDF60`: `if (this[15] != a2) { this[15] = a2; if (!a2) this->vt[0x40](); }` -> **spec+0x3C =
the spec's current request** (one slot per spec) [S]. Client vt[0x28] for client vt `0x1E54A50` is `sub_1989330`:
`operator new(0x40,8)`, `sub_79DA40(req, client[+0x20])` [S].

### 1.3 Request layout (vt `0x01E6D77C`, size 0x40, ctor `sub_79DA40`) [S]
| Off | Field | Writer / reader (address) |
|---|---|---|
| +0x00 | vt `0x01E6D77C` (slot0 gate `0x79B8B0`, slot2 `0x9E4BB0` = return +0x10, slot3 `0x79BA80` = client) | ctor; slots read with get_int |
| +0x08 | client+0x20 (the key `sub_4F32B0` looks up; same lookup as the factory's ctx) | ctor `*(this+2)=a2`; read `0x79BA93` |
| +0x0C | owner | `sub_79C6C0` 0x79C6D5 |
| +0x10 | item = spec | `sub_5B06B0` 0x5B06C5 |
| +0x18/+0x1C | id lo/hi (0 -> taken from `owner->vt[0x48]()` +0xC/+0x10) | `sub_79C6C0` 0x79C6EC..0x79C71C |
| +0x20 | state: 1 submitted (`0x79B8F0`, `0x79C6D8`), 2 building (`0x5C577D`), 4 despawning (`sub_5C58E0`), 6/7 (`sub_5C5A30`/`sub_5C5B90`), 9 failed (`0x5C582C`) | as listed |
| +0x24 | 1 on submit (`0x79B8E3`); switch in fail path (`0x5C5861`) | |
| +0x28/+0x2C | 0 on submit (`0x79B8ED`/`0x79B8EA`); ctor +0x2C = 4 | |
| +0x34 | entity handle, strong (init null handle `&dword_4DD5F8C`); set from `*(ent+0xC8)` | `sub_5B76E0` 0x5B770C..0x5B771C |
| +0x38 | same handle, weak (refcount at +8) | `sub_5B76E0` 0x5B7780 |

Gate `sub_79B8B0` (request vt slot 0): `owner != 0 && item != 0 && sub_4F33A0(item) != 0` [S]. Submit `sub_79B8D0`:
gate, state fields, `sub_48A390(req)` (append to a set), `req->vt[3]()->vt[0x88](req)` (enqueue on the client) [S].

### 1.4 What selects the template, hence the class [S]
- Manager build call `sub_5B06E0(req)` (client vt slot 9, `0x1E54A74`): `item = req->vt[2]()` (= req+0x10),
  `params = sub_4F33C0(item)` = `item+0x32 ? **(item+0x2C) : 0` -> **only the first entry of `spec+0x2C` is ever used**;
  then `sub_45E330(params, params->vt[0x50]())` (disasm 0x5B06E0..0x5B070F).
- `sub_45E330`: `EnterCriticalSection(*0x2ABECA0)` (via `sub_D587F0`), `params->vt[0x7C/4](a2)`, leave; then
  `if (params[0x94] & 2) sub_50EA80(ent,1)` (0x45E33C..0x45E36B).
- SpawnShipParams vt `0x0270A538` slot 31 = `sub_1996AB0`: `ent = sub_46D8E0(params)` (0x1996ABB) then ship-only post
  steps (`sub_468830`, `sub_517490`, `sub_5200C0`/`sub_1CAB3D0`) - no class argument anywhere.
- `sub_46D8E0`: builder = `(hc[2]>>31) & hc[0]` with `hc = *(params+0x4C)` (0x46D8E9..0x46D8FA); `builder->vt[0x44](
  &out, params+0x3C)`; afterwards `if (!(params[0x94] & 1)) sub_469D10(params)` (resets the selector `+0x3C` through
  `sub_7A4350`, swaps handle `+0x88` back to the default `off_27F3F90`, clears `+0x8C`, releases `+0x90`).
- Builder `sub_6060C0` -> `vt[0x4C]` -> `sub_5FD730` -> `sub_5FAC60(builder, sel)`: walks the 8-byte entries at
  `builder+0x94` (u16 count `+0x9A`) and returns the **first whose condition `sub_656110(entry+4, 0)` holds, else the
  default `builder+0x80`**; then `template->vt[3](0,0)` (Duplicate). No RNG in this chain (the condition body
  `sub_656110` was **not** read - UNVERIFIED that it is deterministic world state).

So: class = f(spec -> params[0] -> builder -> first passing template). **The class is a property of the spec, not of
anything a caller can write into the request.** Faction/hostility: no field in the request or in `SpawnShipParams` was
found that selects it (METHOD: request ctor + submit + build chain above read in full; COVERED: request fields
+0x00..+0x3C and the params offsets the build chain reads, +0x3C/+0x4C/+0x88/+0x8C/+0x90/+0x94; NAMES: none) - it
comes with the template (UNPROVEN that it is in the template, not set later by the requester).

**Copied vs referenced:** the request stores the item **pointer** (+0x10) and the owner **pointer** (+0x0C); nothing is
copied. The spec is shared data owned by the requester: its `+0x3C` "current request" slot is overwritten by each
submit (1.2). Writing into the spec or its params to change position would change the requester's own future spawns
(not recommended).

**Contradiction to settle live (UNVERIFIED):** spawn-manager s8 Q2 logged AI `SpawnShipParams+0x4C` =
`0x04DD5F8C`. This session shows `0x4DD5F8C` is the engine's **null handle** (`sub_79DA40` initialises +0x34/+0x38 with
`&dword_4DD5F8C`; `sub_5B76E0` uses it when the entity is 0). A null builder handle makes `sub_46D8E0` return 0, yet those
params produced ships. Either the dump read a different object or the handle is swapped in only for the build. The
probe in s7 step 1 logs `*(params+0x4C)` at **entry** of `0x1996AB0` to settle it. The replay design does not depend
on the answer: it re-submits the whole spec and lets the engine resolve the builder.

---

## 2. How a replay is obtained today, and what a ship replay needs

### 2.1 Existing code (`src/spawn_census.cpp`), checked against the binary
- Capture: `DetFac` on `0xF72ED0` (bytes `55 8B EC 8B 45 08`) records `(req, ctx, item, *item)`; `DetSrc` on `0x79C6C0`
  (`55 8B EC 53 8B 5D 10`) adds `(owner, lo, hi)` by `req` (searches only the newest 64 captures).
- Replay: `SpawnReplayTick` (player thread) calls `sub_569560(item, owner, ctx, lo, hi)` (spawn_census.cpp:475) inside
  `__try`. `ReplayHeld` (line 588) first refuses if `*item` or `*owner` changed vtable.
- L-prior: one NPC replay PASS (n=1, spawn-manager s4 R).
- **Defect, from code reading (not run):** `SpawnReplayFire` mode 1 picks a capture with `itemVt == 0x0270A538`
  (SpawnShipParams vtable, spawn_census.cpp:463). The factory's item is the **spec** (the gate reads `item+0x24`, the build
  reads `item+0x2C`, 1.3/1.4), and the census saw only spec vt `0x01E4A278` items (291/291, L-prior s4 K). So mode 1
  most likely never matches (`"no captured request of that kind"`). No log of a mode-1 fire was found in the evidence
  read here; whether one exists is UNVERIFIED. **Ship requests must be recognised by `*(*(spec+0x2C)) == 0x0270A538`,
  not by the spec's own vtable.**

### 2.2 Re-submit a captured class-C request with a new position?
- **Re-submit: yes, by construction.** `sub_569560` takes only pointers that stay valid while the requester lives:
  spec, owner, ctx, id. No per-spawn state needs resetting: `sub_469D10` already reset the params' selector after the
  original build unless `params[0x94]&1` (1.4).
- **New position: not through the request.** The request (1.3) has no transform field. For sea traffic the spec has no
  `SpawnPositionStaticParams` (L-prior spawn-manager s5: "none (no position params)" for owner vt `0x02708E80`), so the
  guest cannot patch a position. What it should do instead:
  **teleport after the build** with the proven ShipClassBind mode 2 write. Patch offsets: **none in the request**. For
  the id, pass the captured `lo/hi` (or 0/0 to let `owner->vt[0x48]` mint it, 0x79C6EC).
- Owner callbacks are not placement. Owner vt `0x02708E80` slot 3 = `0x54DEB0` = `retn 8` and slot 1/2 = `0x1243A70`
  = `retn 4`. The coordinator owner vt `0x026BDE50` slot 3 is also `0x54DEB0` [S, get_int + disasm]. The success path
  calls `owner->vt[3](req, ent)` at 0x5C580F, so for these owners it does nothing.
- **Risk: the spec's single request slot.** A re-submit sets `spec+0x3C = ourReq` (0x5B06C8). The original ship's request
  is no longer the spec's current one. `sub_79C640` (request dtor) clears `spec+0x3C` only if it still points to itself,
  so there is no dangling write. But any requester logic that finds "its ship" through `spec+0x3C` would now find ours.
  UNVERIFIED whether any does. Test it with an n=1 replay while the original ship is alive (s7 step 2).

---

## 3. Threads, locks, what is safe from the player-update hook
| Item | Fact | Source |
|---|---|---|
| Manager job | `sub_455310` is registered as the "Ai::SpawningManagerUpdate" / "SpawningManagerUpdate2" job (`mov edx, offset sub_455310` 0x663A91, names 0x663AB7/0x663ACF, in `sub_663590`) | [S] disasm |
| Job body | `sub_44CF70(1, cfg)` round-robins the clients `this+8` (u16 `+0xE`) and calls `client->vt[0x74]` (or `[0x6C]`) within a per-tick budget `cfg+0x18`; `sub_44FA20` removal queue; then flushes the pending-add list `this+0x24` (u16 `+0x2A`) through `sub_5A8A60` | [S] decompile 0x455310, 0x44CF70 |
| Client build step | `sub_5C5770` (client vt slot 22, `0x1E54AA8`): state 2, `ent = this->vt[9](req)` (= `sub_5B06E0`), `sub_5BF2E0`, **`sub_5BC470(req, ent)`**, spec+0x34 callback `vt[0x50](ent, item)`, `owner->vt[3](req, ent)`, **`this->vt[3](ent)` = `sub_5B1E90` -> `sub_422FF0` -> `sub_5A8A80(world, ent, slot, 1)`** (world add) | [S] 0x5C5770 + vtable read 0x1E54A50.. + 0x422FF0 |
| Locks on that path | `sub_45E330`: CS `*0x2ABECA0` around the build; `sub_5BC470`: CS `client+4`; `sub_5BC9D0`/`sub_5C5A30`: CS `client+4` | [S] |
| Locks on submit | `sub_79B8D0` -> `client->vt[0x88](req)` (client vt `0x1E54AD8` = `0x5BCAE0`): its body was **not read**; lock UNVERIFIED | - |
| Which thread runs the job | runtime-only (job graph). Stacks from the job thread show `sub_455310 .. sub_5B06E0` | L-prior naval-s0 run 1 |
| Safe from the player thread | `sub_569560` with a validated (spec, owner) pair: L-prior PASS n=1 (NPC). Nothing else on the manager side (Spawn, AddEntity) - naval-s0: Spawn+AddEntity crashed 3/3 | L-prior |

Rule for the implementation: call `sub_569560` **without** `__try`, after checks that do not take locks: `*spec ==`
captured spec vt; `*owner ==` captured owner vt; `spec+0x32 != 0`; `**(spec+0x2C)` vt `== 0x0270A538`. Use
`IsBadReadPtr`-free `VirtualQuery` checks like `readable()`. Reason: the factory and submit go into engine code that
takes locks (`sub_5BC470` pattern), and a swallowed AV inside a held CS deadlocked both copies once (spawn-manager s4,
0xA1F160). A crash leaves a dump; a deadlock leaves nothing.

---

## 4. Getting the built entity back
`sub_5BC470` thiscall(client, req, ent), `retn 8` [S, disasm 0x5BC470..0x5BC49A]:
```
5bc475 mov esi, ecx            ; client
5bc47c call sub_D587F0         ; EnterCriticalSection(client+4)
5bc481 mov eax, [ebp+arg_4]    ; ent
5bc484 mov ecx, [ebp+arg_0]    ; req
5bc488 call sub_5B76E0         ; req+0x34 = *(ent+0xC8) (strong), req+0x38 = same (weak)
...                            ; append req to client+0x24 (u16 +0x2A); LeaveCriticalSection
```
Called only on success, 0x5C57A9, **on the manager job thread**, before the world add (0x5C581C). The existing
`DetSet` (naked, 7-byte prologue `55 8B EC 53 56 8B F1`, spawn_census.cpp:261/330) sees `[esp+4]=req, [esp+8]=ent`, so
`req -> ent` is exact. No position guess is needed.

Do **not** poll `req+0x34` from the player thread. The request is heap memory owned by the client, and nothing read here
proves how long it lives (`sub_480F40` releases kinds 2/3 through `client->vt[0x3C]`). Record `(req, ent)` inside
DetSet into a lock-free ring, and match `req` against the requests the mod submitted itself (s7: thread-local tag in
`DetFac`). On the player thread, accept `ent` only once it is **present in the naval list** (`mgr+0x3E8`, u16 `+0x3EE`).
That list is the same liveness source ShipClassBind already uses. After that, read the class with `ReadShipClass`
(`phase1.cpp:1304`).

---

## 5. Despawn / release
- Engine paths read [S]: client vt slot 4 = `sub_5B1EB0` -> `sub_423010` -> `sub_5A8AC0(world, ent)` (world remove);
  client vt slot 5 = `sub_5C58E0(client, ent)`: finds the request by entity (`sub_5BC9D0`, CS `client+4`), state 4,
  `params->vt[0x54]/[0x58](ent)`, `owner->vt[0x34](ent)`, `params->vt[0x5C](ent)`, `sub_48F6E0`, `owner->vt[4](req,
  ent)`, `sub_480F40(req)`. The world remove is NOT inside it (UNVERIFIED whether a caller pairs it with slot 4).
  Removal queue `sub_44FA20`: `{ent, countdown}` at `mgr+0x48` (u16 `+0x4E`), `sub_5A8AC0` at 0 [S, matches prior].
  Ship teardown `sub_12353B0` -> `sub_107D1D0` (naval list remove) [prior, ship-despawn s3].
- **Does the engine cull a far ship by itself?** UNPROVEN. METHOD: prior p9 enumerated direct callers of
  `0x5A8AC0`/`0x70E880`. COVERED: direct callers only, 27 + 42. The enqueue into `mgr+0x48` was not found. NAMES: none
  (brain-identity-spawn-rng.md l.191). Not re-run here.
- **Design decision for slice 1: no mod-initiated despawn.** Replayed ships are a capped pool (cap 6). When their host
  ship goes away (10 s expiry already in ShipClassBind), the hull becomes a normal free local AI hull and is reused by the
  next host ship of the same class. Slice 1 measures whether the engine removes them by itself (s7 oracle O4). A mod
  despawn (slot 5 + slot 4 from the job thread, or `sub_12353B0`) is slice 2, after the slot-0x88 enqueue and
  `sub_5C58E0`'s caller are read.

---

## 6. AC4BFMP.exe
| SP function | MP | Method |
|---|---|---|
| job "SpawningManagerUpdate2" `sub_455310` | **`sub_C1736B`**: registered next to "Ai::SpawningManagerUpdate"/"SpawningManagerUpdate2" (`mov [ebp+var_54], offset sub_C1736B` 0xC4867C, names 0xC486A1/0xC486B1, in `sub_C482F3`). Same shape: `sub_C0D24F(1)` build pass (client vt `+0x50/+0x58/+0x8C`), `sub_C0D35A(1)`, then flushes the pending-add list `this+0x44` (count `+0x4A & 0x3FFF`) through `sub_B1E4C4` | [S] find_bytes of the string pointers `4C 2E 42 01`, `64 2E 42 01`; decompile |
| `sub_569560`, `sub_79B8D0`, `sub_79C6C0`, `sub_F72ED0`, `sub_46D8E0`, `sub_5C5770`, `sub_5B06E0`, `sub_44FA20`, `sub_1996AB0`, `sub_5C58E0` | **not located (UNPROVEN)** | METHOD: SP `make_signature_for_function` byte signatures searched in MP with `find_bytes`. COVERED: all MP code bytes for 12 signatures; 0 hits for 10 (2 generic prologue hits, not checked). NAMES: none. MP is built differently (thunked `0x40B10E`-style calls; its handle valid bit is at `[3]`, not `[2]`, `sub_C1736B`), so a signature miss does not show absence |
| `SpawnShipParams` / `SpawnPlayerShipParams` / `ShipSpawnedActor` | **absent from MP (NEGATIVE)** | METHOD: (a) `find_bytes` of the class crc32 ids `0x8CB9375D`, `0xB65E7BCD`, `0xCBDEBB70` (little-endian). (b) string regex `(Naval|GcLShip|ShipAI|SpawnShip|ShipNavigation|SSrvNavigation)`. COVERED: whole MP image for (a), the IDA string list for (b). Control: the same searches in SP return 3/1/1 byte hits and 7 strings. NAMES: SpawnShipParams, SpawnPlayerShipParams, ShipSpawnedActor, GcLShip, SSrvNavigation. MP does have "SpawningSpecification" (0x1419E48) and "SpawnEntityParams" (0x1419E60) |

Verdict: the generic SpawningManager exists in both binaries. The **ship** spawn classes exist only in SP. MP gives no
ship-replay reference, so the design rests on SP alone.

---

## 7. Implementation plan (slice 1, `[Coop] ShipSpawnReplay`, default 0)

New file `src/ship_spawn_replay.cpp`. It reuses the hooks in spawn_census.cpp: install `DetFac`/`DetSet` when this flag
is on, alongside SpawnCensus, SpawnKeyBind and SpawnShare. New `decomp/units.json` units are needed for `0x569560`
(direct call) and for the hooked prologues.

1. **Capture (job thread, inside `DetSet`, plain reads of live objects, no engine calls).** For each `(req, ent)`:
   `item = *(req+0x10)`, `owner = *(req+0x0C)`, `ctx = *(req+0x08)`, `lo/hi = *(req+0x18/+0x1C)`. Keep it only if
   `*(u16*)(item+0x32) != 0` and `**(item+0x2C)` vt `== 0x0270A538` (AI SpawnShipParams; this excludes
   SpawnPlayerShipParams `0x026A20C8`). Push `{ent, item, *item, owner, *owner, ctx, lo, hi, params}` into a lock-free
   ring. ctx: `req+0x08` is the key the request's own client lookup uses (0x79BA93), the same one the factory uses
   (0xF72EE0). That the value equals the caller's ctx argument is UNVERIFIED, so prefer `Cap.ctx` from `DetFac` when
   the full 1024 ring has the req, and log both.
2. **Class table (player thread).** Once a captured `ent` is in the naval list, `cls = ReadShipClass(ent)` (skip 0, 7,
   8-16). Store `specFor[cls] = newest tuple`. Clear the table on world change / fast travel (use the existing
   `Phase1_InSave` edge), because the clone-UAF history shows pointers die on travel.
3. **Trigger (in `ShipClassBindFor`, phase1.cpp:5590, the `++s_scbNoShip; return nullptr;` branch).** Call
   `ShipSpawnReplayWant(es.objId, es.arch, es.pos)`. This only queues the request and makes no engine call inside
   ApplyShips.
4. **Fire (player thread, `OnFrameInner`, once per frame at most).** At most 1 request in flight. At least 2000 ms
   between fires. Pool cap 6 replayed ships alive. Skip a host objId already pending or bound. Give up on a class after 3
   fails in 60 s. Before calling: `readable` and vtable checks from s3. Then, without `__try`, with `t_replay = 1` so
   `DetFac` tags the req as ours and `SpawnShareDecide` passes it:
   `((char(__cdecl*)(uintptr_t,uintptr_t,uintptr_t,uint32_t,uint32_t))0x00569560)(item, owner, ctx, 0, 0)`.
   (Pass id 0/0 so `owner->vt[0x48]` mints a fresh id rather than duplicating the original's. UNVERIFIED which is
   safer. Try 0/0 first and log.)
5. **Bind.** When `DetSet` sees a tagged req, record `reserved[ent] = hostObjId`. In `ShipClassBindFor`, before the
   nearest-free search (line 5549), if a reserved ent for `es.objId` is in `live[]` with `liveCls == es.arch`, bind it
   (`s_scb[s_scbN++] = {es.objId, ent, cls, now}`). The other free-hull searches must skip reserved ents. Mode 2 then
   writes the host transform on each snapshot.
6. **Thread summary.** Capture runs on the manager job thread (no locks, no engine calls). Fire and bind run on the
   player-update thread, which is the only place `sub_569560` is called.

**Oracle (pre-registered; each line is a log line, PASS/FAIL without opinion).**
- `[ShipSpawnReplay] cap cls=%u item=%08X owner=%08X ovt=%08X ctx=%08X/%08X ent=%08X pB=%08X` (pB = `*(params+0x4C)`, settles the 1.4 contradiction)
- `[ShipSpawnReplay] req host=%016llX cls=%u item=%08X -> submitted=%d`
- `[ShipSpawnReplay] built host=%016llX want=%u got=%u ent=%08X dt=%llums`
- `[ShipSpawnReplay] bind host=%016llX ent=%08X err=%.1f`
- every 5 s: `[ShipSpawnReplay] stats want=%ld fired=%ld built=%ld classOk=%ld bound=%ld pool=%d noSpec=%ld gone=%ld | localAI=%d boundTotal=%d`

| # | PASS | FAIL |
|---|---|---|
| O1 | built/fired >= 0.9 within 10 s of the fire | < 0.9, any exception or crash |
| O2 | classOk/built >= 0.95 (`want == got`) | < 0.95: the class is not a function of the spec |
| O3 | `boundTotal > localAI` (natural hulls) in some 5 s window, `[ShipClassBind] noLocalOfClass` falls >= 50 % against the same route with the flag 0, and bound replay ships have `err` mean < 5 m | otherwise |
| O4 (measured, decides slice 2) | count of replayed ents that leave the naval list without a mod action, per 5 min | - |
| O5 | both copies alive for 10 min at sea, including 1 fast travel with the pool non-empty | hang/crash; a hang dump showing `RtlEnterCriticalSection` is FAIL by definition |
| Control | flag 0 on the same save and route: `fired=0`, and the ShipClassBind counters are unchanged | - |

Step order: (1) capture only, print `cap` lines (also settles `params+0x4C`). (2) n=1 fire by ini value change, owner
alive, original ship alive (tests the spec+0x3C risk). (3) the automatic trigger.

---

## 8. UNVERIFIED / UNPROVEN list
1. `sub_656110` (template condition) is deterministic world state, so spec -> class is stable. O2 measures it.
2. The `params+0x4C = null handle` contradiction (1.4).
3. Slot `client->vt[0x88]` (`0x5BCAE0`) enqueue body and lock: not read.
4. `req+0x08` equals the caller's ctx (only shown to serve the same lookup).
5. Requester behaviour after `spec+0x3C` is overwritten by our request (2.2 risk).
6. Where a replayed sea-traffic ship first appears (no position params): runtime-only. Harmless if O3 passes.
7. Who places sea-traffic ships at all (owner vt[3] is a no-op; the spec+0x34 callback `vt[0x50](ent, item)` at
   0x5C57FD was not resolved).
8. Faction/hostility comes with the template (no request/params field found, 1.4).
9. Engine distance despawn of far ships: UNPROVEN (s5). Whether `sub_5C58E0` is paired with a world remove.
10. Which OS thread runs the job: runtime-only (L-prior stacks only).
11. Whether a guest ever spawned class C locally (`noSpec`): the guest can only replay classes its own traffic has
    produced since the last travel. Man O' War / super ships may never be available. O3 counts this.
12. MP analogues of the request/submit functions: not located (s6). MP ship classes: absent (NEGATIVE, s6).
13. `SpawnReplayFire` mode 1 never matching (2.1) is a code-reading conclusion; not observed.

---

## Addendum — risk closure (2026-11-27, static, SP session 4b0f0b4a; 3-call budget)

### A1. Risk 1: the spec's request slot `spec+0x3C`
**Writers.** Every write goes through `sub_4EDF60(spec, req)`. xrefs_to returned 11 sites, complete (`more:false`):
- `0x5B06C8`: the submit we use.
- `0x79C65B`: request dtor, clears the slot only if it still points to itself.
- `0x53DACB` (`sub_53DA90`, state 5) and `0x549F4F`: the other request vt `0x01E4D74C`.
- `0x129D0EA`, `0x1BBBBD2`: they create a 0x48-byte request (`sub_52C720`). `sub_129D020` gates it with the game LCG:
  `(v8>>8)%100 < (flags>>2)&0x7F`.
- `0x12E2E10`, `0x12E2E74`: clear the slot for a list of specs.
- `0x13BB0C2`.
- `0x18B2C79`, `0x18B2CB1`.

**Readers.** The only reader I found is spec vt slot 21 (`+0x54`) = `sub_4F70A0`. Its data refs are `0x1E4A2CC`
(= `0x01E4A278 + 0x54`) and `0x1E55424`:
```c
// 0x4F70A0  spec->GetSpawnedEntity()
v1 = *(this + 15);                                                 // spec+0x3C = current request
if ( v1 ) return (*(int *)(*(_DWORD *)(v1 + 52) + 8) >> 31) & **(_DWORD **)(v1 + 52);   // req+0x34 entity handle
else return 0;
```
Its callers are virtual (`call [reg+54h]`), so xrefs cannot list them. **The readers of the slot through vt+0x54 are UNPROVEN.**

METHOD:
- decompiled every slot of spec vt `0x01E4A278` (44 slots) and grepped them for `+0x3C`;
- xrefs_to the writer `sub_4EDF60`.

COVERED:
- the spec vtable bodies;
- the 11 writer sites.

SKIPPED:
- the `lea reg,[reg+3Ch]` and `cmp [reg+3Ch]` families outside those functions;
- the callers of vt+0x54.

NAMES: none.

**What the requesters do.** The one respawn-on-death requester I read, `sub_18B2C40`, tracks its ship through its
**own** handle (`requester+0x300`):
```c
if ( ((*(int *)(v2[192] + 8) >> 31) & *(_DWORD *)v2[192]) == 0 ) {   // own entity handle dead
  sub_4EDF60(v2[24], 0);                                             // clear spec slot
  sub_FCDB00(..., v2[24], 0, 0); }                                   // re-request (0x18B2C90)
```
So that requester is not harmed by the overwrite. **Verdict:** after a replay, `spec->vt[0x54]()` returns **our** ship
instead of the original, for anything that asks the spec for its entity. That is a real loss of tracking for the
original, though no user of it was found. **Implementer must:**
1. Read `old = *(spec+0x3C)` before `sub_569560`.
2. After it returns, `InterlockedCompareExchange(spec+0x3C, old, ourReq)`. The submit is synchronous (A3), and `ourReq`
   is the request `DetFac` tagged.

This is safe for both requests:
- The original request's dtor still clears the slot when the slot equals the original request.
- Our request's dtor sees a slot that is not its own and leaves it alone (0x79C65B check).
- No `spec->vt[0x40]` reset fires, because that only happens on a write of 0.

We track our own ship through `DetSet`, never through the spec.

### A2. Risk 2: class stability, and the `params+0x4C` contradiction
**Contradiction resolved [S].** `params+0x3C` is the selector object, so `params+0x4C` is **selector+0x10**.
`sub_469D10` runs after each build unless `params[0x94]&1`. It calls `sub_7A4350(this+60)` (0x469D1B), and that
function writes `*(this+4) = &dword_4DD5F8C` (0x7A43DB) after releasing the old handle. A dump taken **after** the build
therefore always reads the null handle. Every ship spawn re-selects, because `sub_45B5A0` (SpawnShipParams vt slot 20 =
the `params->vt[0x50]` that `sub_5B06E0` calls) runs:
```c
if ( !*(this + 35) ) { this->vt[0x80](this); this->vt[0x84](this); }   // +0x8C cleared by sub_469D10
return *(this + 35);
```
- slot 32 = `sub_46D6F0`: `sub_469D10`, then `vt[0x88]`. If the spec link `sub_E05060` exists, it takes the spawn
  position (`sub_69D090`, local -> world), runs `sub_7A3BD0`, and stores the chosen handle into `+0x88`.
- slot 33 = `sub_465820`: if `+0x88` is valid, `sub_5FD690(&v4, this+15)` (selector) -> `+0x8C`.

**Template condition [S].** `sub_5FAC60` calls `sub_656110` with `ecx = selector+0x1C`, args `(entry+4, 0)`
(0x5FAC90..0x5FAC99). With `a3 == 0` the function is a membership test:
```c
for ( i = *(_DWORD **)this; *i != *(_DWORD *)a2; ++i ) if ( ++v5 >= count ) return 0;   // 0x656156
return 1;
```
It returns 1 if the selector's tag list contains the template entry's tag. The selector is reset per build
(`sub_7A4350`). It is filled from global world-state tags: `sub_79DD50` ORs in `dword_2AC37A4` entries for which
`sub_65BB20` holds. `sub_7A22F0` copies per-entity bytes.

**Verdict.** The template is chosen by **runtime tags and the spawn position**, not fixed per spec. No RNG appears in
`sub_656110`, `sub_5FAC60`, `sub_79DD50`, `sub_7A22F0` or the part of `sub_46D6F0` that was printed. `sub_7A3BD0` and
`vt[0x88]` (`0x47E0A0`) were **not** read, so RNG there is UNVERIFIED. Expect the same class from the same spec in the
same region and world state. **Implementer must:** keep oracle O2 (`want == got`) as a hard gate. Map spec -> class only
from the guest's **own recent** builds, and drop the map on travel. If O2 fails, bind by the *built* class (the existing
`ShipClassBindFor` already does: it binds by `liveCls`), and count a miss as a `classMiss`, not a crash.

### A3. Client submit queue `0x5BCAE0` (client vt slot 34) [S]
```c
sub_D587F0((LPCRITICAL_SECTION *)this + 1);        // 0x5BCAED  EnterCriticalSection(client+4)
switch ( *(_DWORD *)(a2 + 36) ) { case 1: v5 = sub_15DFE50(this+0x2C, &req); ... }   // already queued?
this->vt[0x30](this, req);                          // 0x5BCB26 -> sub_5B7E90 -> vt[0x40] = sub_5BF420 (priority insert by sub_4EFD00(item)+8 into this+0x2C) + listeners at this+0x64 vt[0]
sub_AC6580(v3);                                     // 0x5BCB36  LeaveCriticalSection(client+4)
```
The whole chain `sub_569560 -> sub_79B8D0 -> client vt[0x88]` runs **synchronously on the caller's thread**, so the
player thread takes **CS client+4**.

The job takes the same CS in:
- `sub_5BC470` (0x5BC47C), around a list append;
- `sub_5BC9D0`, around a lookup;
- the failure paths `sub_5C5770` / `sub_5C5A30`.

The build itself (`sub_5C5770` -> `vt[9]`, 0x5C578F) runs **outside** client+4. That build is under CS `0x2ABECA0` in
`sub_45E330`, a different lock.

**Stall risk: low.** The holds I read are short list operations. The exception is the listeners at `client+0x64`, which
run inside the CS; their bodies are UNVERIFIED. **No `__try` around the call**: an AV in `sub_5BF420` would leave client+4
held, which is the known deadlock pattern.

### A4. Distance cull / despawn of spawned ships: **not done this pass (budget)**
`known.py ActionUnspawn` was not run. The standing result stays **UNPROVEN** (brain-identity-spawn-rng.md l.191):
- METHOD: direct callers of `0x5A8AC0`/`0x70E880` were enumerated.
- COVERED: 27 + 42 direct callers.
- NAMES: none.

New lead [S]: `sub_12E2DE0` walks a spec list and clears each `spec+0x3C`. That is a population-level release; its
callers were not read. Slice 1 keeps measuring this with oracle O4.
