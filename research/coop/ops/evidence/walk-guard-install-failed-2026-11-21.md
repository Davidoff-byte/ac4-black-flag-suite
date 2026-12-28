# WalkNullGuard refused to install — cause found (one byte), and what the run that followed proves

Build: `feat/integration-1121` @ `8da9ddc`, ASI 822,784 B
sha256 `D66AD863CD116B595320863A784D6E4766E4538AD1C2D5DE49E35D94BA350645`
In-game provenance line (`phase1_log_22324.txt` / `24784.txt`):
`[Build] asi=d66ad863cd116b595320863a784d6e476e4538ad1c2d5de49e35d94ba350645 commit=8da9ddc tree=clean`

## 1. The refusal, as logged

Both copies, own file `AC4Coop_walk_guard_<pid>.log`:

```
[WalkGuard] install FAILED: sub_75A1F0 @ 0x0075A1F0:
  prologue 55 8B EC 8B 45 08 50 51, resume 8B 89 A0 00 00 00,
  epilogue(+0x19) 5D C2 04 00 -- nothing patched
```

`[AC4Coop] CFG Coop.WalkNullGuard=1` is present in both `phase1_log_*`, so the flag was read and
`Install()` ran. The absence of an `installed` line in `phase1_log_*.txt` was never evidence of
anything: the guard logs to its **own** file, as designed.

Note the refusal path is the safe one — `Install()` returns before `Hook::DetourFunc` on either site,
so **neither** function was patched.

## 2. Cause: `RESUME[1]` is `0x88`, the real byte is `0x89`

`src/walk_guard.cpp:30`

```c
const BYTE RESUME[6] = { 0x8B, 0x88, 0xA0, 0x00, 0x00, 0x00 };  // mov ecx,[ecx+0A0h]
```

The bytes the process actually read at `0x0075A1F8` are `8B 89 A0 00 00 00`.

`8B /r` is `MOV r32, r/m32`. ModRM `0x89` = `10 001 001` → mod = `10` (disp32),
reg = `001` (**ECX**), r/m = `001` (ECX+disp32). ModRM `0x88` = `10 000 001` →
reg = `000` (**EAX**). So the constant as written is `mov eax,[ecx+0A0h]`, and:

- the decompiled body is `mov ecx,[ecx+0A0h]` (the dereference the crash lands on),
- the runtime bytes are `8B 89 …`,
- the constant disagrees with both by exactly one byte.

This is the only mismatch: `PROLOGUE` (8 bytes) and `EPILOGUE` (`5D C2 04 00`) printed identical to
their constants, and `kTargets[0].epilogueOff = 0x19` resolves to `0x0075A209`, which is the
`pop ebp` in front of `retn 4`.

The stale comment on the same line (`8B 88 A0 00 00 00 = mov ecx,[ecx+0A0h]`) carries the same
error, so the typo was self-consistent and survived review.

**Consequence:** `WalkNullGuard` has never been installed in any run. Every statement about the
guard "protecting" a session so far is void.

## 3. What the same run did prove — and what it did not

Launch: host `22324`, guest `24784`, `WalkNullGuard=1 ProxySkipWalk=0 ShipMirror=1 CoordSync=1`.
Guest `phase1_log_24784.txt`:

```
[ShipMirror] stat live=3 pool=5 created=5 classMiss=0 thisPkt=3 samples=153 meanErr=0.00 maxErr=0.00
EXCEPTION count: 0
```

- **No crash dump** for either pid (WER `%LOCALAPPDATA%\CrashDumps`, window checked: none written).
- Guest created **5** proxies and was still updating them (`live=3`, 153 samples) at end of log.
- Both processes exited; nothing in the log records a fault.

So: **proxies were live in this session and the process did not fault**, with the guard absent.
That does not validate the guard and it does not exonerate the proxy either — it shows the
`L == 0` walk is **intermittent**, not deterministic. `33104` (15:55) and `20216` (16:31) both died
with `0x0035a1f8`; this session did not. Any claim of the form "X fixed the crash" needs a run count,
not one survival.

Corollary for the open question in `proxy-skipwalk-path-2026-11-21.md`: the guard is still the right
fix (it makes a known-fatal dereference harmless) but it must be installed *and* then observed to
catch hits (`[WalkGuard] null L hit n=…`) before the crash can be called handled. A session that
survives with `n=0` proves only that the sequence did not recur.

## 4. Fix

One byte in `src/walk_guard.cpp:30` — `0x88` → `0x89` — plus the comment on line 27. Then rebuild,
gate, and at the next session check for, in order:

1. `[WalkGuard] installed 75A1F0=… 75A1B0=… (null L -> return)` in `AC4Coop_walk_guard_<pid>.log`;
2. `[WalkGuard] null L hit n=N` climbing while the world still renders;
3. no `0x0035a1f8` dump.

Success requires (1) and (3); (2) is expected but its absence is not proof either way.

## 5. Resolution (commit `4a60604`)

One file, `src/walk_guard.cpp`, +6/−2. `RESUME` is now `{ 0x8B, 0x89, 0xA0, 0x00, 0x00, 0x00 }`, and the
comment above `PROLOGUE` records both addresses and the ModRM decode so the `0x88`/`0x89` confusion cannot
be re-introduced by the same reasoning.

**Target 2 was verified independently** — only target 0's bytes had ever been printed at runtime, so the
same class of typo could have been hiding there. Read from `AC4BFSP.exe.i64` (session `7fb0a209`):

| site | offset | bytes | meaning |
|---|---|---|---|
| `0x0075A1B0` | +0x00 | `55 8B EC 8B 45 08 50 51` | prologue — equals `PROLOGUE` |
| `0x0075A1B8` | +0x08 | `8B 89 A0 00 00 00` | `mov ecx,[ecx+0A0h]` — **same instruction as target 0** |
| `0x0075A1C6` | +0x16 | `5D C2 04 00` | `pop ebp; retn 4` — `epilogueOff = 0x16` was already correct |
| `0x0075A1F0` (control) | +0x19 | `5D C2 04 00` | `epilogueOff = 0x19` correct |

The duplicate misaligned `install FAILED` log call **does not exist** at this HEAD: one call, and its varargs
already match the format (`epilogueOff` and `e[0..3]` are passed). What I saw earlier was an artefact of
overlapping grep contexts, not a second copy — worth stating because I had reported it as a possible latent
crash in the guard.

Rebuilt **after** committing, so the provenance line is honest:

```
[Build] asi=6f4567cac70190551fcd24cadbaf1de397c44cae8d22f03b848cf2d49b61b8f9 commit=4a60604 tree=clean
```

ASI 824,320 B, sha256 `6F4567CAC70190551FCD24CADBAF1DE397C44CAE8D22F03B848CF2D49B61B8F9`, gate `VERDICT: OK`
exit 0. Deployed to the test install. **Not yet run** — the deployed hash is a build fact, not a result.

Note for the next evidence log: `build_info.h` is stamped at compile time, so a build taken before its
commit reports `tree=dirty` against the parent. Only the in-game `[Build] … tree=clean` line counts as
provenance; the earlier ASI `64D2DB3C…` was such a build and must not be cited as `4a60604`.

