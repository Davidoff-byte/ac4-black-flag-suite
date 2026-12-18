# UNVERIFIED disposition - 2026-11-17

Sweep of every `UNVERIFIED` row in `ops/evidence/guard-ai/`. Rule 6 requires METHOD / COVERED / NAMES for every negative,
so each row here is **classified**, not merely restated. Three tags only:

- **RESOLVED-STATIC** - settled from the idb today, with the receipt that settles it.
- **LIVE-PENDING** - a **puppet value**. Not answerable statically by construction (the code is the same for both sides; only
  the value differs). The exact read that settles it is given, and the row is now a probe task rather than an ambiguity.
- **CODE-UNVERIFIED** - a code question still open. Names what to read and why it was not read.

Rows whose wording was already `code VERIFIED; value UNVERIFIED` keep the code half and only the value half is downgraded to
LIVE-PENDING.

---

## Resolved today (4)

| file:line | was | why it is settled |
|---|---|---|
| `fightmanager.md:55` | `+0x44` "compared with the candidate ENTITY - Team* unsupported" | `sub_1614EE0` @0x01614FF7-0x0161501C compares `*(v11+0x44) != v9` with `*(v9+0x40) != v11`; `+0x40` is a record pointer, so both sides are **records**. `+0x44` is the record that currently targets this record (mutual-target suppression). |
| `fightmanager.md:60` | `+0x91` receiver "inferred; ecx not read from disasm" | Every one of the 9 call sites loads ecx from `*(fighter+0x40)` before the call (`mov ecx,[esi+40h]` @0x0156CBEE; `mov ecx,edi` with `edi = [esi+40h]` @0x015FD35D). Receiver is the **target record**, and the faction-7 test is applied to that same register. |
| `fightmanager.md:64` | `+0x180` "re-evaluate byte" | Refined to a **0/1 flag**: 17/17 setter callers pass `1`, and both read sites are `cmp byte ptr [reg+180h], 0`. `sub_156CB00` writes `[esi+180h] = (edi == 0)`. Every store is guarded by `[rec+0x18] != 7`. |
| `fightmanager.md:53` | `+0x2C` "only writer UNPROVEN, families covered: mov only" | Re-swept with **both** families and per-hit disassembly: 105 real `[reg+2Ch]` writers in 0x1500000-0x1650000; the four strongest candidates that also touch `+0x4C` were read and are all other classes. Claim narrowed and the method gap closed (still UNPROVEN over unidentified bases, now with coverage stated). |

Also new and load-bearing for several rows below: the fiction of "`rec+0x98` is the round" is retired - the **record's** `+0x98`
is the **engaged-attacker count** (ctor zeroes it @0x0156171B; `sub_1561D40` adjusts it), while `ai+0x98` is the round pointer.
Offset collision.

## LIVE-PENDING - one read each (the bulk of the file)

All of these are the same shape: the code path is verified, only the puppet's value is unknown. One probe pass with
`PuppetListener=1` answers the set marked **(same read)** together.

| file:line | read needed |
|---|---|
| `combat-nav.md:172` (C1) | `u16 [[[P+0xE8]+0x94]+0xA]` **(same read)** |
| `combat-nav.md:173` (C2) | `[[P+0xE8]+0x1C]` **(same read)** |
| `combat-nav.md:174` (C3) | `[sub_5220D0(P)+0x24]` and comp-29 vt+16/vt+20 **(same read)** |
| `combat-nav.md:176` (C5) | `[sub_133FAA0(P)]`, `[sub_5220D0(P)+0x2A4]` **(same read)** |
| `combat-nav.md:178` (C7) | `sub_52C2E0(sub_5220D0(P)+0x24, 1)` result **(same read)** |
| `combat-nav.md:188`, `:205`, `:208` | same two values as C1/C2; component identity = `sub_5220D0(P)` **(same read)** |
| `combat-nav.md:244`, `:263`, `:276`, `:309`, `:319`, `:323`, `:325` | `svc+0x28`, `svc+0x7C`, `svc+0x80`, `svc+0xC`, `svc+0x20`, `svc+0x84` on the puppet's service |
| `decision-tree.md:60`, `:91` | the +0x9C class and C17 state of the puppet while it stands |
| `dwarf-enums.md:15`, `:19` | the puppet's C17 context id / order at the moment a guard is adjacent |
| `fightmanager.md:238`, `:242`, `:245`, `:249`, `:253`, `:256`, `:262`, `:284`, `:287` | puppet `C17 vt+428`, `+0x9C`, `+0x370` holders, `+0x3D4`, `+0x8C8`/`+0x304` linkage, and (new) `+0x5C -> +0x8DC` controller |
| `perception.md:189` (D4), `:197` (D12), `:240`, `:245`, `:249`, `:251`, `:258`, `:273` | `ai+0x8C`, `ai+0x98`, `T+0x9C & 7`, and the CLConflict slots `+0x68/+0x78/+0x7C` |
| `statechart.md:205`, `:207`, `:210`, `:233` | info `+0x70`, target `+0xC8`, target Human vt+0x48, and the state-instance vtable |

## CODE-UNVERIFIED - what to read next, in order

| file:line | open code question | next read |
|---|---|---|
| `fightmanager.md:26` | `fm+0x40` is an embedded object whose vt+48 runs every tick | `sub_1626AB0` call site + that vtable; body of vt+48 |
| `fightmanager.md:100` | effect of `fm+0x318/+0x319` (set by `sub_15DB170`) | xrefs of `+0x318` readers |
| `fightmanager.md:102` | `sub_1622B40` crowd timers + 5 fight-list helpers, bodies unread | decompile the 5 helpers |
| `fightmanager.md:117` | `sub_16186F0` per-entry delayed events | decompile |
| `fightmanager.md:119` | `sub_160A370` reaction condition | decompile |
| `fightmanager.md:271`, `:274` | FM vt 14/15/17 bodies; `%d`-formatting helpers' purpose | decompile `sub_1622450`, `sub_15F77E0`, `sub_15DF210` |
| `perception.md:152` | CLConflict `+0x68/+0x78/+0x7C` roles (slots proven by null-store, holders unknown) | writers of each slot then their readers |
| `statechart.md:84`, `:109`, `:123`, `:199` | slot 8/9 enter/exit pairing, child-region init, auto-activation, state label names | factory body; raw table at 0x030034F4 |
| `decision-tree.md:51` | `DoesPacingAllowNPCActions` world word | the named condition's reader |

## Rule this sweep adds

A row that says "puppet value UNVERIFIED" is not a static task. Reading it again costs a batch and changes nothing; only the
pair changes it. Keep such rows in the LIVE-PENDING table and re-read the **code** half only when the code half is what is
in doubt.
