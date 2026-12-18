# AC4 Black Flag — boarding trigger (plan item N4)

Status: **PARTIAL**. The boarding *offer* path is located and quoted. The exact polled
predicate that decides "show board prompt" is **not** proven; see UNPROVEN.

Source tree: `C:\Users\Administrator\ac4-decomp` (128,340 files, IDA-style `sub_<VA>.c`).
IDA MCP was **not** used; no IDB was opened, so nothing needs closing.

---

## 1. What the string census actually contains

Whole-tree string-literal search (`gamedb strings` / raw SQL over `.gamedb/index.sqlite`) for
`%oarding%` returns **exactly 11 distinct literals**:

```
BOARDING
BOARDINGOBJDESTFLAG
BOARDINGOBJDESTPOW
BOARDINGOBJKILLCAP
BOARDINGOBJKILLCREW
BOARDINGOBJKILLOFF
BOARDINGOBJKILLSCT
BoardingCutGrapple
BoardingTaunt
NavalBoardingSettings
No Boarding
```

`NavalBoardingSettings` occurs exactly once, as the return value of a name accessor:

```c
// 0x13C2A80  sub_13C2A80  size=6
const char *sub_13C2A80()
{
  return "NavalBoardingSettings";
}
```

No literal containing `BoardingDistance`, `BoardingHealth`, `BoardingRange`, `Grapple` or any
threshold-style property name exists anywhere in the tree. The Anvil class property names are
therefore not present as strings in this decompilation; only the class name survives.

`BOARDING` is **not** a gameplay trigger — it is a HUD/options toggle, serialised alongside
`BREATH`, `HEALTH`, `MINIMAP`, `SAILS`, `WANTED_METER`:

```c
// 0x15D65B0  sub_15D65B0  size=1638
  v31 = sub_A2A8D0("%d", (*(_DWORD *)(v5 + 60) & 0x400) == 0);
  sub_986600(a2, "BREATH", v31);
  v32 = sub_A2A8D0("%d", (*(_DWORD *)(v5 + 60) & 0x4000) == 0);
  sub_986600(a2, "BOARDING", v32);
```

`BOARDINGOBJ*` are script-binding/telemetry fields written in `sub_1070CA0`, gated on the ship
object's boarding-objective flag byte at `+632`:

```c
// 0x1070CA0  sub_1070CA0
  sub_986600(a3, "BOARDINGOBJKILLCREW", v23);   // v23 = "1" if (v32[632] & 1) && *((_DWORD*)v32+24)
  sub_986600(a3, "BOARDINGOBJKILLCAP",  v24);   // (v32[632] & 2) && *((_DWORD*)v32+25)
  sub_986600(a3, "BOARDINGOBJKILLOFF",  v25);   // (v32[632] & 4) && *((_DWORD*)v32+27)
  sub_986600(a3, "BOARDINGOBJKILLSCT",  v26);   // (v32[632] & 8) && *((_DWORD*)v32+26)
  sub_986600(a3, "BOARDINGOBJDESTFLAG", v27);   // (v32[632] & 0x10) && *((_DWORD*)v32+28)
  sub_986600(a3, "BOARDINGOBJDESTPOW",  v28);   // (v32[632] & 0x20) && *((_DWORD*)v32+29)
```

This proves the engine tracks a per-ship **boarding objective bitmask at `ship+632`** with six
objectives (kill crew / kill captain / kill officers / kill scouts / destroy flag / destroy
powder). It is a *progress readout*, not the offer predicate.

`"Boarded Ship"` is a separate tiny class (ctor `sub_17592B0`, 0x17592B0, size 33) storing the
literal at `this+20` — an objective/marker type, not the trigger.

---

## 2. The boarding resolution routine (`sub_1235600`)

`0x1235600 sub_1235600 size=2449` — IDA itself flags it:

```c
// 0x1235600  sub_1235600  size=2449
// bad sp value at call has been detected, the output may be wrong!
int __usercall sub_1235600@<eax>(int a1@<ecx>, int a2@<ebp>, int a3@<edi>, int a4@<esi>)
```

