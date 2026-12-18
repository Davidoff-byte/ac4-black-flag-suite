# NEED-RE closure: naval / world (2026-11-27)

```
BINARY : AC4BFSP.exe (imagebase 0x400000), IDA session 6a12fe9d (private copy). AC4BFMP.exe (a779cbe8) NOT queried this pass.
METHOD : live decompile / disasm / xref_query / insn_query / find_bytes (literal patterns) on the SP idb.
         Every address below was read in this session. Hashes were checked with known.py.
SCOPE  : SP only. Every negative or absence claim covers the SP binary only.
```

Tags: [V] = verified by reading code in this session. [L] = layout or name correspondence (strong, but not a code proof).
[UNVERIFIED] = not proven.

---

## Q1. Grapple / boarding start: who sends NavalOrderEvent type 7 and type 12

**The message class.** The `sub_122DF00` reaction (thunk `0x1231C00`, table entry `0x28E837C`) is registered at `0x11F41FF`
(in `sub_11F20D0`) against the class returned by `sub_191D840` -> `off_2A36FC0` -> class-info `0x2A3B1E8`, whose name string is
**`NavalOrderEvent`** [V].
- Its vtable is `0x270677C`; slot 5 is `sub_191D840`. The ctor is `sub_1932A50`. That ctor sets `+0x34 = -1` (the type).
- The allocator is `sub_10828B0` (allocates 224 bytes, then runs the ctor). It has 53 callers.
- The PS3 enum `NavalOrderType` gives: 7 = `BoardingPhase`, 12 = `BoardingOver` [L, `ps3_enums_focus.txt`].

**Producers** [V]. I swept all 53 `sub_10828B0` call sites for `mov [reg+34h], imm` within +0x50 bytes:
- **Type 7:** one writer, `0x12F53FD`, in `sub_12F5210`.
  - `+0x30` = `owner+0xD0` (first handle); `+0xA8` = `owner+0xD4` (second handle).
  - The message is posted to the global dispatcher with `sub_649FE0(sub_128C950())`.
  - `sub_12F5210` is reached through thunk `0x12FD0A0` (vtable `0x26AB3B8`, factory `0x12C8050`, state descriptor near `0x2913B44`).
- **Type 12:** one writer, `0x12EE34E`, in `sub_12EE300(this, a2)`.
  - It sets `+0xCC = a2` and `+0x98 = sub_12CA530(0)` (the outcome that `sub_122DF00` tests for `== 4`, i.e. sink).
  - Callers: `sub_12FEB00`, `sub_12FEF80`, `sub_1302B30`.
- Coverage gap: 22 of the 53 sites had no immediate write within the +0x50 window. They were not re-read with a wider window, so
  "exactly one writer each" is `[UNPROVEN]` for register or late writes.

**The owner is GcLBoardingBattle** [L, layout match].
- The `GcLBoardingBattle` ctor `sub_12ECE30` writes `off_26AEFD8` at `0x12ECE43` and initialises `+0xD0` (`0x12ECE90`), `+0xD4`
  (`0x12ECE96`), `+0xE8` and `+0xEC`. These are the same fields that `sub_12F5210` and `sub_12EE300` use.
- The binding from state descriptor to class is `[UNVERIFIED]`.

**The chain from player input to boarding start** [V]:
1. `sub_19767E0` is a per-tick naval controller. It calls `sub_1961790(...)` when `sub_1C198D0(sub_FC53A0)` passes (an input/action
   gate). The name "local player naval controller" is `[UNVERIFIED]`.
2. `sub_1961790` handles the hold-to-board prompt (`v52 = 125`, `sub_1943D50`). It gates on `a3->vt[+368]` (GcLShip slot 92, the
   boarding predicate per `boarding-threshold-2026-11-20.md`). It then calls `sub_1960430()`, which builds a **`ShipBoardingEvent`**
   (ctor `sub_15373C0`, vtable `0x26D3508`, class-info name `ShipBoardingEvent` via `sub_152AA70` -> `off_299B8B0`). It fills the
   two handles (`sub_1541930`, `sub_7F3670`) and posts the event to `sub_128C950` (the global dispatcher).
