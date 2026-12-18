# Vtable lengths — one row per class, settled 2026-10-27 (C2)

Every disputed length in the corpus, resolved by reading the function that stores the next table head
(ENGINE-FACTS E3 rule 1). All reads are static, from `AC4BFSP.exe` via `data/lengths_probe.py` (walk +
head detection) and `data/disva.py` (VA disassembly, `mov [reg], imm32` scan over all of `.text`).
Class record = `data/id_names.tsv` (record VA, size, factory). Machine-readable: `LENGTHS.tsv`.

| class | vtable | disputed | settled | the instruction that proves the end |
|---|---|---|---|---|
| `SoundPlayClip` | `0x01E49660` | 49 vs 37 | **37** | `0x004EFBFA  mov dword ptr [esi],0x1E496F4` — FUN_004efbf0 is slot 37 of this table *and* the next table's deleting dtor, so the next head is `0x01E49660+0x94+4` |
| `CrowdEntitySelector` | `0x02694E6C` | 8 vs 22 | **8** | `0x010C5AE9  mov dword ptr [esi],0x2694E8C` — the +0x20 head belongs to a *different* ctor (3×0x110 members, getter 028BDB88); this class's own ctor `0x010C5A79` and its 0x1C record size stop at slot 7 |
| `NavalManager` | `0x02692740` | 25 vs 26 | **25** | `0x010A5123  mov dword ptr [esi],0x26927A8` — the dword at +0x64 is zero and the next head is `UIMinigamesContext`'s, installed by its own ctor (base ctor `0x13DDCD0`) |
| `ParticleSystem` | `0x02594BF0` | 48 vs 53 | **24** | `0x0091C05D  mov dword ptr [esi],0x2594C50` — the +0x60 head is `ParticleSystemInstanceData` (record 0x027E57A8, factory `0x0091C3A0` = thunk into that ctor) |
| `CinematicStreamingOperator` | `0x01E61118` | 19 vs 7 | **19** | `0x006B6196  mov dword ptr [esi],0x1E61164` — slot 19 *is* the next table's deleting dtor; its own ctor `0x006B615E` re-runs base ctor `0x650DF0` |
| `GcLComplexCrowdLife` | `0x026922C8` | 29 vs 30 | **29** | `0x01091FF8  mov dword ptr [edi],0x269233C` — slot 29's `0x01098760` defers to this function, which installs the next head at +0x74 |

`6 of 6 disputes settled. 0 UNRESOLVED.`

## Method frequency

| method | settled | classes |
|---|--:|---|
| installing dtor/ctor (E3 rule 1) | **6/6** | all six |
| descriptor-getter boundary (E3b, hint) | 4/6 (67%) | right: CrowdEntitySelector 8, ParticleSystem 24, CinematicStreamingOperator 19, GcLComplexCrowdLife 29; wrong: NavalManager 26 (pad zero shifts it by one); silent: SoundPlayClip (the next table has no slot-5 getter) |
| class-record instance size (sanity bound) | 1/6 decisive | CrowdEntitySelector — a 0x1C allocation cannot host the 3×0x110 layout that the 22-slot reading required |
| zero dword / non-code stop (E3) | 0/6 decisive | it produced every *wrong* answer here (NavalManager 26, GcLComplexCrowdLife 30, ParticleSystem 53) |

**Where each dispute's second value came from.** 49 / 22 / 53 / 30 are raw `vt.py` walks across packed
neighbour tables (the walk only stops on a non-code dword). 7 (CinematicStreamingOperator) is the opposite
error: the reader stopped at the 7-slot reflection-API prefix and called slots 7..18 somebody else's. 48
(ParticleSystem) came from registry spacing to a head that is not a table at all (`0x02594CB0`, slot 5 =
ASCII `"Bill"`). 26 (NavalManager) came from counting the padding zero between the two tables.

**Probes (re-runnable, read-only):**
`tools\p.cmd data\lengths_probe.py 0x<vtable> <n>` (walk + every head in the walk + boundary-candidate disasm),
`tools\p.cmd data\disva.py installs 0x<head>` (every `mov [reg], head` in `.text`),
`tools\p.cmd data\disva.py getter 0x<vtable> 40` (E3b getter boundary, for comparison),
`tools\p.cmd data\_c2_falsify.py` (per-row falsifier: if the next head were installed by the *same*
base-ctor chain as the class's own head, the boundary would be fake — output is `same-chain? no` for all 6).