The object under test is `v5 = *(a1 + 12)`. Verified structure:

```c
  v5 = *(_DWORD *)(a1 + 12);
  v68 = *(_DWORD *)(v5 + 164);
  v79 = *(_DWORD **)(v68 + 92);
  v6 = (void *)sub_6F5F70(v68);
  if ( v6 )
    sub_A014A0(v6, dword_2AC0C3C, 0);
  if ( *(_DWORD *)(v5 + 324) )
  {
    *(_DWORD *)(a1 + 16) = 5;                      // outcome/result slot := 5
    ...
    *(_DWORD *)(v82 + 52) = 21;                    // cinematic/action id 21
    sub_15448C0(0, 1);
  }
```

Then the **only** place in the entire binary where `"No Boarding"` is produced:

```c
  *(_BYTE *)(v5 + 1344) = 0;
  if ( !*(_BYTE *)(v5 + 920) )
  {
    v10 = *(_DWORD **)(v5 + 1488);
    *(_BYTE *)(v5 + 924) = 0;
    v83 = ((int)v10[2] >> 31) & *v10;
    v11 = (unsigned __int16 *)sub_105B470(*(int ***)(v5 + 1392));
    if ( v83 )
    {
      if ( (unsigned __int16 *)v83 == v11 )
      {
        v81 = (*(int *)(*(_DWORD *)(*(_DWORD *)(v5 + 96) + 128) + 8) >> 31) & **(_DWORD **)(*(_DWORD *)(v5 + 96) + 128);
        v80 = v81 ? sub_1906210(*(_DWORD *)(dword_4DE6D48 + 928)) : 1;
        sub_413460(*(_DWORD **)(v5 + 164), &v73);          // vec3 payload
        if ( ((1 << (*((_WORD *)off_28EA4C0 + 33) & 0x1F))
            & *(_DWORD *)(*(_DWORD *)(v5 + 64) + 4 * (*((unsigned __int16 *)off_28EA4C0 + 33) >> 5))) == 0 )
        {
          v82 = 0;
          sub_407A00((char **)&v82, "No Boarding");
          ...
          v78 = *(__m128 **)(*(_DWORD *)(v5 + 1392) + 460);
          ...
          v82 = v78 == (__m128 *)2;
          v14 = *(_DWORD *)(v5 + 1480) == 4;
          ...
          v77 = v16 == 2;
          v17 = sub_121F3E0((_DWORD *)v5);
          sub_107EC20((char *)v85, SHIDWORD(v76), v17, v77, (__int64 *)v78, (char)v79, v80, v81, v82, (char **)v83);
```

Reading strictly from the quoted code:

* The gate that produces `"No Boarding"` is a **bit test in a global mask**:
  `(1 << (off_28EA4C0[33] & 0x1F))` against the bitset at `*(v5 + 64)`. Cleared bit ⇒
  `"No Boarding"`. That is a **gameplay-action enable mask**, not a hull or distance compare.
* The offer payload passed to `sub_107EC20` is built from:
  * `(*(*(v5 + 164) + 156) >> 9) & 0x3F` — a 6-bit field of the ship's naval component,
  * `sub_121F3E0(v5)` — a per-ship callback value,
  * `v77 = (flagValue == 2)`,
  * `v73` — a 3-float vector from `sub_413460(*(v5+164), &v73)`,
  * `v5 + 1480 == 4`,
  * `v80`, `v81` (derived from `*(*(v5+96)+128)`, i.e. player/context state),
  * `(*(*(v5 + 1392) + 460) == 2)`.
* The `== 2` / `== 4` comparisons are enum-state tests against per-object fields, i.e. **state
  machine values**, not thresholds.

No float comparison, no hull read (`GcLShip+0xD0`/`+0xB4`), and no distance/position compare
appears anywhere in this routine. Boarding is decided upstream and merely *reported* here.

---

## 3. Verdict

**Event-driven / state-machine (case b+c). Not forceable by writing hull or distance.**

Justification limited to quoted code above:

