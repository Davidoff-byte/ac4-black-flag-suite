# Co-op RE Plan — exhaustive, stop guessing

Reverse-engineer every co-op-relevant function/field to **verified ground truth**. Every entry has a
target and an **oracle** (the live probe / byte-check that proves it). Nothing ships on a guess.

Order is by what unblocks the most. "✅" = already verified; "⚠️" = guessed/partial (the tight spots).

---

## 1. Health / Death — the kill relay (G2) — CURRENT BLOCKER

| Target | Status | Oracle |
|---|---|---|
| `GetService<CSrvNPCHealth>` (`0x01371140`) — the `this` object + the services-container layout (`+0x0C` → container → `+0x70` array, `+0x76` count) | ⚠️ `this` still unknown. **Ruled out**: entity (froze), Human (returned self), `AIActor` (`+0x0C`/`+0x58` are the track list). **Confirmed**: `FUN_0173e190` reads `*(target+0x5C)` as Life/MaxLife, `==0` = dead | `[Health]` probe (safe read-only, deployed): dump `h+0C`/`h+58` + the services array vtables → identify the health-service entry |
| `CSrvHealth` layout: Life `+0x5C`, MaxLife `+0x5E`, flags `+0x60` | ✅ | COMBAT-RE + the damage handler's `*(target+0x5C)==0` dead-check |
| `HumanDeathState` enum (NotDead/Agonizing/KO/Dead) + `m_DeathState` offset | ⚠️ enum known; field is in **`HumanData`** (line 623), not `Human` — offset needs a live read | dump `human->m_Data` memory; kill a guard + watch it flip 0→3 |
| `SetLife` (`0x019FB4C0`) + the death state machine (`CSrvNPCDeath`) | ⚠️ addresses known, layout not | hook/trace a guard death; confirm the two raw writes (`Life=0xFFFF`, `flags\|=0x01000000`) still kill visually |

**Exit =** detect a guard death live + kill the peer's matched guard the same way.

---

## 2. Guard identity — matching

| Target | Status | Oracle |
|---|---|---|
| `BhvGenericNPC` `+0x14` = `heading<<24 \| archetypeId` | ✅ | the `arch=` dump |
| Full archetype-id map (soldier `0x35F7`, heavies, elites/captains, agiles, marksmen) | ⚠️ only `0x35F7` known | dump `arch` across many populated areas + factions; label each id |
| The **faction** field (Spanish / English / bounty-hunter / Portuguese) | ⚠️ unverified. Found `CrowdFractionCharacterGroup` + `FactionCondition` classes, but the arch id `0x35F7` may already encode faction+archetype (user: "0x35F7 = the Spanish faction soldier") | diff the `BhvGenericNPC` memory across two factions (or confirm the arch low-16 is the combined id) |

**Exit =** a stable `(archetype, faction)` key for every enemy, so matching is exact, not nearest-position.

---

## 3. Combat — fight / damage / assassination (G4)

| Target | Status | Oracle |
|---|---|---|
| Ground stages (`Fight=4`, `Assassinate=7`, `GetAssassinated=9`, …) — already synced | ✅ | the `[Fight]` dump |
| `CSrvAttackPacing` (which attack is off-cooldown) + `FightManager` (the ring) | ⚠️ class ids known, layout not | dump the pacing service + the manager during a fight |
| Damage pipeline `0x0173E190` / `0x018B9EA0` (the damage number) | ⚠️ addresses known, flow partial | hook the handler; capture the damage value on a hit |
| **Assassination action** — the action id + the kill clip (actor states `Assassinate=0x1F`, `StealthAssassinate=0x1E`, air variants) | ⚠️ ids known, play-seam unknown | capture the player's action alias during an assassination; confirm the clip can replay target-less |
| **Hit reaction** — the flinch action id | ⚠️ unknown | capture the action alias on a hit |

**Exit =** the assassination + hit-reaction clip ids, replayable on the puppet as cosmetic actions.

---

## 4. Animation mirror (G3)

| Target | Status | Oracle |
|---|---|---|
| `ActionComponent` action alias + blend tree (the puppet's `SetTargetAction` path) | ✅ | working puppet sync |
| Combat actions (assassinate / hit-reaction) replays | ⚠️ (see §3) | same as §3 |

**Exit =** the guard walks/fights/dies on both screens (per-guard action replication).

---

## 5. NPC spawn — full sync

| Target | Status | Oracle |
|---|---|---|
| Spawn system: spawn manager (`world+0x924`) + template arrays (`+0x84`/`+0x94`) | ⚠️ mapped, not driven | the `[Tpl]` dump |
| Guard posts (`GcLMTGuardPost`) + the deterministic spawn | ⚠️ positions deterministic (verified), the spawn-key unknown | dump the guard post list + the spawn keys |
| How to mirror a spawn host→guest (or disable ambient spawns + host-spawn) | ⚠️ `DisableSpawns` hook exists | test DisableSpawns=1 → empty world → host-spawn |

**Exit =** both machines hold the same guards (same posts), so matching is by post, not drift.

---

## 6. Character controller — guard drive (G1, deferred)

| Target | Status | Oracle |
|---|---|---|
| `CharacterController` + `m_DriveEntity` (the puppet's disable seam) | ✅ for puppet | puppet sync |
| Driving a *live* guard (the crash/freeze) — disable behavior + controller, then drive | ⚠️ crashed | try the statue approach in isolation |

**Exit =** (only if we resume G1) a guard driven as a statue without crash.

---

## The working method per target

1. **Read** the function/field in the gamedb decompile (already indexed).
2. **Name** it + work out the data structures.
3. **Probe** live — a hotkey dumps the field; paste the log.
4. **Mark ✅** only when the probe agrees with the decompile.

The live probe is the gate on every row above. RE tells us *what to probe*; the probe is the proof.