3. The GcLBoardingBattle reaction `sub_12FD2E0` (thunk `0x1302AA0`, registered at `0x12BCB4D` against `ShipBoardingEvent`):
   - copies `ev+8` into `+0xD0` and `ev+0xC` into `+0xD4`;
   - checks that both handles are non-null, that `sub_FB3220(each)` and `sub_11D94E0(each)` are non-null, and that
     `(+0xDC)->vt[+368]` is true;
   - then posts `dword_4DEE1F0`. Any failed check posts `dword_2ABE8E0` instead.
4. The next state's OnEnter, `sub_12F5210`, sends type 7.
5. `sub_122DF00` receives it on every subscribed GcLShip. The ship whose entity (`vt+144`) equals the first handle posts
   `4DEAE08`; the ship equal to the second handle posts `4DEAE0C` (48 -> 49).

**VERDICT Q1.** The start is client-local and event-driven. No host or network component was seen. On the guest, its own input
produces a ShipBoardingEvent on the guest's own dispatcher. That makes the guest's local GcLBoardingBattle bind to
(guest Jackdaw, local copy), so the local copy enters boarding.
- This holds for a repointed or replayed local GcLShip, provided `sub_FB3220` / `sub_11D94E0` resolve on that entity and its
  `vt+368` is true. Both are `[UNVERIFIED]` for a replayed copy.
- Implementer: gate the guest's boarding behind a flag. Choose one:
  - (a) let the guest start locally and relay it to the host, which is authoritative; or
  - (b) detour or relay the `ShipBoardingEvent` post so that the host's battle runs instead.
- Probe: log `sub_12FD2E0` on the guest with PASS = `+0xD0/+0xD4` set and `4DEE1F0` posted; FAIL = `2ABE8E0` posted.

## Q2. The 1000 m auto-sink reference

- `sub_105B470(mgr)` returns `handle->obj` for `mgr+0x1674`, or 0 when that handle is null `dword_4DD5F8C` [V, `0x105B470`].
- `sub_1205280` (state 95, thunk `0x120FBF0`) posts `4DEADE0` when `|ship.pos - ref.pos|^2 > 1e6` and `ref != 0` [V].
- **Writers of `mgr+0x1674`** [V]. I swept all 60 `74 16 00 00` hits:
  - **Set:** `sub_1097320(mgr, entity)`, called from:
    - `sub_109B500` (RegisterShip), when `sub_11DDED0(entity)` is true;
    - `sub_10974B0`, using the entity that `sub_1A741E0()` (from the local player index `sub_5576A0`) resolves through `vt72(49)->vt4`.
  - **Clear:** `0x107D30B` (UnregisterShip, when the removed entity is the reference), `0x1097452`, `0x107CCF2` (reset).
  - **Init:** `0x10A4AF5` (ctor `sub_10A4180`).
- `sub_11DDED0(e)` = the GcLShipAbstract component (`0x295ED18`, name `GcLShipAbstract`, hash `0xC4600452`) `->vt[+184]`.
  GcLShip vtable `0x26A34E8` slot `+0xB8` = `0x121F100` = `mov al,[ecx+398h]` = **IsPlayerShip** (reflected field per
  `feature-classes-2026-11-16.md`) [V].
- **So the reference is the local player's ship entity** (the registered ship with IsPlayerShip = 1, or the local player's
  query-49 object). It is not the on-foot player [V for the setters; "query 49 = current ship" is `[UNVERIFIED]`].
- **Data conditions that keep the sink false (no byte patch):**
  - (a) keep the guest copy within 1000 m of the guest's own Jackdaw;
  - (b) do not put the copy into state 95 on the guest (post `4DEAD5C` only when within 1000 m), because the check exists only in
    state 95;
  - (c) null `mgr+0x1674`. This is not viable, because it is the guest's own ship.
