# Two-instance crash on world unload — 2026-11-27 (both copies, same stack)

Build under test: `[Build] asi=0a9740062f693fc1b215fc7f3cb95d3b3c197cc9488a5415c33ce6aba284abcd commit=23a5627 tree=clean`.
Host pid 15488 (window 960,0), guest pid 27416 (960,540). Ini: new full template + two-instance `[Net]` block
(`Mode=manual PeerIP=127.0.0.1 LocalPort=47801 PeerPort=47802`); new flags ON: `GuardPerceivePuppet=1`,
`ShipSpawnReplay=1`, `ShipClassBindSteal=1`, `SpawnKeyBind=1`, `PoseSync=1` (`PoseSyncApply=0`), `ShipGhost=1`,
`ShipClassBind=2`, `FrameTimeLog=1`, `ShipFields=1`, `Overlay.Enable=1`. `ShipMirror=0`.

## Result
Both processes died within 8 s of each other. WER `Application Error` at 18:27:11 (27416) and 18:27:19 (15488);
dumps `%LOCALAPPDATA%\CrashDumps\AC4BFSP.exe.{27416,15488}.dmp` (1.24 / 1.25 GB) written 18:28:43 / 18:29:03.
Triaged with `tools\dump_triage.py` (cdb x86, 3 s each):

```
ExceptionCode      c0000005   FAILURE_BUCKET_ID SOFTWARE_NX_FAULT_c0000005_AC4BFSP.exe!Unknown
ExceptionAddress   fc4e7bc0 (guest 27416) / fc5b9180 (host 15488)   <- execution outside any module
#00 pc=FC4E7BC0 / FC5B9180
#01 pc=0076E113   #02 pc=0050A24F   #03 pc=00A0BEEA   #04 pc=00470155   #05 pc=00406839
#06 pc=00A327A6   #07 pc=00A1DB19   #08 pc=008165CE   #09 pc=0081662E
#10 pc=00F1DE4B   #11 pc=00F1DED5   #12 kernel32!BaseThreadInitThunk
```
Both stacks are identical apart from the exception address (which is expected for a jump into freed/reused memory).

## Relation to what is already known
- `ops/evidence/fast-travel-crash-2026-11-26.md` records the chain `sub_76E0F0 ← sub_773B60 ← sub_50A240` and a
  use-after-free of a **shared refcounted sub-object**: a clone shares sub-arrays with its source, the source's
  world-unload release frees them, and the clone's later release calls `sub_76E0F0` on freed memory.
- These frames are the same chain: `0x0076E113` is inside `sub_76E0F0`, `0x0050A24F` inside `sub_50A240`.
- The 2026-11-25 dump `AC4BFSP.exe.15564.dmp` (triaged by the tooling run) has the identical `#01/#02/#05`
  frames. **This is the third occurrence of one crash, not a new class.**
- Not attributable to today's features on the evidence available: the failing path is the component release path,
  not the pose compose hook, the hostility cache or the ship-spawn submit. That is an argument from the stack, not
  a proof — the freed allocation is still unidentified (`status: OPEN`).

## Trigger visible in the logs
Guest tail (18:27:15, last line before death):
```
[E] ev=link-down peerMs=10500 world=00000000
[Net] puppet entity gone -> drop ref
[ShipSync] ghost sync latch cleared reason=stale (peer=26406 world=1)
[E] ev=world-change world=73CA8CEE->00000000 localKey=FFFFFFFF
[Net] scene change: localKey=FFFFFFFF peerKey=0008F5BE -> puppet shown
```
A **world unload** (`world 73CA8CEE -> 00000000`) on both copies at the same moment.

## Why `FastTravelCrashFix=1` did not prevent it (code read, hypothesis)
- `phase1.cpp:17301` calls `MirrorRetireAll("world-change")` at the world-change point; `MirrorRetireAll`
  (`phase1.cpp:5731`) retires the **mirror proxy pool** only.
- The ghost ship is a separate object (`g_ghostShip`, `phase1.cpp:1240`) built by `DuplicateShip`, i.e. the same
  clone family; it is not in the proxy pool. Its pointer is dropped post-hoc by the ghost-liveness path
  (`phase1.cpp:17482-17497`), after the engine may already have freed the shared sub-objects.
- **Hypothesis (UNVERIFIED):** `ShipGhost=1` is the object whose shared sub-arrays are freed during the unload.
  Deciding experiment: same run with `ShipGhost=0` (and then `ShipGhost=0 ShipSpawnReplay=0` as the control).

## Not yet done
- Which allocation is freed (the open RE question); whether `ShipSpawnReplay`-created hulls carry a reference that
  also survives the unload; whether retiring the ghost at the world-change point removes the crash.
