# REVIEW-PACKET — AC4 Black Flag co-op

_A self-contained brief for a reviewer with no prior context. Written 2026-10-28._
_All paths below are relative to `bf-coop\`. Target: `AC4BFSP.exe` (single-player), x86, image base `0x400000`, no ASLR._

## 1. What this project is

The goal is two-player co-op inside Assassin's Creed IV Black Flag **single-player**. The shipped plugin is
Kamzik123's `AC4Coop.asi`, loaded into `AC4BFSP.exe`; each machine runs its own complete game world — its own
mission state, its own ambient NPCs, its own physics. Nothing is simulated once and shared between the two.

The peer appears on each machine as a **locally spawned puppet**: a real engine body built from the local
player's cached `EntityBuilder`, driven only by network state — position, plus an action id pushed through the
local player's own `SetTargetAction` and locomotion blend tree. Sync is therefore a thin overlay on two
independent simulations, not a lockstep or authoritative-server design, and every gameplay system we touch
(damage, AI, crowd) stays local unless we explicitly sync it.

## 2. What changed most recently

- The capture-source theory was **falsified by measurement**: `Entity`'s global matrix and `CC+0x1A0` agree to 0.0971 m mean / 0.4253 m max, so the wire reads live data.
- The alive predicate `sub_133F550` is an **OR**, not an AND — any one of three clauses marks an entity dead.
- The writer of the dead bit `0x1000` is **still unobserved**; a page-guard trap caught only readers.
- Combat sync will be built as `DamageEvent` **record and replay**, not by forging health or death state.
- A two-machine kit is built (`dist\2pc-kit-2026-10-28\`) but has **not yet been run** on two machines.
- The **8 October** build had **5 co-op capabilities the current build lacks**; the diff is in `AC4-CAPABILITY-MATRIX.md`.

## 3. Claims to verify, in priority order

| claim | evidence | how to check |
|---|---|---|
| The wire transform is **live**, not stale | 6,600 frames, pid 4196: `Entity` matrix vs `CC+0x1A0` = 0.0971 m mean, 0.4253 m max, **0** samples > 0.5 m | `phase1_log_4196.txt` (game folder, `[Probe]` lines); or re-run with `[Coop] TransformProbe=1` |
| Object ids are **u64 in EDX:EAX** | `0x9F0B50` return pair; container stores the full 64-bit value at `a20123`/`a20126` (`entry+0xC`/`+0x10`) | IDB at `0x9F0B50`, `0xA20123`, `0xA20126`; declare `unsigned __int64 __fastcall(void*)` and the truncation disappears |
| Minted ids are `0xF0000001+n` | counter init `0x1E323C1 mov dword_4DD982C, 0F0000000h`; counter `0x4DD982C`; allocation path `sub_A1C9A0` | IDB at `0x1E323C1`, `0x4DD982C`, `sub_A1C9A0`; live read of any id `>= 0xF0000000` |
| Assassinations are damage **kind 8** | `sub_1732CE0` string refs `"Assassinate Low Profile"` / `"Assassinate High Profile"` at `0x173E6C`/`0x173E71`; no separate kill path | IDB at `sub_1732CE0` and both string addresses |
| **No callable kill exists** | `sub_133F550` is a pure predicate; `sub_133F5A0` is FX-only (checks nothing, sets no guard); death is reached only through the handler's compute/commit vtable pair | disassemble `sub_133F550` and `sub_133F5A0`; read the handler protocol in `28-damage-death.md` §Architecture |
| Build gate + offline oracle PASS | `tools\verify_signatures.py`: 7 sites, 13 targets, 8 vtable samples | `py -3 tools\verify_signatures.py` (see §6) |
| The `0x681817` crash is a **seventh** unguarded null deref | `movzx ecx, word ptr [edi+2B6h]` with `edi == 0`, and the `jz` at `0x681803` targets the dereference instead of skipping it | IDB at `sub_6817C0`, `0x681803`, `0x681817`; compare with the six sites already guarded |

## 4. Known-wrong statements already corrected

- **Capture source** — the old note said the wire read a stale `Entity+0x40` matrix; measurement shows the two transforms agree, so the source is live.
- **Low-32 id** — `0x9F0B50` does return a u64; only its `int` prototype truncated it. Fixed by redeclaring the prototype.
- **AND predicate** — `sub_133F550` was documented as "alive unless both"; it is an OR, and a null entity counts as dead.
- **`0x169EB60`** — was a candidate dead-bit writer; it is `char sub_169EB60() { return 0; }`. Refuted.
- **WP4 attribution** — the identity work was filed under WP4 as if it settled entity matching. It does not: the paged table plus the `0xF0000000` band yields a **mapping layer**, not id equality across clients.
- **`NET_PROTO_VER` 7 vs 9** — the wire version is **9** (`netstate.h:116`, "compact per-field entity wire"); notes citing 7 describe an older entity record.
- **`DisableSpawns`** — was believed harmless; `DisableSpawns=1` made `SpawningRequest::Spawn` decline and blocked `CrowdHerder::UpdateSpawningNeeds`, so soldiers never spawned while map markers remained. `DisableSpawns=0` fixes it.

## 5. Where we are least confident

- The **identity band split** (`[0xF0000000, 0xF8000000)` minted, everything below from data) is **static-only** — never confirmed by a two-client read.
- The **firearm damage kind** `0x18` is unverified: no creator site was found, only a dedicated FX block in `sub_1998D40`.
- The **dead-bit writer** is unknown. Two readers are confirmed; the store is not.
- **Corpse and map-marker ownership** after a death is unknown — we know the transition is FX-only, not what allocates or clears those handles.
- **Nothing in this packet is verified on two machines for the deployed build `f474422f` (2026-10-28) — audit claim D-01.** Every claim above is either static, or measured on one machine. The two-machine co-op report elsewhere belongs to the 2026-10-18 build `64aa4256`, not this one.

## 6. How to reproduce the offline checks

From `bf-coop\ref\AC4Coop`:

```
py -3 tools\verify_signatures.py
```

Expected: `ORACLE: PASS` against the known build — size **45,056,040 B**, sha256
`bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`. A different hash means a different exe and
the addresses in this packet do not apply.

## 7. What a reviewer should NOT do

Do not re-litigate these — each is closed, most with data:

- **Capture source** — measured, not argued (§3, first row).
- **Split-screen / virtual-pad as a second local player** — closed with data.
- **`AC4BFMP.exe` as a host** — closed; it has the replication vocabulary but is not a co-op host.
- **`vtable+0x90` as an interface dispatcher** — refuted, it is a forwarder.
- **`vtable+0x340` as a toggle** — it returns 0 (universal no-op, same body as `0x169EB60`).

## 8. Index of the record

- `STATUS.md` — single source of truth; newest evidence at the top, older entries below as history.
- `subsystem-re\journal\28-damage-death.md` — the four-lane damage/death trace, the OR predicate, the page-guard run.
- `COOP-MASTER-PLAN.md` — work packages WP0–WP7, what each claims and in what order they were ordered.
- `subsystem-re\runtime\B2-wire-audit.md` — wire fields, `PlayerState` 560 B (measured; the earlier 545 was wrong — `align(16)` members are not packed), `NET_PROTO_VER 9`.
- `RE-AC4\40-entity\objectid-anatomy.md` — the paged id container, the mint counter, the `0xF0000000` band.
- `ref\AC4Coop\tools\verify_signatures.py` + `known_builds.txt` — the offline oracle and the accepted build list.
