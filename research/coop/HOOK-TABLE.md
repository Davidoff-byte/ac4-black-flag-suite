# AC4Coop hook table — every patch point, and what verifies it

Every place this ASI writes to `AC4BFSP.exe` (or to one of its modules), with the VA as the source in
`ref\AC4Coop\src` actually resolves it. "Gate coverage" answers one question: if the EXE changed under
us, would anything notice? `AC4BFSP hash` = the build gate hashes the running EXE and refuses to patch an
unlisted build.

| # | what | VA | bytes | gated by | class | migrated | gate coverage |
|---|------|----|-------|----------|-------|----------|---------------|
| 1 | deref site — `[node+0x114]` load in `sub_679750` | `0x6797D6` | 6 | `GuardNullTarget` (default 1) | **crash-class** | migrated | AC4BFSP hash |
| 2 | deref site — `[node+0x118]` load after the +0x114 call in `sub_679750` | `0x6797E4` | 6 | `GuardNullTarget` (default 1) | **crash-class** | migrated | AC4BFSP hash |
| 3 | deref site — `[node+0x114]` load in `sub_681980` | `0x681AE7` | 6 | `GuardNullTarget` (default 1) | **crash-class** | migrated | AC4BFSP hash |
| 4 | deref site — `[node+0x118]` load in `sub_681980` | `0x681B61` | 6 | `GuardNullTarget` (default 1) | **crash-class** | migrated | AC4BFSP hash |
| 5 | deref site — case 3 `[node+0x114]` load in `sub_681980` | `0x681B23` | 6 | `GuardNullTarget` (default 1) | **crash-class** | migrated | AC4BFSP hash |
| 6 | deref site — case 4 `[node+0x114]` load in `sub_681980` | `0x681B49` | 6 | `GuardNullTarget` (default 1) | **crash-class** | migrated | AC4BFSP hash |
| 7 | action gate - `sub_679220` state gate detour | `0x679220` | 7 | `GuardNullActionTarget` (default 0; enabling it crashed on 2026-11-08, D-022) | **crash-class** | migrated | AC4BFSP hash |
| 8 | frame detour — `Human::Update` (`RVA_HumanUpdate`) | `0x016FAACD` | 6 | always | out-of-class | not migrated | AC4BFSP hash |
| 9 | `PlayerPadManager::GetUnusedPadID` (`RVA 0x344CF0`) | `0x00744CF0` | 6 | `LegacyPadIdHook` (default 1) | out | not migrated | AC4BFSP hash |
| 10 | no-pause — focus deactivate `sub_4054D0` | `0x004054D0` | 7 | always | out | not migrated | AC4BFSP hash |
| 11 | unnamed spawn entry, RVA `0x39B8D0` (see X-12: name unearned; `0x5A8700` is a different function) | `0x0079B8D0` | 5 | `DisableSpawns` (default 0) | out | not migrated | AC4BFSP hash |
| 12 | `CrowdHerder::UpdateSpawningNeeds` (`RVA 0x1578B50`) | `0x01978B50` | 6 | `DisableSpawns` (default 0) | out | not migrated | AC4BFSP hash |
| 13 | `SetGlobalMatrixInternal` | `0x00528200` | 6 | always | out | not migrated | AC4BFSP hash |
| 14 | `CreateMutexW` IAT slot (multi-instance) | `0x01E3A20C` (RVA `0x1A3A20C`) | 4 | always | out (IAT) | not migrated | AC4BFSP hash |
| 15 | `CreateWindow` style site — replaces `esi` before `CreateWindowExA` | `0x004065A0` | 6 | `[Display]` (`Fullscreen`/`Borderless`) | out | not migrated | AC4BFSP hash |
| 16 | XInput virtual-pad hook (`InstallVirtualPadHook`) | external module `xinput1_3.dll` | n/a | `[Coop] VPadEnable` (default 0) | out | not migrated | **NO gate coverage: the gate hashes only AC4BFSP.exe. This patch needs its own verification against the patched module.** |
| 17 | CharacterController dirty **setter** latch (`+0x53D` producer) - **proposed, not implemented** | `0x007C9CAC` | n/a (observe only) | wire change-driven send (off) | out-of-class | not migrated | AC4BFSP hash |
| 18 | CharacterController dirty **setter** latch - **proposed, not implemented** | `0x007C809C` | n/a (observe only) | wire change-driven send (off) | out-of-class | not migrated | AC4BFSP hash |
| 19 | CharacterController dirty **setter** latch - **proposed, not implemented** | `0x007C85C5` | n/a (observe only) | wire change-driven send (off) | out-of-class | not migrated | AC4BFSP hash |
| 20 | seventh crash site — `call sub_733FB0` at `0x6817FA` in `sub_6817C0` wrapped so a NULL target returns via the function's own epilogue instead of falling into the deref at `0x681817` (`movzx ecx,[edi+0x2B6]`) | `0x6817FA`, `0x681817` | 5 | `FixNullReturn` (default 1) | **crash-class** | migrated | AC4BFSP hash |
| 21 | NULL-return observer — entry detour on `sub_733FB0`; read-only, logs the caller's return address when the result is NULL (D-015) | `0x733FB0` | 9 | `NullReturnObserver` (default 1) | out-of-class (observe only) | not migrated | AC4BFSP hash |

