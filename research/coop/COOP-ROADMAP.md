# BF Co-op — capability assessment & build roadmap (rev. 2026-10-14)

What we can **build now**, what is a **focused research push**, and what is **verified out of reach**
for a two-instance SP-exe mod. This revision folds in the ship RE (`SHIP-RE.md`), the character-spawn
verdict (`AMBIENT-NPC-SYNC-PLAN.md` §6), and the decompiled-function index (`CODE-MAP.md`).

## What changed since 10/08 (the new verdicts)

1. **Ship mirror is BLOCKED** (3 approaches, all byte-verified dead — `SHIP-RE.md`):
   - deep-copy of a ship → crash (skeleton `FUN_005d55c0` + refcount array `FUN_005559f0` not cloned);
   - drive the original ship → crash (killing its RigidBodyComponent breaks the naval sim `FUN_018e33f0`);
   - render-override the original (with `updatePhysics` cleared) → hull follows, masts/sails don't
     (visual mismatch). The ship has two transform paths (logic vs render) and the skinned mast/sail
     skeleton reads the logic path; no seam moves both.
   - **Still works:** the *hull-only* Jackdaw ghost (the peer's ship rendered as a hull clone) and
     **passenger mode** (puppet placed on the local deck).

2. **"Spawn a specific NPC" is CLOSED** (`AMBIENT-NPC-SYNC-PLAN.md` §6.1–6.5):
   - the template id is a **runtime key** — absent from all 62 forges (TOC names/hashes/file-ids *and*
     raw payload bytes) and from name-CRC (274M prior tests);
   - a character's Visual list (`node+0x60/+0x66`) is filled **only** by the stream loader
     (`FUN_007b8770`/`FUN_00683ba0` via `addVisual` `FUN_00528300`); no runtime writer exists;
   - a full decompile sweep (135,109 functions) + vtable-thunk sweep found **no** hidden spawn route.
   - **Still works:** Kamzik's route (player's cached `EntityBuilder` → a second **Edward**), and the
     **live crowd-body hijack** (clone an existing crowd node + render bind → a random "npc woman").

   - **DROPPED 2026-10-18:** the crowd-body hijack route is abandoned; artifacts archived at
     `bf-coop\archive\hijack-ghost-v1`.

3. **Crowd animation is NOT transplantable**: crowd ctl (`vt 0x026E34D8`) `+0x8D0` is an ID/pointer
   table, not the player's scalar anim fields; the raw player-anim write crashes crowd bodies. The
   crowd walk-state lives on child `c14` (`vt 0x01E41E58`) `+0x150..+0x16C` via `FUN_00425EA0` — mapped,
   not proven drivable.

## Proven foundations (real, verified)

- **Netcode**: UDP P2P handshake + 20 Hz state + acked event channel (2 machines).
- **Partner character**: the Edward puppet — Kamzik's `BuildEntityWithSelector` route + render override
  + action/animation replication (walk/run/climb/swim via the 46-slot blend tree). The *working* way a
  second humanoid exists in SP.
- **Ship presence**: hull-only ship ghost + passenger mode (`ShipPassenger`).
- **Enumeration** (verified live): NavalManager (`GetWorldComponentByType(*(void**)0x028b168c)`), the
  ship list `[mgr+0x3E8]` (handle containers, stride 0xD0), `m_CharacterList`, `m_EntityManager.m_Entities`.
