# Hook gating and entity identity — audit of `ref/AC4Coop`

Tree: `bf-coop/ref/AC4Coop` (alias `AC4Coop`, the reference implementation).
Image base is `0x400000` (per `RE-AC4/findings.jsonl` AC4-F-2010), so `base() + RVA` → VA = RVA + 0x400000.
All line numbers are from the working tree as read on 2026-10-25.

---

## A. The `GetUnusedPadID` hook — is it really unconditional?

### A1. The initialisation block, `src/phase1.cpp:5876-5938` (`Phase1::InstallFrameHook`)

Verbatim (config reads first, then the installs, in this order):

```
5876: void Phase1::InstallFrameHook() {
5877:     g_driveLoco = GetPrivateProfileIntA("Coop", "DriveLocomotion", 0, ".\\AC4Coop.ini");
5878:     g_snapHz = GetPrivateProfileIntA("Net", "SnapshotHz", 20, ".\\AC4Coop.ini");
5879:     if (g_snapHz < 1) g_snapHz = 1;
5880:     if (g_snapHz > 60) g_snapHz = 60;
5881:     g_driveContext = GetPrivateProfileIntA("Coop", "DriveContext", 0, ".\\AC4Coop.ini");
5882:     g_driveActions = GetPrivateProfileIntA("Coop", "DriveActions", 1, ".\\AC4Coop.ini");
5883:     g_disablePuppetAI = GetPrivateProfileIntA("Coop", "DisablePuppetAI", 1, ".\\AC4Coop.ini");
5884:     g_hybridLoco = GetPrivateProfileIntA("Coop", "HybridLoco", 1, ".\\AC4Coop.ini");
5887:     g_puppetParkX = (float)GetPrivateProfileIntA("Coop", "PuppetParkX", 0, ".\\AC4Coop.ini");
5888:     g_seekOnSwitch = GetPrivateProfileIntA("Coop", "SeekOnSwitch", 1, ".\\AC4Coop.ini");
5889:     g_minBlendIn = GetPrivateProfileIntA("Coop", "MinBlendInMs", 100, ".\\AC4Coop.ini") / 1000.0f;
5892-5897:   DriveContextMask (string, hex-or-dec) -> g_ctxMask if non-empty
5898:     // DisableSpawns is the new key; fall back to the old DisableCrowd for back-compat.
5899:     g_disableSpawns = GetPrivateProfileIntA("Coop", "DisableSpawns", 0, ".\\AC4Coop.ini")
5900:                    || GetPrivateProfileIntA("Coop", "DisableCrowd", 0, ".\\AC4Coop.ini");
5901:     g_interpEnabled = GetPrivateProfileIntA("Net", "Interpolation", 1, ".\\AC4Coop.ini");
5902:     g_interpDelayMs = GetPrivateProfileIntA("Net", "InterpDelayMs", 100, ".\\AC4Coop.ini");
5903:     g_interpMaxExtrapMs = GetPrivateProfileIntA("Net", "InterpMaxExtrapMs", 100, ".\\AC4Coop.ini");
5904:     if (g_interpMaxExtrapMs < 0)   g_interpMaxExtrapMs = 0;
5905:     if (g_interpMaxExtrapMs > 300) g_interpMaxExtrapMs = 300;
5907:     g_relevanceRadiusM = (float)GetPrivateProfileIntA("Coop", "RelevanceRadiusM", 250, ".\\AC4Coop.ini");
5908:     g_shipRelevanceRadiusM = (float)GetPrivateProfileIntA("Coop", "ShipRelevanceRadiusM", 1000, ".\\AC4Coop.ini");
5909:     if (g_relevanceRadiusM < 0.0f) g_relevanceRadiusM = 0.0f;
5910:     if (g_shipRelevanceRadiusM < 0.0f) g_shipRelevanceRadiusM = 0.0f;
5913:     InstallGetUnusedPadHook();
5914:     InstallNoPauseHook();
5915:     if (g_disableSpawns) { InstallSpawnRequestHook(); InstallCrowdSpawnHook(); }
5916:     uintptr_t b = base();
5917:     uint8_t* at = (uint8_t*)(b + RVA_HumanUpdate);          // frame hook, installed unconditionally
5919-5924:   VirtualProtect + E9 patch on RVA_HumanUpdate (steal 6)
5929-5937:   // SetGlobalMatrixInternal (VA 0x00528200 / RVA 0x128200) tracer — installed unconditionally
5938: }
```

