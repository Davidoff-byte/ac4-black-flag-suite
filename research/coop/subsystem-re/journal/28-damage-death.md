# 28 — Damage and death systems (4-lane trace, 2026-10-28)

Four lanes traced the damage/death paths in parallel against IDB session `528bb5c3`: core damage application
and the health vtable, stealth/assassination, ranged/firearm, and darts/poison. Everything below cites
disassembly or decompilation. Items that could not be proven are marked **UNVERIFIED**.

## Architecture

Damage is **event-driven**. A `DamageEvent` is built, then a per-class handler object runs a
**compute-then-commit virtual pair** with `(killed, health)` out-parameters. In `sub_173E190`:

```
0x173e397  sub_18B9EA0(&v36)                              ; read current health
0x173e3c5  v15(v38, ev, target, &killed, &health, flag)    ; vtable slot 0  = COMPUTE
0x173e417  (*(*v14 + 4))(v14, ev, target, &killed, &health); ; vtable slot 4 = COMMIT
0x173e44a  if (killed) sub_1732CE0(kind, attacker, victim) ; kill-type classification
0x173e1fb  sub_133F5A0(target)                            ; death transition
```

**There is no callable `ApplyDamage(entity, amount)` and no `Kill(entity)`.** Death is not a function; it is a
state reached through the event pipeline. Handler objects come from a factory: `subsystem_vtable + 0x48(typeId)`
— type `96` is the default damage handler, `98` a variant.

Two discriminators select the route:
- `event+0x54`: `1` = direct damage → health service; `0` = the other route (`sub_185DA80`, **UNVERIFIED**, unread).
- receiver class type (`0xFAD500`: `if ([this+0x54] == 1) sub_FA7490(this, ev)`).

## The shared tail (verified)

```
sub_133F630(target, attacker, kind, typeId, 0)   ; damage gate: friendly fire, faction [+0x9C]&7, block/parry
sub_133F550(entity)                              ; alive test
sub_133F5A0(entity)                              ; death transition (__cdecl, 1 arg) — FX only
sub_1998D40(ev, amount, alreadyDead)             ; impact FX record
```

Ordering detail that matters: on a lethal hit `alreadyDead = 1` is set **before** `sub_133F5A0`, so
`sub_1998D40` skips the damage work and runs FX only.

## Kill kinds

- `event+0x20` is the kind switch. **Kind `8` = assassination** — string-verified: `sub_1732CE0` classifies it
  and its only string references are `"Assassinate Low Profile"` / `"Assassinate High Profile"`
  (`0x173E6C`/`0x173E71`). Assassination is **not** a separate kill path; it is a damage event with kind 8,
  handled by the same `sub_173E190`, taking the default arm of its `switch([ev+0x20]-0xD)`.
- `sub_1732CE0` also names `CounterKill`, `StunKill`, `ComboKill`, `RegularKill` — it is a kill-type
  classifier whose return value is discarded at its only call site.
- Firearms: kind candidate **`0x18`** — **UNVERIFIED**; no creator site was found. Kind `0x18` is the only kind
  with a dedicated extra FX block in `sub_1998D40` (`0x1998F09 cmp ecx,18h`).
- `event+0x10 == 0x19` forces `amount = 100` (`0xFA7711`). **No headshot or bone-region logic exists anywhere**;
  hit position (`event+0x30`, 3 floats) is consumed for impact FX only.

## Status effects — darts

Not one struct. They are **AI behaviour conditions** plus an **effect-entity registry**:

- `CLBerserk` (name at `0x270c580`, descriptor `0x270c560..0x270c588`, handler thunk `0x19B4B40` → `sub_19B00A0`).
- `CLSleep` (`0x270e750`) — sits immediately before `"CSrvDesynchronization"` (`0x270e758`), i.e. sleep is tied
  to a server-desync counter. `CLWakeUpSleepingNPC` exists; `IsTargetSleeping` has 9 AI-update consumers.
- `CLDazedBySmoke` (`0x271afac`).
- Registry: character → `+0x92` → `+2268`; array pointer `+964`, u16 count `+970`, 8-byte entries
  `{effectEntityId, flags}`. `sub_19AFF00` = membership test (idempotency); `sub_19AFF60` = free slot.

**Callable primitive:** `sub_14A08B0(entity, character, "CLBerserk"|"CLSleep"|"CLDazedBySmoke", 0, 1)`.
Returns 0 when the behaviour is already running → naturally idempotent, suitable for sync.
`sub_133F110(character, effectEntity)` registers an effect entity (second half of the spawn sequence).

Lethality: sleep and berserk are **non-lethal and reversible**; poison is lethal over time and reaches the
damage path through `event+0x54 == 1`, so its kill is ordinary damage.

## Health service

