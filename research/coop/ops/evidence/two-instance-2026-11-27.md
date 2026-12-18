# Two-instance test — 2026-11-27 (E0-A executed)

Build: `[Build] asi=6eab6ac38bf410876eaf34f21cd49af923d19d9e484ffd5e6b4b86247cce4c4f commit=9bccee3 tree=dirty`
Binary: `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe`
Host: Windows 10/11 x64, one install, one user profile, Steam + Ubisoft Connect already running.

## Config (single shared `AC4Coop.ini`, read by both instances)

```
[Net]
Enabled=1
Mode=manual
PeerIP=127.0.0.1
LocalPort=47801
PeerPort=47802
[Coop]
EntityHost=1
HookMultiInstance=1
AutoContinue=1
[Display]
Fullscreen=0
```

`Mode=manual` is required for a shared ini: `Mode=host` on both sides makes both
wait for a `LOBBY_HELLO` (`net.cpp:1551`, `net.cpp:2680-2682`) and nothing connects.
Manual mode sets the peer directly (`net.cpp:2648-2654`).

## What happened

| # | check | result | evidence |
|---|---|---|---|
| 1 | both processes alive | **PASS** | PIDs 14980 (started 14:43:32) and 9832 (14:45:40), both with a window, both still alive |
| 2 | second instance gets past the single-instance mutex | **PASS** | 9832 logged `[Net] instance slot=2 not host (g_entHost=0)` (`phase1.cpp:12124`); 14980 logged no such line |
| 3 | per-instance port assignment | **PASS (by design path)** | marker mutex `AC4Coop_InstanceSlot_v1` (`net.cpp:144-160`) → slot 1 binds LocalPort, slot 2 binds PeerPort (`net.cpp:2573-2583`). The `bound:` line goes to OutputDebugString only (`[Net] init=1 (bound/peer line goes to OutputDebugString)`), so it is not in the file. |
| 4 | bidirectional traffic | **PASS** | host `[Net] stats tx=434 pkt, 254495 B, 1620 recs  rx=329 pkt, 174160 B`; guest has `[Net] apply seq=8691 pos=(-4038.0,4087.7,0.1)` and 297 apply lines |
| 5 | same world | **PASS** | both log `world=73CA8CEE scene=0007FA07` |
| 6 | peer clock | **PASS** | guest `[Clock] role=guest skewUs=0 have=1 ... samples=1365 rxPing=1312 lost=0` |
| 7 | puppet exists on both sides | **PASS** | host `[Sight] on=1 host=1 puppet=3A615170`, guest `[Sight] on=1 host=0 puppet=37675140`; `[Net] PUP act=50 (rx=50)` on both |
| 8 | puppet moves (visual) | **NOT RUN** | both players loaded the same save and stood still; `puppet frames=300 moved=0 (0.0%)` on both |

Both instances auto-loaded the same save via `[Coop] AutoContinue=1`, so both Edwards
stand ~1.8 m apart at `(-4038.0,4087.7,0.1)` vs `(-4036.2,4087.7,0.1)`.

## Observation — link liveness flapping

`[E] ev=link-up` / `[E] ev=link-down` alternate: host 730 up / 729 down, guest 722/721
over the run, with `peerMs` 0 and 16. Traffic is low (434 tx over ~10 min at
`SnapshotHz=20`) because neither player is moving, so this is consistent with the
liveness timeout expiring between idle snapshots — **not proven a bug**. Decide by
moving a player: if the flap stops while movement packets flow, it is idle-timeout
behaviour, not a defect.

## Asymmetries worth noting (not failures)

* host `[Own] guards=0 puppet=0 ... bodies=0`, guest `[Own] ... bodies=32`.
* host `[Sight] puppetPicks=196`, guest `puppetPicks=0` (host does the perception, by config).

## Environment

Window layout used for observation: host window at `(960,0) 960x540`, guest at
`(960,540) 960x540` on a 1920x1080 desktop.

Backups taken before the run:
* `AC4Coop.ini.bak-2inst-20261127`
* `save3dmgames.bak-2inst-20261127` (0.05 MB)

## Verdict

The same-PC two-instance path works: two processes, distinct instance slots, distinct
ports, bidirectional snapshots, applied puppet, shared world id, working peer clock.
This satisfies E0-A checks 1–5 and unlocks running M1–M5 functional gates on one PC
with two logs from distinct PIDs (per E0-A §5). The "non-loopback peer" transport claim
still requires a second machine.