Install order: **GetUnusedPadID → NoPause → (SpawnRequest + CrowdSpawn, conditional) → HumanUpdate frame hook → SGM tracer.**

### A2. `InstallGetUnusedPadHook` (`src/phase1.cpp:5756-5761`)

```
5756: static void InstallGetUnusedPadHook() {
5757:     uintptr_t fn = base() + 0x344CF0;                  // PlayerPadManager::GetUnusedPadID
5758:     g_origGetUnusedPad = (GetUnusedPad_t)buildTrampoline(fn, 6);
5759:     patchJmp(fn, (void*)&MyGetUnusedPadID, 6);
5760:     OutputDebugStringA("[Phase1] GetUnusedPadID hook installed\n");
5761: }
```

- Target expression: **`base() + 0x344CF0`**, i.e. RVA `0x344CF0` → VA **`0x00744CF0`** (correct for base 0x400000).
- Guard: **none.** The function body has no condition; its only caller (`phase1.cpp:5913`) is not inside any `if`.
- Callback (`src/phase1.cpp:5742-5754`):

```
5742: static char __fastcall MyGetUnusedPadID(void* padMgr, void* edx, uint8_t* out) {
5743:     if (g_blockReg) {                                  // a puppet exists -> give it its own slot
5744:         for (int i = 0; i < 8; ++i) {
5745:             if (((void**)padMgr)[i] == nullptr) {
5746:                 *out = (uint8_t)i;
5749:                 return 1;
5750:             }
5751:         }
5752:     }
5753:     return g_origGetUnusedPad(padMgr, edx, out);        // real player / fallback
5754: }
```