- Whether `+0x570` is one shared manager for all ships is `[UNVERIFIED]` (implied by the list registry).
- How often the state-95 reaction runs is `[UNVERIFIED]`.

## Q3. Collectable events

**Mapping** [V for the statechart wiring in `sub_1A23AE0`, L for the names from PS3]:
- The `sub_1A23AE0` statechart registers:
  - `off_2A6BDB4` on `4E27260` in substate v8;
  - `off_2A6BE28` on `4E2725C` and `off_2A6BE3C` on `4E27264`, both in substate v12;
  - `off_2A6BE64` on `4E2725C` in substate v16.
- PS3 symbols:
  - `Started_CompletionHandler` reacts to **Lost** only;
  - `..._ItemAndCollectionComplete` reacts to **Collected** and **ItemCollected**;
  - `..._CollectionComplete` reacts to **Collected** only.
- PS3 trigger order is Collected, Lost, ItemCollected, HasBeenCollected, GetCollectableInventoryItem. That matches the PC
  registration order `25C, 260, 264, 268, 26C` in `sub_19CD3A0`, and the last two are hash-confirmed.
- Result:
  - **`dword_4E2725C` = Collected**
  - **`dword_4E27260` = Lost** (single fire site `0x1A0EF03` in `sub_1A0EEA0`, after a component `vt+92(handle,1)` call)
  - **`dword_4E27264` = ItemCollected**
- The hashes (`0x85F92C07`, `0x5CD2744E`, `0xC616E960`) are not crc32 of the plain or prefixed names (I tested 11 prefixes ×
  3 cases). known.py returns 0 rows.

**Hide without credit:** **UNFINISHED.** Next step: decompile the reactions `off_2A6BDB4` / `off_2A6BE28` / `off_2A6BE3C` to find
the inventory or progression call. Then look for an entity visibility or activation toggle (for example a `World::RemoveEntity`
analogue, as in brain-identity-spawn-rng.md) that is reachable without going through the Collected reaction.

## Q4. MilitaryTrap: **UNFINISHED**

Not read this pass. Next step: find the statechart builder that registers states for `GcLConcreteMilitaryTrap` (`0x026CE370`),
using the same technique as Q1 (class getter -> xrefs -> `sub_9F1540` / `sub_9F1610` registration). Then read its trigger ids and
any external `sub_A014A0` fire sites. Classification stays UNKNOWN.

## Q5. Ship despawn: **UNFINISHED** (partial lead)

- [V] `sub_12E2DE0` is called seven times from `sub_12ED140`, on `GcLBoardingBattle+0x100..+0x130`. That is the battle-reset
  OnEnter, which also nulls `+0xD0` / `+0xD4` and posts `dword_2AC357C`.
- So **this `sub_12E2DE0` caller is boarding-battle crew-spec cleanup, not a distance cull**. It was reached through
  `sub_12F5010` (one xref).
- Other callers of `sub_12E2DE0`, `known.py ActionUnspawn` and the callers of `0x107D2C2` (`0x121F889` = state 94 sink,
  `0x12353CB`) are not yet read. The distance-cull claim stays **UNPROVEN**:
  - METHOD: xref of `sub_12ED140` only;
  - COVERED: one caller;
  - NAMES: none.

## UNVERIFIED list

1. That the state descriptor near `0x2913B44` belongs to GcLBoardingBattle (layout match only).
2. Which ShipBoardingEvent handle (`+8` or `+0xC`) is attacker and which is target. The setters `sub_1541930` / `sub_7F3670`
   were not decompiled.
3. That `sub_FB3220` / `sub_11D94E0` / `vt+368` pass on a replayed copy on the guest.
4. That `vt72(49)` on the player resolves the current ship.
5. That `GcLShip+0x570` is a singleton.
6. The Q3 names rely on PS3 correspondence.
7. Nothing was checked against AC4BFMP.exe.
