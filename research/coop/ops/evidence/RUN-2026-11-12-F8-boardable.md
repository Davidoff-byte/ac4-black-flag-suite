# F8 live: SetBoardable flips one of the two boardable predicates — 2026-11-12

```
BUILD  : EXP-9f6fe53-livetests-8B296E75 (pin cddbc41 + SkelAttach(off) + BoardableTest), ini next-live.ini, pid 27728
METHOD : [Coop] BoardableTest=1: nearest non-local AI ship (vt 0x01E4A128) within 200 m; obj = sub_122BA20(ship);
         read obj+0x3A9, obj+0x540, obj->vtbl[+408](), obj->vtbl[+368](); call sub_1207960(obj, 1); read again.
COVERED: 1 ship, 1 call, undamaged (user did not fire on it).
```

Log (verbatim):
```
[Board] BEFORE ship=3D24B040 obj=3D24B510 dist=184.3 +0x3A9=0 +0x540=0 pred408=0 pred368=0
[Board] AFTER  ship=3D24B040 +0x3A9=1 +0x540=1 pred408=0 pred368=1
[E] ev=boardable-set ok=1
```

Facts: the setter writes both bytes as decoded statically; predicate `vtbl[+368]` follows the flag (0 -> 1); predicate
`vtbl[+408]` does not (0 -> 0). `BoardingCondition` (slot 14) requires both. No crash.

Unverified (labelled): what `+408` tests (damage / disabled / range are candidates, none read). In-game visual result:
pending the user's look at the ship.

**Visual (user, after approaching the ship): "it's not boardable."** Consistent with `pred408 = 0`: the flag alone is NOT
sufficient. VERDICT for "SetBoardable alone makes an undamaged ship boardable": **NEGATIVE** (1 ship, 1 call, undamaged).

## The two predicates (live vtable + IDA, same session)

- Live: `obj 3D24B510` vtable = **`0x026A34E8` = `GcLShip`** (class map). So `sub_FB3220(entity,0)` returns the ship's
  **GcLShip** object. This **contradicts** `naval-invisible-flag.md` ("per-ship entity object, *not* GcLShip") - the live
  vtable is the stronger evidence; that note's claim is withdrawn for this object.
- `vtbl[+368]` -> `0x11E98B0`: `return *(u8*)(this->vtbl[+176]() + 144)` - reads a byte through another accessor; it went
  0 -> 1 with the setter, so it reflects the boardable flag (path through `+176` not decoded).
- `vtbl[+408]` -> `0x121F3B0`: `return bit_test(*(u32*)(this+0x40), index = *(u16*)(desc+0x42))` with desc = `*(0x28E9720)`
  = `0x028E96D0` (not in the class map), index **95**. Same bitset-at-`+0x40` pattern the setter uses for its event-listener
  check (desc `0x028EBF60`, index 135). So `+408` asks "does this GcLShip have state/flag #95 set" - an independent
  condition the setter does not touch. **What sets bit 95 is not known** (candidates: the naval "disabled / ready to
  board" state after hull damage - unverified).

## Bit 95 is an EVENT-HANDLER bit (IDA, same day)

- `0x028E96D0` is an event/message **type descriptor**: its only code xref is the 702-line static initializer
  `sub_11F20D0` (called once from `0x1B6E00D`); it carries a factory `0x011FD840` that allocates a 16-byte handler object
  with vtable `0x026A1960` - adjacent to the `0x26A1918..` vtable whose slot `0x26A1928` is the only route to the boarding
  reporter `sub_1235600` (`negative-retests-3.md` §1.2). Same family, **interpretation**: event 95 belongs to boarding.
- `0x028EC200..0x028EC2F0` is **GcLShip's event table**: 57 type-descriptor pointers, terminated by the class id
  `0x74E5C733` (= crc32("GcLShip")). It contains both `0x028E96D0` (bit 95, the `+408` check) and `0x028EBF60` (bit 135,
  the setter's notify).
- So `GcLShip+0x40` is the per-object bitset of **event handlers currently bound**, and `vtbl[+408]` = "is a handler for
  event 95 bound right now". The setter does not bind it.
- Writer sweep (`ida_batch bitsetwriters`): `or [base+idx*4], mask` with idx from `[x+42h]` within 14 insns -> **0 hits**
  over all functions. COVERED: that one encoding family. NOT COVERED: `bts`, helper-call writers, pre-offset bases.
  So: **writer not found (UNPROVEN)**, not "no writer".

## RESULT — self-running test: PASS (build b13bc23, pid 27036)

```
[Board] S0 baseline ship=3F329940 obj=3F329E10 vt=026A34E8 dist=149.7 hull=900.0 flag=1 bit95=0 pred408=0 pred368=1
[Board] S1 after SetBoardable flag=1 bit95=0 pred408=0 pred368=1
[Board] S2 damage write=1 hull 900.0 -> 45.0 (max 900.0, ShipGcLObj=3F329E10 sameobj=1) flag=1 bit95=1 pred408=1 pred368=1
[Board] S3 t=0s hull=45.0 flag=1 bit95=1 pred408=1 pred368=1
[E] ev=boardtest verdict=PASS samples=1
```

- **Damage binds event handler #95** (bit 95 0->1) and turns `vtbl[+408]` true; with the flag (`+368`) already true the game's
  own `BoardingCondition` is satisfied. Oracle: the engine's predicates, no human judgement.
- `ShipGcLObj` (`sub_1038330`) and `sub_122BA20` return the **same** object (`sameobj=1`) = GcLShip (`0x026A34E8`).
- This ship had flag=1 at baseline (spawned boardable); the earlier ship (184 m, 2026-11-12) had flag=0. The flag is
  per-ship data; `SetBoardable` covers ships that spawn with 0.
- NOT measured: the hull threshold that binds #95 (5 % sufficed; one sample), whether the setter's damage path is
  required or any hull write works, and the user's visual/boarding confirmation for this run.

**User confirmation (same session): "Boarded it."** - the ship forced to 5 % hull + flag was boarded in game. The engine
oracle (BoardingCondition PASS) and the in-game result agree.

**Recipe (engine calls only, VERIFIED engine-oracle + in game):** `SetBoardable(obj, 1)` (`sub_1207960`) + `WriteShipHullHP(ship, <= 5 % of max)` (slot 0x12C).

## Next — self-running (no human judgement)

`EXP-b13bc23-boardtest-9778C74F.asi`: BoardableTest now stages S0 baseline -> S1 SetBoardable -> S2 hull to 5 % via the
engine's damage-aware setter (F9 path) -> S3 20 s of samples, and scores the game's own BoardingCondition
(`+408 && +368`): `[E] ev=boardtest verdict=PASS|FAIL|ABORT`.
