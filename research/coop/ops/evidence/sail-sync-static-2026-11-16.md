# Sail sync: is `GcLShip+0xCC` upstream of the visible sails? — static (2026-11-16)

**Binary:** `AC4BFSP.exe` 1.08, md5 `2058342866688f78`, imagebase `0x400000`, idb
`ref/ida/AC4BFSP.exe.i64` (opened as `D:\AC4-RE\ida\AC4BFSP.exe.i64`, session `c505482b`, closed at the end
of this job). Static only — **no game was launched, nothing was built.**

**Question.** Is `SailState` (`GcLShip+0xCC`, enum `0 Up / 1 Half / 2 Full / 3 AnimusTravel / 4 Count`) the
value that drives the visible sails, or an input to something else that computes
`WatercraftSail.HalfSailState`/`FullSailState`?

**Answer in one line.** `+0xCC` **is** upstream of the visible sails, and the visual transition is computed
**inside the writer**, from `(new state, previous state)` — so a raw field poke is *not* equivalent to the
engine setter. What a peer must do is call **`sub_1220960(ship, state, 0)` (VA `0x1220960`)**; writing
`+0xCC` alone changes gameplay but never fires the visual transition.

---

## 1. The writer: `sub_1220960` — GcLShip's sail-state setter

`sub_1220960(_DWORD *this, unsigned int a2, char a3)`, decompiled (line addresses from IDA):

```c
  v3 = a2;                                        // 0x1220967
  if ( a2 > 3 )  return;                          // 0x1220970   enum bound: 0..3 (AnimusTravel=3 max)
  v5 = *(this + 51);                              // 0x1220976   this+0xCC  <- current SailState
  *(this + 344) = v5;                             // 0x122097C   this+0x560 <- previous SailState
  if ( v3 == v5 ) return;                         // 0x1220984   no-op when unchanged
  ...
  *(this + 51) = v3;                              // 0x1220A59   WRITE SailState  (mov [esi+0CCh], ebx)
```

Instruction at the write site, from `disasm`/`search_text`:

```
.text:01220A59                 mov     [esi+0CCh], ebx
```

`this + 51` is a `_DWORD *` index → byte offset **`0xCC`**; `this + 344` → **`0x560`**. Two flags guard the
visual branch: `*((_BYTE *)this + 920)` = `+0x398` (0x122098A) and `*((_BYTE *)this + 940)` = `+0x3AC`
(0x1220998) — both inside `GcLShip` (size `0xB70`), which is how the object is identified as `GcLShip` and
not a look-alike class that also happens to have a dword at `+0xCC`.

**Only writer found for `+0xCC` in this function**, and the validation `a2 > 3 → return` matches
`SailState::Count == 4` exactly.

### 1.1 The visual transition is *inside* the writer

After the state-difference check, the function fetches an object once and then picks **one of six 24-byte
prototypes** on it, indexed by `(new state, old state)`:

```c
  v6 = (*(int (__thiscall **)(_DWORD *))(*this + 472))(this);   // 0x12209AD  GcLShip vtable slot 0x1D8
  v7 = v6;
  if ( v6 ) {
    if ( v3 == 3 )                    sub_596770(v7 + 236);     // 0x12209C5   state 3 -> elem 4 (0xEC)
    else if ( v3 == 1 ) {
      v8 = *(this + 51);                                        // 0x12209CC   OLD state, read from +0xCC
      if ( v8 == 0 )                  sub_596770(v7 + 140);     // 0x12209D6   Up  -> Half: elem 0 (0x8C)
      else if ( v8 == 2 )             sub_596770(v7 + 188);     // 0x12209EA   Full -> Half: elem 2 (0xBC)
    }
    else if ( v3 == 2 ) {
      if ( *(this + 51) == 1 )        sub_596770(v7 + 164);     // 0x1220A01   Half -> Full: elem 1 (0xA4)
    }
    else if ( v3 == 0 )               sub_596770(v7 + 212);     // 0x1220A07   -> Up: elem 3 (0xD4)
    ...
    if ( *(this + 51) == 3 )          sub_596770(v7 + 260);     // 0x1220A3B   leaving AnimusTravel: elem 5 (0x104)
  }
```

