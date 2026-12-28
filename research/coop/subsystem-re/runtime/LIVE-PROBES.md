# Live probes -- queued, blocked on a running process

Everything here is **already decided**; it only needs a game process and a debugger (IDA/x64dbg/Frida).
Each entry states the probe, the expected observation, and the **verdict rule** so the result is not a matter
of interpretation afterwards. Static work is done; do not re-open these questions by reading more code.

Status: **BLOCKED** -- needs a live process (currently unavailable: zombie/reboot).

---

## L1 -- Can a spawned puppet enter the Universe component vector?  (A3b falsifier)

* **Addresses:** singleton `0x02AC1F70`; appender `0x0065C570`; count `[0x02AC1F70]+0x16` (u16).
* **Probe:** hardware **execute** BP on `0x0065C570` with `ecx == [0x02AC1F70]`; then spawn the puppet.
  Also sample `u16 [0x02AC1F70+0x16]` before load, after load, and 60 s into gameplay.
* **PASS (membership possible):** the BP fires from a spawn-path caller, **or** the count rises after load.
* **FAIL (disallowed):** the count stays equal to the number of subsystem ctors and no spawn-path call fires.
* **Static expectation:** FAIL -- all 13 appends are ctor-time, the appended pointer is `&this->OFF` inside a
  long-lived subsystem object (`runtime/A3b-ai-driver.md`).

## L2 -- Does a spawned puppet have AI state at all?  (the T3 gate)

* **Addresses:** `AIActivity*` at `entity+0xA0`; `AICondition*` at `entity+0xAC` (E8, proven by the engine's
  own `"%s does not have an aiactivity set"` / `"%s does not have an aicondition set"` strings).
* **Probe:** read both dwords on (a) a normal NPC, (b) the puppet, (c) the puppet 5 s after spawn.
* **PASS:** puppet fields non-null and stable.
* **FAIL:** null on the puppet while non-null on the NPC -> T3 is gated on AI state we must attach ourselves.
* **Note:** this is the probe that decides whether the wire's action lane is worth anything (the owner's point).

## L3 -- Does the drive path move the character without a matrix warp?  (A5 falsifier)

* **Addresses:** `CC+0x40..0x5C` (lerp endpoints), `CC+0x53D` (dirty), `CC+0x5A0` (mode), `CC+0x1A0`
  (translation), `CC+0x1C0` (basis); functions `0x007C9970` (producer), `0x007C88C0` (consumer),
  `0x007c7da0` (transform writer).
* **Probe:** HW **write** BPs on `CC+0x1A0` and `CC+0x53D`; poke `+0x40..0x5C`, `+0x4E8=1`, `+0x588=1`,
  `+0x5A0=0`; step 2 frames. Also a **read** BP on `CC+0x40`.
* **PASS (drive works):** writers of `+0x1A0` come from the physics/AI stack and the position changes.
* **FAIL (drive inert):** no `+0x1A0` write attributable to the poke; read BP hits only `007C84A2`/`007C8729`.
* **Static expectation:** FAIL -- keep the warp+interpolate stack (`runtime/A5-drive-vs-warp.md`).

## L4 -- Is `Entity+0x10` refreshed per frame?  (B2 open item)

* **Address:** `Entity+0x40` (translation row of the global matrix), matrix at `+0x10..0x4C`.
* **Probe:** 4-byte HW **write** BP on `Entity+0x40`, run one frame, log callers.
* **Why:** 561 candidate writers in the corpus, so static attribution cannot settle it. If it *is* refreshed,
  the wire may read the matrix after all (cheaper than the CC path); if not, B2's correction stands.

## L5 -- Who writes the CameraProxy frame delta?

* **Address:** `*(DAT_02ABE4D0+4)+0x1C` (the delta `CameraTargetTracker` reads in `FUN_00737300`).
* **Probe:** HW write BP; the writer is not reachable through the global literal statically.
* **Use:** if the delta is derived from the same clock as `+0x53D`, it constrains the send cadence.

