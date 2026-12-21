# Reverse-engineering guide

## What we share, and what you make yourself

This repo has our **findings**: addresses, structure offsets, names, call chains, and how each one was checked. It does
not have game code, databases or assets. You make those from your own copy.

| Not included | How to get it |
|---|---|
| `AC4BFSP.exe`, `AC4BFMP.exe` | your own game folder. Copy them out before you open them in IDA. |
| IDA databases (`.i64`) | open the copied exe in IDA (x86, base `0x400000`) and let it analyse |
| Decompiled functions (about 236,000 files) | `tools/code-re/decompile/` on your database |
| The searchable index | `tools/code-re/index/` on your exports |
| Forge contents, scripts, textures | the forge tools below, on your own forges |
| The game's menu ActionScript | JPEXS FFDec on the SWF taken from your own forge |

Some notes had long decompiler listings. Those are replaced by a list of addresses to open in your own database. Short
fragments of a line or two remain where the argument depends on them.

## Where the findings are

| Topic | Place |
|---|---|
| **Engine map**: 18 modules, 972 claims, 844 verified in the binary | [SYNTHESIS](../research/code-re/reports/SYNTHESIS.md), one `S-*.md` per module, claims in `research/code-re/claims/*.tsv` |
| What is still unknown | [GAP-REGISTER](../research/code-re/reports/GAP-REGISTER.md) |
| **Names for functions we use now** (35 rows, with confidence) | [TARGETED-NAMES](../living-caribbean/work/phase5/re/TARGETED-NAMES-2026-12-21.md) and its `.tsv` |
| Living Caribbean seams: sea hunters, boarding, contracts UI, HUD, LB | [`living-caribbean/work/phase5/re/`](../living-caribbean/work/phase5/re/), final verdicts in [NATIVE-RE-FINAL-VERDICTS](../living-caribbean/work/phase5/re/NATIVE-RE-FINAL-VERDICTS.md) |
| Co-op: spawning, AI, ships, combat, input | [`research/coop/`](../research/coop/), and `docs/v2/re/` in the co-op repo |
| Movement (from Assassin's Creed 2008, same engine family) | [`research/movement/`](../research/movement/) |
| Forge, terrain and mission formats | [FORMATS](../map-studio/docs/FORMATS.md), [CLAIMS](../map-studio/docs/CLAIMS.md) |
| Mission scripts (Domino) | [STATUS](../research/extraction/STATUS.md) |
| Combat, graphics, healing, rope, weapons, hot-swap | the notes in each folder |
| Public knowledge base and modder's guide | [ac4-black-flag-re](https://github.com/Davidoff-byte/ac4-black-flag-re), [assassins-creed-modding-kit](https://github.com/Davidoff-byte/assassins-creed-modding-kit) |

A larger automatic naming run over the whole executable is not finished. Its output is not included, and none of it has
been reviewed.

In the claim files, the `witness` column says where the proof is (`FILE=sp/0047F950.c|LINE=68`). The path is inside the
decompile tree you make yourself, and line numbers can shift with another IDA version. The address is what counts. The
quoted source line was removed.

## Make your own decompile tree

The pipeline was written for IDA 9.2 with Hex-Rays and `idalib`. The order is:

1. Copy the exe, open it in IDA, let the analysis finish and save. Work on copies of the `.i64` from here on.
2. `tools/code-re/ledger/export_idb_funcs.py`: list every function.
3. `tools/code-re/decompile/run_chunks_v2.py`: decompile in chunks (it can resume). Settings are in
   [BATCH-CONFIG-v2](../tools/code-re/decompile/BATCH-CONFIG-v2.md).
4. `tools/code-re/index/export_idb_index.py`, `merge_index_exports.py`, `build_index.py`: strings, xrefs, class info.
5. `tools/code-re/query/decomp_query.py --index-dir <yours>`: search it.

```powershell
py -3.14 tools\code-re\query\decomp_query.py --class ActionUnspawn --limit 10 --index-dir <yours>
```

Run each script with `--help` first. Their default folders are the owner's (`D:\AC4-RE\decomp\...`). **The pipeline has not
been rerun from this repo.** You do not need the whole tree for most work: opening single addresses in IDA is enough.

## Read forge data

- `map-studio`: `ac4map entries`, `entities`, `export`, `verify` and `diff` on a forge.
- `tools/domino-forge/`: catalogues the forges and reads script records.
- AnvilToolkit and AC4Tweaker are other people's tools for textures and models.

Write everything to a scratch folder. `.gitignore` blocks the usual file types, but it does not catch everything.

## How to write down a finding

Every fact needs an address or offset and one tag:

| Tag | Meaning |
|---|---|
| `VERIFIED-BINARY` | you read it in the bytes or disassembly |
| `VERIFIED-LIVE` | you saw it happen in the running game, with a log |
| `UNVERIFIED` | a lead or a guess |

"There is no X" needs three more things: **METHOD** (how you looked), **COVERED** (which binary, which forges, which
address range) and **NAMES** (what you searched for). Several "impossible" results here turned out to be false because
the search could not have found the answer. The full rules are in [RULES-RE](../research/coop/ops/RULES-RE.md), and the
mistakes behind them are in [LESSONS](../research/coop/ops/LESSONS.md).

Also remember:

- Say which executable you mean. `AC4BFSP.exe` and `AC4BFMP.exe` have different addresses.
- Say VA or RVA. RVA = VA - `0x400000`.
- "IDA has no function here" does not mean there is no code. Look at the bytes and define the function.
- Two people must not save the same `.i64`. Share names as text (`address`, `name`, `confidence`, `evidence`).
