# N3 — sail sync: implementation-ready spec (ghost ship sails match the peer)

**Status: design only. No code changed by this document.** One file written
(`ops/evidence/sail-sync-spec.md`). Everything below is anchored to the two sail evidence files, the
authority model, the proto ledger and `wire_model_test.py` — all read this session. Claims that are
inferences are marked `[inference]`; anything not established is in §8 UNPROVEN.

Sources: `ops/evidence/sail-state.md`, `ops/evidence/sail-angle-billow.md`,
`ops/evidence/authority-model.md`, `ops/PROTOCOL-LEDGER.md`,
`ops/tools/wire_model_test.py`, `ref/AC4Coop/src/netstate.h` (constant block + `PlayerState` header
comment only).

---

## 0. Answer up front

| decision | value |
|---|---|
| fields transmitted | **2**: `sailMode` (`u32`, from `*(a3+0x314)`), `sailScale` (`f32`, from `*(a3+0x320)`) |
| fields deliberately dropped | `+0xC8`, `+0xD4` (tick outputs); `+0xD0` (tick mirror); `+0xD8` (no proven visual reader); `+0xDC`, `+0xE0`, `+0xE4` (ship-class tuning, read-only in the tick); `+0x124` (no writer known) |
| transport | `PlayerState`, appended **inside the existing tail pad** (`sailMode`/`sailScale` at `+560`/`+564`; `valid` moves `+560` → `+568`). No field *before* `valid` moves, and the struct size does not change |
| `sizeof(PlayerState)` | **576 → 576** — **unchanged**: the 8 B of new fields land at `+560..+567` *inside* the 15 B tail pad that already existed after `valid@+560`, so the used total is 569 B and `round_up(569, 16) = 576` (arithmetic in §3.2) |
| `NET_PROTO_VER` | **11 → 14**, forced by **R1** (11 is spent; 12 = C2, 13 = C2-R4/N6) **and by R2**: because the size does *not* change, an 11/12/13 peer passes the length equality and would read `valid` from its old `+560`, which now holds `sailMode`'s low byte — a silent mis-decode, caught only by the `peerProto` gate. Same-bytes-different-meaning is exactly §4.2 |
| ghost-side write target | the **source**, `*(a3+0x314)` / `*(a3+0x320)` — **never** `SailManager+0xBC` |
| write cadence | **every tick, before** the original `sub_FEDC50` runs (mirror discipline) |
| entity lane | **untouched** — no `EF_*` bit, `EntityState` stays 52, `EntityPacket` stays 6672 |

The one-sentence form: **capture from the component (safe, because the mirror is a faithful copy);
apply to the source (necessary, because the component is clobbered).**

---

## 1. Minimal input set, justified from the consumers

Every `SailManager` field falls into exactly one of three classes, and the class decides everything.
Classification is from the read/write tables in `sail-angle-billow.md` §1–§2 and `sail-state.md` §4.

| class | meaning | sendable as a component write? |
|---|---|---|
| **input** | read by the tick, never assigned by the tick | yes, but only if a consumer needs it |
| **mirror** | assigned by the tick from *another object's* field | **no** — write the other object instead |
| **output** | computed by the tick from inputs + state | no — it is derived, never transmit |

| field | class | evidence | consumer | decision |
|---|---|---|---|---|
| `+0xBC` mode | **mirror** of `*(a3+0x314)` | `sub_FEDC50`: `v4 = *(a3+788); *(this+188) = v4;` | `sub_FE2CC0` (`a1[11].m128_i32[3] == 3`), `sub_FE7870` (`v9 = *(a1+188)`, `==3` / `==0` / other), `sub_FE7640` (`switch` → `0.5` / `1.0`), `sub_FE7280` (`==3` → `return 1.0`), `sub_FEDC50` (`==3` selects a branch) | **SEND** — five distinct branch sites; the only field with proven enum character |
| `+0xC4` sail scale | **mirror** of `*(a3+0x320)` | `sub_FEDC50`: `*(float*)(this+196) = *(float*)(a3+800);` | `sub_FE7640`: `v12 = *(float*)(this+196) * v11;` — multiplies the mode×angle effectiveness term | **SEND** — multiplicative; a wrong scale is a wrong sail force even at the right level, and it is a mirror so the same source-write trick applies |
| `+0xD0` target speed | **mirror** of the ship's `+0x94` (`+0x98` in mode 3) | `sub_FE7870`: `*(a1+208) = *(v27+152)` / `*(v27+148)`, assigned in **both** branches | speed model | **DROP** — clobbered identically to `+0xBC`; and both peers run the same ship class, so the source already agrees. If a probe shows it diverging, the fix is a write to the **ship** object, not the component (reserve 15) |
| `+0xD8` current speed | input (writer unidentified) | read-only in `sub_FE7870` (`v11 = *(a1+216)`, `0.0005` epsilon); no other reader proven | `sub_FE7870` only | **DROP (this increment)** — an orphan under authority-model **RULE 4** until a visual consumer is proven; also not overwritten by the tick, so it *is* technically writable — keep as the first candidate for a later increment |
| `+0xC8` accel | **output** | `sub_FE7870`: `*(a1+200) = sub_1C51E40(...) ...` | physics | **DROP** — derived |
| `+0xD4` | **output** | `sub_FE7870`: `*(a1+212) = *(a1+224) * v11;` | physics | **DROP** — pure function of `+0xE0` and speed |
| `+0xDC` clamp, `+0xE0` multiplier | input, no proven writer | read-only in `sub_FE7870`; ctor `0.0` / `1.0` | `sub_FE7870` | **DROP** — per-class tuning; both peers have the same class |
| `+0xE4` wind speed | input, no proven writer | read-only; falls back to ship `+0x9C` | `sub_FE7870` | **DROP** — same argument |
| `+0x124` sail-force scale | input, **writer unknown** | read by `sub_FE7730` (`*(float*)&*(u32*)(a1+292)`), ctor leaves it `0` | force integration | **DROP, with a warning** — see §8.2. It is in `+0x100..+0x143`, the only region with no found writer. Writing it would be guessing whether the write survives |

