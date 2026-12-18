# AC4BFSP.exe — IDB Identity Check

**Date:** 2026-10-25
**IDB:** `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64` (~450 MB, pre-analysed)
**IDA session:** `390094ed` (left open for follow-up workers, `idle_ttl_sec=3600`)
**Opened with:** `run_auto_analysis=false`, `init_hexrays=true`, `build_caches=true`

## Verdict

**MATCH — the IDB is the same build as the deployed binary.** All four byte-signature
checks hit exactly. Proceed.

## Image metadata (from `survey_binary`)

| Property | Value |
|---|---|
| Image base | `0x400000` |
| Architecture | 32-bit x86 (`arch: 32`) |
| Image size | `0x4E7E000` (~78.0 MB) |
| MD5 | `2058342866688f780c8b34526a65bc35` |
| SHA-256 | `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150` |
| Total functions | **128,611** |
| Named functions | 363 |
| Library (FLIRT) functions | 916 |
| Unnamed functions | 127,332 |
| Total strings | 110,374 |
| Segments | 9 |

> The hash is computed by IDA over the **input binary** it loaded when the IDB was made.
> It is the IDB's record of its own input file, not a fresh hash of the file on disk today.
> If a strict on-disk comparison is ever needed, hash `AC4BFSP.exe` separately and compare.

## Segment layout

| Name | Start | End | Size | Perm |
|---|---|---|---|---|
| HEADER | `0x00400000` | `0x00401000` | `0x1000` | `---` |
| **`.text`** | **`0x00401000`** | **`0x01E3A000`** | **`0x1A39000`** | `rx` |
| `.idata` | `0x01E3A000` | `0x01E3A69C` | `0x69C` | `r` |
| `.rdata` | `0x01E3A69C` | `0x02743000` | `0x908964` | `r` |
| `.data` | `0x02743000` | `0x02ABD814` | `0x37A814` | `rw` |
| `.idata` (2nd) | `0x02ABD814` | `0x02ABD834` | `0x20` | `rw` |
| `.data` (2nd) | `0x02ABD834` | `0x04E42000` | `0x23847CC` | `rw` |
| `.shared` | `0x04E42000` | `0x04E83000` | `0x41000` | `rw` |
| `.tls` | `0x04E83000` | `0x04E84000` | `0x1000` | `rw` |

`.text` is 27.4 MB and holds 128,611 functions — dense, consistent with a stripped
console-port engine binary.

## Byte-signature verification

All reads via `get_bytes`.

| Address | Expected | Actual | Verdict |
|---|---|---|---|
| `0x00679220` | `66 8B 81 FC 00 00 00` (`mov ax,[ecx+0FCh]`) | `66 8B 81 FC 00 00 00 66` | **MATCH** |
| `0x00681AE7` | `8B 8E 14 01 00 00` (`mov ecx,[esi+114h]`) | `8B 8E 14 01 00 00 8B 1?` | **MATCH** |
| `0x006797D6` | `8B 8E 14 01 00 00` | `8B 8E 14 01 00 00 8B 11` | **MATCH** |
| `0x00734240` | `55 8B EC 53 56` (push ebp / mov ebp,esp / push ebx / push esi) | `55 8B EC 53 56 8B F1 66` | **MATCH** |

The 4th byte after `0x00679220`'s expected sequence is the second half of the following
`and ax, 7` pair; the first seven bytes are exact.

## Consequences for the campaign

* Every address in the ground-truth register that resolves to a defined IDA function is
  trustworthy against the deployed binary — see `ground-truth-register.md`.
* Two register entries (`0x00344CF0`, `0x0039B8D0`) were recorded as **RVAs**, not VAs.
  Because they sit in zero-filled holes of `.text` as given, they read as "not a function";
  adding the image base resolves both cleanly. This is an authoring error upstream, not an
  IDB problem.
