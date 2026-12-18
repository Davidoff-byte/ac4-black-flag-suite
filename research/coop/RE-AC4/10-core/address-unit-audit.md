# Address-unit audit — `0x00344CF0` and `0x0039B8D0`

**Question.** The IDA sweep established that two addresses used across this project are
**RVAs, not VAs**; adding the image base yields real functions:

| As documented | Real VA | Documented meaning |
|---|---|---|
| `0x00344CF0` | `0x00744CF0` | `PlayerPadManager::GetUnusedPadID` hook target (`spawn_body`) |
| `0x0039B8D0` | `0x0079B8D0` | `SpawningRequest::Spawn` |

This audit lists every occurrence in the tree, decides whether the *compiled* plugin acts on
the wrong address, and names the underlying convention.

Search: `Get-ChildItem -Recurse -File` over `bf-coop` + `Select-String -CaseSensitive:$false`
for `344CF0`, `39B8D0`, `744CF0`, `79B8D0`. 19 matching lines, in 15 files.

## Hits

| # | File:line | Surrounding text | Kind | Assessment |
|---:|---|---|---|---|
| 1 | `AC4-CAPABILITY-MATRIX.md:51` | `pad fix `0x344CF0`` | doc (capability matrix) | Unit unlabelled; reads as a VA. Misleading, harmless. |
| 2 | `AMBIENT-NPC-SYNC-PLAN.md:153` | ``re-enable `SpawningRequest::Spawn` (`0x39B8D0`)`` | doc (plan) | Same slip. |
| 3 | `AMBIENT-NPC-SYNC-PLAN.md:156` | ``the two RVA patches already documented (`0x39B8D0`, `0x1578B50`)`` | doc (plan) | Calls them "RVA patches" but gives them bare — internally inconsistent. |
| 4 | `COOP-MASTER-PLAN.md:536` | `` `spawn_body` (`GetUnusedPadID` detour `0x344CF0`) \| **leave off** `` | doc (feature table) | Slip + the "leave off" claim is stale (see §2). |
| 5 | `COOP-REVIEW.md:96` | ``The `spawn_body` `GetUnusedPadID` detour (`0x344CF0`) trips the NVIDIA shader compiler`` | doc (review note) | Slip. |
| 6 | `COOP-STATUS-AND-PLAN.html:352` | `<code>0x344CF0</code> … <code>PlayerPadManager::GetUnusedPadID</code>` | doc (status page) | Presents the RVA as the address in a "hook target" column. |
| 7 | `MODLOG.md:2179` | ``RVAs `0x39B8D0` (`SpawningRequest::Spawn` - decline ambient spawns`` | log (changelog entry) | Correctly labelled RVA. Historical entry, do not rewrite. |
| 8 | `SHIP-RE.md:229` | ``0x39B8D0 (SpawningRequest::Spawn …) is MID-function (NOFUNC in Ghidra)`` | doc (RE note) | Slip. Note: NOFUNC at the RVA is *explained* by the unit error — the byte at `0x0039B8D0` is padding/zero, not the middle of a function. |
| 9 | `SPAWN-RETHINK.md:492` | ``// pad: hook PlayerPadManager::GetUnusedPadID (RVA 0x344CF0) -> force an empty pad`` | doc (code sketch, labelled) | Correct: explicitly says RVA. |
| 10 | `RE-AC4/10-core/ground-truth-register.md:15` | ``Failed as given, **resolved by adding image base** (RVA mislabel) \| 2 / 21 (`0x00344CF0`, `0x0039B8D0`)`` | doc (register) | Correct — this is the record of the finding. |
| 11 | `RE-AC4/10-core/ground-truth-register.md:32` | ``**RVA - corrected VA `0x00744CF0`** \| Real function at `0x400000+value` … body not studied`` | doc (register row) | Correct. |
| 12 | `RE-AC4/10-core/ground-truth-register.md:34` | ``**RVA - corrected VA `0x0079B8D0`** … virtual dispatch through `this->vtbl[0]``` | doc (register row) | Correct. |
| 13 | `RE-AC4/10-core/identity-check.md:68` | ``Two register entries (`0x00344CF0`, `0x0039B8D0`) were recorded as **RVAs**, not VAs.`` | doc (finding) | Correct. |
| 14 | `ref/AC4Coop/README.md:115` | `` \| `0x39B8D0` \| `SpawningRequest::Spawn`: declines ambient spawns while the player is in the world. \| `` | doc (hook table) | **The worst offender**: a table of hook targets in which every other row is a VA, with no RVA marker. |
| 15 | `ref/AC4Coop/README.md:117` | `` \| `0x344CF0` \| `PlayerPadManager::GetUnusedPadID`: gives the puppet its own empty pad slot … `` | doc (hook table) | Same. |
| 16 | `ref/AC4Coop/src/phase1.cpp:106` | ``// (1) SpawningRequest::Spawn (RVA 0x39B8D0) -> return 0 (declined)`` | source comment | Correct, labelled RVA. |
| 17 | `ref/AC4Coop/src/phase1.cpp:5757` | ``uintptr_t fn = base() + 0x344CF0;  // PlayerPadManager::GetUnusedPadID`` | **compiled code** | **Correct.** `base()` is the module handle, so this resolves to `0x744CF0`. |
| 18 | `ref/AC4Coop/src/phase1.cpp:5800` / `:5806` | ``// Universal spawn gate … (RVA 0x39B8D0)`` / ``const uintptr_t RVA_SpawnRequestSpawn = 0x39B8D0;`` | source comment + **compiled code** | **Correct.** Consumed at `:5816` as `base() + RVA_SpawnRequestSpawn`, i.e. `0x79B8D0`. |
| 19 | `tools/_dis_pad.py:13` | ``for rva,n in [(0x344CF0,40),(0x336540,14)]:`` | tool (offline) | Variable is named `rva`; consistent with the RVA convention. Not shipped. |
| 20 | `tools/_verify_spawnbody.py:86` | ``(0x00344CF0, "fn", "PlayerPadManager::GetUnusedPadID (fastcall)"),`` | tool (offline) | **Stale.** Treats the RVA as a VA in a list where every neighbour (`0x00A2D5A0`, `0x00528200`, …) really is a VA. This is the one artefact that reproduces the original error and should be re-pointed at `0x00744CF0`. Not compiled, not shipped. |
| 21 | `tools/_verify_spawnbody_rva.py:71-73` | ``# The recipe … gives this one as base()+0x344CF0, i.e. already an RVA; its VA is 0x00744CF0.`` / ``(0x00744CF0, …)`` | tool (offline) | Correct — this is the corrected checker. |

(21 rows from 19 unique matching lines + 2 context lines: `phase1.cpp:5816` and the
`_verify_spawnbody_rva.py` comment pair are included because they decide correctness.)

## 1. Does the *compiled* plugin patch either address?

Both files of interest are in the build: `AC4Coop.vcxproj` lists `<ClCompile Include="src\phase1.cpp" />`
(and `Hook.cpp`, `dllmain.cpp`, the `Scimitar\*` units). There is no second copy of these
hooks — the whole tree contains exactly two *code* sites for these values, both in
`phase1.cpp`, both already unit-correct:

**`spawn_body` / `GetUnusedPadID`** — `phase1.cpp:5756-5761`

```cpp
static void InstallGetUnusedPadHook() {
    uintptr_t fn = base() + 0x344CF0;                  // PlayerPadManager::GetUnusedPadID
    g_origGetUnusedPad = (GetUnusedPad_t)buildTrampoline(fn, 6);
    patchJmp(fn, (void*)&MyGetUnusedPadID, 6);
```

with `phase1.cpp:152`

```cpp
uintptr_t base() { return (uintptr_t)GetModuleHandleW(nullptr); }
```

`GetModuleHandleW(nullptr)` is the image base (`0x400000`), so `fn == 0x744CF0` — the real
function found by the sweep. **It would not patch the wrong place.** Note however that the
docs are wrong about it being off: `InstallGetUnusedPadHook()` is called **unconditionally**
at `phase1.cpp:5913` inside `Phase1::InstallFrameHook()` (line 5876), not gated by any ini
key — unlike the spawn gate below it at `:5915`, which is behind `if (g_disableSpawns)`.
So the "leave off" advice in `COOP-MASTER-PLAN.md:536` and `COOP-REVIEW.md:96` no longer
describes the code. That is a separate issue from the unit question: the hook is *live*,
at the *correct* address, with its target's identity still "unclear" per the
ground-truth register (a real prologue — `push ebp / mov ebp,esp / sub esp,8` — but not yet
proven to be `GetUnusedPadID`).

**`SpawningRequest::Spawn`** — `phase1.cpp:5806`, `5815-5821`

```cpp
const uintptr_t RVA_SpawnRequestSpawn = 0x39B8D0;
...
    uintptr_t fn = base() + RVA_SpawnRequestSpawn;
    g_origSpawnReq = (SpawnReq_t)buildTrampoline(fn, 5);
```

Resolves to `0x79B8D0`. Correct. It is only installed when
`g_disableSpawns` (ini `[Coop] DisableSpawns`, default `0`, `phase1.cpp:5899-5900,5915`) is
non-zero, so by default it is dead code, and when enabled it patches the right function.

**Conclusion for §1: no compiled code depends on the bad unit.** The only artefact that
actually uses `0x00344CF0` as an absolute address is the offline script
`tools/_verify_spawnbody.py:86`.

## 2. What convention does the project actually use?

`Hook.h:7-9` states the rule explicitly:

```cpp
// Absolute image base of AC4BFSP.exe. The engine is not ASLR-relocated here, so engine code/data
// addresses are used as absolute VAs elsewhere in the project.
extern uintptr_t GameModuleBase;
```

`Hook.cpp:6` fixes the value:

```cpp
uintptr_t GameModuleBase = (uintptr_t)GetModuleHandleA("ac4bfsp.exe");
```

And the detour helpers take an **absolute** address — `Hook.h:13-15`:

```cpp
// Overwrite the first dwLen bytes at pAddress with a relative JMP to dwJumpTo (padded with NOPs).
int  DetourFunc(BYTE* pAddress, DWORD dwJumpTo, DWORD dwLen);
```

So the documented convention is **absolute VAs**. A function that is handled as an RVA is
an explicit, local exception and says so in the identifier — as in the other hook sites in
`phase1.cpp`:

```cpp
const uintptr_t RVA_HumanUpdate = ...;          // used as  base() + RVA_HumanUpdate
// SetGlobalMatrixInternal (VA 0x00528200, RVA 0x128200) __thiscall ...
uint8_t* sgm = (uint8_t*)(b + 0x128200);        // phase1.cpp:5927-5930
```

`0x344CF0` and `0x39B8D0` follow that same pattern (`base() + <value>`), so they are
handled as RVAs — but four documents (`README.md` hook table, the capability matrix, the
status page, and the two "plan" notes) print them in places where every neighbouring number
is a VA, with no `RVA` marker. That is exactly how the mislabel propagated into the
ground-truth register in the first place.

## 3. Verdict

**Documentation-only.** No live, compiled code patches the wrong address:

* the only two code sites (`phase1.cpp:5757` and `:5806`/`:5816`) add `base()` and therefore
  resolve to `0x744CF0` and `0x79B8D0` — the same addresses the binary sweep found;
* the spawn gate is additionally off by default (`DisableSpawns` default 0).

What is wrong, and worth correcting (not corrected here, per instructions):

1. `ref/AC4Coop/README.md:115,117` — hook table lists `0x39B8D0` / `0x344CF0` in a table of
   VAs; should read `0x0079B8D0` / `0x00744CF0` (or be marked `RVA`). Highest priority: it
   is the reference document a new reader trusts.
2. `AC4-CAPABILITY-MATRIX.md:51`, `COOP-STATUS-AND-PLAN.html:352`, `COOP-MASTER-PLAN.md:536`,
   `COOP-REVIEW.md:96`, `AMBIENT-NPC-SYNC-PLAN.md:153,156`, `SHIP-RE.md:229` — same slip.
   `AMBIENT-NPC-SYNC-PLAN.md:156` and `MODLOG.md:2179` do say "RVA" while printing the bare
   value, so they are merely terse.
3. `tools/_verify_spawnbody.py:86` — the only file that would *act* on the wrong address
   (`0x00344CF0` in a list of VAs). Offline and non-shipping; re-point to `0x00744CF0`.
4. `SHIP-RE.md:229`'s "MID-function (NOFUNC in Ghidra)" is an artefact of the unit error —
   `0x0039B8D0` is not mid-function, it is not in the function at all. The corrected VA
   `0x0079B8D0` starts a 0x4A-byte thunk (`push esi / mov esi,ecx / mov eax,[esi] / …`).
5. Independent of units: `COOP-MASTER-PLAN.md:536` and `COOP-REVIEW.md:96` say the
   `spawn_body` detour is "leave off", but `InstallGetUnusedPadHook()` runs unconditionally
   from `Phase1::InstallFrameHook()` (`phase1.cpp:5913`). Either the docs or the call site
   is out of date — and the register still marks the target body as "unclear", so a live
   install there is unproven code running in every session.

Correct and needing no change: `ground-truth-register.md:15,32,34`, `identity-check.md:68`,
`SPAWN-RETHINK.md:492`, `phase1.cpp:106,5757,5800,5806`, `tools/_dis_pad.py:13`,
`tools/_verify_spawnbody_rva.py:71-73`.
