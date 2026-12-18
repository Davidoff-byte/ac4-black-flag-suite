# AC4 co-op — Line of Work to Finish (v2, 2026-11-26)

Inputs: `ops/STATUS-TRUTH.md`, `ops/OPEN.md` (re-status 2026-11-23), `ops/BACKLOG-RE-2026-11-23.md`,
`ops/BACKLOG-IMPL-2026-11-23.md`, `ops/AUDIT-CLAUDE-WORK-2026-11-23.md`,
`ops/HANDOVER-MP-BLUEPRINT-2026-11-21.md`, `ops/RULES-RE.md` — **plus** the AC4COOP session's read of
Claude's 11-24/25 session (89 commits).

Routing (2026-11-26): OpenCode Go **`go`** preset active — `@heavy = opencode-go/gemini-4-argon`
(SRE-Bench 44.27%), `@medium = opencode-go/deepseek-v4.1-flash`, `@fast = opencode-go/glm-5.3-flash`.
All binary-RE reasoning goes through the `ida` MCP server. No guessing.

---

## What changed since v1 (from Claude's 11-24/25 work)

- **§13 crash-class triaged.** CR-2 (`reloadBuilder` static slot, `1af33d3`), CR-3 (`WbTrap` re-arm,
  `f06e32e`), CR-4 (`SgmDetour` per-call state + `__try`, `1af33d3`, live 0 exceptions) → **fixed**.
  CR-6 and CR-7 → **closed by disassembly, no change needed**. **CR-5 open** — "guards written from the
  player thread"; `OwnUpdateGuards=1` scored *worse*.
- **The spawn funnel was found** — one door for all spawned AI:
  `SpawningManager job sub_455310 → sub_5B06E0 → sub_45E330 → SpawnShipParams::Spawn sub_1996AB0
   → sub_46D8E0 → EntityBuilder vt[0x44] → template Duplicate`.
  Replay works: re-submit through `sub_569560` and the manager builds it. 21/21 AI ships and 132/141
  characters come out of this.
  Shared spawner key: `SpawnPositionStaticParams` anchor → world spawn point `W`, equal and unique
  **68/69**. `SpawnKeyBind`: **12/12 keyed guards at 0.0 m** (coverage 12/32 — the other 20 are ship
  crews). `ShipClassBind=2`: **168/168 ships bound**, err mean 1.3–2.5 m, 0 exceptions.
- **On foot:** puppet sinking fixed (`PuppetUpdatePhysics=1`) · host kills land on the guest **17/17**
  · guard motion stall **83% → ~2%**, pops **64 → 1** · animation carry (`PuppetFightCarry=2`) alias
  match **92–97%** ground/air/climb.

## Phase 0a — corrections that must land before the rest is actionable

1. **Tool paths are broken in the working tree.** `GATES.md` and `triage.py` — named by v1 Phase 0/2 —
   exist **only under `.claude/worktrees/*`** (stale copies). Restore them to the working tree, or
   replace every reference with the real path. Until then "score both logs with `triage.py` + gate M1"
   is unactionable.
2. **The shipped `AC4Coop.ini` makes the lane features inert.** The repo template has `IntentLane=0`
   **and** `DisableSpawns=1`, so `Brain`, `OwnerDamage`, `SailSync`, `SpawnKeyBind` do **nothing** in a
   kit built from the repo. The owner's sessions ran the *install* ini. This is the same class of defect
   as `ShipMirrorInstantiate`: **the thing you test is not the thing you ship.** Fix the template (or
   make the install ini the single source of truth and ship it).
3. **Provenance is split three ways.** deployed `B8533A49` = commit `058b987` (926,208 B); HEAD
   `cf93d15`; test-kit ASI `4A2A28FA` (956,928 B, clean tree, **not committed** — it carries EOS
   credentials). The kit is the newest artifact and the install is **11 commits behind it**. Decide:
   commit the kit safely (strip creds) or rebuild at HEAD; then make the install match.
4. **O2's real save path is `<install>\save3dmgames`**, not the Ubisoft `savegames` folder.

## The single gate (unchanged)
Every co-op-visible feature is scored two-machine: **O7 ← O6**. Nothing co-op-visible goes READY until a
second machine is on A's subnet.

---