On entry it only tests `g_blockReg`. **When disabled it does not touch game memory at all** — it reads one global and tail-calls the trampoline. In the enabled path it *reads* `padMgr[0..7]` (8 pointer loads) and *writes* `*out` (the caller's `outId` byte, which is a caller-stack byte, not engine state) and returns 1. `g_blockReg` is not set by any ini read in `InstallFrameHook` and is not referenced by any `SpawnBody` code in this tree.

### A3. The `SpawnBody` config key

**It does not exist in the source tree.** A content grep over all `*.cpp`, `*.h`, `*.hpp` under `bf-coop` for `SpawnBody` returns **no matches**. Consequences:

- There is no `GetPrivateProfileIntA(..., "SpawnBody", ...)` line anywhere in source.
- There is no code path that reads `SpawnBody`, `SpawnBodyAuto`, `SpawnBodyKey`, `SpawnBodyOffset`, `SpawnBodySettleMs`.
- Those keys exist only in shipped/deployed inis and docs:
  - `dist/spawnbody-v1/AC.BlackFlag.PatchFix.spawnbody-v1.ini:27-30` (`SpawnBody=true`, `SpawnBodyAuto=true`, …)
  - `dist/archive/AC4BF-Coop-v0.6-HOST.ini:27-32` (`SpawnBody=true` …)
  - `dist/archive/AC4BF-Coop-v0.9-HOST.ini:27-34` (`SpawnBody=false`, `SpawnBodyAuto=false`, …)
  - `dist/archive/AC4BF-Coop-v0.5/…`, `v0.6/…` inis likewise.
  - docs: `STATUS.md:171`, `COOP-REVIEW.md:96-98`, `COOP-MASTER-PLAN.md:538`, `SPAWN-RETHINK.md:492`.

So the tree in `ref/AC4Coop` is **not** the build that produced the `spawnbody-v1` / v0.6 inis: that build had a `SpawnBody` feature whose source is absent here. Any claim of the form "SpawnBody=false disables the pad hook" cannot be sourced from this tree.

### A4. Verdict for the shipped default ini

- `GetUnusedPadID` detour: **installed, always.** Deciding line: `phase1.cpp:5913  InstallGetUnusedPadHook();` — bare statement, no `if`, no config read.
- With `SpawnBody=false` / `SpawnBody=0` as the only difference, nothing changes in this code: the hook is still installed. Even if the deployed build gated spawning on `SpawnBody`, the *detour itself* here is unconditional.
- Does the callback do work when the feature is "disabled"? Only if `g_blockReg` is true. When `g_blockReg == 0` the callback is a pure pass-through (`phase1.cpp:5753`). `g_blockReg` is the real gate, and it is a runtime flag, not an ini value — so a "disabled" build still pays one jump + one global test per `GetUnusedPadID` call.
- Note the string in the log line, `"[Phase1] GetUnusedPadID hook installed\n"` (`5756`), is unconditional, so a log grep alone cannot distinguish the two states.

### A5. `InstallSpawnRequestHook` (`src/phase1.cpp:5815-5821`)

```
5806: const uintptr_t RVA_SpawnRequestSpawn = 0x39B8D0;
5815: static void InstallSpawnRequestHook() {
5816:     uintptr_t fn = base() + RVA_SpawnRequestSpawn;
5817:     // Steal 5 bytes: push esi; mov esi,ecx; mov eax,[esi] (56 8B F1 8B 06)
5818:     g_origSpawnReq = (SpawnReq_t)buildTrampoline(fn, 5);
5819:     patchJmp(fn, (void*)&MySpawnRequest, 5);
5820: }
```

- Gated by **`g_disableSpawns`** at the call site: `5915: if (g_disableSpawns) { InstallSpawnRequestHook(); InstallCrowdSpawnHook(); }`.
- `g_disableSpawns` default is **0** (`5899`), ORed with the legacy `DisableCrowd` (`5900`). So with a default ini this hook is **not installed**.
- Resolved VA: `base()+0x39B8D0` = **`0x0079B8D0`**.
- Callback (`5810-5813`) additionally requires `playerInWorld()` (`5811`), i.e. it only declines ambient spawns once the local player exists; boot/world-load/respawn spawns pass through.

---

## B. Entity identity in the deployed code

### B1. Grep hits

Pattern `GetObjectID|9F0B50|9F0B10|A1F160|ObjectID|objId|objID|EntitySpawnedCondition_ID` over `ref/AC4Coop/src`:

| Symbol | Hits |
|---|---|
| `GetObjectID` | `Scimitar/ManagedObject.h:12`, `Scimitar/ManagedObject.cpp:4,6`, `Scimitar/World.cpp:46`, `Scimitar/BaseTypes.h:38`, `phase1.cpp:966, 2913, 2944, 4902, 5151, 5173` |
| `9F0B50` | `Scimitar/ManagedObject.cpp:6` (only), documented at `ManagedObject.h:12` |
| `9F0B10` | **no hits** |
| `A1F160` | **no hits** |
| `ObjectID` | `ManagedObject.h:12`, `BaseTypes.h:38/42` (`m_ObjectID`), `netstate.h:137` (comment) |
| `objId` | `netstate.h:137,167`; `phase1.cpp` 2172-2244, 2368-2441, 2460-2522, 2610-2621, 2728-2782, 2909-2944, 4010-4025, 4150-4200, 4257-4258; `net.cpp:48-64,106,133-151,180-243` |
| `objID` (odd case) | no hits |
| `EntitySpawnedCondition_ID` | **no hits** |

Engine binding for the id, `Scimitar/ManagedObject.cpp:4-7`:

```
4: uint64_t __thiscall ManagedObject::GetObjectID()
5: {
6: 	return Hook::CallClassMethod<uint64_t, ManagedObject*>(0x009F0B50, this);
7: }
```

`0x9F0B10` and `0xA1F160` are **not referenced anywhere in this tree** — they are not part of the identity path as built.

### B2. Capture: where an entity comes in, and what the wire identity is

`CaptureGuards` (`phase1.cpp:2263`) walks the world's reference array and takes the raw object pointer out of the handle container:

```
2270:     BaseBigArray<Reference>& ents = world->m_EntityManager.m_Entities;
2271:     int nobj = ents.GetSize();
2275:             Reference* ref = ents.GetElement(i);
2277:             HandleContainer* hc = ref->m_HandleContainer;
2279:             Entity* e = (Entity*)hc->m_Object;
```

The wire identity is the **u64 object id stored in the `HandleContainer`** (offset +12 in a packed 20-byte entry):

```
2368:             es.objId = hc->GetObjectID();
```

`BaseTypes.h:26-43`:

```
26: class HandleContainer
29: 	ManagedObject* m_Object;
30: 	int m_SoftRefCount;
31: 	int m_HardRefCount;
38: 	uint64_t GetObjectID() {
39: 		return m_ObjectID;
40: 	}
42: 	uint64_t m_ObjectID;
```

So: not a handle, not a pointer — a **u64 `m_ObjectID`** taken straight off the container the entity was enumerated through. There is a *second* notion of id used for `worldId` (`netstate.h:36`, `phase1.cpp:966`/`4902`), also `GetObjectID`.

The host then builds an **id → pointer** table (`phase1.cpp:2172-2196`):

```
2174: struct ObjEntry { uint64_t objId; unsigned int ent; unsigned int hp; };
2179: static void ObjMapAdd(uint64_t objId, unsigned int ent, unsigned int hp) { … }
2188: static bool ObjMapFind(uint64_t objId, unsigned int* ent, unsigned int* hp) {
2190:         if (s_objMap[i].objId == objId) {
```

and, on the guest, a second one (`2231-2246`):

```
2234: static void GuestObjAdd(uint64_t objId, unsigned int ent) { … }
2243: static unsigned int GuestObjFind(uint64_t objId) {
2244:     for (int i = 0; i < s_guestObjN; ++i) if (s_guestObj[i].objId == objId) return s_guestObj[i].ent;
```

`ent` is `unsigned int` — a **32-bit truncation of the raw `Entity*`**. That is the first half of the problem: the map value is an address, and on this 32-bit build it survives only because pointers fit in 32 bits; but nothing validates it before use except later `readable()`/SEH guards.

### B3. Resolution: pointer scan + position match, not a handle-table lookup

Guest side, `ApplyGuards` (`phase1.cpp:2689-2771`). Resolution is **not** `FindContainer(objId)`; it is a full re-scan of `m_EntityManager.m_Entities` with a nearest-position match, with the objId map only used as a *sticky binding*:

```
2693:             Entity* best = 0; Component* bestBhv = 0; float bestD = 1.5f * 1.5f;   // 1.5m match tolerance
2697:                 HandleContainer* hc = ref->m_HandleContainer;
2699:                 Entity* e = (Entity*)hc->m_Object;
...
2731:                 if (es.objId && GuestObjFind(es.objId) == (unsigned int)e) {
2736:                     const uint16_t localArch = (uint16_t)(*(uint32_t*)((char*)bhvC + 0x14) & 0xFFFF);
2737:                     const bool archOk = (!es.arch || localArch == es.arch);
2741:                     if (archOk && (sdx*sdx + sdy*sdy + sdz*sdz) < 100.0f * 100.0f) {
2742:                         best = e; bestBhv = bhvC; break;
2743:                     }
2744:                     GuestObjForget(es.objId);
2745:                 }
2746:                 float dx = e->m_GlobalMatrix.M41 - es.pos[0];
...
2750:                 if (d < bestD) { bestD = d; best = e; bestBhv = bhvC; }
...
2757:             if (es.objId) {
2758:                 uint64_t owner = GuestObjOfEnt((unsigned int)best);
2759:                 if (owner && owner != es.objId) { … "refused to steal" … continue; }
...
2776:             GuestObjAdd(es.objId, (unsigned int)best);   // objId -> local mirror, for inbound events
```

Host side, inbound health events, `ApplyPeerHealth` (`phase1.cpp:4152-4200`):

```
4152: static void ApplyPeerHealth(uint64_t objId, unsigned short life, float x, float y, float z) {
4154:     bool byId = ObjMapFind(objId, &ent, &hp);
4156:         // Guest side: objId -> local mirror, learned from the snapshots.
4157:         unsigned int ge = GuestObjFind(objId);
4162:         if (!e) { L("[Kill] event objId=%llu unresolved (no soldier within 4m)\n", …); return; }
4165:         L("[Kill] objId=%llu unknown -> position fallback ent=%08X\n", …);
4175:             L("[Kill] objId=%llu -> stale ent=%08X, binding dropped\n", …);
4176:             GuestObjForget(objId);
```

So the ordering is: **id→pointer map first, raw pointer second, 4 m position search only as a last resort** — i.e. id resolution is exact when the map is warm, and positional when it is not.

`Scimitar/HandleManager.h:30-31` does declare the engine's real lookups:

```
30: 	HandleContainer* __thiscall FindContainerNoLock(uint64_t ID, int memoryAddress);	// 0xA0BBF0
31: 	HandleContainer* __thiscall FindContainer(uint64_t ID, void* memoryAddress);		// 0xA0BB40
```

**No call site of `FindContainer`/`FindContainerNoLock` appears in the identity paths quoted above** — capture reads `hc->GetObjectID()` off a container it already has, and the guest resolves by scanning and comparing positions. (A repo-wide grep for `FindContainer` was not run inside this audit's budget; the negative claim covers the identity functions quoted here.)

### B4. Explicit statement: raw pointers, and the two addresses

- **Yes, the code stores and compares raw pointers.** `ObjEntry::ent` and the guest table's `ent` are `unsigned int` casts of `Entity*`/`Human*`/health-service addresses (`phase1.cpp:2174`, `2234`, `2380`, `2776`), and the sticky-binding test is pointer equality: `GuestObjFind(es.objId) == (unsigned int)e` (`2731`), plus pointer-set membership in `usedEnt[]` (`2725`), `PeerApplied` (`2255-2257`), `s_capDead[]` (`2396`), and `GuestObjOfEnt` (`2613`). Stale-pointer defence is *after the fact*: `readable()`, SEH, and the 100 m "impossible jump" test at `2741`.
- **`0x9F0B50` is used** — it is the engine `ManagedObject::GetObjectID`, called through `ManagedObject.cpp:6`. It is only used for `worldId` in this tree's capture path (`phase1.cpp:966`, `2913`, `4902`, `5151`); the per-entity `objId` comes from the container's stored `m_ObjectID`, not from a call.
- **`0x9F0B10` is not used anywhere.**
- **`0xA1F160` is not used anywhere.**

### B5. Wire struct fields used for identity (`src/netstate.h`)

```
127: struct EntityState {
128:     uint32_t key;          // index in the source list
129:     uint8_t  kind;         // 2 = guard (soldier), 1 = ship
130:     uint8_t  dead;
131:     uint8_t  stage;
132:     uint8_t  _pad;
133:     float    pos[3];
134:     float    quat[4];
135:     uint32_t actionAlias;
136:     int      hullHP;
137:     uint64_t objId;        // host-assigned stable identity (HandleContainer::m_ObjectID); 0 = unknown
138:     uint16_t hp;
139:     uint16_t arch;         // archetype id at behaviour+0x14
140: };
142: struct EntityPacket {
143:     uint32_t magic;
144:     uint32_t protoVer;
145:     uint32_t seq;
146:     uint32_t count;
147:     EntityState ents[MAX_SYNC_ENTITIES];
148: };
```

Identity on the compact wire (`netstate.h:158-181`, `net.cpp:63-151`): the record identity is `(idKind, wireId)`, where `idKind = 0` means "real objId" and `idKind = 1` means "synthesised from `kind`+`key`" (`net.cpp:133-134`, `ShadowId` at `63-64`). `EF_OBJID = 1u << 8` is declared (`netstate.h:167`) but `net.cpp:128` states objId is carried by the record identity, **never** by a field bit — so `EF_OBJID` is dead in the encoder. `key` is a *list index* (`netstate.h:128`, "index in the source list"), which is not stable across peers and is why ships fall back to `0xAABBCCDD00000000 + i`-style shadow ids (`net.cpp:48-49`, synthetic id at `192`).

---

## Table — hook | target expression | resolved VA | gated by | installed by default? | does work when disabled?

| Hook | Target expression (`src/phase1.cpp`) | Resolved VA | Gated by | Installed by default? | Does work when disabled? |
|---|---|---|---|---|---|
| `PlayerPadManager::GetUnusedPadID` (`MyGetUnusedPadID`) | `base() + 0x344CF0` (`5757`) | `0x00744CF0` | **nothing** — call at `5913` is unconditional; internally `g_blockReg` (`5743`) | **Yes** | No: pure pass-through to trampoline (`5753`); no game-memory read/write on that path |
| `SpawningRequest::Spawn` (`MySpawnRequest`) | `base() + RVA_SpawnRequestSpawn` = `base()+0x39B8D0` (`5806`, `5816`) | `0x0079B8D0` | `g_disableSpawns` at `5915`; callback also needs `playerInWorld()` (`5811`) | No (default 0 at `5899`) | n/a — not installed; if installed with flag flipped at runtime, forwards to original (`5812`) |
| `CrowdHerder::UpdateSpawningNeeds` (`MyCrowdSpawnNeeds`) | `base() + 0x1578B50` (`5827`, `5837`) | `0x01978B50` | `g_disableSpawns` at `5915`; callback checks it at `5832` | No | n/a — early-returns when `g_disableSpawns` |
| Focus-loss `sub_4054D0` (`MyDeactivate`) | `base() + RVA_Deactivate` (`5772`) | (RVA constant, `5772`) | **nothing** — `5914` | Yes | n/a — swallows `active==0` only |
| `Human` update frame hook (`FrameDetour`) | `base() + RVA_HumanUpdate` (`5917`) | (RVA constant) | **nothing** | **Yes** | always runs (per-frame, main thread) |
| `SetGlobalMatrixInternal` tracer (`SgmDetour`) | `base() + 0x128200` (`5930`) | `0x00528200` | **nothing** | **Yes** | always runs; logs the caller of every ship transform write |

---

## Identity path summary

| Step | Function | Address / location | Mechanism |
|---|---|---|---|
| Enumerate | `CaptureGuards` | `phase1.cpp:2263` | `world->m_EntityManager.m_Entities` (`BaseBigArray<Reference>`) → `Reference::m_HandleContainer` → `HandleContainer::m_Object` raw `Entity*` |
| Derive id (per entity) | inline `HandleContainer::GetObjectID` | `BaseTypes.h:38-42`, field `m_ObjectID` at +12 | u64 read off the 20-byte container; **no engine call** |
| Engine id API (world only) | `ManagedObject::GetObjectID` | `ManagedObject.cpp:4-7` → `Hook::CallClassMethod(0x009F0B50, this)` | u64 |
| Host store | `ObjMapAdd` / `ObjMapFind` | `phase1.cpp:2179` / `2188` | `objId → (u32)Entity*`, plus health-service address; 256 entries |
| Host life watch | `HostLifeFor` | `phase1.cpp:2210` | `objId → hpSvc ptr`, generation-stamped |
| Wire | `EntityState::objId` / `EntityWireHeader` | `netstate.h:137`, `172-178`; `net.cpp:63-151` | u64 objId, or synthesised `kind+key` id with `idKind=1` |
| Guest store | `GuestObjAdd` / `GuestObjFind` / `GuestObjOfEnt` / `GuestObjForget` | `phase1.cpp:2234` / `2243` / `2613` / `2619` | `objId → (u32)Entity*` |
| Guest resolve | `ApplyGuards` | `phase1.cpp:2689-2771` | sticky binding by map + arch + 100 m sanity, else nearest body within **1.5 m** (`2693`), one-body-per-objId check (`2757`) |
| Inbound event resolve | `ApplyPeerHealth` | `phase1.cpp:4152-4200` | `ObjMapFind` → `GuestObjFind` → 4 m positional fallback (`4162`), stale-binding drop (`4175`) |
| Engine table API (unused here) | `HandleManager::FindContainer` / `FindContainerNoLock` | `HandleManager.h:30-31` → `0xA0BB40` / `0xA0BBF0` | declared but not called in these paths |

---

## What should change

1. **`phase1.cpp:5913` — gate the pad hook or admit it is permanent.** `InstallGetUnusedPadHook();` runs regardless of every ini value; combined with `dist/archive/AC4BF-Coop-v0.9-HOST.ini:27 SpawnBody=false`, the deployed configuration cannot actually turn the detour off. Reason: a documented "off" switch that only silences *behaviour* while still patching engine code is a false guarantee, and `COOP-REVIEW.md:96-98` attributes an NVIDIA shader-compiler interaction to this detour — a feature that keeps a trampoline live in `GetUnusedPadID` for a feature that is off is the worst of both.
2. **`phase1.cpp:5742-5754` — move the gate ahead of the trampoline build, or add an ini key.** `g_blockReg` is a runtime flag; add a `SpawnBody`/`PadHook` read in `InstallFrameHook` (the `SpawnBody` keys exist in shipped inis at `dist/spawnbody-v1/…ini:27-30` but **no source reads them**) so the decision is made once at install, not inferred at runtime.
3. **`phase1.cpp:2174` and `2234` — stop storing `Entity*` as `unsigned int`.** `struct ObjEntry { … unsigned int ent; }` and `s_guestObj[].ent` hold truncated pointers; every consumer then needs `readable()`/SEH (`4167-4176`) to survive heap reuse. Store the `HandleContainer*` or re-resolve through `HandleManager::FindContainer(0xA0BB40)` before use.
4. **`phase1.cpp:2731` — replace the pointer-equality sticky test with an id lookup.** `GuestObjFind(es.objId) == (unsigned int)e` presumes the stored address is still the entity; the follow-up 100 m test (`2741`) is an admission that the assumption is unsafe. Resolve `objId` → container → `m_Object` each tick, or verify `hc->m_ObjectID` still equals `es.objId` while scanning (the scan at `2697-2699` already has `hc` in hand — one comparison there makes the binding self-validating).
5. **`phase1.cpp:2693` — the 1.5 m positional match is the only cross-peer identity fallback.** Two peers in the same crowd can bind the same body to different host entities (guarded only by `usedEnt[]` at `2725` and the steal check at `2757`). An objId-first path — `FindContainer(objId)` at `0xA0BB40` — would remove this class of mismatch entirely, and `Scimitar/HandleManager.h:30-31` already encodes it.
6. **`netstate.h:167` — remove `EF_OBJID` or honour it.** `net.cpp:128` explicitly says objId is carried by the record identity and never by a field bit; a live enum value that the encoder ignores invites a future change to emit it twice.
7. **`netstate.h:128` — `key` is a list index, not an identity.** `uint32_t key; // index in the source list` is the fallback identity (`idKind=1`, `net.cpp:133`), which `net.cpp:48-49` already acknowledges as unstable for ships. Any entity without a container id is unidentifiable across peers by construction; treat "no objId" as "don't sync", or add a content hash as `phase1.cpp:2909` proposes ("the id is content-derived and can replace position matching entirely").

---

### Residual unknowns (not resolvable in this tree)

- The build that ships `SpawnBody*` ini keys has **no source here** (`SpawnBody` has zero hits across all `*.cpp/*.h/*.hpp`), so its default and its gating of `InstallGetUnusedPadHook` cannot be quoted from code.
- `9F0B10`, `A1F160` and `EntitySpawnedCondition_ID` are absent from the tree; whatever the plan expects them to be, nothing in `ref/AC4Coop` touches them.
- A repo-wide grep for `HandleManager::FindContainer` call sites was not run (budget); the "unused" finding covers the identity functions quoted above only.
