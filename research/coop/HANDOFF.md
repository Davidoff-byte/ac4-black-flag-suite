# Black Flag co-op — HANDOFF (2026-10-12)

## ⏭ Resume here (2026-10-13) — ship RE mapped; next = passenger mode

> **STALE (checked 2026-11-16).** Dated 2026-10-12 and still pointing at the ship-passenger work and build `4E7B03B7`. It is ~4 weeks behind. Resume from `ops/MASTER-LEDGER.md` instead; blockers are in `ops/OPEN.md`.

**Fresh agent: read `SHIP-RE.md` first — it is the ship-RE source of truth.**

- **Ship RE is done and mapped:** ship entity vtable fingerprint **`0x01E4A128`**; ship transform @
  `+0x10` (rotation 3×3) / `+0x40` (xyz, w `+0x4C` = 1.0) — same layout as the player `m_GlobalMatrix`;
  the ship is resolved from the Human via `h->m_IsOnShipEntity`. Full detail: **`SHIP-RE.md` §1-7**.
- **Next task = implement passenger mode.** The concrete spec is `SHIP-COMBAT-PLAN.md` §3 **Phase S2**
  (the S2 body was rewritten 2026-10-13): the peer's puppet is re-placed onto the **LOCAL** player's deck
  at `localShipTransform × deck offset` (near the helm), driven by the already-present `isOnShip` wire
  flag — **no new wire fields**. Behind flag `ShipPassenger` (default 0).
- **The one open RE item:** ship **HP** — it is **not** in the entity header, it lives in a sub-object;
  the `FUN_00fb3220` **`__thiscall`** convention fix is pending.
- **Deployed build hash:** `4E7B03B7C0F6DA555FCD552F336F184F9FBA01F137276708EB58091D43692B02`
  (the live F10 ship-probe build).
- **Game forges reverted to vanilla on 2026-10-13** (mod16 / modP12 preserved in `D:\bf4_mod`).

## Read this first
Two-player co-op for **AC4 Black Flag single-player** (`AC4BFSP.exe`, x86, image base `0x400000`,
no ASLR), for a user who owns the game. **It works end-to-end, on two machines, over Radmin VPN.**
The project's whole history is the gap between two implementations: **our plugin**
(`ac-rogue\AC.PatchFix`, an ASI that hijacks/spawns/clones a body and drives it with raw bone writes)
and **Kamzik123's AC4Coop** (a full PC co-op mod cloned at `bf-coop\ref\AC4Coop`, GitHub
`Kamzik123/AC4Coop`). **Kamzik's approach is the one that shipped** — it spawns a puppet from the
player's own cached `EntityBuilder` and animates it by action replication (`SetTargetAction` + the
locomotion blend tree + the local player's `CharacterActionSet`), not by copying bone matrices. Our
plugin reached a working spawn and a working rendered/animated body three separate ways, but each
route has a specific, evidence-backed wall — none of them is what we shipped. For the spawn history
read `SPAWN-RETHINK.md` **§15** — **not §12–§14, which are the retracted naive-route dead ends**.

## ⏸ SUPERSEDED (2026-10-12) — ambient-NPC-sync effort DROPPED; co-op is the deliverable

**The ambient-NPC-sync effort is dropped — closed by user decision on 2026-10-12, not paused.** Do NOT
re-run the crowd-builder probe (F8); the two "Resume here" blocks beneath this one are kept as history.
Two-player co-op is unaffected and remains the shipped deliverable.

- **Working co-op:** two players, two machines, over Radmin VPN — each client sees the other's
  **engine-spawned** puppet **animated via action replication** (moving + synced), built from the local
  player's own cached `EntityBuilder`. Both machines keep their own ambient NPCs (`DisableSpawns=0`).
- **Deployed build (co-op):** `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4Coop.asi`,
  SHA-256 `6F6B9F362E16628D216F27E8A5B1E3D2DB619A2D960DAA69E8381C0B65344899` (160,768 B). Every probe build
  left it unchanged — all probe code lives on the F8 path only.
- **F8 neutralised:** `CrowdProbeIntegrate=0` in the live `AC4Coop.ini` (backup
  `bf-coop\dist\archive\AC4Coop.ini.pre-npcdrop`) — a stray F8 can no longer add a clone. One-line revert.
- **One built-but-never-deployed artifact is dead:** `bf-coop\ref\AC4Coop\bin\AC4Coop.asi`
  SHA-256 `E2496B4F9CAAE45F460E7AFC74ED7A9BC632B5AE0F6543DDBC423195EDC11A59` (a spawn-table count
  diagnostic). **Do not deploy.**
- **Full record:** `MODLOG.md` 2026-10-12 (state / proven / dead-ends) and `STATUS.md`.