`off_2712F60` (`0x02712F60`), 190+ slots, class id `0x57EEEEC7` (CRC32 `"CSrvNPCHealth"`), resolver `sub_1371140`.
Numeric mutators only: `+0x40` Life (`sub_19FB4C0`), `+0x44` Max, `+0x48` flags. **No TakeDamage slot exists** —
all health mutation is external, through the vtable.

Fields: Life `+0x5C` (u16), Max `+0x5E`, flags `+0x60`, `+0x62` bit `0x8`. Getter `sub_18B9EA0` (returns 3 on failure).

## The dead bit — still unresolved

`sub_133F550(entity)` is an **OR**. It returns ALIVE (`1`) only if every test passes:

```
133f550  if (!entity)                                   -> xor al,al; return   (DEAD)
133f560  c1 = sub_7025F0(entity)
133f56d  if (c1 && (*(u8*)(c1+0xB8) & 0x0C) == 4)       -> DEAD
133f579  c2 = sub_10EF8C0(entity)
133f586  if (c2 && (*(u32*)(c2+4) & 0x1000))            -> DEAD
133f591  mov al,1; return                               (ALIVE)
```

DEAD when **any** of the three clauses holds: the entity pointer is null; the byte at `sub_7025F0(entity)+0xB8`
masked with `0x0C` equals `4`; or the dword at `sub_10EF8C0(entity)+4` has bit `0x1000` set. A **null entity
counts as dead**. The clauses are independent — either death route is sufficient on its own.

(This was previously mis-stated here as an AND — "alive unless both". It is not cosmetic: satisfying one branch
of an OR is enough for the game to report "dead", which is exactly what writing `0x1000` by hand produced — a
dead verdict with no death, because the engine's real death almost certainly sets the **other** branch. The
wrong reading also sent the search after a single writer of `0x1000` as if it were the only one.)

- **No literal immediate writes `0x1000` anywhere in `.text`.** Every encoding was searched; hits were `cmp`
  comparisons in OpenSSL-style code, not `or`/`mov`. It is composed into a flags dword and stored whole.
- Candidate `0x169EB60` — **REFUTED by direct decompile: `char sub_169EB60() { return 0; }`**. (The same
  universal no-op also appears at `RigidBodyComponent` vtable `+0x340`, which is why it looked plausible twice.)
  `sub_6C7780` is likewise `return 0`.
- The chain defers through virtual dispatch: `sub_64D8C0` → `vtable[9]` → `sub_423C10` → `sub_796470`.

## Observed with the page-guard trap (2026-10-28)

`[TD]` dump values at the moment of arming: `svc=FCA2DFC0 svcFlags=00000000 life=36/36 flags=00000004`.

A page guard on `svc+4` caught **2 distinct EIPs, all reads** (`val=00000000`). The target was never killed
while armed, so no write was ever exercised:

- `0x0133F586` — inside `sub_133F550`, `shr ecx,0Ch; test cl,1` → bit `0x1000` (the clause above).
- `0x01ACE125` — inside `sub_1ACDFE0`, `shr ecx,4; test cl,1` → bit `0x10`.

Cost: **2000 guard-page exceptions produced 43 real hits**. The page is too hot for a page guard to be usable
instrumentation at this address — the miss ratio makes the signal untrustworthy. The right instrument is a
**hardware breakpoint on the exact address, applied to all threads**; the earlier per-thread DR attempt never
fired because the engine writes this state from **job threads**, not the thread that armed it.

**Status: the writer of `0x1000` is still unobserved.**

## Our previous recipe is disproven

1. Writing Life is inert — `sub_19FB4C0` only stores the value (and fires one global notify when negative).
2. Setting `0x1000` by hand makes the alive query report dead **without running the transition**, which is
   exactly the observed symptom: health dead, death animation looping, no corpse, map marker still present.
3. `sub_133F5A0` is FX-only; it checks nothing and sets no guard.

Crash consequence: a half-dead entity yields a null behaviour pointer. Fault at `0x681817`
(`movzx ecx, word ptr [edi+2B6h]` with `edi == 0`) inside `sub_6817C0`; the `jz` at `0x681803` targets the
dereference rather than skipping it. That is a **seventh** null-deref site, in a function we never guarded.

## Recommended next step

Static analysis has bottomed out at virtual dispatch. The decisive experiment is **dynamic**: a write watchpoint
on health `+0x5C` and on the flags dword while a guard dies normally in-game, capturing the call stack. That
names the writer directly, with no inference.

## Design consequence

Because a death is a **data event**, the robust co-op design is **record and replay**: hook the damage handler on
the host, capture the `DamageEvent`, and reconstruct it on the guest. Same handler, same kind — stealth, ranged
and poison semantics are preserved automatically — and the death runs identically on both machines. This avoids
forging any death state, which is what failed before.
