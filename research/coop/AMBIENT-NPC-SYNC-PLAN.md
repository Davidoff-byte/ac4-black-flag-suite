> **REOPENED 2026-10-14 — template-table thread exhaustively closed (see §6).**

> **DROPPED 2026-10-12 — effort closed by user decision (not paused).** The ambient-NPC-sync work is
> closed; the two-player co-op is unaffected (it still ships and works). See `MODLOG.md` 2026-10-12 for
> the proven/dead-end summary. The plan body below is kept as **reference only** — do not start Phase 1.

# Ambient NPC sync — engineering plan (architecture + phased roadmap)

_Status: plan. Not implemented. Companion to `PLAN-v2.md` (the working co-op) and the SPAWN-RETHINK notes. Read this before committing any RE time to the "NPC tail"._

Target: `AC4BFSP.exe`, x86, base `0x400000`, single-player. All RVAs below are base-relative; VAs in the corpus are RVAs = VA − `0x400000`.

---

## 1. Honest framing — is this achievable, and what does it cost?

**Short answer: partial, not full.** "Ambient NPCs appear and match on both clients" splits into three
things that have very different difficulty:

| What you want | Verdict | The wall |
|---|---|---|
| NPC **presence** matches (the same guard/pedestrian exists on both screens at the same spot) | **Achievable** | identity — but *soft* if one side is authoritative (host assigns the id) |
| NPC **position** matches and stays within a tolerance | **Achievable, cheap** | none — this is just the existing puppet matrix replication, reused N times |
| NPC **animation** matches (the crowd's actual locomotion/gesture) | **Not transplantable as-is** | crowd anim class — the puppet's 46-slot action path is a *different class* from crowd bodies |
| NPC **full state** (health, alert, combat, mission scripting) | **Out of scope forever** | world authority stays local; missions/AI/events are never shared (the corpus's own verdict) |

### The hard walls, ranked by how hard they really are

1. **Crowd anim class — the real wall.** The puppet is animated via `SetTargetAction` + the 46-slot
   locomotion blend tree on the *player/puppet* anim layout (`+0x8D0` = scalar anim layout). Crowd
   bodies have a **different layout** (`+0x8D0` = mixed pointer tables), crowd ctl vt `0x026E34D8`,
   behavior vt `0x026E2820`. **You cannot point the puppet's action-replication path at a crowd body.**
   This is the wall that decides the whole design: either you (a) give up crowd-exact animation and
   approximate with the puppet's locomotion blend, or (b) do crowd-specific RE on the crowd anim
   controller — a new, unproven action path. There is no third option.

2. **Identity — hard but solvable *only if one side owns the list*.** No cross-machine-stable entity id.
   The only matching signal the corpus has is type + world position + stderr. Matching two
   *independently-seeded* crowds (the "twin" model) is a fragile nearest-neighbour guess that breaks on
   crossing, death, and despawn. But if one client is **authoritative** (the host enumerates its own
   crowd and numbers them), identity becomes trivial — the id is just the host's array index. This is
   why the twin-drive option is the trap and the relay option is the exit.

3. **Cull/streaming — hard but *managed*, not fatal.** Crowd bodies are streamed within ~200 m and
   "streamed away and re-picked". Anything that holds a raw pointer across frames will go stale. This
   kills any "spawn a body and keep driving it by pointer" naive loop. The mitigation already exists in
   the corpus: 64-bit id lookup via `HandleManager` (singleton VA `0x04DD5FA0`, `CreateReference` RVA
   `0x60BE50`) — resolve by id every frame, re-acquire on stream-in, drop on stream-out. Combined with a
   **relevance window** (our own, since BF MP's `S2C_GettingRelevant/Irrelevant` is compiled out of SP),
   the cull becomes a feature: you only ever represent the ~N NPCs near the host player.

4. **Bandwidth — hard *if you try to mirror everything*, cheap *if you tier it*.** The wire is one
   packed `PlayerState` (≈400 B: matrix + speed/heading + action + `blendFactors[46]` + ratio + blend-in
   + 128 B swim union) at 20 Hz ≈ 8 KB/s *per NPC*. Full-pose mirroring of 20 NPCs = 160 KB/s/dir —
   works on a LAN, degrades on Radmin VPN, and is mostly wasted (you don't need 20 Hz pose for a
   pedestrian 150 m away). Tiering (full anim for nearest 1–3, position+state for the rest at 5–10 Hz)
   brings 20 NPCs to a few KB/s.

5. **The "spawn a non-player body" question — the gating unknown.** Everything that works today spawns
   **the peer's avatar from the *local player's* cached `EntityBuilder`** — i.e. it always builds a
   player-shaped body. To represent an NPC you need a guard/pedestrian/ship-shaped body. It is
   **unverified** whether `BuildEntityWithSelector` (`0x1FAC00`) + the `ProgressionCharacterSelector`
   (`0x9F1F876B`) can be made to yield a non-player character, or whether the puppet body's character
   model can be swapped post-build. **This is the single most important follow-up RE probe**; see §4.

**Soft walls** (mutable, no RE miracle needed): the wire format (add a packet type), the relevance
window (pure bookkeeping), the interest cap (a constant), the interpolation (reuse the existing 100 ms
lerp), and the freeze/placement primitives (already proven — see §3).

**Conclusion up front:** "Send the NPC data from one PC to the other" is **not** the dead end the other
routes were — *presence + position + coarse state* relay genuinely works. But "send the NPC data" is not
sufficient: you must also (a) pick an authority, (b) build a relevance window because there's no
interest management in SP, and (c) solve the body-skinning question, because the only proven animation
path animates player-shaped bodies. Full crowd-animation fidelity and mission/scripted NPCs remain out
of reach. That is the honest framing.

---

## 2. Design options (ranked)

### D — Accept-local-crowds (zero-effort baseline) — *do this first, always*
- **Mechanism:** `DisableSpawns=0`. Each client keeps its own full, independently-seeded crowd.
- **What it needs:** nothing. One flag.
- **Cost:** zero.
- **Fidelity:** ambience restored, but NPCs do *not* match — guards exist on one screen that don't on the
  other, they walk differently, they're in different places.
- **Verdict:** This is the honest "weekend" result and the correct *starting point* for every other
  option. It is also the fallback if the body-skinning probe fails. **Not optional — this is phase 0.**

### A — Suppress-own + mirror-relay (host-authoritative) — *the recommended core*
- **Mechanism:** Host runs `DisableSpawns=0`; client runs `DisableSpawns=1`. Host enumerates its own
  crowd (via the crowd/free-roam spawn bookkeeping, `0x1FD730`, enqueue/drain `0x1A8A80`/`0x55240`) and
  assigns array-index ids. Host broadcasts an `NpcState[]` tiered stream. Client spawns/represents one
  body per host id and drives it with the *existing* placement + action-replication primitives.
- **What it needs:** a wire addition (separate packet type), a relevance window (host-side), a
  body-skinning capability (the §4 unknown), and the freeze/placement primitives (proven).
- **Cost:** moderate (days of RE + engine work, mostly the skinning probe).
- **Fidelity:** presence + position + coarse locomotion (walk/run/idle from the 46-blend), *not*
  crowd-exact animation. Health/alert/combat not shared.
- **Verdict:** the only architecture that sidesteps identity (host authority) and cull (per-frame id
  re-resolve + window). Recommended, scoped by E2.

### B — Twin-drive (client keeps its own crowd, matches + freezes + drives twins) — *the trap*
- **Mechanism:** both clients `DisableSpawns=0`. Each matches its own crowd member to the host's by
  type + position; on the client, freeze the twin (`Component::SetEnabled(false)`, proven) and drive its
  matrix from the host.
- **What it needs:** a cross-machine matching pass (nearest same-type within radius), plus *still* the
  crowd-anim problem (you froze the twin, now you must animate it — and the puppet path won't).
- **Cost:** high; brittle.
- **Fidelity:** potentially higher when matching is right (the client's own crowd supplies the model and
  the ambient behaviour), but **matching errors = popping, duplicate guards, phantom deaths**. The
  identity wall is at its maximum here, *and* it doesn't even escape the crowd-anim wall.
- **Verdict:** Rejected as a primary route. The project already closed "match by position" as
  "matching is ours" precisely because it's the hard part; B makes it the load-bearing part. Keep only
  as a *possible skinning fallback* inside A (see §3 phase A2).

### C — Hybrid (relay decides, local crowd supplies the skin)
- **Mechanism:** A's host-relay for presence/position/state, but when the client already has a
  matching local crowd member it *uses* that body as the skin and only overrides matrix/state; otherwise
  it falls back to a relayed puppet body.
- **What it needs:** everything in A *plus* the B matching pass as a soft fallback.
- **Cost:** highest; two anim paths, two spawn paths, matching on top.
- **Fidelity:** best-case high, worst-case = A. Complexity/risk highest.
- **Verdict:** the eventual ideal, **not** the next step. Get A solid first; C is A2-with-a-cache.

### E — Narrower scoping (decide what "NPC" means before building anything)
- **E1 — guards only:** sync only a small, salient, bounded subset. Lower N, lower bandwidth, high
  perceived coherence (players notice a missing guard more than a missing pedestrian). *Strongly
  recommended as the first real slice.*
- **E2 — relevance window / nearest-N:** cap the stream to the ~N NPCs within a radius of the host
  player. Replaces the compiled-out BF MP interest management with a 20-line distance filter. *Required
  regardless of E1.*
- **E3 — only presence, not state:** ship type + matrix + coarse state (walk/idle), never health/alert.
  This is not a "reduction" — it's the *definition* of what's actually achievable; anything more hits
  the world-authority wall.
- **E3-bis — scripted/mission NPCs: NOT an escape hatch.** "Sync only mission NPCs" sounds narrower but
  is *harder*: mission NPCs are owned by mission logic, which the corpus's own verdict says is never
  shared. Syncing them means syncing mission state, which is the true "long tail", not a shortcut. Flag
  it so it's never re-chased.

**Ranking:** `D` (free) → `A ∩ E2 ∩ E1` (the build) → `C` (long-term polish). `B` is a trap. `E3-bis`
is a mislabeled hard problem.

---

## 3. Recommended route + phased roadmap

**Route:** host-authoritative mirror-relay (A), scoped to a relevance-windowed, tiered, guards-first
slice (E2 ∩ E1), presence + coarse locomotion only (E3). Every phase ships independently and has its own
oracle.

### Phase 0 — Restore ambience (D), flag-driven — *hours, no RE*
- **Mechanism:** add a runtime toggle to re-enable `SpawningRequest::Spawn` (`0x39B8D0`) and un-no-op
  `CrowdHerder::UpdateSpawningNeeds` (`0x1578B50`) so both clients run their own crowd. Keep the puppet
  path untouched.
- **Hooks:** the two RVA patches already documented (`0x39B8D0`, `0x1578B50`); `DisableSpawns` becomes a
  per-instance value instead of a hard no-op.
- **Wire:** none.
- **Risks:** crowd + puppet coexistence is untested — the puppet's `SetEnabled(false)` freeze must not
  accidentally freeze *other* crowd bodies via a shared `AIComponent` table walk. **Unknown to confirm
  first:** how crowd bodies are found, so the freeze can be scoped to exactly one entity.
- **Acceptance oracle (numbered in-game check):** (1) both clients show ≥1 crowd NPC in a plaza scene
  with `DisableSpawns=0`; (2) the puppet still moves and animates; (3) no crash over 5 min. Log a
  `CrowdHerder` spawn count each side — **PASS = count > 0 on both, puppet intact, no crash.**

### Phase 1 — Host-side enumeration + relevance window (A, host half) — *days*
- **Mechanism:** host hooks the per-frame Human update (`0x12FAACD`) to walk the crowd spawn
  bookkeeping (`0x1FD730`, `0x1A8A80`/`0x55240`) and build a bounded list: `{index, type, matrix, coarse
  state}` for the nearest-N (N ≈ 8–20) crowd entities within a radius of the host player. Drop
  streamed-out entities (re-resolve by `HandleManager` id each frame — `0x04DD5FA0` + `CreateReference`
  `0x60BE50`). Assign stable index ids by insert-order + handle, so an entity that streams out and back
  keeps its id.
- **Hooks:** `0x12FAACD`, `0x1FD730`, `0x1A8A80`/`0x55240`, `HandleManager` id lookup.
- **Wire:** add a **second packet type** `NpcStatePacket { u8 count; NpcState npcs[N]; }` with
  `NpcState { u32 id; u32 type; f32 x,y,z; f32 yaw; u8 stateFlags; }` ≈ 32 B/NPC. **Do not** extend
  `PlayerState` — it is size-checked and the 20 Hz puppet path must stay untouched. Ship this packet at
  5–10 Hz, separate from the puppet stream.
- **Risks:** enumeration source is unverified — the free-roam spawn API may not expose a live, iterable
  list of *currently-streamed* crowd entities. **Unknown to confirm first:** is there a walking
  container of streamed crowd, or must we instrument spawn/drain (`0x1A8A80`/`0x55240`) ourselves to
  maintain the list?
- **Acceptance oracle (log-comparable):** host dumps its broadcast set (`id,type,x,z`) to stderr; a
  scripted "teleport both players to a fixed plaza" scene makes it deterministic. **PASS = the host's
  broadcast set is stable across two runs (same scene → same set, modulo stream jitter), and its size
  stays ≤ N.** This is a byte/log-diffable signal, not "looks right".

### Phase 2 — Client representation + coarse drive (A, client half) — *the long phase*
- **Mechanism:** client (still `DisableSpawns=1`) receives `NpcStatePacket` and, for each id, ensures a
  body exists, then places + drives it: freeze (`Component::SetEnabled(false)`, `phase1.cpp:572`),
  place via `SetGlobalMatrixInternal` + `CharacterController::m_DriveEntity=false` (jitter-free, proven),
  and animate coarse locomotion through the **existing** puppet action path (walk/run/idle from the
  46-blend tree). Resolve by id every frame; on stream-out of the *client's* body, re-acquire.
- **Hooks:** the puppet placement/freeze path (proven), `HandleManager` id lookup, `BuildEntityWithSelector`
  `0x1FAC00` / `world->AddEntity` `0x30E860` for any (re)spawn.
- **Wire:** none new; consume the Phase 1 packet.
- **Risks — the two that decide feasibility:**
  1. **Body skinning (gating).** The current spawn route always builds a *player-shaped* body from the
     local player's `EntityBuilder`. Producing a guard/pedestrian body is **unverified**. Options: (a)
     `BuildEntityWithSelector` + `ProgressionCharacterSelector` (`0x9F1F876B`) forced to a crowd
     character; (b) post-build model swap on a puppet body; (c) **B-as-skinning**: client keeps a hidden
     local crowd and reuses its bodies as skins, driving their matrices only. **Confirm (a)/(b)/(c) before
     promising anything.**
  2. **Do NOT try to drive crowd-class bodies with `SetTargetAction`.** It will not transplant (crowd
     `+0x8D0` ≠ player `+0x8D0`). If skins end up crowd-class (option c), the animation must come from a
     crowd-specific path — `0x1FD730`, motor setter `0x425EA0`, walk-child vt `0x01E41E58` — a *new*,
     unproven RE surface. If that's the only path, coarse-anim fidelity drops to "position + facing" and
     this phase shrinks accordingly.
- **Acceptance oracle (numbered in-game check + log):** with both players in the fixed plaza, (1) the
  client renders the same *number* of guards as the host within the window; (2) a host-watched walking
  guard's client twin stays within ~2 m (log the max position delta over 30 s — **PASS = max delta < 2 m,
  anim alias matches walk**); (3) no T-pose/glide (the pose-mirror failure mode the project already
  closed — its absence is itself a check).

### Phase 3 — Tiered animation + bandwidth budget — *days, polish*
- **Mechanism:** full 46-blend anim only for the nearest 1–3 NPCs (reuse the existing `PlayerState`
  anim fields, or a slimmed `NpcAnimState`); position+state only for the rest. Tune tick rates (5–10 Hz
  far, 20 Hz near) and interp (reuse the 100 ms lerp).
- **Hooks:** none new — parameterization of Phase 1/2.
- **Wire:** optional `NpcAnimState` for the near tier.
- **Risks:** bandwidth only. Measure, don't guess.
- **Acceptance oracle (measured):** capture UDP bytes/sec on the host link with N = 20 NPCs.
  **PASS = < 32 KB/s per direction while Phase 2's position-delta oracle still holds.** Log the link
  rate so it's a number, not a feeling.

### Phase 4 — (Only if Phase 2's skinning works) hybrid C polish
- Local-crowd skin reuse with relay fallback. **Do not start until A is shipped and stable.** No new
  oracles; it must keep Phase 2's oracles green.

**Ships: no ships.** Ships are a vehicle class, not a character; neither the puppet action path nor the
crowd anim class applies. At best they become presence-only markers (type + matrix). List them under
"never / presence-only" so nobody burns a sprint on ship animation.

---

## 4. Unsolved / to-confirm-first (stated explicitly)

1. **Body skinning — can a non-player-shaped body be produced?** (Phase 2 gate.) Options to probe:
   `BuildEntityWithSelector` (`0x1FAC00`) with a crowd `ProgressionCharacterSelector` (`0x9F1F876B`);
   model swap on a puppet body; or crowd-body reuse as skin. **Unknown. Confirm before committing.**
2. **Crowd anim drive — how to animate a crowd-class body at all.** `SetTargetAction` does not
   transplant. If skins are crowd-class, the anim path (`0x1FD730` / `0x425EA0` / `0x01E41E58`) is
   unproven. **Unknown.**
3. **Enumeration source — is there a live iterable list of streamed crowd entities**, or must we
   instrument spawn/drain (`0x1A8A80`/`0x55240`) to maintain it? (Phase 1 gate.) **Unknown.**
4. **Freeze scoping — does disabling `AIComponent` on the puppet risk freezing other crowd bodies**
   sharing the same table/manager? **Unknown.**
5. **Identity matching** — solved *only* by host authority; the position-based twin matching (B) remains
   unsolved and is deliberately avoided.
6. **Cull** — managed by per-frame `HandleManager` id re-resolution + relevance window; correctness of
   the id-reuse-across-stream-out is untested (does a re-picked entity keep its 64-bit id?).
7. **Bandwidth for N** — bounded by tiering; the exact N and tick-rate are tuning, not research.
8. **Mission/scripted NPCs and world state** — explicitly out of scope, forever, per the world-authority
   verdict. Syncing them means syncing mission state, which is the long tail, not this plan.

Every item 1–4 must be a *cheap, throwaway* probe before the phase that depends on it — not a
multi-week bet.

**2026-10-12 — first probe attempt (item 1): NO-GO was a false negative (typing bug).** The
`TryCrowdProbe` GO/NO-GO (F8; first build SHA-256 `8E4B6C0E…`) logged **NO-GO**, but that is not a
real answer: step 1 dereferenced `world+0xA48`/`+0xA44` as **raw pointers**, whereas they hold a
**SmartPtr/handle** (`Ref::get(*(u32*)(world+0xA48))`), so the status word was misread as a vtable
(`vt = 00000001`); and `world+0x924` is the `Ai::SpawningManager`, not a builder. Step 1 is fixed
(handle-resolved path + a `world+0x000..0x2000` vt sweep for the builder family {`0x1E57790`,
`0x1E577E0`}) and **deployed** (SHA-256 `31BB7309…`). **Gate:** pending re-probe — relaunch, F8, read
`phase1_log_<pid>.txt` live. Family found → **GO** → Phase 1; sweep empty ∧ no cached family →
**NO-GO** → no hijack fallback (dropped 2026-10-18). So item 1 remains **Unknown/open**, not
decided by the failed run.

**2026-10-12 (re-run) - item 1 answered: YES, a body CAN be created; the crowd route + items 2-4 stay open.** The second `TryCrowdProbe` run (build `31BB7309...`, pid 22784) is a **GO on body creation**: step 1 acquired a valid EntityBuilder (`cachedBuilder = 37D6FB30`, `vt = 0x1E57790`, `builderFamily = 1`), and the **`BuildEntityWithSelector` (vtable slot 17)** route built entity `0x48CBDFD0` (vt `0x1E4CE90`, children=32), issued `AddEntity`, placed it at player+g_offset (`added=1`), no crash - **user-verified an Edward clone/puppet rendered.** So the section 4.1 question ("can a non-player-shaped body be produced?") is **answered in part: a renderable engine character body can be created** - but so far only a **player-shaped clone** (it used the player's cached selector). Also re-confirmed: `world+0xA48`/`+0xA44` are SmartPtr/handle values, not pointers, and `world+0x924` = `Ai::SpawningManager` (`vt = 0x1E61278`). **Open items now:** (a) `FUN_005FD730` with `this = spawn manager` (`*(world+0x924)`) and the 1-arg / 2-arg `(group, hash)` forms - the crowd hash-spawn that AVs **3/3** (`0xC0000005`) when `this` = builder; (b) a crowd-body **selector/skinning** path (to get a sailor/guard rather than an Edward clone); (c) the sync transport (unchanged). Items 2-4 remain **Unknown**.

---

## 5. Cost/benefit verdict

| Effort | What you get |
|---|---|
| **A weekend** | Phase 0 (ambience restored, unsynced) + Phase 1 host-side enumeration & window proven with a log oracle. Real, shippable, no false promises. |
| **A month** | Phase 2 client representation *if* the body-skinning probe (item 1) pans out: presence + position + coarse locomotion for a bounded set of guards/pedestrians, matching on both screens within tolerance. This is the ceiling of honest value. |
| **The "never" list** | Crowd-exact animation; full NPC state (health/alert/combat); mission/scripted NPCs; ship animation; the twin-drive position-matching model (B) as a primary route. |

**Does "send the NPC data across" work?** Partly. Sending *presence + position + coarse state* from an
authoritative host works, and it is **not** a dead end like the spawn-glide / clone-resolver / raw-matrix
routes the project already closed — because it reuses the one proven primitive (relay-driven puppet
bodies) and sidesteps identity by choosing authority. But "send the data" is necessary, **not
sufficient**: you must additionally (a) build a relevance window (no interest management in SP),
(b) tier the stream (the wire is a single struct, not an entity list), and (c) solve body skinning,
which is an open RE question. If (c) fails, the honest fallback is **D** (unsynced crowds) plus a
narrower *presence-only* relay of dots/markers — still useful, but not "the NPCs match".

**Bottom line:** build D now; probe the four "unknown to confirm first" items next; only then commit to
A∩E2∩E1. Do not write a single line of the client-representation code until the body-skinning probe
returns.

---

## 6. Template-table thread — EXHAUSTIVELY CLOSED (2026-10-14)

The one open thread from the drop — "the live template table was never successfully enumerated" — is now
closed with certainty (decompile + live probe):

- **`FUN_005fd730` (crowd/free-roam spawn) = `__thiscall`**: `ECX` = a **transient pass-object** manager,
  stack arg = a pointer to a template-key struct. Slow path: `FUN_005fac60` (slot getter) walks
  `[mgr+0x94]` (count `u16 @ +0x9a`, 8-byte entries) → `template->vt[+0xC]` clone → `FUN_00526590`
  activate → `FUN_00a2e820` flush. The manager is a per-call object; its slot table is **empty outside a
  live spawn** (live probe: `*(world+0x924)`'s `+0x84`/`+0x94` read as garbage — that global is the
  Ai::SpawningManager, NOT the template manager).
- **Population manager** (`vt 0x1E57830`, family 0x1E577E0-0x1E578A0): its clone (`FUN_00608b90`) copies
  only `+8` (array, count `u16 @ +0xE`, 4-byte template-id entries) + `+0x10` (a reference). It is **not a
  world field** (live scan of `world+0x000..0x2000` found no `vt 0x1E57830` pointer). The old "3584-entry
  catalog" figure matches no field verified now — unlocated/likely a misread.
- **Conclusion:** there is no freely-enumerable, persistent template table in SP. A **specific**
  guard/pedestrian cannot be spawned by name/hash at runtime. The template ids are **runtime keys**, not
  name CRCs (hash-reverse hunt already closed at 274M tests).

**Net of the whole character-spawn question (this + §12–§15 of SPAWN-RETHINK.md):**
- **Spawn a second player-class character (Edward):** YES — Kamzik's route (player's cached
  `EntityBuilder` → `BuildEntityWithSelector`), verified two-Edwards.
- **Spawn a random crowd body:** YES — clone an existing crowd node (`FUN_00503600`) + render bind (copy
  `+0x5C`, `Entity::addVisual`, borrow `+0xB0`), verified ("an npc woman").
- **Spawn a SPECIFIC guard/pedestrian:** NO — no enumerable template source (this section).
- **Crowd animation:** NO transplant — crowd ctl (`vt 0x026E34D8`) `+0x8D0` is an ID/pointer table, not
  the player's scalar fields; the raw player-anim write crashes on crowd bodies. Crowd-native walk/sprint
  sits on child `c14` (`vt 0x01E41E58`) `+0x150..+0x16C` via motor-setter `FUN_00425EA0` — mapped, not
  proven drivable.

**Achievable character-sync ceiling:** presence + position (Edward clone or random crowd-body hijack,
driven by the proven render override). Specific appearance + full animation + full state = out of reach.
Ships = blocked (see SHIP-RE.md).

### 6.1 Xref sweep of spawn/render primitives — EVERY call site (2026-10-14)
Ghidra xref sweep of the spawn/render primitives confirms no hidden "spawn a visible specific character"
route exists:
- `FUN_00527ba0 EntityBuilder::Instantiate` = **42 call sites** — all LOW-LEVEL instantiation: the
  grid/streaming instantiator `FUN_01459dd0` (iterates a 24×24 grid, instantiating cells/objects) and
  "instantiate+place" helpers `FUN_0188b700` / `FUN_01900b20` / `FUN_01a904e0`. They produce entity NODES,
  not visible characters (the visual list is filled only by the stream loader, next line).
- `FUN_0070d3e0 streamed-descriptor-filler` = **2 call sites** (`FUN_00683ba0`, `FUN_0073e910`) — the
  stream loader that fills `node+0x60/+0x66` (the Visual list) = the ONLY source of appearance.
- `FUN_004b7c70 renderable-body-builder` = **1 caller** (`FUN_004c58b0`) — the destruction/debris builder.
- `FUN_0106abf0 domino-spawn-op` = **1 caller** (`FUN_010914b0`) — the mission spawn (gated).
- `FUN_00528300 Entity::addVisual` = **0 direct callers** — vtable-indirect (slot +0x70), reached only by
  the stream loader / spawn code.
- `FUN_005fd730 crowd-spawn` = 0 direct xrefs (called via the transient manager's vtable).

**Net:** appearance is stream-only (2 sites) or mission-gated (1 site). The 42 Instantiate sites never
bind a visual. The only renderable spawn remains Kamzik's route (player's cached builder). "Spawn a
specific guard" is closed with certainty.

### 6.2 Forge data — template ids are runtime keys, NOT forge-referencable (2026-10-14)
- Raw byte search of `DataPC_extra_chr.forge` (3851 extracted files) for the captured template ids
  (0x49BB47AC crowd, 0x462A56BC/0x4718F87C Tulum): **0 raw-byte hits**.
- Forge TOC sweep of **all 62 forges** (recursive; after adding v26 support — the `multi`/MP forges are
  forge version 26 with block @ +0x20, 16-byte index, 0xBC name entries, 0x1B8 payload header): the ids
  match **neither** `hash_lo`, `hash_hi`, `file_id`, nor `crc32(name)` of any entry.
- Full **payload byte-scan** of all 62 forges (124,537 decompressed entries): **0 matches**.
- The forge DOES hold the character models: `CHR_ABE_Crowd`, `Addon_CHR_C_M_*_Head_*` (crowd head
  variants), `Addon_CHR_C_M_Caucasian_Brute_*`, etc. — the random crowd body is an `Addon_CHR_C_*` head
  variant selected by a runtime key, not by any forge name/hash.

### 6.3 addVisual callers — appearance is stream-only, airtight (2026-10-14)
- `Entity::addVisual` (FUN_00528300) lives at vtable slot `+0x70` in the Entity vtable family: Entity
  `0x1E4CE90`, Ship `0x1E4A128`, DerivedShip `0x1E64680`, and `0x1E809A0` (confirmed by .rdata scan).
- No plain `call [reg+0x70]` sites exist in `.text` (byte sweep over 27 MB) — addVisual is invoked via
  `mov reg,[vt+0x70]; call reg` or a thunk, not a direct indirect-call.
- The ONLY writers of the Visual list are the stream path: `FUN_007b8770` (reflection deserializer that
  reads the Component/Visual list via `FUN_009fc0b0`/`FUN_009fdb00`/`FUN_009fdbb0`) and its materialize
  caller `FUN_00683ba0` (alloc 0x158 + `FUN_0070d3e0` fill + register). No runtime writer exists —
  consistent with §14's "only writer site in the whole decompile."

**FINAL:** "spawn a specific guard/pedestrian" is closed on every axis — the template id is a runtime key
(not in the forge), the Visual list is populated only by the stream deserializer (no runtime writer), and
the only renderable spawn is the player's cached builder (Edward) or a live crowd-body hijack.

### 6.4 FULL function decompile sweep (2026-10-14)
- The binary has **135,109 functions** (not ~20k as previously estimated). A full Ghidra decompile pass
  decompiled **135,106** and string-matched them against the spawn/render primitives
  (addVisual/Instantiate/Duplicate/stream-filler/SetGlobalMatrixInternal).
- **43 functions** reference those primitives — all the already-known direct callers (the stream loader
  `FUN_00683ba0`/`FUN_0073e910`, the grid instantiator `FUN_01459dd0` + its `FUN_0143xxxx` helpers, the
  instantiate+place helpers, Kamzik's `BuildEntityWithSelector` path, the domino spawn). **No new callers.**
- Caveat (stated, not hidden): the name-match finds direct references + decompiler-resolved vtable calls;
  a `mov reg,[vt+0x70]; call reg` thunk could evade the name-match, but the `call [reg+0x70]` byte sweep
  found 0 such sites, and §14's independent "only writer site in the whole decompile" agrees.

### 6.5 vtable-thunk sweep — the +0x70/+0xC/+0x38 slots (2026-10-14)
- `mov reg,[reg2+off]; call reg` thunk sweep for the addVisual (+0x70) / Duplicate (+0xC) /
  SetGlobalMatrixInternal (+0x38) slots: **2,368 sites** total, **251 of which are +0x70**.
- The +0x70 slot is addVisual ONLY in the Entity vtable family (0x1E4CE90/0x1E4A128/0x1E64680/0x1E809A0);
  in other vtables +0x70 is an unrelated method, so the 251 sites are general vtable calls, not all
  addVisual binders. The actual addVisual callers remain the stream loader + spawn code (§6.3/§6.4).
- Nothing in the thunk sweep contradicts "no runtime writer of the Visual list."

So across: (a) 62/62 forge TOCs + extra_chr raw bytes, (b) the xref sweep of the primitives, and (c) a
full 135k-function decompile — no route exists to name/spawn a specific character at runtime.
