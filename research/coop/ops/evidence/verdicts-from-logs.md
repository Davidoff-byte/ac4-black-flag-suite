# Verdicts recovered from captured run logs (2026-11-08)

Scope: the five claims demoted to `STATUS-TRUTH.md` §6 because no evidence *file* carried a verdict
sentence. For four of them a captured run log does carry one.

All quotes are verbatim from `phase1_log_*.txt` in the live capture folder
`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\` (read-only; nothing in the game folder
was touched). Line numbers are 1-based against the file as it stands on disk, and were re-read for this
document. `ops/evidence/RUN-2026-10-29-killworks/phase1_log_12372.txt` is an in-repo copy of the 12372
capture (partial — 470 386 of 597 593 bytes) and is cited where the quoted line survives in it.

Rule applied: a line counts only if it states the **outcome** (`bound==sent`, `rx>0`, `applied`, a
show/hide decision). A line that only shows the code path ran does not count.

| # | claim | verdict |
|---|---|---|
| 1 | C14 identity binding | **TRACEABLE** (narrow — see caveat) |
| 2 | UDP peer link | **TRACEABLE** |
| 3 | Puppet spawn / position mirror | **TRACEABLE** |
| 4 | Enemy targeting / filtering | **NOT TRACEABLE** |
| 5 | World / scene gate | **TRACEABLE** |

---

## 1. C14 identity binding — TRACEABLE (narrow)

`phase1_log_28764.txt` (build `[Build] … commit=8d4d3d0 tree=clean`), line 289:

```
[Sync] bind sent=12 bound=12 unmatched=0 meanErr=0.01 maxErr=0.13
```

Every record that was sent resolved to a body: `bound == sent`, `unmatched=0`, mean positional error
0.01 m. That is the outcome the "READY — PROVEN LIVE" claim rests on, on a non-zero sample.

Two caveats, both from the same file, and both must travel with the claim:

- The run had **no peer**: line 181 reads
  `[Net] stats tx=303 pkt, 169680 B, 0 ent  rx=0 pkt, 0 B  |  33.1 kB/s up, 0.0 kB/s down  |  mirror ok=0 nobod=0 steal=0`
  and line 189 reads
  `[Net] WARNING: 10 s of tx with rx=0 - peer not running, wrong PeerIP/port, firewall, or proto mismatch`.
  So this proves the resolver binds every record **locally**; it does not prove a peer ever received them.
- The widely-quoted `sent=51` figure is **not** a success line. The only `sent=51` capture on disk,
  `phase1_log_26972.txt:4135`, reads:

  ```
  [Sync] bind sent=51 bound=0 unmatched=51 meanErr=0.00 maxErr=0.00
  ```

  The same failure shape appears at `phase1_log_2348.txt:626` (`sent=30 bound=0 unmatched=30`),
  `phase1_log_28684.txt:402` (`sent=22 bound=0 unmatched=22`) and `phase1_log_26264.txt:522`
  (`sent=3 bound=0 unmatched=3`). `bound=12` is the one success in the corpus.

Interpretation: the identity resolver is exercised and can bind 100 % of its records; the `51/51` wording
in the older docs was a transcription error of a `51/0` line.

## 2. UDP peer link — TRACEABLE

Same file, `phase1_log_26972.txt` (build `commit=cb40135`), lines 79–81 — the configuration and the
receiver's counter:

```
[Net] cfg enabled=1 peer=127.0.0.1 local=47801 peerPort=47802 strictPeer=1
[Net] stats tx=0 pkt, 0 B, 0 ent  rx=4150 pkt, 1242925 B  |  0.0 kB/s up, 8.3 kB/s down  |  mirror ok=0 nobod=0 steal=0
```

`tx=0` with `rx=4150 pkt / 1 242 925 B` cannot be a self-echo: this process received 1.2 MB while sending
nothing, so the bytes came from the other instance. Later in the same run it is bidirectional, line 287:

```
[Net] stats tx=78 pkt, 43680 B, 0 ent  rx=196 pkt, 58702 B  |  8.5 kB/s up, 11.4 kB/s down  |  mirror ok=0 nobod=0 steal=0
```

and `phase1_log_17924.txt:478` (build `commit=cb40135`) shows the same under load:

```
[Net] stats tx=352 pkt, 194138 B, 723 ent  rx=69 pkt, 38640 B  |  37.9 kB/s up, 7.5 kB/s down  |  mirror ok=0 nobod=0 steal=0
```

On `[Net] up: bound:<p>`: it is genuinely absent from every log on disk — but that is a **logging
transport** fact, not a link fact. Line 78 of the same file says why:

```
[Net] init=1  (bound/peer line goes to OutputDebugString)
```

Interpretation: the UDP link between two instances is established and carries traffic both ways. The
`PARSER-SELFTEST.md` note about the missing `[Net] up` line stays true; it never bore on whether packets
flowed.

## 3. Puppet spawn / position mirror — TRACEABLE

Spawn, with the trigger and the resulting handle, `phase1_log_26972.txt` lines 260 and 269–270:

```
[Net] peer in world (id=000000029816CCA1) -> spawning puppet (try 1)
[Net] spawn succeeded, g_puppet=3F52CD70
[Pup] mode=position physics=0 collision=disabled
```

The spawn is driven by an id that arrived from the peer, and it yields a live entity handle — not a log
of a code path. The same run's mirror error, line 501:

```
[Smooth] frames=97 hold=0 ext=0 clamp=0 eqT=0 drop=0 wipe=0 extra=0 avgD=0.0617 maxD=0.1191
```

and `phase1_log_17924.txt:1254`:

```
[Smooth] frames=99 hold=0 ext=0 clamp=0 eqT=0 drop=0 wipe=0 extra=0 avgD=0.0607 maxD=0.0919
```

Both files had live traffic at that moment (§2 quotes), so the tracked target is the peer's reported
position. `avgD ≈ 0.061` is exactly the `avgD=0.06` figure the feature doc quotes.

Interpretation: the puppet is spawned from a peer-supplied id and its rendered position tracks the target
with a mean deviation of ~6 cm; recovery transients exist (`maxD` up to 7.3 m on a re-entry frame).

## 4. Enemy targeting / filtering — NOT TRACEABLE

**Authority for every `sent=` reading in this section:** `ops/evidence/scope-line-semantics.md` (settled from HEAD `5f4b1a5`) — `sent` is a ~5 s window cumulative, not a per-snapshot count.

Searched, and found no outcome line:

- all 196 `phase1_log_*.txt` files with mtime ≥ 2026-10-27 in the live capture folder (90.8 MB);
- every file under `ops/evidence/RUN-*/` (no match for `[Sync]`, `[Mirror]`, `[Net]`, `avgD` there — those
  copies predate the net logging or are guard logs);
- `ops/` markdown, for a quoted line.

> **HO-3 banner (2026-11-09) - read this before the block below.** `enemies=` was retired from the
> scope line in the source: it was `weapon || guardIcon`, a discriminator the same file declares dead,
> and it printed a hostile-looking number beside the real `hostile=`. A reader of this document who
> wants the hostile population must check **`hostile=`** (and `unknown=`), not `enemies=`. The seven
> capture lines below are kept verbatim as history - they were real output of the old build, and
> `enemies=0` in them is the *expected* output of a dead discriminator.

What does exist is the filter reporting **zero** enemies selected, in every run on disk:

```
phase1_log_1656.txt:257    [Sync] scope candidates=173 inRadius=173 enemies=0 sent=173 (SyncEnemiesOnly=1, SyncRadiusM=60, SyncMaxEntities=32)
phase1_log_24472.txt:291   [Sync] scope candidates=173 inRadius=173 enemies=0 sent=173 (SyncEnemiesOnly=1, SyncRadiusM=60, SyncMaxEntities=32)
phase1_log_17924.txt:266   [Sync] scope candidates=131 inRadius=131 enemies=0 sent=131 (SyncEnemiesOnly=1, SyncRadiusM=60, SyncMaxEntities=32)
phase1_log_19000.txt:155   [Sync] scope candidates=452 enemies=0 sent=0 (SyncEnemiesOnly=1)
phase1_log_19064.txt:16011 [Sync] scope candidates=174 inRadius=0 enemies=0 sent=0 (SyncEnemiesOnly=1, SyncRadiusM=60, SyncMaxEntities=32)
phase1_log_20736.txt:5092  [Sync] scope candidates=22 inRadius=0 enemies=0 sent=0 (SyncEnemiesOnly=1, SyncRadiusM=60, SyncMaxEntities=32)
phase1_log_21312.txt:158   [Sync] scope candidates=498 enemies=0 sent=0 (SyncEnemiesOnly=1)
```

Not one line anywhere reads `enemies=<n>` with n > 0. That fact alone carries the verdict, and it does
not involve `sent`.

> **Correction (2026-11-08) — the reasoning that stood here used `sent` and is now void.** It read
> `sent` as a per-snapshot emission count. Authority: `ops/evidence/scope-line-semantics.md`. The
> superseded wording, kept verbatim so history stays visible:
>
> > Worse for the claim: where `sent` is non-zero it equals `candidates`, i.e. with
> > `SyncEnemiesOnly=1` the enemy predicate selected nothing and the send set was not restricted by it
> > (173 sent with 0 enemies).
> >
> > **Missing observation:** a `[Sync] scope` line with `enemies=N`, N > 0, followed by a send/mirror
> > line whose count equals that N — i.e. the enemy predicate actually admitting a subset and only
> > that subset being mirrored. Also unexplained: `sent == candidates` in the same lines where
> > `enemies == 0`.
>
> Why it is void: `sent` is `s_scopeSent`, incremented once per packed record inside `EmitGuardEntity`
> (`phase1.cpp:3734`) and reset only once per 5 s `[Net]` stats window (`phase1.cpp:8630`, inside the
> block opened at `8515`), while `CaptureGuards` runs per snapshot (`[Net] SnapshotHz`, default 20;
> call sites `5119`/`5141`). The printed figure is a **~5 s cumulative**, ceiling ≈ `5 × 20 × 32 =
> 3200`, so `sent > SyncMaxEntities` is ordinary and `sent == inRadius` says only that the cap never
> truncated inside that window. `sent` is a **scope** number, not a filter number.

**What the verdict actually rests on, restated without `sent`:** `enemies=` was the only hostile count
the line carried, and it read `0` in every capture while `candidates=173 / 131 / 452 / 498 / 174 / 22`
were non-zero. `enemies` was incremented in the same loop as `candidates`, from `isEnemy = weapon ||
guardIcon` (`3886`), so a non-zero candidate population with `enemies=0` was a genuine negative reading
of that discriminator - and, as §7.2 of `STATUS-TRUTH.md` records, the discriminator was dead: two
vtable ids never attached to a live body. **The correct oracle today is `hostile=`/`unknown=`**, which
are counted from `HostilityToPlayer` before the gate; the `enemies=0` corpus below proves nothing
about hostility either way, because the counter could not read anything else. No line, anywhere, shows
a positive hostile count - therefore no outcome line can evidence enemy targeting.

**Missing observation (unchanged in substance):** a `[Sync] scope` line with `hostile=N`, N > 0,
followed by a send/mirror line whose count equals that N - i.e. the enemy predicate admitting a subset
and only that subset being mirrored. `sent == candidates` is *not* on this list: both are window sums,
and equality only records `inRadius == candidates` (nothing dropped between the radius gate and
emission) in those windows.

**New invariant, quoted from `scope-line-semantics.md` §4.1:**

> Invariant per window: `sent ≤ inRadius ≤ candidates`. There is no upper bound of 32 on any of the
> three; 32 bounds one capture only.

## 5. World / scene gate — TRACEABLE

`phase1_log_26972.txt` lines 156–157 — same world key, peer key unknown then known:

```
[Net] scene change: localKey=001F6C33 peerKey=00000000 -> puppet hidden
[Net] scene change: localKey=001F6C33 peerKey=001F6C33 -> puppet shown
```

`phase1_log_17924.txt` lines 401–403 and 417 — a genuine mismatch, both directions:

```
[Net] scene change: localKey=001F6C2F peerKey=001F6C2F -> puppet shown
[Net] scene change: localKey=001F6C2E peerKey=001F6C2F -> puppet hidden
[Net] scene change: localKey=001F6C2E peerKey=001F6C2E -> puppet shown
[Net] scene change: localKey=000F6C2D peerKey=001F6C2D -> puppet hidden
```

Interpretation: the gate reads the peer's scene key and makes a **discriminating** decision — equal keys
show the puppet, differing keys hide it, and the transition is re-evaluated when the key changes. This is
the outcome, not the code path.

One caveat on what "hidden" costs: in 17924 line 417 the local key `000F6C2D` differs from the peer's
`001F6C2D` only in the high byte, and the puppet was hidden rather than relocated — the gate is
conservative (any key difference hides), which is consistent with `world-transitions.md` but means
cross-world play has never been observed, only gated off.
