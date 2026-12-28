# N1 — native pause-menu page + LB read (CORE-V5 step 1)

| Field | Value |
|---|---|
| **Card ID** | `N1-v1` |
| **Title** | Living Caribbean pause-menu entry and page (native), LB tap/hold read (log only) |
| **Phase** | `6` (native bridge) |
| **Version** | `v1` (frozen) |
| **Frozen UTC** | `2026-12-21T19:27:30Z` (corrected 19:32Z before any run: 20:30 was local time written as UTC; no other change) |
| **Status** | `PENDING` |
| **Executor** | Claude (this machine), pilot input, hidden desktop |

## Build and files under test
- Plugin: `work/phase2/build-cache/AC4LivingCaribbean-CORE-V5-N1-5e94521b.asi`, 734,720 B,
  sha256 `5e94521be6d9cdb135a9ca3ae6d0ebbee2532f3d7ab32cd1771736a3fc3d0ddf` (CORE-V4-P5C tree + `native.cpp`; P5c stays
  default off and Native refuses to start in P5c mode).
- Menu mod forge, solo: `work/phase6/ui/out-solo/Mods/LivingCaribbeanUI/DataPC_LivingCaribbeanUI.forge`,
  2,457,600 B, sha256 `3de933aff223bbbcae981e7493e8363255862168457cec3d7b067fccb7898cf4`.
- Menu mod forge, with Map Creator: `work/phase6/ui/out-mapcreator/.../DataPC_LivingCaribbeanUI.forge`, 2,457,600 B,
  sha256 `a0dab41a9dae1f19a4a77dc1679baef7995d136fc19f7e99758d28f8c74401fe` (built from `D:\AC4-MAIN\game\Mods\MapCreatorUI`
  sha256 `bdfc087f…`).
- Checker: `work/phase6/tools/check_n1.py` (hashed in FREEZE-v11). The plugin never writes the checker's inputs except
  its own journal lines, which the checker reads as data.

## Where it runs
- Test install `D:\AC4-ALC\game` (made by `work/phase6/tools/make_alc_install.ps1`): retail files hard-linked, saves copied,
  Community Patches + loader + test pilot (`plugins\AC4Coop.asi`, `[Pilot] Enabled=1 PadIndex=3`) copied from `D:\AC4-MAP\game`.
  The retail install, its frozen manifest and the four PASS cards on CORE-V3E are not touched.
- Hidden desktop (`hidden.ps1` pattern), sound muted, one AC4 process on the PC at a time: the run refuses to start when
  any `AC4BFSP.exe` is running.
- Exe sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150` (gate in the plugin + checked before launch).

## Static facts relied on (no live result assumed)
- `sub_803E50` menu handler base, prologue `55 8B EC 83 EC 7C` (exe read 2026-12-21), args[0] = command id; Map Creator
  proved live that page commands reach it (2026-12-17).
- Pad poll `sub_A28A50`: only reference = vtable slot `0x025A5490` (exe dword scan), no E8/E9 caller in `.text` (exe scan);
  thiscall, no stack args, plain `ret` (capstone, all three returns). LB byte `pad+0x1DB` = `wButtons & 0x100`;
  previous copy `pad+0x1CB` (`movq [esi+1C0h] <- [esi+1D0h]`, `[esi+1C8h] <- [esi+1D8h]`).
- ModPackages precedence: plain mod forges rank 0, first in `Mods\` name order wins (CP source) — UNVERIFIED live; X1–X5
  test it.

## Config ([Native] keys; everything else = the O5-v4-2 rendered feature config with LogDir/StatePath set to the run dir)
```
[Native]
Enable=1      ; control run: 0
Menu=1
PadLB=1
InstallDelayMs=8000
HoldMs=500
```

## Procedure
Run A — control (flag off, no menu forge): `[Native] Enable=0`, `Mods\LivingCaribbeanUI` absent. Boot to world (pilot
`boot`), wait 20 s, START, frame `control_pause.png`, START, exit.  → check `control`.
Run B — menu + LB (solo forge installed, Enable=1):
1. Boot to world, wait 20 s (hooks install at 8 s).
2. `idle` 20 s, no input.
3. LB: `lb tap` ×3 (0.15 s each, 1.5 s apart), then `lb hold` ×2 (1.2 s each, 2 s apart). Frames `lb_on_a.png` before and
   `lb_on_b.png` after the holds.
4. START, navigate to "living caribbean", frame `pause_root.png`, A → frame `page_open.png`, A on "status" → wait 1 s,
   B → frame `page_closed.png`, START (resume), wait 5 s, exit.  → checks `menu` and `lb`.
Run C — combo (Map Creator installed: `AC4MapCreator.asi` + `Mods\MapCreatorUI` from AC4-MAIN, our combo forge):
boot, START, frame `combo_root.png`, open "living caribbean" (A), B, then open "map editor" (A), wait 3 s, exit. → check `combo`.
Each pilot action is appended to `actions.txt` with its UTC time by the run script; `exit` = close request, then kill by PID
after 30 s; a missing process before `exit` is logged as `crash`.

## PASS criteria (check_n1.py, all must pass)
- C1–C5 (control), M1–M7 (menu), L1–L5 (LB), X1–X5 (combo) exactly as coded in `check_n1.py`.
- L5 and X3 are frames a human reads (weakest oracle; stated as such in the result).
- "Vanilla LB unchanged": the hook stores nothing into the pad (code: `PadPollHook` reads `+0x1DB/+0x1CB` only, after the
  original returns). Live part = L5 frames, human-judged. Recorded as PARTIAL evidence, not as a PASS of its own.

## FAIL / stop / rollback
- Crash, hang, or a FAIL → stop, keep logs, write `oracles/results/N1-v1.md`; never edit this card or the checker.
- Rollback = delete `D:\AC4-ALC\game\AC4LivingCaribbean.*` and `Mods\LivingCaribbeanUI`; the retail install is untouched.