## Phase 0 — unblock the gate
- **O2** fresh save backup at the correct path (`<install>\save3dmgames`).
- **O6** machine B: `PeerIP` onto A's subnet, install `B.ini` + the same ASI hash as A.
- **O7** two-machine run; score both logs — **needs `triage.py` restored (Phase 0a.1)**.
- **Provenance** (Phase 0a.3): deploy at HEAD, record the in-game `[Build]` line, re-soak
  `ShipMirrorInstantiate` on the **committed** artifact.

## Phase 1 — the crash, the captured-line batch, and CR-5
- **Fast-travel crash — now the worst open item (was audit rec 2).** A release during the sea → Havana
  world unload: chain `sub_76E0F0 ← sub_773B60 ← sub_50A240`, needs **ship clones alive 5/5**.
  `ReleaseStaleGuard` only *moves* it. Current mitigation is turning `ShipMirror`/`ShipGhost` **off** —
  i.e. disabling the feature. **Oracle:** N consecutive fast travels with ShipMirror/ShipGhost ON, 0
  exceptions, plus the released object identified (is it mod-created?).
- **CR-5 ("guards written from the player thread")** — `OwnUpdateGuards=1` scored *worse*; find the
  correct fix, with the negative recorded.
- **Captured-line batch** (one line each): `DEC_STALE` observed · `hostile=N` with N>0 · a
  `SIZE MISMATCH` line · the `applied=0` latch reason · the F-E survival probe.

## Phase 2 — M2 presence & animation (F1–F3)
- Two-machine run of presence/puppet. (On-foot baselines above already achieved solo.)
- Pose parity: design the pose wire block (bone map by `crc32(HumanIK name)` via `sub_44DB80`), proto
  bump in lockstep.
- **Oracle:** `[Pose] matched=N/N`; `entdiff` pose words track the peer.

## Phase 3 — M3 enemy sync — anchored on the spawn funnel
- **Funnel:** replay spawns through `sub_569560`; the manager builds them (NPC n=1 proven).
- **Shared key:** `SpawnPositionStaticParams` anchor → world spawn point `W` (68/69 equal+unique).
- **Binding:** `SpawnKeyBind` 12/12 at 0.0 m; coverage 12/32 — the rest are ship crews, so **bind ships
  first** (`ShipClassBind=2`).
- **Identity:** confirm guard ids are data-defined vs minted; mirror, do not mint on the guest.
- **Mirror/alert/combat/stealth:** `ApplyGuards` two-machine (`[Sync] bind sent=N bound=N` rx>0, error
  at the NEXT apply); consume the `stage` byte; `CharacterAI+0xA0` conflict with a guest consumer; damage
  relay + death lane; `GuardSeesPuppet` with `[G10] aggro=1` attributable to the puppet.
- **F9** only if mirrors prove insufficient.

## Phase 4 — M4 ship sync
- Basis is now `ShipClassBind=2` (168/168, err 1.3–2.5 m). Keep **engine proxies, never clones**.
- **Sequencing note:** clones are implicated in the Phase-1 fast-travel crash — **resolve that crash
  before scaling ship mirrors**, or the mitigation ("turn ShipMirror off") becomes permanent.
- Boarding mirror (bit 95 + `+0x540`, `params+0x58` still UNPROVEN); sail sync (state-only, accepted).
- **Oracles:** per-ship error at next apply; no crash 30 min at sea ≥4 ships; boardable flips within 1 s;
  sink agreement.

## Phase 5 — M5 polish & scale
- Launcher: `EntityHost` by role, relay field, firewall rule, network self-check.
- Multi-guest: peer table, one puppet per guest, host fan-out.
- In-game ImGui overlay (after `UiProbe`).

## Rules binding every phase
- **Define the oracle first.** A missing log line is a FAIL, not "maybe".
- Every new behaviour ships behind an `AC4Coop.ini` flag default 0 until verified live — **and the
  shipped template must actually enable what you tested** (Phase 0a.2).
- Every engine fact verified in IDA + a live probe; negatives carry **METHOD / COVERED / NAMES**.
- Never commit to `main`; commit messages state what was verified, how, and what is not.
- Do not attribute behaviour to a build from a refuted capture.

## Hard-won rules from Claude's 11-24/25 incidents (5 recorded; the 2 most dangerous)
- **Never call a lock-taking engine function under `__try`** — it deadlocked both copies.
- **Never rewrite a live ini with `WriteAllText`** — it truncated the file to 4096 B mid-run.
- (Three more recorded in Claude's 11-24/25 evidence — read them before touching the ini or the trap.)
