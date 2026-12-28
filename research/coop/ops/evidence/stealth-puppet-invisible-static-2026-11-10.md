# Why guards ignore the puppet — static follow-up to X2 round 3, 2026-11-10

Status: **collision hypothesis REFUTED live the same day** (`RUN-2026-11-10-X2b/RESULT.md`: PuppetPhysics=1, collision
untouched, guard facing the puppet at 11 m for 57 s - no reaction). §1 (g_blockReg retraction) and §3 (perception is fed
by an event `Channel`) still stand. Original status: leading hypothesis, statically supported, NOT yet tested live. Binary: AC4BFSP (IDA md5 2058342866688f78…),
DB discarded on exit. Source: `ref/AC4Coop` at `cddbc41`.

## 1. Retracted suspect: `g_blockReg`

`RESULT-round3.md` ranked "`g_blockReg` keeps the puppet out of player/gamer registration" first. **Wrong.** The
mod's `MyGetUnusedPadID` detour (phase1.cpp ~10353) only acts while `g_blockReg` is set and then hands the puppet the
first **empty pad slot**; `BhvAssassin::AddToWorldInternal` still enrols it. The puppet IS a registered player/gamer,
on its own pad. (The comment at TrySpawnPuppet step 5 - "skips player/gamer/pad enrollment" - is stale.)

## 2. What the mod does to the puppet's physical presence (source, default config)

- `[Coop] PuppetPhysics=0` (default): every snapshot `SetGlobalMatrixInternal(&m, updatePhysics=false)` - matrix and
  graphic/skeleton only, "no capsule push, no physics invalidation" (phase1.cpp ~1640).
- `CharacterController::m_DriveEntity = false` (both modes).
- One-shot per puppet: `sub_636480(&cc->m_FilterInfo, 0x28)` - collision layer **0x28 = Disabled** (`[Pup] collision
  filter -> Disabled`). `sub_636480` special-cases layer 40 (0x28): when either the old or new layer is 40 it skips
  the per-layer flag recomputation and just stores the layer bits (`*this & 0x3F`), then propagates to the physics
  object at `this+8`.
- Net effect: the puppet is a render mirror with no collision participation.

## 3. Perception's candidate source is an EVENT CHANNEL, not a spatial broad-phase (correction)

`perception-manager-step.md` describes `0x174AF70` registering "the query with the global broad-phase" via
`sub_777350(this+60, sub_7B0BA0())`. Read in IDA:

- `sub_7B0BA0` (144 callers) = lazy singleton: `alloc 32` -> `sub_6687F0` sets vtable **`0x01E5CBD0` = class `Channel`**
  (class-info-map.tsv, desc `0x02788FA8`).
- `sub_777350(this, a2)` = `sub_66CD30(this)`: takes a refcounted handle to the listener and **appends it to the
  channel's listener array** (grow at `+0x0C/+0x0E` or `+0x1C/+0x1E`), under a lock (`dword_2AC1F84`).

So the guard's perception step **subscribes a listener to an event `Channel`**; candidates arrive as posted events
(`a3+0x0C` handle per record), not from a spatial scan the mod could join by having a valid handle. Who posts those
events was not read. The most plausible poster for "a body is near/visible" is physics/trigger overlap, which a
collision-layer-Disabled body never produces.

## 4. Hypothesis and the decisive test

**H:** guards never receive perception events for the puppet because its capsule is on the Disabled collision layer
(and/or never moved by physics), so the event source never sees it.

**Test (config only, no build):** rerun the X2 rooftop protocol with `[Coop] PuppetPhysics=1` (physics warp each
snapshot, collision filter untouched). Control as before; puppet in front of an unalerted rooftop guard.
- Guard flips `+0x7C` 4 -> 12 (and/or `+0x7E` pulse 10) with the player hidden -> H confirmed; stealth parity needs the
  puppet's collision presence (with its own side effects: the puppet can push/block, the reason position mode exists).
- No change -> H refuted for collision; next suspect is the event poster's own filter (static: who posts on the
  Channel that `0x174AF70` subscribes to).

## 5. Not covered

The event poster; whether layer 0x28 alone or the frozen physics transform is what matters; AC4BFMP.
