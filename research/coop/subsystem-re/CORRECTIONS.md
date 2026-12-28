# Corrections (fleet-level)

Claims in a journal that later evidence showed to be wrong. The journal keeps its original text (the
audit trail); the correction lives here and a pointer line is added to that journal.

**Standing rule:** a correction must cite the check that settles it, not an opinion. If the check is a
tool, the tool's output goes in the row.

---

## C-001 — `UI_HUD-015` (journal `02-ui-hud.md`): RVA/VA units error, claim withdrawn

**Claim as written:** on-disk vtables only carry contents up to VA `0x026BDA00`, because the `.data` raw
image ends there (`.data VA 0x2343000, rawsize 0x37AA00` vs `vsize 0x26FEFE0`), so tables registered above
that read as zeros and `vt.py` reports `slots=0`; 7 named classes therefore have no static slots.

**What is true:** the numbers are right but their unit is RVA, not VA. `.data` RVA `0x2343000` is VA
`0x02743000`, and the raw-backed end is RVA `0x26BDA00` = **VA `0x02ABDA00`**. Every address the claim
lists (`0x02721B90 0x026BFDC0 0x026CF3B8 0x026E0A78 0x02725E58 0x026FD228 0x026F74B0`) is **below**
`0x02ABDA00`, i.e. fully raw-backed.

Also: those addresses are in `.rdata` (VA `0x01E3A000`, vsize `0x90874A`, rawsize `0x908800`), not
`.data` — and `.rdata` has **no** zero-filled tail at all.

**Check that settles it** (rerun any time):
```
py "bf-coop\subsystem-re\tools\vt.py" --class ShowWeaponSelectorMenuEvent --max 12
# vtable 0x026882E8 ... slots=12 (upper bound); boundary candidate +0x28 => 10 slots
```
and a direct read: `PE.dword(0x026BDA00) = 0x013E04C0`, `PE.dword(0x026C0000) = 0x013DDE30` — both
non-zero, both code.

**Cause of the original `slots=0`:** the concurrent `vt.py` edit bug (`.text` end compared as RVA, see
`RUN-LOG.md`), not BSS. Fixed; a vtable in `.rdata` is always statically readable.

**Standing consequence:** the only zero-filled tail in this image is `.data` above VA `0x02ABDA00`
(raw-backed end). Before blaming BSS for a `slots=0`, check the address against the section table.

---

## C-003 — `SHIP-017` restated (journal `10-ship.md`): right length, wrong cause

**Claim as written (wave 4):** "`vt.py` still truncates (SHIP-017 not fixed) — `ShipPhysicComponent` is
128 slots, not 40; slot 40 is `0x01c9dfe0 > 0x1a39a00`."

**Right:** the length. `ShipPhysicComponent` is **128 slots** (`0x0272D378`, slot 128 = `0xBEE66666`,
non-code → real end).

**Wrong:** the arithmetic and the cause. `0x01C9DFE0` is **less than** `0x01E39A00`, the fixed `.text`
end (`BASE + RVA end`), so the fixed `vt.py` walks straight through slot 40 into 128. Verified:
```
py "bf-coop\subsystem-re\tools\vt.py" --class ShipPhysicComponent --max 200
# slots=128 (upper bound); slot 40 = 0x01C9DFE0, is_code=True, text_end=0x01E39A00
```
The agent was almost certainly running a stale copy of `vt.py` (it also reported `py` failing from the
project directory and switching to absolute paths elsewhere). The 128-slot measurement itself was done by
raw PE walking, so the finding survives; only the explanation is withdrawn.

Standing consequence: a `slots=N` that looks truncated should be re-run before being journalled as a tool
bug — and the numbers in the report should be checked against the actual constants (`0x1C9_DFE0` vs
`0x1E3_9A00` differ in the third hex digit, not the first).

---

## C-004 — `ENGINE-FACTS` E10 ("global event queue"): mine, wrong, withdrawn

**Claim as written (me, 2026-10-27):** "`DAT_02AC1FBC` is a global vector of pending events ... filled by
spawners that allocate, ctor and push ... the closest thing found to a single 'post an event' entry point",
based on Net/MP's spawners and UI/HUD's `FUN_00fa2cc0` both writing it -- with the drain marked unknown.

**Wrong.** `@ac4bf-ui-hud` read the consumer. `FUN_0043A360` (`part_00003.c:6547-6578`) walks the array and
calls `FUN_014E52F0` on every entry, then clears the count; `FUN_014E52F0` is
`(**(code **)*in_ECX)(0)` -- **vtable slot 0 with flag 0**, the deleting destructor.

So it is a **deferred-destruction list**, not a dispatch queue. I re-read both functions myself before
writing this correction -- the drain and the slot-0 call are exactly as quoted.

**Why it happened:** two buckets each saw half of the lifecycle (creation) and neither saw disposal; I
merged them into a story that fit and labelled only the *drain* as unknown, instead of noticing that
"push to a global array" is not evidence of a queue. The rule I wrote in E10 applied to me: do not assume
it is a dispatch loop without reading the consumer.

## C-006 -- G3's sync payload: two offsets and one role were wrong (found by A5)

**Claim as written (G3, `journal/00-sync-payload.md` + `RUNTIME-HANDOFF.md`):** "smallest justified payload
26 B per character per tick: 12 B position offset (`+0xA0`) + 12 B heading pair (`+0x40`) + 1 B mode
(`+0x168`) + 1 B dirty (`+0x53D`)."

**Corrected by A5 (`runtime/A5-drive-vs-warp.md`):**