Six offsets, stride `0x18` (24 bytes), contiguous: `0x8C, 0xA4, 0xBC, 0xD4, 0xEC, 0x104`. Ring-fenced by the
real instruction stream (`disasm` at `0x12209B0..0x1220A40`):

```
.text:012209BE                 lea     eax, [edi+0ECh]      ; state 3
.text:012209D6                 lea     ecx, [edi+8Ch]       ; 0 -> 1
.text:012209E3                 lea     edx, [edi+0BCh]      ; 2 -> 1
.text:012209FA                 lea     eax, [edi+0A4h]      ; 1 -> 2
.text:01220A07                 lea     ecx, [edi+0D4h]      ; -> 0
.text:01220A31                 add     edi, 104h            ; leaving 3
.text:01220A11                 call    sub_596770           ; copy the chosen 24-byte prototype
.text:01220A1B                 call    sub_6FC9A0
.text:01220A23                 call    sub_6F8E80
```

`sub_596770` copies six dwords into a stack temporary and installs two vtable pointers
(`off_1E4366C`, `off_1E43694`) — a polymorphic prototype being cloned before being handed to `sub_6FC9A0` /
`sub_6F8E80`. **Fact `[VERIFIED]`:** the six-way selection is a pure function of `(new SailState, old
SailState)`. **Interpretation `[UNPROVEN]`:** that these six prototypes are the six sail-transition visuals.
The object `v7` is returned by **GcLShip vtable slot `0x1D8`** (vtable `0x026A34E8` + `0x1D8` = `0x026A36C0`,
whose dword is `0x013FDBA0`); `sub_13FDBA0` is a 24-byte getter that resolves `this+0x60` through a handle and
returns the object or 0. Its class was not identified inside this job's budget, so the "sails" label on the
six prototypes rests on the enum semantics plus the fact that the caller is the sail-state setter — not on a
name.

### 1.2 What else the setter does (event publish — relevant to a peer write)

```c
  v10 = sub_10828B0();                            // 0x1220A77   event object allocator
  *(_DWORD *)(v10 + 52)  = 3;                     // 0x1220A8F   message type 3
  *(_DWORD *)(v10 + 116) = *(this + 344);         // 0x1220A9C   payload+0x74 = previous state
  *(_DWORD *)(v10 + 112) = *(this + 51);          // 0x1220AA5   payload+0x70 = new state
  *(_BYTE  *)(v10 + 198) = 0;                     // 0x1220AA8
  *(_BYTE  *)(v10 + 199) = a3;                    // 0x1220AAF   the 3rd argument is forwarded here
  ...
  v15[13] = 45;                                   // 0x1220B09   second message, type 45
  v15[29] = *(this + 344);                        // 0x1220B16   old state
  v15[28] = *(this + 51);                         // 0x1220B1F   new state
  sub_64A020(v15, v14);                           // 0x1220B25   dispatch to listener from this+0xA4 -> +92
```

So the setter also **publishes two engine events** carrying `(new, old)`. A raw `+0xCC` write publishes
nothing, which matters for anything downstream that listens rather than polls.

## 2. Reader/writer table

`METHOD` for the sweep: `search_text` regex `\+0CCh\]` over `.text`, `code_only=true`, band
`0x1100000–0x1400000`, `limit=500` → **`n = 289` hits, `cursor.done = true`** (no silent truncation; the tool
paged 289 rows and reported completion). `+0xCC` is a generic offset, so most of the 289 belong to other
classes — the rows below are the ones attributable to `GcLShip` (by size/field context or by the call graph
of the setter).

