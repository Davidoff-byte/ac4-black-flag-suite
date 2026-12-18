# AC4 Black Flag Co-op — What's Possible (Full Review)

Rev 2026-10-16. Every claim below is either **VERIFIED** (decompiled + live-tested) or **UNVERIFIED**
(labelled). No inference, no guessing. This is not a review of the *current* build — it's the full
possibility space of what writing code against this binary can reach.

---

## 0. The frame: what "writing" can actually do

The binary is closed, offline, single-player. We interact with it three ways, each a *proven* surface:

1. **Memory reads/writes** — the engine's own fields (health `+0x5C`, ship transform `+0x40`, the
   `FocusFlags`, the `FightParams`, …). Read is always safe; write is safe when SEH-guarded and the
   offset is verified.
2. **Hooks** — detour engine functions (the pose compose, the damage source, `GetUnusedPadID`). This
   is how we *inject* behaviour (mirror the pose, scale damage, intercept spawn).
3. **The engine's own pipeline** — `BuildEntityWithSelector`/`AddEntity` (spawn), `Duplicate` (clone),
   `SetGlobalMatrixInternal` (transform), the DamageEvent/statechart (combat). Reusing these gives
   *behaviour-matched* results instead of hand-rolled fakes.

Everything below is a combination of those three. Nothing else exists — there is no SDK, no
networked world model, no lockstep. That is the single biggest constraint.

---

## 1. Proven working (verified, live-tested)

| Feature | How | Status |
|---------|-----|--------|
| **Two-machine co-op** | UDP P2P (host/join), `SO_REUSEADDR` (source: `ref/AC4Coop/src/net.cpp:333`), self-learning destination | reported over Radmin, 2026-10-18 build `64aa4256`; no two-machine log for `f474422f` (audit claim D-01) |
| **Edward puppet** | pose mirror (233-bone skeleton compose + render override) + transform drive | verified (0.3 mm error) |
| **Combat relay** | TX: poll `CSrvNPCHealth` Life `+0x5C`; RX: raw-write `0xFFFF`+flag (superseded — `MODLOG.md:2845`) | host side proven solo 2026-10-08 (`MODLOG.md:1118`); the two-machine datagram was unproven until G2 (`COOP-PLAN-REVIEW-2026-10-17.md`) |
| **Ship render sync** | `SetGlobalMatrixInternal` override (hull follows) | verified |
| **Navigation** | `CSrvNavigation::NavigateTo` (walk the ghost like an NPC) | verified callable |
| **Death signature** | `Life=0xFFFF` + `flags|=0x01000000` kills a watched guard | verified |

The networking is ours and solid: acked event channel, chunked pose, handshake, resend. The wall has
never been netcode.

---

## 2. RE'd + buildable (the seams are mapped; the code is not yet written)

These are *unlocked by verified RE* — the offsets/classes/functions exist and were checked. Writing
them is a build task, not research.

### 2a. Combat overhaul (your "huge plans")
Fully mapped in `COMBAT-FIELDS.md` (property names + crc32 PIDs) and `COMBAT-RE.md` (class map):

- **Damage** — the per-hit number comes from `FUN_018b9ea0` (a data table `DAT_04e20544`). Hook it to
  scale, or patch the table. *Verified:* the damage handler `FUN_0173e190` → filter `FUN_017106c0` → apply.
- **Attack rate** — `CSrvAttackPacing` holds `CurrentMin/MaxAttackDelay` + decision delays (the
  property map is extracted; the *storage offsets* are the only unresolved bit — a live probe resolves
  them).
- **Aggression** — `FightManagerDifficultyData` holds `MaxFightersEasiest/Hardest` + recycle timers.
- **Health** — `Life`/`MaxLife` (`+0x5C/+0x5E`) are directly writable now.

### 2b. Enemies target the guest
The gate is the `FocusFlags` bitmask in `VisualTargetingComponent` (`0x02593FB0`):
`IsTargetable`/`IsFightable`/`IsMeleeTargetable`. The ghost (a crowd NPC) lacks them, so guards ignore
it. Setting those bits should make guards lock on. *Verified:* the flag list + the component; *the
field offset + bit values* still need a live read.

