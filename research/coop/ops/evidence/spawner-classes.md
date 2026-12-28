# Spawner class family — what it is for, given that spawn already works another way

**Status: RECONCILED.** This note supersedes the "open the spawn classes" RE dispatch. The class family
below was identified **by name only** in the earlier `enemy-spawn-parity.md` / `scripted-spawner.md` /
`spawn-params-lead.md` passes and called "the spawn path" — but it is **authored source data**, not the
ingestion path. Spawn is already resolved and verified live, through a different mechanism (`EntityBuilder`).

Binary: `AC4BFSP.exe` (SP, sha256 pin `bc11ad79…ab5150`, imagebase `0x400000`). Descriptors are the
`class-info-map.tsv` col-2 records; the allocator descriptor layout is confirmed: `+0x18` = object size,
`+0x30` = constructor/clone pointer, `+0x58` = alloc flags (the exact fields `sub_A38120` reads).

## The resolved spawn route (not this class family)

From `SPAWN-RETHINK.md` §15, verified in game 2026-10-11, live in `ref/AC4Coop/src/phase1.cpp`
`Phase1::TrySpawnPuppet` (L471):

```
world  = GetCurrentWorld()                    RVA 0x14D4D0  (VA 0x0054D4D0)
player = world->GetPlayer()                   RVA 0x30E810  (VA 0x0070E810)
selector  = *(void**)0x04DEEF90               // PlayerProgression cached RowSelector
builderHC = *(void**)0x04DEEF94               // cached EntityBuilder HandleContainer
DuplicationManager::Begin(1,0)                RVA 0x62D5A0
dupSel = selector->Duplicate(0,0)             RVA 0x3A3BD0
DuplicationManager::End()                     RVA 0x62F320
rc = builder->BuildEntityWithSelector(&e, dupSel)  RVA 0x1FAC00 (VA 0x005FAC00)
world->AddEntity(e)                           RVA 0x30E860
```

The populated builder is the **player's cached EntityBuilder** — the object the naive passes never looked
for. `BuildEntityWithSelector` is `EntityBuilder` vtable **slot 17** (`+0x44`, `0x5FAC00`). The old verdicts
were written about the *naive routes* (class-descriptor factory `sub_A38120`, `Spawn*Params` blobs,
`SceneSpawner` virtuals). Those routes fail — but they are routes that fail, **not proof of absence**.

## What the class family actually is (verified this pass)

| class | descriptor | +0x18 size | +0x30 ctor/clone | vtable (tsv col 1) | note |
|---|---|---|---|---|---|
| `Spawner` | `0x0278DE00` | `0x120` | `0x6B2ED0` (thunk → `0x6B2150`) | `0x01E609E8` | base of the spawner hierarchy |
| `SpawnerComponent` | `0x027B0410` | `0x130` | `0x79C520` | `0x01E6D288` | ctor installs vtable + calls base ctor `0x6B22D0` |
| `SceneSpawner` | `0x029B4F38` | `0x108` | `0x16122E0` (thunk → `0x160CA30`) | `0x026DADE8` | scripted-spawner.md: "no spawn virtual" |
| `SceneSpawningSource` | `0x02ABB2F0` | `0x30` | `0x1C65AC0` (clone: `sub_A38120(off_2AB4C98, …)` + float-array copy) | — | copy/clone ctor, not a spawner |
| `SceneActorSource` | `0x02790FD8` | `0x20` | **null** (abstract) | `0x01E615D0` | never constructed directly |
| `SpawnShipVehicleParams` | `0x029E32C8` | `0xA0` | `0x1718B70` (clone: `sub_A38120(off_29DDF98[0], …)` + `sub_6F54F0` + `sub_A27530(+44)`) | — | ship-vehicle **params blob**, clone-shaped |

Key observation: `SceneSpawningSource` and `SpawnShipVehicleParams` store a **clone** at descriptor `+0x30`,
and `SceneActorSource` stores **null** — none stores a "make an entity" constructor. `sub_A38120(descriptor, 0)`
calls `+0x30` as a ctor; for these classes that slot is a clone (thiscall, 3 args) or empty. These are
**serializable source/params records**, exactly as `scripted-spawner.md` and `spawn-params-lead.md` concluded.
The class names were **never the missing mechanism** — the missing piece was the *consumer* (the player's
`EntityBuilder`), which `SPAWN-RETHINK.md` §15 located and `AMBIENT-NPC-SYNC-PLAN.md` L269 re-confirmed.

## Still unproven (do not build on these)

1. **A guard-shaped (non-player) body.** `BuildEntityWithSelector` with the player's cached `RowSelector`
   produces an **Edward clone** (`AMBIENT-NPC-SYNC-PLAN.md` L269: entity vt `0x1E4CE90`, children=32,
   `added=1`, user-verified rendered). Producing a *sailor/guard* body needs a crowd selector/skinning path;
   the crowd route (`EntityBuilder` slot 39 = `0x5FD730`, hash → template → clone → activate → job flush)
   AV'd **3/3** (`0xC0000005`) when driven with `this` = builder, and `world+0x924` is `Ai::SpawningManager`
   (its `+0x84`/`+0x94` read as garbage), not the template manager.
2. **AI / faction / streaming membership** of the driven body — §15 verifies a *rendered* body, not a body
   the world's AI/streaming treats as a living NPC.
3. **Pad-enrollment hook required** (`PlayerPadManager::GetUnusedPadID` RVA `0x344CF0`) so the puppet does not
   steal the real player's pad/gamer (else "you lose inventory").
4. **Builder-handle reload path** (if the cached builder is released: `HandleManager::CreateReference`
   RVA `0x60BE50` + `LoadingThread::AddLoadTask_Callback` RVA `0x62A6C0` + `GetWaitTasks` RVA `0x6278F0`) —
   listed, not verified live (the verified run used a live cached builder).