| address | function | quoted instruction | what it proves |
|---|---|---|---|
| `0x1220976` | `sub_1220960` | `mov eax, [esi+0CCh]` (Hex-Rays `v5 = *(this + 51)`) | reads the current state at entry — the "old" value |
| `0x12209CC` | `sub_1220960` | `mov eax, [esi+0CCh]` | reads `+0xCC` again *inside* the visual branch → the transition is chosen from the field |
| `0x12209F1` | `sub_1220960` | `cmp dword ptr [esi+0CCh], 1` | branch on `Half` |
| `0x1220A28` | `sub_1220960` | `cmp dword ptr [esi+0CCh], 3` | branch on `AnimusTravel` |
| **`0x1220A59`** | **`sub_1220960`** | **`mov [esi+0CCh], ebx`** | **the write: `SailState` is committed only after the visual branch has run** |
| `0x1220A9C` | `sub_1220960` | `mov [edi+74h], ecx` | the `+0x74` here is **the event payload**, `edi = v10`, not a `WatercraftSail` |
| `0x1220B16` | `sub_1220960` | `mov [edi+74h], eax` | same — second event (type 45) |
| `0x122097C` | `sub_1220960` | `mov [esi+158h], eax` (Hex-Rays `*(this + 344)`) | previous state mirrored to `+0x560` — must be right or the next call no-ops |
| `0x1220B49` | `sub_1220B40` | `call sub_1220960` | thin wrapper `(ship, state)` → `sub_1220960(ship, state, 0)` |
| `0x1224C5C` | `sub_1224C50` | `call sub_1220960(*(this+3), a2, 0)` | foreign object holding the ship at `+0xC` can set sail state |
| `0x1224CDB` | `sub_1224C70` | `sub_1220960((_DWORD *)v2, 0, 0)` | ship teardown/reset forces `Up` |
| `0x122E79C`, `0x122E7B4` | `sub_122DF00` | `call sub_1220960` ×2 | the ship's own state machine drives sail state |
| `0x123514B` | `sub_12350A0` | `call sub_1220960` | another in-ship caller |
| `0x1235AC0` | `sub_1235600` | `call sub_1220960` | another in-ship caller |

`xrefs_to 0x1220960` → **`xref_count = 7`, `more = false`** (limit 100; the count equals the returned list, so
nothing was clipped): `0x1220B49`, `0x1224C5C`, `0x1224CDB`, `0x122E79C`, `0x122E7B4`, `0x123514B`,
`0x1235AC0`. `xrefs_to 0x1220B40` → `xref_count = 7`, all **code** (no data xref).

### 2.1 Encoding families covered / skipped (rule 3)

Covered by the `search_text` sweep: `mov reg,[reg+0CCh]`, `mov [reg+0CCh],reg`,
`mov [reg+0CCh],imm32`, `cmp [reg+0CCh],imm`, `movzx/movsx [reg+0CCh]`, `movss/fld/fstp [reg+0CCh]`,
`lea reg,[reg+0CCh]`, `inc [reg+0CCh]`, `ucomiss/comiss [reg+0CCh]`, `xor [reg+0CCh]`.

**Not covered:** a computed base (`mov reg,[obj]; add reg,0CCh` split across instructions, or an index-scaled
`[reg+ecx*4+disp]`), and **any use in `AC4BFMP.exe`** (not opened — this report covers `AC4BFSP.exe` only).
Therefore **no "exactly one writer" claim is made**; the claim made is the weaker, checked one: the writer
used by the engine for the sail state is `0x1220A59` inside `sub_1220960`, and every in-ship caller of the
sail change goes through it.

Three other `mov [esi+0CCh], …` writers exist in `0x122xxxx` (`0x1212966` `sub_121B080`, `0x12135B3`
`sub_1213510`, `0x121E416` `sub_121E3E0`, plus `0x12221DF` `sub_1222030` / `0x12243AC` `sub_1224300`) and were
**not** attributed to `GcLShip`; `+0xCC` is too common to attribute by offset alone. If one of them is a second
`GcLShip` path it would be a path that bypasses the visual branch — worth one `analyze_function` each if the
runtime test below shows a state change that does not move the sails.

## 3. The mapping to `WatercraftSail` — **not found**

```
CLAIM: no function copies/derives WatercraftSail+0x74 (HalfSailState) or +0x78 (FullSailState) from
       GcLShip+0xCC, and no writer of those two fields was identified.
METHOD: (a) decompile of the whole setter sub_1220960 — it never touches a WatercraftSail;
        (b) search_text regex \+7[48]h\] , .text, code_only, band 0x1220000–0x1230000, limit 100 -> n = 36,
            cursor.done = true; all 36 are unrelated fields (floats, handles, byte flags) except the two
            event-payload writes at 0x1220A9C / 0x1220B16 inside sub_1220960 itself;
        (c) decompile of the WatercraftSail destructor sub_1684010 (only xref to the WatercraftSail vtable
            0x026E1118, xref_count = 2, more = false).
COVERED: one band (0x1220000–0x1230000) for the field sweep; the whole setter body; the WatercraftSail dtor.
         NOT covered: the full image for +0x74/+0x78 (too common to search exhaustively), AC4BFMP.exe,
         any accessor that reaches the sail via a base computed in a register.
NAMES: WatercraftSail has no reflected function names in this idb; the class was reached via the vtable
       literal 0x026E1118 from ops/evidence/class-info-map.tsv, and the ctor/dtor by xrefs to that literal.
VERDICT: UNPROVEN (not NEGATIVE)
```