#### If ever resumed (the one open thread, and only this)
Enumerate the **spawn manager's live template table** properly. `[mgr+0x94]` reads as a pointer but the
`u16` count at `[mgr+0x9A]` reads 0 — almost certainly a misread (expect an MSVC `std::vector` with
begin/end/capacity at `+0x94`/`+0x98`/`+0x9C`, count = (end−begin)/8). Confirm that layout first; the
captured template constants (`0x49BB47AC` / `0x47CD5ECC` / `0x479DB35C`) are **stale heap pointers** and
must NOT be reused. Nothing else from the probe is worth re-running.

## ⏭ Resume here (2026-10-12) [SUPERSEDED — see the DROPPED block above] — crowd-builder probe re-run

**Current build (the one to test):** `AC4Coop.asi` SHA-256
`31BB7309A9E425656984A93A7648CD05527A39C9AE0AD92CC61BA61AD7EE1E39` (157,696 B), deployed to
`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4Coop.asi`
(previous probe build backed up to `bf-coop\dist\archive\AC4Coop.asi.pre-sweep`).

**What the probe is:** the body-skinning / crowd-builder **GO/NO-GO** for `AMBIENT-NPC-SYNC-PLAN.md` —
can we acquire the engine's cached crowd `EntityBuilder`? Entry point **F8 → `Phase1::TryCrowdProbe`**.

**First attempt was a false NO-GO (a typing bug):** step 1 dereferenced `world+0xA48` / `+0xA44` as
**raw pointers**, but they hold a **SmartPtr / handle** — the correct read is the
`Ref::get(*(u32*)(world+0xA48))` path — so the status word came back as a bogus "vtable"
(`vt = 00000001`, unaligned `3D356129`). `world+0x924` is the `Ai::SpawningManager`, **not** a builder.
Step 1 is rewritten: the proven `PlayerProgression::GetCachedBuilderHandle()` / `handleDeref()` path,
raw+resolved logging, and a sweep of `world+0x000..0x2000` step 4 for vt ∈ {`0x1E57790`, `0x1E577E0`}.

**Exact re-probe procedure:**
1. **Relaunch** `AC4BFSP.exe` (it was stopped to unlock the `.asi`; AC4 auto-resumes the last save → in-world).
2. Load in-world and **press F8**.
3. Read **live** (no quit needed): `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\phase1_log_<pid>.txt`.
4. Relaunching the game normally requires the `.asi` not be locked — that's why step 1 matters.

**Decider (the gate):**
- `cachedBuilder = … builderFamily = ?` **plus** any `SWEEP … FAMILY` line.
- **Family found → GO** → start `AMBIENT-NPC-SYNC-PLAN.md` **Phase 1** (host enumeration + relevance window).
- **Sweep empty AND cached builder not in family → NO-GO** → no hijack fallback (route dropped 2026-10-18).

**Honest side note:** stopping the running game was **not** a requested action — the deployed `.asi` was
locked by `AC4BFSP.exe` (pid 13104) and had to be replaced, so the game was stopped. Not a code defect.

> **SUPERSEDED 2026-10-12 — NPC-sync effort DROPPED (see the top block). Do not re-run the probe.**

## ⏭ Resume here (2026-10-12, second run) — probe GO on body creation; crowd route retarget pending

**Probe result (build SHA-256 `31BB7309…`, pid 22784): GO on body creation — user-verified visible.**
Step 1 acquired a real EntityBuilder (`cachedBuilder = 37D6FB30`, `vt = 0x1E57790`, `builderFamily = 1`);
the **`BuildEntityWithSelector` (vtable slot 17)** route built entity `0x48CBDFD0` (vt `0x1E4CE90`,
children=32), issued `AddEntity`, placed it at player+g_offset (`added=1`), no crash — the user **saw an
"Edward clone/puppet" appear**. Also re-confirmed: `world+0xA48`/`+0xA44` are SmartPtr/handle values, not
pointers; `world+0x924` = `Ai::SpawningManager` (`vt = 0x1E61278`).

**Still broken — the crowd hash-spawn.** `FUN_005FD730` AVs **3/3** (`0xC0000005`) called with `this` = the
builder; per RE its ECX is the **spawn manager** (`*(world+0x924)`), signature effectively
`FUN_005fd730(group, hash)`.

**The produced body is a player (Edward) clone, not a crowd NPC** — it used the player's cached selector.
Genuine crowd bodies (sailor/guard) are **not yet achieved**.

**Exact next test:** the next build (in progress; it retargets step 2 of `TryCrowdProbe` to `this = spawnMgr`,
trying the 1-arg and the 2-arg `(group, hash)` forms) → **deploy, then press F8 in-world** and read the log.
Its SHA-256 is **not yet reported** — record it here when it lands.