| item | G3 said | actually |
|---|---|---|
| mode byte | `+0x168` | **`+0x5A0`** -- `in_ECX` is `int*`, so `in_ECX[0x168]` is byte `+0x5A0` (proved at `007C99B7`/`007C99C7`/`007C9CB3`). G3's `+0x168` is lane 2 of `movaps [esi+0x160],xmm0` @ `007C8977`. |
| `+0xA0` role | "position offset" | **procedural sway**, not locomotion: scaled by `sin([+0x608]*dt)` in wrapper `007C9CF0` (`007C9E68..007C9E78`); sampled into a 32 B history ring `[[[CC+0x510]+8]+0x380]`, never written back to the node matrix. |
| `+0x40` / `+0x50` | inputs to movement | `+0x40` is **read 0 times** inside `FUN_007c9970`/`FUN_007C88C0`; `+0x50` is read **once**, as a delta test that only fires a `[vtbl+0x174]` notify. |

**The real live transform:** written by `FUN_007c7da0` at `007C8089..007C8098` into `[[CC+0x510]+0x18]`,
translation **`+0x1A0`** (`007C7FC7`), basis **`+0x1C0`** (`007C7E88`) -- fields the `+0x40`/`+0x50` pair never
touches. `SetGlobalMatrixInternal` (`0x528200`) is a **third, disjoint** target that never sees
`[entity+0x510]`.

**Consequence:** the payload figure was premature. A candidate payload now has to be built from
`CC+0x1A0` (translation) and `CC+0x1C0` (basis) plus `+0x53D` as the dirty gate -- those are the fields the
engine actually pushes. Re-derive the byte count before quoting one.

**Why it matters:** this is the second time a plausible offset pair was accepted from a decompiled body
without checking the pointer scaling (`int*` vs `char*`). A5's falsifier -- "any `+0x1A0` write traceable to a
`+0x40`/`+0x50` poke" -- returned 0 hits across all three functions.

## C-007 -- two invariant/semantics slips found while writing D1

**(a) `0x02ABECBC` holds a *pointer*, not the block.** The example invariant I circulated
(`*(void**)0x02ABECBC == 0x01E445A8`) is **never true**: the image contains `00000000` in all 15 cells, because
the block is a **heap allocation** made at boot and the global only receives its address. The correct check is
two-step: `blk = *(u32*)0x02ABECBC; rd32(blk) == 0x01E445A8`, then the alias set (`0x02ABE4D0 == blk+8`, ...).

**(b) `+0x53D == 1` does not mean "dirty, needs sending".** In `FUN_007C88C0` the flag being set at the
`0x7C8C02` epilogue **means the transform was rejected**: the sanity gate `FUN_00BAA790` refuses it and two
exits skip the clear at `0x7C8BFB`. So a send-on-dirty rule that treats `+0x53D` as "new position available"
can transmit a **rejected** transform. B1 must reconcile this before any dirty-gated wire is trusted.

Also corrected: `0x02AC08A4` is block `+0x6F0`, not "DominoManager+4".

## C-002 — `NameError: re` reports (`07-naval.md`, `09-world.md`, `02-ui-hud.md`)

Three agents independently reported `vt.py` raising `NameError: name 're' is not defined` in `refs()`.
That was a real transient: `vt.py` was edited in place while the fleet was running (`import re` landed
one edit after the function that uses it). Current `vt.py` imports `re` at line 28 and runs clean
(`py tools\vt.py --class CharacterTask --max 30` exits 0). No journal needs rewriting beyond the pointer
line; the lesson is in `RUN-LOG.md` (do not mutate shared tools mid-fleet).

---

## C-005 - `MISSION_DOMINO-241` (journal `03-mission-domino.md`): the "no .text immediate" half is wrong

**Claim as written:** `0xBB638CCE`, the class id MissionEndMenuFireComponent slot 24 compares against,
"does not occur anywhere in the image (no .data class record, no .text immediate)", so the compared value
"is not a compile-time class id".

**What is true:** the value **is** a compile-time compare immediate. Slot 24 of vtable `0x026A8D68` is
`FUN_0128DDC0`, and at VA `0x0128DDE4` it executes:

```
0128DDE4  81 7F 0C CE 8C 63 BB   cmp dword ptr [edi + 0xc], 0xbb638cce
0128DDEB  75 06                  jne 0x128ddf3
0128DDED  83 7F 10 06            cmp dword ptr [edi + 0x10], 6
```

The corpus prints the same constant, sign-extended, as `-0x449c7332` at `part_00143.c:11946`
(`if ((*(int *)(iVar2 + 0xc) != -0x449c7332) || (*(int *)(iVar2 + 0x10) != 6))`), so a grep for the
positive hex also misses it there.

**Cause of the original no-hit:** the scan looked for the id as an aligned 32-bit dword. The immediate's
first byte sits at VA `0x0128DDE7`, i.e. VA mod 4 = 3, so no aligned dword in the image equals
`0xBB638CCE`: an aligned scan returns 0 hits, a raw byte scan returns exactly 1 (that operand). The
record/name half of the claim survives: no `.data` record and no registry entry carries the id, so it is
not a *registered* class id - it is an unregistered compile-time tag compared at this one site.

**Check that settles it** (rerun any time):
```
py bf-coop\tools\bdis.py 0xe8ddc0 80
# 0128DDE4  cmp dword ptr [edi + 0xc], 0xbb638cce
py "bf-coop\subsystem-re\tools\vt.py" --class MissionEndMenuFireComponent
# [24] 0x0128DDC0 part_00143.c:11935-11964
```

**Standing consequence:** an `idscan`-style absence claim is only as strong as its alignment rule. State
the scan's alignment (and search the decompiled bodies for the sign-extended form) before writing "does
not occur anywhere in the image".