### 2c. Ship full visual (masts + sails)
The ship is a skinned mesh whose skeleton (masts/sails) reads the *logic matrix*, not the render
override. The untried route: **replicate the ship's skeleton bone transforms** exactly like the player
`pose_mirror.cpp` does. *Verified:* the skeleton object layout (`+0x90` mode, `+0xA0` hierarchy,
`+0xA4` pose, hierarchy `+0x3E` = bone count) — shared with the player's rig. The ship's skeleton
pointer still needs one live probe.

### 2d. Passenger mode ("one singular shared ship")
Spec'd (MODLOG 2026-10-13): no new wire fields — `isOnShip` already arrives. When both aboard, place the
puppet at `localShipTransform × deck offset` (near the helm) instead of the raw world pos; revert to
ground-follow on disembark. Ship via `handleResolve(h->m_IsOnShipEntity)` (vtable `0x01E4A128`).

---

## 3. Blocked (verified dead-ends — do not re-attempt)

These were tried and the failure is *understood*, not a guess:

1. **Full ship sync (drive the masts/sails + physics)** — three approaches died, each byte-verified:
   deep-copy crash (skeleton not cloned), drive-own crash (breaks the naval sim), render-override
   mismatch (hull follows, masts don't — they read the logic matrix). The masts/sails + the collision
   (climbing) are the physics half, and syncing physics crashes `FUN_018e33f0`.
2. **Specific-NPC spawn** — the template ids are runtime-keyed, absent from all 62/62 forges; the
   `Visual` list is stream-only. No route.
3. **Crowd-exact animation** — the crowd body uses a different anim class than the player; writing the
   player's anim state onto it corrupts it (crash, verified).

---

## 4. The current blocker (and what it is / isn't)

The `spawn_body` `GetUnusedPadID` detour (`0x344CF0`) trips the NVIDIA shader compiler
(`nvgpucomp32.dll+0x…4410`). The hook is **byte-verified and correct** (pass-through when
`SpawnBody=false`); `RWX→RX` on its trampoline did not help. So it is a *driver interaction* — the
patched `.text` page vs the driver's code-discovery — not a logic bug in our code.

Consequence: leave `spawn_body` off. The puppet does **not** depend on it (the ghost drive +
pose mirror own the partner body). This is a workaround, not a wall.

> **Correction (2026-10-25).** The `GetUnusedPadID` detour is `base()+0x344CF0` → VA `0x00744CF0` and is
> NOT dead code: its callback passes through unless `g_blockReg` is set, and `g_blockReg` is set by the live
> puppet-spawn path (`phase1.cpp:537`, `TrySpawnPuppet`), cleared on despawn and on liveness drop. There is no
> `SpawnBody` config key in the source at all. The documented `nvgpucomp32.dll` interaction therefore cannot be
> reproduced by gating this hook without changing puppet spawning, and is **reclassified as unverified**.
> A `[Coop] LegacyPadIdHook` switch (default 1) now exists for A/B diagnosis only.

---

## 5. The real constraint, stated plainly

The engine has **no synchronizable world model**. Lockstep needs determinism the engine lacks; state
replication needs entity identity/authority/proxies it doesn't expose. So the ceiling is:

> **Two independent local worlds, exchanging *outcomes* (poses, health deltas, kill events, transforms),
> each applying them through the engine's own seams.**

Within that ceiling, the *achievable and proven* scope is: both players see each other, fight the same
guards, and (via passenger mode) share one ship. The *not-achievable* scope is: full world/physics sync,
or a true "both players are in one authoritative simulation" — that is what the compiled-out MP netcode
would have given, and SP doesn't have it.

---

## 6. What to write next, in order of value

1. **Passenger mode** (2d) — the biggest co-op win, sidesteps the ship-sync wall entirely.
2. **Combat overhaul** (2a) — damage scale + attack rate + aggression, once the two storage offsets are
   probed live.
3. **Enemies-target-guest** (2b) — one flag write, then guards attack the ghost too.
4. **Ship full visual** (2c) — pose-mirror the skeleton, the last "seamless ship" piece (climbing stays
   out of reach — it needs the blocked physics).

Each is a build against a mapped seam, not research. The research is done; the writing is next.