`21 rows: 18 implemented, 3 proposed (not implemented) - 8 migrated, 13 not - 8/8 crash-class sites resolved offline - 6 installed by default (action gate resolves, does not install) - 1 external-module patch with no gate coverage (#16).`

## How each VA was checked

- **#1–#6** are not absolute VAs in the source: `deref_guard.cpp` stores them as offsets from two pattern-
  resolved function bases (`LITERAL_FUNC_A 0x00679750` / `LITERAL_FUNC_B 0x00681980`, used only on a known
  build). `0x679750 + {0x86, 0x94}` = `0x6797D6`, `0x6797E4`; `0x681980 + {0x167, 0x1E1, 0x1A3, 0x1C9}` =
  `0x681AE7`, `0x681B61`, `0x681B23`, `0x681B49`. Each steals 6 bytes (`mov ecx/edx,[esi+0x114|0x118]`) and
  every site is prologue-checked before patching. All six resolve by pattern today, so "7/7 crash-class"
  (#1–#7) holds without a literal fallback.
- **#7** `action_guard.cpp`: `VA_GATE 0x00679220`, `STEAL_LEN 7`, prologue
  `66 8B 81 FC 00 00 00` verified by `memcmp` before the detour. As of the resolve-then-log change the
  address is resolved and logged (`[SIG] sub_679220 resolved ...`) **before** the config gate, so a
  `GuardNullActionTarget=0` run still records that the site was found and matched — it just does not
  detour, build a trampoline, or write anything.
- **#8** `phase1.cpp`: `RVA_HumanUpdate 0x12FAACD` + image base `0x400000` = `0x16FAACD`, "steals 6 bytes".
- **#9** `phase1.cpp`: `base() + 0x344CF0`, `buildTrampoline(fn,6)` / `patchJmp(fn,...,6)`.
- **#10** `phase1.cpp`: `sub_4054D0`, `buildTrampoline(fn,7)` / `patchJmp(fn,...,7)`.
- **#11** `phase1.cpp`: `RVA_SpawnRequestSpawn 0x39B8D0`, 5 bytes (`56 8B F1 8B 06`).
- **#12** `phase1.cpp`: `RVA_CrowdSpawnNeeds 0x1578B50`, 6 bytes.
- **#13** `phase1.cpp`: VA `0x00528200`, jmp-back recorded as `+6`.
- **#14** `dllmain.cpp`: `(void**)(base + 0x1A3A20C)`, i.e. RVA `0x1A3A20C` → VA `0x01E3A20C`, the 4-byte IAT slot for `CreateMutexW` (verified: PE import table, current value `14 0A 34 02`).
- **#15** `windowed.cpp`: `RVA_CreateWindowStyle = 0x65A0` → VA `0x4065A0`, `STEAL_LEN 6`, expected bytes
  `81 C6 00 00 CA 00` matched before the jump is written. **Correction to the hand-off list:** this row was
  given as `0x006C07D3`, which appears nowhere in the source. `0x6C07D3 - 0x400000 = 0x2C07D3`, whereas the
  real constant is `0x65A0`; the nearby `0x26C07D3` (VA `0x2AC07D3`) is the *fullscreen flag byte*, a data
  location that `ForceWindowedLoop` re-writes for 5 s — a write, but not a patch point and not a hook.
- **#16** `phase1.cpp` `InstallVirtualPadHook()` patches `xinput1_3.dll`, which the gate never hashes and
  whose version is whatever the machine has installed. Nothing in `known_builds.txt` covers it.

## Known evidence gaps

- #16's target module is unverified by construction; a version change there is invisible to the gate.
- The `[BG]` record now carries `ts=` and `pid=` (`AC4Coop_build_<pid>.log`, `build-provenance.txt`), but
  the records already on disk from before this change do not, so they stay unattributable.

> **Why the three setter latches:** `+0x53D` is produced AND consumed inside task #8 (`FUN_007C88C0`, read `0x007C89AA`, clear `0x007C8BFB`), so no sampler at a task boundary sees it set on an ordinary movement frame; when it survives to the epilogue it can mean "rejected" (`0x7C8C02`, gate `0x00BAA790`). Latching at the setters is the only correct trigger for a change-driven send. Source: `subsystem-re/runtime/` B1.