- **Decompiled-function index**: `bf4_re\sp_src\` (176.9 MB, 134,020 functions) + `gamedb` `index.sqlite`
  (call graph + strings). Query via `bf-coop\tools\gamedb.py {func,callers,callees,str}`.
- **Forge reader**: `tools/ac4_forge.py` (v26 + v27) — the model/archetype data is all reachable by name.

## Tier 1 — buildable now

1. **Partner locomotion/animation mirror** — done for the Edward puppet (the state/action replication).
2. **Session lifecycle** — join spawn / leave release / save-fingerprint check (hello has `save_fp`).
3. **Marker + name tag** — floating tag over the ghost.
4. **Scene awareness** — send a scene id, hide the ghost in sub-scenes (interior coords are local).
5. **Health/state HUD** — stream the partner's health + basic stances.
6. **Passenger mode polish** — puppet as ship crew on the local deck (the one ship item that works).

## Tier 2 — focused research pushes

7. **Second Edward (no hijack)** — *done in principle*: Kamzik's route already spawns a second Edward.
   The remaining nuance: it's player-shaped; a *chosen* outfit is a forge def-swap (the parked skin
   pipeline), and a *specific guard/pedestrian* is **not** reachable (verdict #2).
8. **Combat co-op (per-system authority)** — SUPERSEDED 2026-10-29: the earlier host-authoritative label is
   replaced by `ops/DECISIONS.md` D-002 (pose = owner, damage = causer, alert = observer, objectives =
   grow-only union); see the matching "Combat co-op" sections below and `COOP-MASTER-PLAN.md`.
9. **World interaction for the partner** — SUPERSEDED 2026-10-18: the perception-feeding route was dropped
   (`COOP-MASTER-PLAN.md:123`); do not schedule it. Whether an explicit stimulus injection is acceptable
   remains a `DECIDE` for AI + ORCH.

## Out of reach (verified, not just "hard")

- **Full ship sync** — both players seeing each other's complete ship (hull + masts + sails). Blocked:
  the skinned mast/sail skeleton has no drivable seam (verdict #1).
- **Specific NPC appearance** — spawning a chosen guard/pedestrian by name/hash. Closed: runtime-key ids
  + stream-only Visual list (verdict #2).
- **Crowd-exact animation** — the crowd body's anim class can't take the player anim path (verdict #3).
- **Full NPC state** (health/alert/combat/mission) — world authority stays local; never shared.
- **Engine-level co-simulation** — two machines sharing one dynamic world. The SP engine has no netcode;
  we build presence + illusion, not a second simulated world.

## Combat co-op — the achievable "clear enemies together"

**Enemy identity is solvable.** The crowd/guard spawner's *type* (template `FUN_005fac60`) and *position*
(streamer `FUN_00602b8c`) are **not** RNG-dependent — only the cosmetic *variant* (which face/outfit,
`FUN_0046dad0`'s LCG `state*0x19660D+0x3C6EF35F` at `DAT_04dd992c+4`) is nondeterministic. So a placed
guard is **the same guard** (same type, same spot, same count) on both machines, with a different face on
the guest. Matching by **type + position**: SUPERSEDED 2026-10-29 — see `ops/DECISIONS.md` D-002 and
`COOP-MASTER-PLAN.md:197`; two guards 0.3 m apart break a nearest-position match, so the identity key
needs the plan's mapping layer rather than type + position alone.

Per-system authority (`ops/DECISIONS.md` D-002); the guest's world shows the visuals; combat *outcomes*
relay as events, not world state:

1. **Link matching** — match each local guard to its remote twin through the plan's identity layer (`COOP-MASTER-PLAN.md:197`), not by nearest position.
2. **Damage relay** — guest hits their twin → damage event (position/type/amount) → host applies to its matched guard.
3. **Death sync** — host resolves death → kill event → guest runs its local kill path. Both see the same guard fall.
4. **Guest health/death/respawn** — plugin-side HP for the guest proxy.
5. **Enemies target the guest** — dropped 2026-10-18 with the perception-feeding route (`COOP-MASTER-PLAN.md:123`); not part of the combat deliverable.

Cosmetic caveat: the dead guard's face/outfit may differ from what the other player saw (the LCG variant).
Ambient *pedestrians* (streaming crowd) remain the fragile part — out of scope for combat.

Combat RE is **now done for the health half** — see `COMBAT-RE.md` (all verified against the binary):

- Health service = `FUN_01371140` @ `0x01371140` (`GetService<CSrvNPCHealth>`, class id `0x57EEEEC7`,
  vtable `0x02712F60`).
- **Life field = `*(short*)(svc + 0x5C)`** — current HP. GetLife `FUN_01bff520`, SetLife `FUN_019fb4c0`
  (vtable+0x40). Flags byte `+0x62`, secondary shorts `+0x5E`/`+0x60`.
- Damage path = `FUN_0173e190` @ `0x0173e190` (DamageEvent `0x67F2E868` + ExplosionDamageEvent
  `0x9B804F9C` Reaction handler) → filter `FUN_017106c0`.

Still to map for the relay (next): NPC enumeration, per-guard type+position for the deterministic link
match, and the clean death trigger (dispatch a real `DamageEvent` vs. write `Life` + death reaction).

## Netcode scope

The socket layer is ours (P2P host/join over UDP). Upgrading it (NAT punchthrough, relay, reliability,
crypto, reconnect, versioning) is pure software — buildable on request. The wall is not netcode; it's that
the engine has no synchronizable world model: lockstep needs determinism the engine lacks; state
replication needs entity identity/authority/proxies the engine doesn't have. So the architecture stays:
**two independent local worlds, replicating the partner (and combat outcomes) between them.**

## Recommended order

1. Finish partner locomotion/action mirror (done; polish).
2. Session lifecycle + scene awareness + marker (correctness + readability).
3. **Combat co-op C3.1→C3.3** (the headline: both players damage/kill the same enemies).
4. Passenger-mode polish (the ship item that works).
5. ~~World-interaction / perception (enemies target the guest)~~ — dropped 2026-10-18 (`COOP-MASTER-PLAN.md:123`).
6. Do **not** re-attempt full ship sync or specific-NPC spawn — verified blocked (verdicts #1/#2).