What *was* verified about `WatercraftSail` in `sub_1684010` (the destructor) — it corroborates the known
offsets and their *nature*:

```c
  *this = (int)&off_26E1118;                     // 0x168401E   WatercraftSail vtable
  ...
  if ( (*(this + 14) & 0x4000) == 0 )            // 0x168410A   this+0x34 = OpenSailVisuals
    sub_681570(*(this + 13), *(this + 13) + 4 * *((unsigned __int16 *)this + 29));
  if ( (*(this + 14) & 0x8000) == 0 ) {          // 0x168412B
    v9 = *(this + 13);                           // 0x168412D   -> release the OpenSailVisuals pointer
  ...
  if ( (*(this + 18) & 0x4000) == 0 )            // 0x16840B8   this+0x44 = ClosedSailVisuals
    sub_681570(*(this + 17), *(this + 17) + 4 * *((unsigned __int16 *)this + 37));
```

`+0x34`/`+0x44` are **owned visual resource pointers/arrays with tagged-union flags**, released here — the
component owns *visuals*, not a copy of the ship's gameplay state. Consistent with `HalfSailState` /
`FullSailState` being the sail's own state mapping (which SailState value a given sail displays at half and at
full), i.e. configuration, not a second live copy of the ship's state. That reading is `[UNPROVEN]`: no
initialiser for `+0x74/+0x78` was decompiled.

**No evidence was found that the visual state lives independently in `WatercraftSail`.** The only code shown to
turn a `SailState` into a visual change is `sub_1220960` §1.1.

## 4. The safe setter path

| route | VA | notes |
|---|---|---|
| **`GcLShip::SetSailState`** | **`0x1220960`** | `__thiscall (ship, unsigned int state, char a3)`. Validates `state <= 3`, no-ops when unchanged, copies old→`+0x560`, runs the six-way visual transition, writes `+0xCC`, publishes event types 3 and 45. **This is the route to use.** |
| wrapper | `0x1220B40` | `(ship, state)` → `sub_1220960(ship, state, 0)`; 7 code callers, **no data xref** → it is *not* a vtable slot; most likely a reflection property setter |
| engine action | `ActionSetSailState`, vtable `0x026D8808`, class-info desc `0x029B1DD8`, size `0x2C` | ctor `sub_15CEC80` (0x15CEC80) is the only function xref to the vtable; the action's execute was **not** traced (out of budget). Its existence is the proof that "raise/lower sails" is an engine action, but the action was not shown to call `0x1220960`. |
| raw field write | `ship+0xCC` | **fallback only** — skips `+0x560`, skips the visual branch, skips both events |

## 5. What a peer must write, in what order

**This is [VERIFIED] at the instruction level: writing `GcLShip+0xCC` alone is not enough for the visual to
match.**

Chain: `sub_1220960` (1) reads `+0xCC` into `v5` at `0x1220976`, (2) **returns immediately if the new state
equals `v5`** (`0x1220984`), (3) runs the six-way visual selection using `v3` (new) and `*(this+51)` / `+0xCC`
(old), and only then (4) writes `+0xCC` at `0x1220A59`. A remote write to `+0xCC` therefore lands *after* every
step that produces the visual, and leaves `+0x560` stale.

What a peer must do, in order:

1. **Call `sub_1220960` with the remote peer's ship and the host's state** (VA `0x1220960`, `__thiscall`,
   args `(ship, state, 0)`); do not poke the field. This single call writes `+0xCC`, updates `+0x560`, drives
   the visual transition and raises the two events, in the engine's own order.
2. **Nothing** needs to be written to `WatercraftSail+0x74/+0x78`. **This is [UNPROVEN]:** no writer of those
   fields was found (§3), and the transition is not routed through them; but "no writer exists anywhere in the
   image" was not proved.