1. The only boarding *offer/failure* site found in the corpus (`sub_1235600`) reads two
   state enums (`field+460 == 2`, `field+1480 == 4`), a global gameplay-action bitmask
   (`*(v5+64)` indexed by `off_28EA4C0[33]`), and a 6-bit naval progress field — then hands a
   pre-built payload to `sub_107EC20`. It performs **no** threshold arithmetic of its own.
2. The prompt is therefore a *consequence* of engine-side state (ship boarding objective /
   naval component state), produced inside the same routine that also emits the boarding
   cinematic (`*(v5+324)` ⇒ `*(a1+16)=5`, action id 21). That is a state machine that must be
   entered through its own transition, not a polled condition.
3. Nothing found lets an external writer "satisfy" a comparison, because no such comparison
   was located.

**Forceable? No — not by a hull/distance write.** What blocks it: the gate is an internal
gameplay-action mask bit plus per-object enum state consumed inside a 2449-byte routine that
IDA itself flags as mis-decompiled (`bad sp value at call`), so the exact field mapping cannot be
trusted for writes without IDA-level confirmation.

## 4. Synchronisation

**Coarse state sync only; the visual result is not reproducible from a few numbers.**

Minimal data a peer would need, all of which is already per-ship:

| field | evidence |
|---|---|
| ship entity id / networked object id | target of the boarding |
| outcome slot `*(a1+16)` (observed `5`) | `*(_DWORD *)(a1 + 16) = 5;` |
| action/cinematic id `*(v82+52)` (observed `21`) | `*(_DWORD *)(v82 + 52) = 21;` |
| naval progress field `(*(v5+164)+156 >> 9) & 0x3F` | payload arg to `sub_107EC20` |
| boarding objective bitmask `ship+632` (6 bits) | `BOARDINGOBJ*` block in `sub_1070CA0` |
| phase enum `*(*(v5+1392)+460)` and `*(v5+1480)` | `== 2` / `== 4` tests |
| boarding-objective vec3 (`sub_413460`) | payload arg |

A peer told "ship X is boarding, phase N, objectives M" can render the marker and the objective
strings (both are literal-driven: `"Boarded Ship"`, `BOARDINGOBJ*`), but the cinematic itself is
driven locally by `*(v5+324)` and action id 21, so the *animation* is not synchronised by data
alone.

---

## UNPROVEN

* The **exact** predicate (which field, which comparison, which thresholds) that makes the HUD
  prompt appear. Not found as a self-contained comparison; `sub_1235600` is a reporter, and its
  caller could not be located because the index is incomplete:
  `functions.file_id` is **NULL for all rows** and `edges.src_id`/`dst_id` are **NULL**, so
  `gamedb graph` and callers-by-join return empty for every symbol (verified against
  `functions` sample rows and `pragma table_info(edges)`). No `rg.exe` on PATH either.
* Whether `NavalBoardingSettings` (class id 3722276019, size 0x890) actually holds the hull
  fraction / distance thresholds. Only its name accessor is present; **no property strings
  exist in the tree**, so its layout is unverified.
* The identity of `v5` (which component owns `+324`, `+920`, `+1344`, `+1392`, `+1480`, `+1488`,
  `+2184`, `+2386`). Not established.
* The meaning of `off_28EA4C0[33]` (the mask bit index) and of bitset `*(v5+64)`.
* The semantics of `sub_107EC20` (prompt builder vs. telemetry) — its body was not read.
* Whether the two enum constants (`2`, `4`) correspond to "surrendered"/"derelict"/"grappled".
  **Do not** assume; no evidence.
* Live behaviour: no probe was run, so the claim "prompt appears when badly damaged and close"
  remains an observation from play, unverified in code.

### To close this properly
1. Open `AC4BFSP.exe.i64` in IDA, `xrefs_to(0x1235600)` to get the caller, decompile that, and
   read `sub_107EC20` (`xrefs_to` on it likewise).
2. In IDA, resolve `off_28EA4C0` and the `GcLShip`-side object at `v5` by RTTI.
3. Dump the `NavalBoardingSettings` (0x3722276019) vtable/property table from the class registry
   (the size-0x890 descriptor) — that is where the hull fraction and max board distance will be,
   if they exist.
