# MEMDIFF — differential memory for AC4

Read-only tool that answers "what actually changed in memory between two states?"
by diffing live memory, not code. Static analysis tells you what *can* change a
field; a diff tells you what *does* (`RULES-RE.md` rule 7: prefer a diff over a
fourth decompile).

It never writes to the target process — the only memory operation is
`ReadProcessMemory` (no `WriteProcessMemory` anywhere). It refuses any process
that is not `AC4BFSP.exe` / `AC4BFMP.exe` unless you pass `--any`.

## Subcommands

| command | what it does |
|---|---|
| `snap --pid P --out F [--heap]` | dump every writable module section to `F`; with `--heap`, also every private committed region (heaps/stacks/VirtualAlloc — **can be GBs**) |
| `diff --a A --b B --out R [--stable]` | compare two snapshots by address; emit every changed 4-byte *and* 8-byte word, grouped by module and region |
| `watch --pid P --addr H [--format f32] --hz N` | poll known address(es) at `N` Hz and print a timestamped table (the cheap per-field diff) |
| `--selftest` | spawn a child, mutate 2 known words, and prove the diff finds exactly those 2 and not the control |

Snapshot file = one JSON header line (region index: base / size / module /
unreadable holes) followed by the zlib-compressed raw bytes. Partial
`ReadProcessMemory` reads (`ERROR_PARTIAL_COPY`) are zero-filled and recorded as
holes, which `diff` skips — a bad page never aborts the run or fabricates a
change.

AC4 is a **32-bit** process: pointers are 4 bytes, so read them with `u32`
(default) or `f32` formats.

---

## The three questions

### 1. Player entity pointer

The player-entity pointer sits in a writable section of `AC4BFSP.exe`; aboard a
ship it becomes the ship entity's heap address, on foot it points elsewhere.
Snapshot both states and diff:

```powershell
py -3.14 ops/tools/memdiff.py snap --pid <PID> --out ops/evidence/snap-foot.md
# board a ship, then:
py -3.14 ops/tools/memdiff.py snap --pid <PID> --out ops/evidence/snap-aboard.md
py -3.14 ops/tools/memdiff.py diff --a ops/evidence/snap-foot.md ^
    --b ops/evidence/snap-aboard.md --out ops/evidence/diff-foot-aboard.txt --stable
```

Scan the report's `module=AC4BFSP.exe` blocks for a `u32` word whose **new**
value is a heap address (a large `0x01xxxxxx..0x7Fxxxxxx` value that is not a
module base) — that is the pointer-sized word that changed to a heap address.

### 2. Boarding mask

Snapshot near a sinkable ship with boarding *not* offered vs *offered*, and diff
the two:

```powershell
py -3.14 ops/tools/memdiff.py snap --pid <PID> --out ops/evidence/snap-noboard.md
# position the ship so boarding is offered, then:
py -3.14 ops/tools/memdiff.py snap --pid <PID> --out ops/evidence/snap-board.md
py -3.14 ops/tools/memdiff.py diff --a ops/evidence/snap-noboard.md ^
    --b ops/evidence/snap-board.md --out ops/evidence/diff-board.txt --stable
```

The boarding flag is the word in the ship object's region that flips between the
two states; `--stable` drops heap churn so the real toggle stands out.

### 3. Hull damage source (`GcLShip+0xD0`)

Once you know the ship object base (`[ShipDump]` log from the ASI, or question 1
above), watch the hull field at `base+0xD0` at 20 Hz while taking one shot:

```powershell
py -3.14 ops/tools/memdiff.py watch --pid <PID> --addr 0x<SHIP_BASE + 0xD0> ^
    --format f32 --hz 20 --seconds 6
```

Take a single cannon hit mid-capture. The hull float steps once at the hit
frame; the timestamped table gives you the exact frame, which you then match to
the writer (via `xrefs_to` on the field) to identify the damage source.

---

## Notes / limits

- `--heap` snapshots are only as big as the process is; for the game they can be
  GBs and the blob is built in memory before zlib compression — run it against a
  paused/quiet game or target a region you already know with `watch`.
- `diff` compares the **intersection** of region bases; a region that appears in
  one snapshot only (new allocation / unloaded module) is skipped, not reported.
- `--stable` drops changes whose numeric delta is ≤ `--stable-delta` (default
  `0x1000`) in non-module (heap/private) regions only.
- The previous ship-watcher was renamed to `memdiff_shipwatch.py` to make room
  for this general tool; its `[ShipDump]`-log consumers are unchanged.