Result: **2 fields, 8 bytes.**

### 1.1 Why `+0xBC` must be sent even though its visual meaning is unproven

`sail-state.md` §6.4 is explicit: `0` = "no propulsion" and `3` = "a distinct branch" are proven; the
mapping `0..3 → furl..full` is not. The spec does not depend on the mapping. We replicate the peer's
value, whatever it means, because the ghost must take the *same* branch in `sub_FE2CC0`,
`sub_FE7870`, `sub_FE7640` and `sub_FE7280` as the peer did. Reproducing a branch is not the same
claim as explaining it.

### 1.2 What is deliberately *not* synced: the force

The sail force is `fabs(dot) * (1 − angleDeg/cutoffDeg) * ship[+0x48]` with `angleDeg =
acos(dot(shipDir, wind)) * 57.29578` — computed per tick from the ship's heading and **the local
wind** (`sub_FE2CC0`, `sub_FE7280`). The ghost's wind is the ghost's own wind. So even with an
identical mode and scale, the ghost's sail **force** differs from the peer's.

That is not a defect to fix here; it is the same shape as authority-model **C4** (X/Y + quaternion
remote, Z derived-local). Under **RULE 2** verb 3 the force is a **locally derived term**: the level
is remote, the force is local. Say so in the code comment, or the next reader will "fix" it by
shipping wind vectors.

---

## 2. The mirror problem

### 2.1 What `a3+788` is

`a3` is the **third argument of `SailManager`'s vtable slot `+0xB8`** (`sub_FEDC50`), the class's
per-update entry point. Proven reads on it, all in the same call:

```
v4 = *(_DWORD *)(a3 + 788);                     // a3+0x314 -> SailManager+0xBC
*(float *)(this + 196) = *(float *)(a3 + 800);  // a3+0x320 -> SailManager+0xC4
sub_FE7870(this, ..., a3, this, (float *)a3, a2);  // a3 is also sub_FE7870's `a5` ("owner ship")
```

and, inside `sub_FE7870`, `result[9].m128_f32[1]` (`= a5+0x94`) and `result[10].m128_f32[0]`
(`= a5+0xA0`) — i.e. `a5` carries floats at the offsets the **ship** object is quoted with
(`+0x94` = target-speed source for `+0xD0`). `a5[292]` (`= a5+0x124`) is read by `sub_FE7730`.

So: `a3` is an object with at least `+0x94`, `+0x9C`, `+0xA0`, `+0x124`, `+0x314`, `+0x320`, handed to
the sail component by whatever drives it. `[inference]` it is the same object `sub_1733D20(this)`
returns (the ship/watercraft), which would explain the shared offsets — **not proven**, and the spec
is written so that it does not matter (see §2.3).

**Its class is not identified.** Neither sail evidence file names it; `sail-state.md` §4a calls it
"the updater object" and stops there.

### 2.2 Can the mod reach it? Yes — as a pointer, not as a type.

No symbol, no header, no vtable name exists for it. But a detour on the slot we already have to reason
about (`0x0268A098 + 0xB8` → `sub_FEDC50`) receives it as an argument on every tick. Capturing
`a3` costs one store into a small per-`SailManager` table and needs no knowledge of its layout beyond
the two offsets that are already proven by the engine's own arithmetic.

That is the whole trick, and it is why this section is short: **the mod does not need to identify
`a3`; it needs the pointer and two verified offsets.**

### 2.3 What the receiver must write

**Write `*(a3+0x314)` and `*(a3+0x320)`, in the detour, before calling the original.**

Why this and not `SailManager+0xBC`:

1. `sub_FEDC50` assigns `+0xBC`/`+0xC4` from `a3` on **every** call. A component write is dead within
   one tick — `sail-state.md` §5 says exactly this ("Do not write `SailManager+0xBC` and expect it to
   stick").
2. Writing the source feeds the engine's own path: `+0xBC`, `+0xC4`, the `% 3` branch selection, the
   `0 → positive` transition test, and every consumer downstream all see the remote value *in the
   same tick*. This is authority-model **RULE 1** applied literally — feed the owner, never simulate
   downstream.
3. It is self-verifying: the engine guarantees `*(this+0xBC) == *(a3+0x314)` after an unmodified pass.
   Comparing the two on the first tick proves the offset assumption or refutes it (§4 step 3).

Rejected alternatives, and why:

| alternative | reject because |
|---|---|
| write `SailManager+0xBC` each tick **after** the original | the consumers run *inside* the original, so they read the stale value; the write only changes what a later reader sees, and any subsequent writer wins. It fights the writer instead of feeding it |
| write `+0xBC` once and hope | overwritten on the next update — a one-tick sail level |
| hook `sub_FE7870` instead of `sub_FEDC50` | `sub_FEDC50` also writes `+0xC4` and runs the `==3` block *after* calling `sub_FE7870`; hooking the inner function leaves those stale |
| write the **ship** object's `+0x94`/`+0x98` for target speed | `[inference]` `a3` and the ship may be the same object, but the receiver does not own the ship's tuning constants; out of scope (§1, `+0xD0`) |

### 2.4 Fields that this problem makes **unsendable**

Stated plainly, as required:

- `+0xBC` and `+0xC4` are **not sendable as component writes at all**. Any spec, test or code path
  that writes `SailManager+0xBC` on a ghost is wrong regardless of what it observes in the first
  frame.
- `+0xD0` is in the same class (mirror of the ship's `+0x94`/`+0x98`, assigned in both branches of
  `sub_FE7870`). It is dropped rather than re-sourced, because re-sourcing means writing ship tuning
  from the peer.

---

## 3. Wire change

### 3.1 Struct choice: `PlayerState`, not a new ship block

The ghost ship's body state already travels on the PlayerState lane and is applied by
`ApplyRemoteState` (`shipPos`, `shipQuat`, `shipHP` → `g_ghostSyncPos`/`g_ghostSyncQuat`/
`g_ghostSyncHP`). Sail level is the same kind of fact: **the sender's own body state**, i.e.
authority-model rows 1/6/7 — sender-authoritative, no host lane involved.

A new `SailPacket` block was considered and rejected: it needs its own magic, its own decoder, its own
identity binding (which ghost?), its own rate, and its own loss story — five new surfaces to hold one
`u32` and one `f32`, and it splits one fact across two channels, which authority-model **RULE 3**
forbids. `EntityState` was rejected too: it would need a new `EF_*` bit, a longer record, a new
`ENTITY_WIRE_RECORD_MAX` worst case, and it is the *entity* lane (guards, non-player ships), not the
sender's own ship.

### 3.2 Layout

Append at the tail so **no existing offset moves** (a mid-struct insert is what makes C3 expensive;
an append does not):

| field | type | offset | size | source on the local ship |
|---|---|---|---|---|
| `sailMode` | `uint32_t` | **`+560`** | 4 | `*(u32*)(localSailMgr + 0xBC)` (mirror of `a3+0x314`) |
| `sailScale` | `float` | **`+564`** | 4 | `*(f32*)(localSailMgr + 0xC4)` (mirror of `a3+0x320`) |
| `valid` | `uint8_t` | **`+568`** | 1 | **moves** from `+560`; it follows the two new fields and is not new |
| *(tail pad)* | — | `+569` | 7 | the unspent remainder of the pad that was already there (`+561..+575` before this change) |

**`sizeof(PlayerState)`: 576 → 576 — unchanged.**

Arithmetic, so it can be checked rather than trusted: before the change the struct used 561 B
(`valid` at `+560`, 1 B) and `round_up(561, 16) = 576`, i.e. **15 B of tail pad already existed at
`+561..+575`**. The two 4-byte fields occupy `+560..+567`, `valid` moves to `+568`, the used total
becomes 569 B, and `round_up(569, 16) = 576` because the struct's `__declspec(align(16))` members fix
its alignment at 16. **The append consumes padding; it adds no bytes.** `wire_model_test.py`'s
`c_layout` applies the same rule, so its two `576` asserts do not move.

Two cross-checks that this is the rule and not an accident:
- `netstate.h` already absorbed a 4-byte `shipClass` at `+560` exactly this way: the comment above
  `static_assert(sizeof(PlayerState) == 576)` records that it "lands at +560 inside what was 15 B of
  tail pad, so adding it does NOT grow the struct". The compiler asserts the result.
- In the tree as committed today `shipClass` holds `+560` and `valid` sits at `+564`, so there the
  sail pair goes to `+564`/`+568`, `valid` → `+572`, used 573 B, `round_up(573, 16) = 576`. Same
  answer: **576**.

> **Correction, 2026-11-08 — the `592` figure in this section was wrong.** It derived
> `round_up(584, 16) = 592` by placing the fields *after* the padded size (`+576`/`+580`) instead of
> inside the pad. That would have produced a 592-byte packet which a real 576-byte build rejects at the
> `n == (int)sizeof(PlayerState)` equality (`net.cpp:521`) — a total interop break. Authority:
> `static_assert(sizeof(PlayerState) == 576, "PlayerState wire size changed - update peer9.py and
> wire_model_test.py");` (`ref/AC4Coop/src/netstate.h:136`) plus green `wire_model_test.py` and
> `peer9.py --selftest` (576 / 52 / 6672). See §8.4 and `consistency-audit.md`.

> **Correction, 2026-11-08 (`ref/AC4Coop` commit `c3ca579`).** The claim below that a size mismatch is
> "rejected with a version-named log" was **wrong for the player lane**, and it was worse than anonymous:
> a correct-magic player datagram whose `n != sizeof(PlayerState)` was dropped *before* the
> `if (playerPkt || entityPkt)` gate and therefore incremented **no** counter at all - it was silent, not
> merely unnamed. `c3ca579` now emits a one-shot
> `[Net] player packet SIZE MISMATCH n=%d expected=%d (peer build differs; protoVer=%u)` (configured peer
> only) and increments `Net::Stats::sizeMismatch`, surfaced on the `[Net] rx rejects=... protoMismatch=...
> sizeMismatch=...` line and on the `[Health]` line (buffer 256 -> 288). The entity lane never had this
> gap: `n >= ENTITY_WIRE_HEADER_SIZE` is a minimum, so it always reaches the named
> `LogProtoMismatch("entity", ...)`; a sub-header entity datagram carries no build-difference signal.
> Authoritative correction: `PROTOCOL-LEDGER.md` 4.4 and 8.1. The body below is left as written so the
> history stays readable.
### 3.3 Proto bump: **yes — 11 → 14**

Apply the ledger's rule literally, because the obvious argument is the wrong one:

- **R2 says** a bump is needed when an old peer would **mis-decode or mis-behave** rather than
  reject. With the size **unchanged at 576**, the equality `n == (int)sizeof(PlayerState)`
  (`net.cpp:521`) is satisfied by an old peer, so it does **not** reject: it goes on to read `valid`
  from `+560`, which now holds the low byte of `sailMode` (a boolean-ish validity flag derived from a
  mode value), while the sender's real `valid` at `+568` is never read — a silent mis-decode of
  exactly the kind R2 exists for. Only the `peerProto` gate (`playerOk`, `net.cpp:547`) stops it.
  **R2 therefore forces this bump as well**, and it is the *primary* reason now that the length gate
  no longer discriminates the builds. (Same class as C2's kind-3 change.)
- **R1 forces it**: 11 is spent (`PROTOCOL-LEDGER` §2, §4.2 "current, landed, frozen"). Code may only
  be added to a number that has never left the build machine, and U6 says nobody has confirmed 11 is
  still unshipped. So a layout change at 11 is not available.
- **R3** then requires the constant and the code in one commit.
- Secondary and worth keeping: bumping converts a *size* rejection into a *version-named* rejection.
  Without the bump the operator sees an anonymous length failure; with it the ledger's own reject line
  names both numbers (`expected=14`), which is `PROTOCOL-LEDGER` §7 step 7's whole point.

**Number: 14.** 12 is C2's (§3.3), 13 is C2-R4 / N6 (§3.4, §4.4). Allocate 14 here and add the row to
`PROTOCOL-LEDGER` §4.4 / §6 when the code lands (this document is the only artifact I write, so the
ledger edit is a follow-up, not done).

Changelog comment shape, per ledger step 2 — number, structural change, meaning, in the existing
style:

```cpp
static const uint32_t NET_PROTO_VER = 14;  // 14: PlayerState + sailMode/sailScale (ghost sail level);
                                           // 11: entity chunking + worldId ...
```

**The narrow fold:** if the operator confirms (a) no build carrying 11 ever ran on a second machine
(ledger U6) **and** (b) C2 has not landed, then this change is part of 11's first ship and no bump
occurs — ledger §3.3. Default is 14; the fold needs the operator's word, not an inference from git.

### 3.4 What `wire_model_test.py` must assert afterwards

The file already derives the layout from `netstate.h` and compares it against `peer9._PLAYER_FIELDS`;
it needs no new logic, only correct expectations. Four edits, none of which loosen an assertion:

1. `peer9.py` — append **two** entries to `_PLAYER_FIELDS`: `("sailMode", "I")`, `("sailScale", "f")`,
   and shrink whatever `_pad*` entry already models the 15 B tail pad by the same 8 B (15 → 7).
   `py_player_layout` must still return **576**. If it returns anything else, the pad entry was
   mis-modelled and the assert should fail on it — do not "fix" it by moving the total.
2. `wire_model_test.py` — **the two size asserts stay `576`**: `if c_total != 576`,
   `if py_total != 576`. What must change is the *offset* the model reports for `valid`
   (`+560` → `+568`; `+572` in a tree that already carries `shipClass`), not the total.
3. `wire_model_test.py` — the literal in the print at the end of the `PlayerState` block
   (`sizeof(PlayerState) reported %d`, `576`) **stays `576`**, and the docstring's "total == 576"
   stays. Editing either to 592 is the error this section used to prescribe.
4. `SelfTestWire` (ledger §7 step 5) — the `sizeof(PlayerState)` assertion **stays `576`**, and the
   receive buffer needs `>= 576`, which `char buf[16384]` (`net.cpp:512`) satisfies with room to
   spare (§8.3); no buffer change is required.

**Do not touch** the entity-lane assertions (`EntityState` 52, `EntityPacket` 6672, header 32,
record 62, `EF_ALL` 0x01F7). Their staying green is the machine-checkable proof that the sail change
did not move the entity lane. `--self-check` must still exit 0 — it is orthogonal and must not be
edited.

---

## 4. Ghost-side write path

Two halves, and they are asymmetric on purpose (§0): **capture reads the component, apply writes the
source.**

### 4.1 Capture (local ship) — no hook needed

The mirror invariant `*(mgr+0xBC) == *(a3+0x314)` holds at the end of every update, so a *read* of the
component is guaranteed to be the value the source produced. Capture therefore does not need `a3`, a
detour, or a tick.

```
// in CaptureLocalState, after shipPos/shipQuat/shipHP
if (readable(g_localSailMgr, 0x2D0) && *(void**)g_localSailMgr == (void*)0x0268A098) {
    ps.sailMode  = *(u32*)((char*)g_localSailMgr + 0xBC);
    ps.sailScale = *(f32*)((char*)g_localSailMgr + 0xC4);
} else {
    ps.sailMode  = 0;          // "no propulsion" — the only value proven to be safe
    ps.sailScale = 1.0f;       // ctor default (dword_1E3D7B4)
}
```

`g_localSailMgr` is cached, not searched per tick: the same component-array walk the
`sail-state.md` §7.1 probe prescribes — entity `+0x60` array / `+0x66` count, first entry whose
vtable is `0x0268A098` — refreshed on ship change and invalidated on a failed vtable read.

Sending `0`/`1.0` on an unreadable component is deliberate: it is the ctor's own state for "unknown",
so the peer degrades to furled rather than to a NaN or a garbage level.

### 4.2 Apply (ghost ship) — one detour, write before the original

Install **one** detour on the class slot `0x0268A098 + 0xB8` (`sub_FEDC50`). One detour, not one per
instance, and it early-outs for every `SailManager` that is not the ghost's. Vtable-slot detours are
the mod's existing pattern for component behaviour, so this adds no new mechanism.

Order inside the detour is load-bearing:

```
detour_SubFEDC50(this, a2, a3):                       // this = SailManager*, a3 = source object
  1. if (this != g_ghostSailMgr)              -> return original(this, a2, a3)      // 1 instance only
  2. if (!readable(this, 0x2D0) || !readable(a3, 0x328))  -> return original(...)   // null/short source
  3. __try {
       if (*(void**)this != (void*)0x0268A098) -> return original(...)              // vtable gate
       if (!sailBinding.bound)          Bind(this, a3)                              // §4.3
       if (sailBinding.disabled)        -> return original(...)                     // failed proof
       if (!SampleFresh(now))           -> return original(...)                      // §4.4 release
       *(u32*)((char*)a3 + 0x314) = sample.sailMode;                                // SOURCE, not mirror
       *(f32*)((char*)a3 + 0x320) = sample.sailScale;
     } __except (EXCEPTION_EXECUTE_HANDLER) {
       sailBinding.disabled = true;  LogOnce("[Sail] apply SEH this=%p a3=%p", this, a3);
       return original(this, a2, a3);
     }
  4. r = original(this, a2, a3);
  5. __try { OracleLog(this, a3, sample); } __except (...) { }                      // §5 read-back
  6. return r;
```

Rules encoded above:

- **Write before the original.** The original is what copies `a3+0x314 → this+0xBC`, `a3+0x320 →
  this+0xC4`, evaluates `== 3`, and runs the `0 → positive` transition. Writing after it would delay
  everything by one tick and let the transition branch see the wrong `v5`.
- **Every tick, not once.** Two independent reasons: the mirror is re-derived each call (a one-tick
  write is a one-tick sail level), and the ghost's own sail-input logic may write `a3+0x314` back.
  Per-tick is idempotent and cheap (two stores).
- **Never write the local ship's source.** `this != g_ghostSailMgr` is the first check, not the last:
  writing the source behind the *local* `SailManager` would fight the player's own trim input and is
  the one way this design could corrupt local gameplay. This is authority-model RULE 1's "one writer,
  chosen by ownership" as a single comparison.
- **A failed proof disables, it does not retry.** If §4.3 fails, the binding is marked disabled for
  that `SailManager` and the ghost simply keeps its local level — a visible defect, but a safe one,
  and it logs once instead of 60 times a second.
- **No write at all on an unreadable/stale sample** — the ghost reverts to local behaviour rather than
  holding a frozen remote value forever.

### 4.3 Binding proof — the offset assumption verifies itself once

This is the guard that makes the two hard-coded offsets honest, and it is available only because of
the mirror invariant:

```
Bind(this, a3):
  modeOk  = (*(u32*)(a3+0x314) == *(u32*)(this+0xBC));
  scaleOk = F32Eq(*(f32*)(a3+0x320), *(f32*)(this+0xC4));   // 1e-6 relative, or both zero
  bound = true;  disabled = !(modeOk && scaleOk);
  if (disabled) LogOnce("[Sail] bind REJECT this=%p a3=%p src=%u/%.3f mirror=%u/%.3f "
                        "-- source offsets do not reproduce the mirror", ...);
```

If the two never agree, `a3+0x314`/`a3+0x320` are not what this document says they are, and the
correct outcome is to **stop**, not to write anyway. This is the difference between a spec and a
guess: the spec's central assumption is checked by the engine on the first tick it is used.

Caveat, stated: the comparison is sampled *inside the detour, before the original*, so it compares
`a3` against the **previous** tick's mirror, not the current one. That is exactly what makes it a
useful test — a stale-but-equal pair means the source is stable and the mirror tracked it. A single
mismatch on a legitimate mode *change* tick is possible if some other code updated `a3+0x314` between
ticks; therefore require the proof over **two consecutive ticks** before enabling, and only then
start writing.

### 4.4 Release

`sailBinding.stamp` is refreshed on each received `PlayerState`. If `now - stamp > 1.0 s`, stop
writing and log once:

```
[Sail] ghost sail RELEASE this=%p after %ums (no sail sample)
```

Rationale is authority-model **RULE 6** in spirit: a gate that holds a remote value must also be able
to release it, or a dropped peer leaves a ghost with sails stuck at full.

---

## 5. Oracle

Three tiers, strongest first (AGENTS.md ordering). Tier 1 is the gate; tier 3 is confirmation only.

### 5.1 Tier 1 — mirror equality, from the log (machine-checkable)

Two lines, both rate-limited; the second is the oracle:

```
[Sail] tx  tick=%llu mode=%u scale=%.3f mgr=%p
[Sail] rx  tick=%llu mode=%u scale=%.3f src=%p mirror=%u/%.3f ok=%d
```

- `mode`/`scale` — what the wire carried.
- `src` — the captured `a3` pointer (proves the detour bound).
- `mirror` — `*(u32*)(this+0xBC)` and `*(f32*)(this+0xC4)` read **after** the original returns. This
  is the only value that matters: it is what the five consumers will branch on next tick.
- `ok` — 1 iff the pre-write binding proof held and the stores executed.

**PASS** iff, for every sample after the first two ticks of a session:

1. `mirror == mode` (exactly, integer) and `|mirrorScale − scale| <= 1e-3` (relative) — i.e. the
   mirror reproduced what we wrote, on the ghost; and
2. on the peer, a mode change produces **exactly one** `[Sail] tx` line with a new `mode` **and
   exactly one** `[Sail] rx` line whose `mirror` follows it, within **≤ 3 network ticks**; and
3. **no oscillation**: within 30 ticks of a transition, `mirror` takes on at most the old and the new
   value, and never a third (a third value means something else is writing `a3+0x314` and we are
   fighting it).

**FAIL** signals and what each means — these are the diagnostic value of the oracle:

| symptom | meaning |
|---|---|
| `ok=0` on every line, one `bind REJECT` | the offset assumption is wrong; do not ship, re-derive `a3+0x314` |
| `ok=1` but `mirror != mode` | something writes `a3+0x314` *after* our detour, or the mirror is not sourced from `a3` on this path |
| `mirror` correct, sails visually unchanged | the level is not the visual source → see §8.1, the `+0x100..+0x143` gap becomes the blocker |
| `rx` present but `mirror` never moves and no `[Sail] tx` | the send side never sampled (local `SailManager` not found — check the vtable walk) |

### 5.2 Tier 2 — negative control (catches a design that only *looks* like a fix)

Kill the send path (or run the ghost with no peer) and confirm the ghost's `mirror` **reverts within
one tick** to the ghost's own value and stays there. If it does not revert, we are not feeding the
source — we are poking something that persists, and the mechanism in §2.3 is not what is running.

Second negative control: set the peer's mode to `0` (proven "no propulsion") and confirm the ghost's
`mirror` is `0` **and** the ghost's `+0xC8` (accel output) is exactly `0` on the same tick — the
`sub_FE7870` mode-0 early-out is the one branch with a proven side effect, so it doubles as proof
that the branch, not just the field, is being reproduced.

### 5.3 Tier 3 — visual (weakest; confirmation only, never the gate)

Both clients in the same scene, sails commanded `0 → 1 → 2 → 3` and back, screenshots at the same
timestamp on both sides:

- same sail level on the ghost as on the peer, **≤ 0.5 s** (5 ticks at a 10 Hz net tick) after the
  peer's change;
- after a release (§4.4), the ghost's sails return to its own level within **1 s**;
- no flicker *between* levels at a constant command (the `0 → positive` transition branch firing
  repeatedly would look like exactly this, and 5.1's "no oscillation" clause is what catches it in
  the log instead of by eye).

The tick rate used above (10 Hz) is the net tick, **not measured in this session** — §8.5. Convert to
frames on the day; do not quote "5 ticks" as a frame count.

---

## 6. Cost

- Wire: 8 B of payload per `PlayerState`, i.e. 16 B of struct growth once padding is counted. At the
  player tick (arithmetic, not measurement — §8.5) 10 Hz × 8 B = **80 B/s**. It rides the existing
  datagram; no new packet, no new fragmentation risk (the player lane is a single struct, far under
  MTU).
- CPU: two stores per `SailManager` update on the ghost, one pointer compare per update on every
  `SailManager`. No allocation, no locking, no per-frame component walk (the pointer is cached).
- Risk surface: one vtable slot detour, one 2-entry table, two verified offsets, one SEH block.

---

## 7. Implementation order (so the oracle exists before the fix)

1. `peer9.py` + `wire_model_test.py` + `SelfTestWire` expectations → run the test, confirm it is
   **red only on the two `PlayerState` sizes** and green on the entity lane.
2. Append the two fields to `PlayerState`, bump `NET_PROTO_VER` → 14 with the changelog comment, same
   commit (R3). Test green again.
3. `CaptureLocalState` reads `g_localSailMgr + 0xBC/+0xC4` (§4.1) and logs `[Sail] tx`. **Ship this
   alone first**: it proves the local `SailManager` is found and the values move when the player trims,
   with zero risk to the ghost.
4. Apply side: binding + proof (§4.3) with the write **disabled** — log `[Sail] rx ok=0 proof=pass`.
   This validates the offsets before any write happens.
5. Enable the two stores. Run §5.1, then §5.2, then §5.3.

Step 4 is the one that pays for itself: it turns §4.3's assumption into a logged fact before the
first byte of game state is modified.

---

## 8. UNPROVEN

Each item names what would settle it. None of these is a reason to guess; several are reasons to
stop.

### 8.1 The `+0x100..+0x143` writer gap — the main threat to this spec

`+0x124` is **read** as a sail-force scale by `sub_FE7730` and is left at `0` by the ctor, so a
per-tick writer must exist — but `sail-angle-billow.md` §4 searched the decompiled tree and a
whole-image `movss` scan and found **none** for that region, and `sub_FE2CC0`, `sub_FE7870`,
`sub_FEDC50`, `sub_FE7640`, `sub_FE7730` touch none of it. The clone (`sub_FE6E40`) does **not**
copy it, which proves the engine treats it as derived, not state.

**Consequence for this spec:** the spec's guarantee is exactly *"the sail level/mode and the sail
scale the mirror consumes"*. It cannot promise billow amplitude, furl animation, or sail curvature,
because the field that would carry them has no known writer and no known storage discipline —
writing an unowned, derived, uncopied region is the definition of guessing.

The failure mode is therefore **degraded, not corrupting**: if the ghost ends up at the right level
but with different billow, this increment is insufficient and the missing writer becomes the blocking
item (§5.1's third FAIL row names that outcome explicitly so it is not mistaken for success).

### 8.2 Whether `+0x124` in `sub_FE7730` is the `SailManager`'s field at all

`sub_FE7870` reads `a5[292]` (`a5+0x124`) and `sub_FE7730` reads `a1+292` — and `a5` in `sub_FE7870`
is the **`a3` source object**, while `a1` in `sub_FE7730` is the `SailManager` (it reads `a1+188`
mode). Either both objects genuinely carry a `+0x124`, or one of the two identifications is wrong.
If it is the **ship's** field, then the "no writer found" result is an artifact of searching
`SailManager` code, and the region is fine — the writer is in ship code. Settle by breakpointing
`sub_FE7730` and comparing `a1` against the cached `SailManager` pointer. This matters because it
decides whether §8.1's gap is real or a search-scope error.

### 8.3 The player receive path's exact check and buffer

`sail-sync-spec.md` §3.3 relies on `netstate.h`'s own comment that the receive path requires
`n == sizeof(PlayerState)`. **Settled in the ledger (§8.1), from `net.cpp`:** the check is
`bool playerPkt = (magic == NET_MAGIC && n == (int)sizeof(PlayerState));` (`net.cpp:521`) and the
socket read is `char buf[16384]` (`net.cpp:512`), not 576. With the corrected arithmetic the packet
is 576 B, so this path is not even exercised by the sail change — and because 576 == 576, the
**version** gate at `net.cpp:547` is now what rejects a mixed pair, loudly. If a future change does
grow `PlayerState`, the buffer is already 28x larger than needed and still no constraint.

### 8.4 The `PlayerState` base size on disk — SETTLED: 576

`ref/AC4Coop/src/netstate.h:136` carries the compiler's own statement, quoted verbatim:

```cpp
static_assert(sizeof(PlayerState) == 576, "PlayerState wire size changed - update peer9.py and wire_model_test.py");
```

The comment above it records that `shipClass` (`u32`) landed at `+560` inside what was 15 B of tail
pad, so adding it did not grow the struct. `ops/tools/wire_model_test.py` asserts 576 and
`py -3.14 ops/tools/peer9.py --selftest` prints `sizeof(PlayerState)=576`; the entity oracle prints
`EntityState` 52 and `EntityPacket` 6672. The disk base and both oracles agree.

The caveat that used to live here — "take the base from a green run, not from this document" —
stands as a **rule**, but its question is answered: the base is **576**, and the sail append is
absorbed by the same pad (§3.2), so the total is **576**, not 592.

### 8.5 The player tick rate

Used for the bandwidth figure (§6) and the "≤ 5 ticks" bound (§5.3). Not measured in this session
and not read from `net.cpp`. Settle by logging the interval between two `CaptureLocalState` calls, or
by reading the tick constant. Until then, quote the bound in milliseconds, not frames.

### 8.6 Whether `a3` is the object `sub_1733D20` returns

§2.1 marks this `[inference]` from shared offsets (`+0x94`, `+0x9C`, `+0x124`). It does not change the
design — the write goes through the pointer the engine hands us, not through `sub_1733D20` — but it
does change where a *future* `+0xD0` fix would live. Settle by comparing the pointers at a breakpoint
on `sub_FEDC50` entry.

### 8.7 Whether the ghost's `SailManager` update runs at all

The whole apply path assumes `sub_FEDC50` is called on the ghost ship's `SailManager` each tick. If
the ghost body's drive is disabled (`m_DriveEntity = false`, per `authority-model` C5) and the sail
component is on the driven path, the detour may never fire on the ghost — in which case the source
write has no carrier and the level must be written to the mirror **inside a hook that runs before the
consumers**, or the design needs a per-frame re-assert from a different seam. **This is the single
assumption that would invalidate §4.2**, and it is cheap to test: step 4 of §7 logs on every
`SailManager` update, so `g_ghostSailMgr` appearing in that log answers it before any write is
enabled.

### 8.8 `+0xBC` value → visual mapping

Proven: `0` = no propulsion, `3` = a distinct branch that ignores the wind angle (`sub_FE2CC0`) and
returns `1.0` effectiveness (`sub_FE7280`). **Not proven:** what `1` and `2` look like, and whether
`0..3` maps monotonically to furl → full. The spec replicates the peer's value rather than
interpreting it, so it does not depend on the mapping — but §5.3's "same sail level" expectation is
phrased as *same value*, not *same visual*, precisely because of this.

### 8.9 Whether anything else writes `a3+0x314` on the ghost

The "no oscillation" clause (§5.1.3) is the detector, not a proof of absence. If the ghost's sail
input logic runs and writes `a3+0x314` every tick, our write wins (we run before the original) but the
two writers are in a per-tick race whose ordering is only established for the one call site we hooked.
Settle by the oscillation clause and, if it fires, by moving the write into the same function that
writes it.

---

## 9. Verification status of this document

| claim | status |
|---|---|
| `+0xBC`/`+0xC4` are mirrors written from `a3+0x314`/`a3+0x320` every update | **verified** — quoted assignments in `sub_FEDC50` (`sail-state.md` §4a) |
| `+0xBC` consumer set (five branch sites) | **verified** — `sub_FE2CC0`, `sub_FE7870`, `sub_FE7640`, `sub_FE7280`, `sub_FEDC50` |
| `+0xC4` multiplies the effectiveness term | **verified** — `v12 = *(float*)(this+196) * v11` in `sub_FE7640` |
| `+0xC8`/`+0xD4` are tick outputs; `+0xD0` is a tick mirror | **verified** — assignment sites in `sub_FE7870` |
| `+0xD8` has no proven visual consumer | **verified as an absence in the read evidence**, not as impossibility (`sail-state.md` §6) |
| `sizeof(PlayerState)` stays **576** (the 8 B sail pair is absorbed by the existing tail pad; `round_up(569, 16) = 576`) | **compiler-verified** — `static_assert(sizeof(PlayerState) == 576)` at `ref/AC4Coop/src/netstate.h:136`, plus green `wire_model_test.py` / `peer9.py --selftest` (576 / 52 / 6672). §8.4 |
| proto 14 allocation | **derived** from `PROTOCOL-LEDGER` §3.3/§3.4/§4.4 reservations; the constant edit itself is a follow-up |
| old peer rejects (not mis-decodes) a longer `PlayerState` | **quoted from `netstate.h` prose**, not from the decoder — §8.3 |
| write ordering "before the original" | **derived** from the call graph (`sub_FEDC50` calls `sub_FE7870` then writes the mirror and runs the `==3` block) |
| sail *force* deliberately local | **derived** — `sub_FE2CC0`/`sub_FE7280` consume the local wind |
| ghost sail tick actually runs | **NOT verified** — §8.7, the load-bearing assumption |
| `+0x100..+0x143` writer | **NOT found** — §8.1/§8.2, the reason the scope stops at level + scale |