**Deployment precondition:** the game must be **closed** — the deployed `.asi` is locked by the running
game (as in the previous run, where `AC4BFSP.exe` had to be stopped). Back up the current `.asi` before the
swap.

**Log path convention:** `phase1_log_<pid>.txt` in the game **root**
(`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\phase1_log_<pid>.txt`), **live-readable**
while the game runs — the logger opens with `_fsopen(..., "w", _SH_DENYWR)`, so no quit is needed.

## Current truth

**What works — the co-op (it works now)**
- **Two players, two machines, over Radmin VPN: both see each other's second player** — a genuine
  **engine-spawned** body (from the local player's own cached `EntityBuilder`) **animated via action
  replication**, moving and synced.
- **The shipped implementation is Kamzik123's AC4Coop**, plus **the launch-chain bind fix**:
  1. `dllmain.cpp` — don't `Net::Init()` at DLL attach;
  2. `phase1.cpp` — start the link on the **first in-world frame**;
  3. `net.cpp` — add **`SO_REUSEADDR`** (must stay paired with the deferred init; alone it regresses).
  Root cause: AC4's launch chain loads the ASI in **several processes**; a transient bound UDP `47801`
  and died, leaving a corpse socket, so the live game's bind failed with `10048` → no net (the puppet
  spawned but never moved). `netstat` showed `47801` held by a PID that was **not** the live
  `AC4BFSP.exe`.
- **Working build (SHA-256):** `FDF433D3AD6DD094E1CA47556AE1E741A16F6CEF446FE048EFD98296F8F5E2C5`.
- **Working kit:** `bf-coop\dist\AC4Coop-kamzik.zip` (`AC4Coop.asi` + `AC4Coop.ini` + `dinput8.dll`;
  game-root install). Two-PC net: `PeerIP` = the **other** machine, `LocalPort=PeerPort=47801`.
  Live folder `bf-coop\dist\AC4Coop-kamzik\`; frozen snapshot
  `bf-coop\dist\archive\AC4Coop-kamzik-WORKING-FDF433D3\`.
- **Also proven (for the record):** the Radmin link carries UDP (a direct UDP test delivered packets);
  the Windows Firewall rule for `AC4BFSP.exe` allows all profiles; ping works.
- **Our plugin is NOT deployed and is NOT what shipped** (`ac-rogue\AC.PatchFix`; the game's
  `plugins\` folder holds only `.bak` / `.disabled` backups).

**What's still true about our plugin (the dead ends — unchanged)**
- **The engine-spawned body glides** in *our* plugin: its walk-child skeleton pointer is null
  (`c14+0x134 == 0`), so the pose mirror's gate `if (ghost == 0 || in_skel != ghost) return;` never
  fires → `[PoseMirror] mirrored=0 rwrites=0`. Kamzik sidesteps this with action replication — which is
  the route that works.
- **Clone source resolver** (`clone_body_make`) — deep-copies the player node but its source resolver
  was broken (RVA off by `0x2000000`; corrected to array ptr `0x26C16A0` / count `0x26C16A6`) and even
  corrected it did not resolve live. **Closed.**
- **Raw-matrix drive / `ApiMove`** — the engine `set_world_matrix_helper` makes the engine re-place
  ("snap away") the body. **Closed.**

## Key paths
| what | where |
|---|---|
| Working kit | `bf-coop\dist\AC4Coop-kamzik.zip` (folder: `dist\AC4Coop-kamzik\`) |
| Frozen working snapshot | `bf-coop\dist\archive\AC4Coop-kamzik-WORKING-FDF433D3\` |
| Reference clone + the fix | `bf-coop\ref\AC4Coop` (GitHub `Kamzik123/AC4Coop`); fix in `src\dllmain.cpp`, `src\phase1.cpp`, `src\net.cpp` |
| Our plugin (not shipped) | `ac-rogue\AC.PatchFix` (`core\`, `games\ac\blackflag\src\coop\`), CMake/VS2022 x86 → `.asi` |
| mod16 forge | `D:\bf4_mod\DataPC_extra_chr_mod16.forge` (deployed as the game's `DataPC_extra_chr.forge`) |
| RE notes / history | `bf-coop\SPAWN-RETHINK.md` (§15), `bf-coop\MODLOG.md` |
| Current status / plan | `bf-coop\STATUS.md`, `bf-coop\PLAN-v2.md` |

## Practical notes
- AC4 **auto-resumes the last save on launch**, so a relaunch is an in-world test (no menu driving).
- Cap Frida/plugin hooks at ≤2 live hooks for stability.
- Save-safe: the plugin touches only memory, never saves.
- If the co-op ever silently doesn't move the partner: check `netstat -ano -p UDP` — `47801` should be
  held by the **live** `AC4BFSP.exe`, not a transient. The deferred-init + `SO_REUSEADDR` fix makes
  this robust across the launch chain.
