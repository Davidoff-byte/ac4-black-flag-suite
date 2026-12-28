# Guest crash 2026-11-21 — invalid critical-section pointer in the id resolver

**Build:** `feat/integration-1121` @ `e749e37`, ASI 819,712 B sha256 `f19b9d92…24605f`, in-game stamp
`commit=e749e37 tree=clean`. Host pid 32868 (survived), **guest pid 30168 crashed**.
**Flags:** `ShipMirror=1`, `CoordSync=1`, `SailTestCycle=1`, `GuardActionLane=1`, `CombatTimingProbe=1`.
**Dump:** `%LOCALAPPDATA%\CrashDumps\AC4BFSP.exe.30168.dmp` (94 MB). Two earlier dumps of the same shape
exist (`4536` at 14:01, `32528` on 11-20 18:27), which makes this a recurring class, not a one-off.

---

## 1. What Windows recorded

```
Faulting module : ntdll.dll
Exception       : 0xc0000005
Fault offset    : ntdll+0x541f0
WRITE_ADDRESS   : 000194d6
FAILURE_BUCKET  : INVALID_POINTER_WRITE_c0000005_AC4BFSP.exe!Unknown
```

## 2. The faulting instruction

```
775541f0  lock btr dword ptr [ecx],0      ds:002b:000194d6=????????
```

That is `RtlEnterCriticalSection` doing its atomic test on `[ecx]`, with **`ecx = 0x000194d2`** — a
garbage pointer, not a real `CRITICAL_SECTION`. The write at `+4` (`0x194d6`) is the fault.

So the crash is not a null deref and not a wild call: a **lock is being taken on an object whose lock
pointer is corrupt or freed**.

## 3. Stack (addresses only — the module's public symbols are wrong)

The resolved symbol names in this dump (`iZReverb…`, `ReadData+0x…`) are nonsense: they come from a
mismatched public PDB, not from our build. Use the addresses:

```
ntdll!RtlEnterCriticalSection+0x20
AC4BFSP 0x00d587f9
AC4BFSP 0x0066943e
AC4BFSP 0x0057e276
AC4BFSP 0x00a327a6
AC4BFSP 0x00a1db19        <- adjacent to the handle resolver (0xA1F160 / 0xA1DC00)
AC4BFSP 0x008165ce
AC4BFSP 0x0081662e
AC4BFSP 0x00f1de4b
AC4BFSP 0x00f1ded5
```

## 4. The guest's own last words, in order

```
[Net] apply seq=4462 …
[Mirror] resolver retry id=4026573359 hit=0
[IdRes] id=00000000F000A22F miss -> scan
[Net] scene change: localKey=00056DCF peerKey=000579D4 -> puppet shown
[E] ev=scene-change localKey=00056DCF world=73CA8CEE
[ShipSync] driving ghost to (-4449.0, 2813.4, 0.8)
[Net] cap action=… VEL=0.261
[Net] PUP act=50 …
[Net] cap SWITCH …
[E] ev=link-down peerMs=31 …
[E] ev=link-up peerMs=0 …
[Net] apply seq=4492 …
```

No `EXCEPTION` line and **no `AC4Coop_crashctx_30168*` file**, so the fault bypassed the mod's handler
entirely — consistent with a lock corruption rather than a guarded deref.

## 5. Working hypothesis, stated as a hypothesis

The two lines immediately before the death are the mirror's **id resolver on a miss**
(`resolver retry … hit=0`, `miss -> scan`), and the stack's deepest game frame (`0x00a1db19`) sits in
the resolver's neighbourhood. Hypothesis: the resolver takes a lock during the miss/scan path, on a
container whose lock pointer our own write has already damaged.

Not yet proven. `ops/evidence/guest-crash-dump-2026-11-21.md` is the static job that names the lock, the
object that owns it, and where the pointer would have been corrupted.

## 6. Why this matters more than the mirrors themselves

Three dumps of the same shape across two builds — `4536`, `32528`, `30168` — mean the mirror/coordinator
work is sitting on an intermittent corruption, and every "it ran for 90 s" result is provisional. The
soak question from `integration-run-2026-11-21.md` §"not proven" is now the top item.

---

## 7. Second crash, same session — parking EXONERATED (15:55)

Re-ran with `MirrorParkFar=0` (retired proxies left in place, no teleport to `y=-100000`), `ShipMirror=1`,
`CoordSync=1`, `SailTestCycle=1`, `GuardActionLane=1`. **The guest died again** — so the far-parking
teleport is *not* the trigger, and §5's "what makes it fire immediately" was wrong.

New dump `AC4BFSP.exe.33104.dmp`; different signature, same worker:

```
0x0075a1f8  mov ecx,dword ptr [ecx+0A0h]     ecx = 0      READ at 000000a0
FAILURE_BUCKET: NULL_CLASS_PTR_READ_c0000005_AC4BFSP.exe!Unknown
stack: ConcRT -> 0x00a327a6 -> 0x0057e0de -> 0x0065de0d -> 0x004adb0f -> …
```

| dump | fault | bucket |
|---|---|---|
| `30168` | `RtlEnterCriticalSection`, `ecx = 0x194d2` | INVALID_POINTER_WRITE |
| `33104` | `mov ecx,[ecx+0A0h]`, `ecx = 0` | NULL_CLASS_PTR_READ |

Both walk the **world-update worker**. The only factor unique to these runs is that the ShipMirror has
created proxy entities and left them in the world (they render, `meanErr=0.00`, `classMiss=0`). Each
feature alone has been stable across many runs.

New working hypothesis, replacing §5: **a `DuplicateShip` clone is present in a list the world update
walks, without every object that walk dereferences** — null at `+0xA0` in one symptom, a garbage lock
wrapper at `X+0x104` in the other. `ops/evidence/proxy-update-crash-2026-11-21.md` is the job naming the
list, the required fields, and what `DuplicateShip` skips.

**Practical consequence:** until that is answered, `ShipMirror=1` is not safe to leave running, and every
"mirror works" result should be read as *"the movement channel is correct while the process survives"*.