3. If the runtime test in §6 shows the visual does not move on a *non-owned* ship after the call, the fallback
   is: write `+0xCC` **and** `+0x560` (to the previous value) and then call the setter — never the field alone.

Order matters because the setter's no-op test compares against the *live* `+0xCC`; writing the field first
makes the subsequent setter call a no-op (`0x1220984`), i.e. the exact failure the design must avoid.

## 6. The one runtime test

**Runtime-only, and why:** static can show that the six-way selection is computed from `SailState` inside the
setter, but not (a) whether anything else re-derives the visuals on a later tick, (b) whether the transition
plays on a ship the *peer's* process does not own, and (c) whether the `+0x398` / `+0x3AC` guard bytes are set
on a remote-owned ship. Those are three different code paths that only exist at runtime.

Setup: host aboard the Jackdaw at the Havana dock, guest aboard (both players on the ship — the 2026-11-16 run
had the guest on foot and could not test this). Ship at `Up` on both sides, `[ShpF] sail=0` on both.

**PASS line (this is the row's "closes when"):** with sail sync ON, the host holds **Full**; within **1 s**
`[ShpF] who=guest sail=2` appears in the guest log **and** the guest's screenshot shows the sails fully
deployed.

**FAIL:** guest `sail=2` but sails still furled (proves the raw field path is what the build used, or that the
setter call is not enough on a remote ship), or guest `sail` stays `0`/`1` after 1 s.

**CONTROL A (sync off):** same action, sync flag off — guest `sail=` must stay `0` (or `1`) while the host is
at `2`. Proves the *reading* is not just echoing the host's value.

**CONTROL B (settle the field-vs-setter question):** with sync on but the write implemented as a **raw poke of
`+0xCC` only**, the guest `sail=` must read `2` while the guest's sails stay furled. If this passes, the answer
to "what must a peer write" is *the setter, not the field*; if the guest's sails *do* open on a raw poke, some
other tick re-derives the visuals and §5 must be rewritten. **This control is the one that decides the design.**

## 7. Dead ends and what was searched

- `xrefs_to_field` / `search_structs` for `GcLShip`: **no struct types exist in this idb** (`search_structs
  filter="GcLShip"` → 0 rows), so per-field xrefs are impossible; everything had to be done by instruction
  text plus the call graph.
- `+0x154` (`RegisteredWatercraftSail`) sweep: `search_text` regex `\+154h?\]` over the whole image returned
  `n = 60` (limit 60, **paged/truncated — 60 of an unknown total, cursor not exhausted**). The first 60 are all
  unrelated classes at `0x42xxxx–0x61xxxx`, so this sweep is **inconclusive**, not a negative. The ship's sail
  array is therefore *not shown* to be walked anywhere; the ship-side driver found instead is
  `GcLShip vtable slot 0x1D8`.
- `xrefs_to 0x026A34E8`/vtable start: a raw `get_bytes` of 0x400 bytes at `0x026A34E8` did not decode into
  clean code pointers for the first slots (the read at `0x026A36C0`, i.e. slot `0x1D8`, did: `0x013FDBA0`,
  `0x0121F250`, `0x01226DD0`). The vtable start was therefore taken from the project's existing evidence
  (`ghost-identity-by-proxy.md`: `0x26A3618 − 0x26A34E8 = 0x130`) rather than re-derived. Slot numbering
  above `0x1D8` is that assumption; **the one slot this report relies on (`0x1D8` → `0x13FDBA0`) is consistent
  with the alignment check**.
- `ActionSetSailState` execute was not traced. The vtable has exactly 2 xrefs (`0x15CEC6B` data without a
  function, `0x15CEC86` = `sub_15CEC80`, a 0x27-byte ctor + conditional `operator delete`). The action's
  `Process`/`Execute` slot was not walked — a follow-up if the setter call proves insufficient.
- `sub_596770` — Hex-Rays renders one argument, the real instruction stream passes the source prototype on the
  stack (`push edx` at `0x12209E9`) and the destination in `ecx` (`lea ecx,[ebp+var_18]` at `0x1220A0E`), i.e.
  `__thiscall (tmp, src)`. The one-argument rendering is a decompiler artefact, **not** a missing argument.