## L6 -- The two unresolved frame tasks

* **Addresses:** task #13 `MenusAndSounds` slot `+0x1208`; task #23 `AfterAIAndSkel` slot `+0x1398`.
* **Probe:** dump both dwords at runtime; they look like body-less container nodes.
* **Then:** decompile `FUN_00E05060` and the `0x12D8` node ctor to name them.

---

## Ordering when the box is back

1. **L2** -- cheapest, decides T3 and therefore whether B3/B4 matter at all.
2. **L1** -- same session as L2; both are "spawn the puppet and look".
3. **L3** -- if drive-only works, the warp stack can be retired; if not, confirmed as permanent.
4. **L4 / L5 / L6** -- cleanup, each one debugger session.

Do not batch L1/L2 with L3: L1/L2 need a spawn, L3 needs controlled pokes, and mixing them makes a negative
result ambiguous.

## L7 -- AddObserver into the tick vector (the T3 probe)

* **Addresses:** `Universe = [0x02AC1F70]`; weak-observer vector `Universe+0x08`; observer count `u16
  Universe+0x1E` is the *strong* vector (`+0x18`) -- for the tick list watch the `+0x08` count that the five
  phases read (`mov esi,[ecx+8]`); insert path `0x66F630` (1 caller `0x6DED70`, reached from script binding
  `0x6E6C64`); phases `0x657BE0/10/40/70/CA0` (frame task #2).
* **Probe:**
  1. hardware **execute** BP on `0x66F630`; record `ecx` and the pushed object pointer.
  2. **observer-count oracle:** sample the `+0x08` list count before load, after load, and after your own
     `0x66F630` call. Expected: constant after load (static membership), then **+1** if your call succeeded.
     Count is **`u16 [Universe+0x0E]`**, cap is **`[Universe+0x0C] & 0x3FFF`** (proven in
     `A3-addobserver.txt`, 2026-10-27 — not inferred from the `+0x18` vector).
  3. **slot-fire check:** set an execute BP on the puppet's vtable slots `+0x3C/+0x40/+0x44/+0x48/+0x4C`
     (the five phase targets), then step 2 frames. Expected if ticking works: one of them fires with
     `ecx == puppet`.
  4. record `[puppet+0x880]` -- A3d proved registration's only field gate is `[obj+0x880] in {0,1}`.
  5. **weak-ref count semantics (owner addition):** for the node behind the `+0x08` entry, record the 0x14-byte
     node's `weak count` **bits 0..23** and **dead bit31** before and after the add. Expect the weak count to
     increment by 1 and dead bit31 to stay 0. If dead bit31 is set, the node is already dead and the entry is a
     stale observer -- do not proceed.
  6. **teardown:** release through the `+0x08` weak path (node at `{obj, weak+8}`; the weak-ref bump is
     `0x0A0BE50`). A weak ref that outlives the object is safe *by design*, but leaving a stale count will
     confuse the next probe, so record the count after release and confirm it returned to its pre-add value.
* **PASS:** the count rises by 1 and a phase slot fires with `ecx == puppet`.
* **FAIL:** the call returns without growing the list, or no phase slot fires -- then the tick requires
  something the vector does not express and the next probe is the `0x6DED70` caller chain.
* **Danger:** calling `0x66F630` on an object that is not interned in pool `0x4DD5FA0` may fault; do it in a
  throwaway session with the game paused. Keep both teardown paths to hand: `0x006609A0` removes the
  **strong** `+0x18` entry; the **weak** `+0x08` entry is released through the weak-ref path (bump/release
  `0x0A0BE50`) -- confirm the exact release entry during the probe and record it here.
* **Guardrail (owner):** **do not register the puppet.** H1 landed (registration can start a
  transform-rebuild walk that fights `SetGlobalMatrixInternal`), and A3's code adds a stronger reason:
  `0x66F630`'s **first action is a callback into the object** — `obj->vtable+0x38`, invoked with the
  Universe — *at add time*, before any tick question applies.

## L8 -- Hierarchy gate, two words (cheap read)

* **Addresses:** `puppet+0x50` (flag word, test bit `0x20000`), `puppet+0x66` (u16 child count).
* **Probe:** read both; compare with a known-good NPC.
* **Interpretation:** performed by `runtime/H1-hierarchy-gate.md` (static) -- the probe only confirms which
  combination the puppet is in.

---

## L9 -- Does the rebuild consume `CC+0x1A0`?  (the flicker fix candidate)

Added after H1. `SetGlobalMatrixInternal` writes the matrix and sets `+0x50` bit `0x20000`; phases 2/3
then rebuild the transform from the CharacterController and overwrite us. If the rebuild reads
`CC+0x1A0` (translation), writing *that* makes the engine produce our value and the fight ends.

* **Write:** `*(Vector4*)(cc + 0x1A0) = {x,y,z,1.0}`. **Do not** call `SetGlobalMatrixInternal`.
* **Then:** step 2 frames.
* **Read:** `*(Vector4*)(puppet + 0x40)` (translation row of `Entity+0x10`).
* **PASS:** the matrix translation matches the value written, within a few cm -> the warp + interpolate
  stack can be retired.
* **FAIL:** no movement, or overwritten -> the rebuild uses another source; keep the warp and rely on
  fixing #2/#3 from H1 (keep out of ticked parents; re-assert).
* **Caveat:** do not raise `+0x50` bit `0x20000` yourself *and* claim the test proves the rebuild -
  either let the engine raise it, or raise it deliberately and say so in the log.
* **Static expectation:** unknown. This is the one probe where the outcome would change the architecture.

## Ordering (supersedes the section above)

1. **L2** - AI state (`+0xA0`/`+0xAC`); decides whether T3 and the wire's action lane matter at all.
2. **L1 + L4 + L8** - same paused session, all passive or read-only (count sample, writer BP, two words).
3. **L9** - the flicker experiment; needs a write + 2 frames, still non-destructive.
4. **L7** - AddObserver; H1 says it destabilises, so run only as a negative test, throwaway session.
5. **L3** - invasive pokes, last, clean scene only.

**Pre-session static task (RESOLVED 2026-10-27):** the weak `+0x08` vector's count is **`u16 +0x0E`** and its
cap is **`+0x0C & 0x3FFF`**, read straight out of `0x66F630`'s body (`expand: cap >= 0x18 ? cap/3 + cap :
cap + 4`). Do not confuse it with the **strong** `+0x18` vector (`{base @+0x18, cap @+0x1C, count @+0x1E}`).
### L9 correction (2026-10-27, #4) -- the read target was wrong

`Entity+0x10` is **not** the matrix this path writes. `0x7C7DA0` is a CharacterController method
(`esi = ecx`) that reads `[esi+0x1A0]` (`7C7FC7`) and `[esi+0x1C0]` (`7C7E88`) and writes the
**node matrix at `[[CC+0x510]+0x00..0x3F]`** (`7C807C..7C8098`). It is reached from exactly two sites,
both inside `0x7C9970`, which B1 placed in **task #8**.

So L9 must read `[[CC+0x510]] + 0x30` (translation row), **not** `puppet+0x40`. Reading `Entity+0x10`
after writing `CC+0x1A0` would show no change even if the write worked.

**Capture candidates, in order of preference once the space question is settled:**
1. `[[CC+0x510]]` -- the composed node matrix, written after composition each frame.
2. `CC+0x1A0` / `CC+0x1C0` -- one step upstream (inputs to the composition).
3. `Entity+0x40` -- what the wire reads today; written only by the ctor and `SetGlobalMatrixInternal`.

**Three-source comparison (one paused session, no pokes):** while walking, read all three in the same
frame; then repeat standing on a boat. The pair that matches on foot tells you the chain, and the boat
case separates world space from parent/ship-local. That single reading decides the capture source.

**Still open from #4:** the six candidate stores to `+0x1A0` (`0x40BBD3, 0x40C7D4, 0x41C3CE, 0x42C245,
0x42C2F1, 0x43319F, 0x4AEE6B`) are **not proven** to be CC stores -- none references `0x510/0x53D/0x5A0`;
and `+0x5A0` writers are unenumerated.

## L10 -- Which transform source is live, and is the wire source stale at rest?

Added 2026-10-27 with the TransformProbe build. This is the passive counterpart of L9: no pokes, no writes,
one launch, every frame already carries all four lanes.

* **Purpose:** decide which of the three documented transform sources is live, and whether the wire source
  (`Entity`'s global matrix) is stale at rest.
* **Prerequisites:** the TransformProbe build deployed (254,464 B,
  `8a4c191bd39a1a1d9db137ba25f63bcd791efa05e306adf89d76d9c8a7ae4bf5`), `[Coop] TransformProbe=1`,
  `EntitySync` unchanged, one launch.
* **Procedure:** stand still 10 s; walk 10 s; climb; then repeat standing and walking **on a boat**.
* **How to read:** compare the four float lanes per sample. At rest all four should agree. While moving, the
  source whose translation changes every sample is live; a lane that freezes or lags is stale. On a boat, the
  lane that jumps with the boat is ship-local; the one that moves smoothly is world-space.
* **Decision table:**

  | observation | conclusion |
  |---|---|
  | wire lane changes every sample on foot **and** on the boat, tracking the character smoothly | **wire-live** -- `Entity`'s global matrix is usable as the capture source; the CC/node chain is not needed. |
  | `CC+0x1A0` / `CC+0x1C0` move every sample while the wire lane freezes or lags | **CC-live** -- capture from the CharacterController; the wire source is stale and must be replaced. |
  | only `[[CC+0x510]]+0x00..0x3F` tracks (wire and CC both stale or one frame behind) | **node-live** -- capture the composed node matrix; a one-frame-late `CC+0x1A0` read is expected anyway (see caveat). |
  | wire lane jumps with the boat while another lane moves smoothly | **wire-live-but-ship-local** -- `Entity`'s matrix is parent/ship-relative for decked actors; the wire needs a world-space transform (or the ship's) before it can be sent. |
  | all four agree at rest but the wire lane lags while moving | **all-agree-at-rest-but-wire-lags-while-moving** -- the wire is refreshed, just not every frame; usable only with an interpolation path, not as a per-frame truth. |
* **This probe cannot settle:** it does not compare the puppets' rendered position (a lane can be numerically
  correct and the puppet still rendered elsewhere), and `CC+0x1A0` read at the top of a frame shows the
  previous frame's composition -- do not read a one-frame offset as staleness. Both need a separate check.

**RESULT 2026-10-27 (pid 4196, 6,600 frames, 179 live samples): the wire source is LIVE — hypothesis FALSIFIED.**
`|wire − cc1A0|` mean **0.0971 m**, max **0.4253 m**, 0 samples over 0.5 m, across walking `(76,−74)→(111,−74)` and
sailing `(−4363.7,2290.2)→(−4562.4,2429.3)`. `cc1A0` and `cc1C0` are adjacent vec4s of one structure (`cc1C0`
~0.318 m higher in z), not independent sources. The `node` lane is **invalid** — NaN, changed 4/220 samples,
otherwise constant `(2.58,1.70,3.15)` — so reading `[[CC+0x510]]` as a 16-float matrix pointer is wrong; that
candidate is dropped. 41 samples sit at translation ≈ 0 (frames 30–645, 4560–5100, 6510–6600) — load/transition
states, not gameplay; if the wire ever sends that state the puppet would jump to origin, which is a separate
latent bug worth watching.
**Consequence: do not change the capture source. The 4.83 m `maxD` and the pauses have some other cause.**