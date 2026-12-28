# coop-anything — what we took, what we skipped

Upstream: <https://github.com/cranebeaker/coop-anything> (MIT).
**Pin: `a71be2ca706c5d6e4edc02f957e0081fd2742e43`** ("Merge #262"), cloned shallow at
`C:\Users\Administrator\coop-anything`. Not vendored into this repo: it is 1.6 MB of someone else's MIT
code that we do not own and will not fork; the pin plus this file is the reference.

Tool tests run here and pass (`py -3.14 -I tools/test_all.py chaos gamepool gameslot buildlock` → `ALL OK`,
236 s). Standard library only, no game started.

## Taken — with the reason each one earns its place

| tool | why it is here |
|---|---|
| **`gamepool`** | Isolated hardlinked installs, a warm pool, minimized launches, readiness probes, crash-log reading. This is the local two-instance harness we do not have. |
| **`gameslot`** | Lease lock so two lanes never run AC4 copies at once, with a RAM guard and kills scoped to processes it started. Prevents the "two copies fight over one save" failure. |
| **`chaos`** | UDP relay with loss, reorder, duplicates, bursts, one-way cuts, `lan`→`hell`. **The only way to test our chunking, `DEC_STALE` and the 65-datagram epoch** — loopback cannot fragment or reorder, which is why those rows are still "code exists, unobserved". |
| **`buildlock`** | Lease lock for the build tree. Two agents ran MSBuild on this solution concurrently earlier and corrupted an incremental build; this makes that impossible. |

## Skipped — and why, so nobody re-litigates it

| skipped | reason |
|---|---|
| the playbook, `AGENTS.md`, the skills, the MCP server | Ours is deeper *for this game*: decompiled bodies, a pinned build, a 98-finding register, an evidence index. Adopting theirs would replace receipts with prose. |
| `ownership` | It is our design — one owner per actor, epochs, handoff, stale/echo rejection. We arrived at tombstones + `GKT` + the 65-packet epoch independently. Independent confirmation, not a port. |
| `flight` | Genuinely better than what we have (finds the *first divergence to bucket/key/value*). Deferred, not rejected: it needs a `.cofr` trace format wired into our send/apply path, which is a real change to a pinned build. Take it after the two-machine run, not before. |
| `fuzz`, `fakeworld`, `mutants`, `animcheck`, `inspect`, `bridge`, `bots`, `scenarios` | Each needs a per-game adapter we do not have. Worth revisiting when we want automated regression without a human. |
| `hotreload` | Highest value of the skipped set — it would end the close-game/swap-ASI loop — but splitting a pinned ASI into loader+core invalidates the pin and every gate that measured it. Post-run. |
| `couchlink` | Runs one game copy per player with split screen. Attractive, but our mirror model already puts both players in each world; adding a second copy per machine changes the topology we are about to validate. |

## The AC4 config

`ac4-gamepool.json` is a starting point, written against their schema (`gamepool/README.md`), with the two
things we could not verify marked in `_notes`.

**Two unproven prerequisites — check these before trusting a two-instance run:**

1. **Ubisoft Connect may refuse a second concurrent session.** AC4 needs Uplay; two copies on one account may
   not both authenticate. If it fails, this path is dead and the two-machine run is the only route.
2. **Saves are not per-instance.** AC4 writes to
   `%LOCALAPPDATA%\Ubisoft Game Launcher\savegames\<guid>\437\`. `gamepool` can *protect* that path but cannot
   redirect it, so two copies loading saves would share one folder. Back it up before any attempt, and prefer
   one instance at a menu and one in-world.

**What is *not* a problem locally:** `PeerIP=127.0.0.1` is correct for a loopback pair — the `strictPeer`
trap that bit us in the two-machine config is exactly right here. Ports must differ between the two copies;
`AC4Coop.ini` is listed in `link.per_instance_files` so each copy gets its own.

The mod already has a same-PC second-instance path (`DetectSecondInstance`, `SO_REUSEADDR`, and a port
auto-swap), which is worth exercising — it has never been tested either.

## What the two-instance attempt actually proved (2026-11-10)

`provision --n 2` works and costs nothing:

```
instance 0: D:\AC4-RE\gamepool-instances\0 links={'hardlink': 1829, 'copy': 0}
instance 1: D:\AC4-RE\gamepool-instances\1 links={'hardlink': 1829, 'copy': 0}
D: free before 546.4 GB, after 546.4 GB
```

32.6 GB of game, two copies, **0 bytes consumed**. `set-instance-role.py` then gave the two copies
different ports and roles (host 47801→47802, guest 47802→47801, both `PeerIP=127.0.0.1`).

**`up --n 2` fails, and it is the game, not the harness.** Instance 0 exited within 10 s with code 0. Its
own log is the proof that the mod was fine:

```
[Build] asi=7b1450b0… commit=0c737d8 tree=clean
[Paths] module=D:\AC4-RE\gamepool-instances\0 …
[Phase1] DriveContext=0 ctxMask=0x440
```
617 bytes, then exit — the ASI loaded, the game quit before the world (no `RUN`, no `CFG`).

Cause: **Steam DRM plus Uplay.** The install carries `steam_api.dll` and `uplay_r1_loader.dll`, and the copy
was launched directly rather than through Steam. A second copy cannot be launched through Steam either — one
app id, one instance.

**Verdict: a local two-instance AC4 run is not reachable** without a no-DRM copy or a Steam emulator. Both
are outside what we should do here, and neither is needed: the two-machine run is the supported path. This is
worth knowing definitively — it was the one route that could have validated proto 11 tonight.

## Two bugs in my own config, found by the attempt

1. **`ready.type = log_line` was unsound.** The game folder had accumulated **808** `phase1_log_*.txt` from
   every previous session, and hardlinking carries them into each instance — so a log-line match would have
   fired on an old run and declared a dead copy "ready". Switched to `window` + `title_contains`.
2. **The install was polluted.** I moved **1,426** stale logs to `D:\AC4-RE\logs-archive` (5 zero-byte files
   remained locked by the dead pid; harmless). The install now holds only the current files, which also makes
   `collect_logs` meaningful for the next run.

## Chaos for the real two-machine run

On the host machine, relay to the peer's mod port:

```
py -3.14 -I tools/chaos/chaos.py relay --target <peer-ip>:47801 --profile lan --log out/chaos/lan.jsonl
py -3.14 -I tools/chaos/chaos.py call --rpc-port 53212 set_profile '{"profile":"bad_wifi"}'
```

Start at `lan` to prove the relay itself is transparent, then `bad_wifi` and `hell`. What each profile must
show:

| profile | what it proves |
|---|---|
| `lan` (0.5 ms, no loss) | the relay is transparent; `triage.py` verdict identical to a direct run |
| `bad_wifi` | chunk reassembly survives ordinary loss/reorder — this is the `DEC_STALE` path |
| `hell` (8 % loss, 10 % reorder, 5 % dup, 512 kbit/s) | the 65-datagram epoch re-baseline actually recovers, and the corpse budget keeps the snapshot inside one chunk |

A run that survives `hell` with `rejects=`/`stale=` climbing but no liveness loss is the observation the
register is waiting for.
