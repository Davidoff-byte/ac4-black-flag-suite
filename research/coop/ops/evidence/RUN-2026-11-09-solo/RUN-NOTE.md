# Solo run — 2026-11-09, pin 0c737d8 / 7B1450B0

One machine, `EntityHost=1`, `Net.Enabled=1`, `PeerIP` unreachable by design. Game launched from Steam,
save auto-loaded, ~4 minutes in a populated area, quit cleanly. Log: `phase1_log_14868.txt` (39 KB, 519 lines).

## What this run was for

The newest code had never executed: the `RUN` line, the 85-key `CFG` dump, the 15 `[E]` events, the
`[Health]` line at buffer 384. And `HO-4` — *"what do `0x17114C0` / `0x1719FF0` actually return per real
body"* — was the one open finding a single machine could answer, because `[Sync] scope` is gated on
`Net::Enabled()` (`phase1.cpp:9473`) and **not** on a peer.

## Result — every new surface works

```
[AC4Coop] RUN build=0c737d8 tree=clean proto=11 ini=…\AC4Coop.ini pid=14868 exe=…\AC4Coop.asi
[AC4Coop] CFG …            85 lines
[Health] net=1 peerMs=4294967295 proto=11 bind(...) ents(sent=87 …) ships(ghost=0 …) dmgRelay=0
         rejects=0 protoMismatch=0 sizeMismatch=0 stale=0 world=9816CCA1 scene=001F6C16
         hostile=187 unknown=0
[Net] WARNING: 10 s of tx with rx=0 - peer not running, wrong PeerIP/port, firewall, or proto mismatch
```

* `RUN` proves the **pinned** build is installed — preflight blocker B1 closed by observation, not by hash.
* 85 `CFG` lines, exactly as designed, with `Net.PeerIP` printed as used.
* `[Health]` prints in full at buffer 384, including the new `stale=` and `hostile=`/`unknown=`.
* tx climbed to 351 packets / ~197 KB with `rx=0`; no rejects, no proto or size mismatch — the send path
  and every counter work, and the 10 s warning fired as designed.

## `HO-4` — answered, and the predicate discriminates

`[Sync] scope` across the session, one line per 5 s window, `HostileOnly=0` so nothing is filtered:

| candidates | inRadius | hostile | unknown |
|---|---|---|---|
| 120 | 120 | 0 | 0 |
| 257 | 257 | 17 | 0 |
| 1083 | 1078 | 83 | 0 |
| 1090 | 1079 | 492 | 0 |
| 850 | 850 | **850** | 0 |

`hostile` ranges **0 → 850** and reaches **100 % of candidates** in a hostile scene, while `unknown` stays
**0** throughout. That settles three things:

1. **`0x17114C0` returns `HOST_YES` for real bodies.** `A28` is not a filter that always says "not hostile".
2. **Factions resolve** for every candidate (`unknown=0`), so the `0x133A4C0` path works on live entities —
   the `UNKNOWN` arm is not being hit and silently keeping bodies.
3. **The counter is scene-dependent, not stuck.** The first window (a neutral area) read `hostile=0`; the
   same code read `850/850` later. A dead counter cannot do that.

**Not settled by this run:** whether the argument order is correct. An inverted `(subject, other)` would also
return 0 in a neutral scene and could still return 1 in a hostile one if both directions are symmetric. That
needs one provoked fight, or a two-machine run where the peer's body is a known hostile.

## Two observations for the next build (no code changed)

1. **`[E] ev=world-change` is misnamed.** It fires per **scene cell** — 42 events, 42 distinct `localKey`
   values, across **2** distinct `world` values. A reader or a scraper takes the name literally and concludes
   the world changed 42 times. `triage.py` now judges by the `world=` value instead of the count, and the
   LOG-GUIDE says so, but the event should be `scene-change` with `world-change` reserved for a real change.
2. **`[Health] ents(sent=87)` vs `[Net] stats … 610 ent`.** Two different entity counters on adjacent lines.
   Both are correct for what they count, but a reader will treat them as contradictory. Worth naming them
   `recs=` and `pkts=`.

## Triage

`py ops\tools\triage.py --solo <log>` → **4 PASS / 0 FAIL / 8 SILENT**, exit 0. The `--solo` flag exists
because a run with no peer is not a failed run: `link` and `hull` are "not exercised", not failures.
