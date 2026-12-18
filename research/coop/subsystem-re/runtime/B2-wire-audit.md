# B2 — audit of our own sync payload against the engine

Scope: the wire the mod actually sends, field by field, against what the engine writes and when.
Inputs: `journal/00-sync-payload.md` (G3) + `data/perframe_state.tsv`, `runtime/A5-drive-vs-warp.md`,
`CORRECTIONS.md` C-006. Machine-readable ledger: **`data/b2_wire_fields.tsv` (32 rows)**.
Falsifier run: `runtime/b2_wire.py` (new; reuses `a5_dis.py` PE access).

## 0. Which file is the wire

The mod's wire is **not** in the subsystem-re tree — it is in the mod source:

| file | what it defines |
|---|---|
| `bf-coop/ref/AC4Coop/src/netstate.h` | `PlayerState` (`#pragma pack(1)`, `NET_PROTO_VER = 9`, 560 B (measured; the earlier 545 was wrong — `align(16)` members are not packed)), `EntityState`/`EntityWireHeader` |
| `bf-coop/ref/AC4Coop/src/phase1.cpp` | `CaptureLocalState` (957-1148), `ApplyRemoteState` (1152-1504), `CaptureGuards` (2263-2430), `EntitySyncTick` (2976-3079) |
| `bf-coop/ref/AC4Coop/src/net.cpp` | `Net::Send` (every frame) / `SendEntities` (20 Hz + entity delta mask) |
| `bf-coop/ref/AC4Coop/src/ship_sync.cpp` | ship transform/HP capture |

Two cadences, so "per-frame" means two different things: `PlayerState` is sent from `Phase1::OnFrame`
**every frame** (`phase1.cpp:5438`), `EntityPacket` at `SnapshotHz` = 20 Hz with a 6-frame floor
(`phase1.cpp:3038`, `net.cpp:118-121`). Sizes: `PlayerState` = 560 B by field sizes
(`matrix` 11.4 %, `ctx` 22.9 %, `blendFactors` 32.9 %); at 60 Hz that is 33.6 kB/s before entities.

## 1. Method (G3's, applied to the wire)

For each wire field: name the engine object and offset it is read from, name the engine **writer**, and
decide from the writer whether it is rewritten every tick. If no writer can be named, the field is *not*
called per-frame — that is the falsifier for this document. Result classes:

* **per-frame** — the engine rewrites the value every tick, so the peer must receive it continuously;
* **per-event** — the engine writes it on a transition/damage/context change; send on change;
* **never** — write-once, derived, diagnostic, or mod-owned; must not be streamed.

**32 of 32 wire fields classified** (`data/b2_wire_fields.tsv`, 7 columns, 32 rows). Reconciliation:
3 re-sourced (position, orientation, matrix container) + 6 removed/downgraded (curSpeed, sceneCellId,
isTransitionAction, blendCount, ctx, blendFactors quantisation) + 1 mod-owned and not on the wire
(builder id) + 22 kept = 32. The three G3 oracles are reproduced in §4 where they still apply.

## 2. C-006 re-derivation: position, heading, mode

The mod reads `s.matrix = player->m_GlobalMatrix` (`phase1.cpp:976`). `m_GlobalMatrix` is
`BaseEntity`'s member: `Object` is 4 B (vtable only), `ManagedObject` adds 4 B of flags, `m_Hierarchy`
+4, `CustomFlags` +4, then the 16-byte-aligned `Transform` → **`Entity+0x10`**
(`Scimitar/Object.h:5-6`, `ManagedObject.h`, `Entity.h:24-26`). Therefore:

| wire value | current source (byte) | correct source (byte) |
|---|---|---|
| position | `Entity+0x40/+0x44/+0x48` (M41..M43) | **`CC+0x1A0`** (vec4, xyz) |
| heading / orientation | `Entity+0x10..+0x3C` (rows 0-2) | **`CC+0x1C0`** (quaternion, 16 B) |
| mode | *not on the wire* | if added: **`CC+0x5A0`** (byte), never `+0x168` |

Evidence, re-read from the PE for this audit (`py a5_dis.py dump 0x7C7DA0`):

```
007C7FC7  0f2896a0010000   movaps xmm2, xmmword ptr [esi + 0x1a0]     ; translation
007C7E88  0f2896c0010000   movaps xmm2, xmmword ptr [esi + 0x1c0]     ; orientation (quat)
007C8086  8b4018           mov eax, dword ptr [eax + 0x18]             ; eax = [[CC+0x510]+0x18]
007C8089  0f2900           movaps xmmword ptr [eax], xmm0              ; live 4x4 row 0
007C8090  0f294010         movaps xmmword ptr [eax + 0x10], xmm0       ; row 1
007C8094  0f295020         movaps xmmword ptr [eax + 0x20], xmm2       ; row 2
007C8098  0f295830         movaps xmmword ptr [eax + 0x30], xmm3       ; row 3 (translation)
007C809C  c6863d05000001   mov byte ptr [esi + 0x53d], 1
```

`esi` is the `CharacterController` (the function is reached from `FUN_007c9970`'s tail), so
`+0x1A0`/`+0x1C0` are **CC-relative**, while the mod's `+0x40` is **Entity-relative** — same number,
different object. That is the trap C-006 records, and it is still live in the wire code.

**Named writers of the corrected fields** (this answers the "name the writer" requirement):

| field | writer | proof |
|---|---|---|
| `CC+0x1A0` (translation) | `FUN_007c8c40` (8 stores) | writes `+0x1A0..+0x1AC` from a vec4, then sets `+0x547=1`; `FUN_007c7da0` tests exactly `+0x547` at `007C7E14` |
| `CC+0x1C0` (quat) | `FUN_007c8cb0` (trace-based matrix→quat, `SQRT`/`divps`) | writes `+0x1C0..+0x1CC`, sets `+0x545`/`+0x543`, both tested by `FUN_007c7da0` |

So the transform is **produced** by the pose-set path (`007c8c40`/`007c8cb0`), **pushed** every call of
`007c7da0`, and the mod reads a different (entity) copy. The mod's entity matrix has only two named
writers: the constructor `FUN_00637AB0` and `FUN_0063c2d0` via `SetGlobalMatrixInternal` (`FUN_00528200`)
— the teleport path. **No per-frame writer of `Entity+0x10` was named**, so the wire's per-frame
position claim currently rests on an unproven copy. That is a finding, not a guess:

> *Falsifier for the other direction:* any write to `Entity+0x10` (4-byte HW write BP on `Entity+0x40`)
> during a normal walk whose stack is **not** `FUN_007c7da0`/`FUN_007c8c40`. A corpus sweep for
> functions writing ≥8 of the 16 matrix lanes returns **561 functions**, so static attribution cannot
> settle it; the BP is the cheap settle (`b2_wire.py entity10` prints the 561).

**Mode.** `+0x5A0` is not in the wire at all. G3's `+0x168` was `in_ECX[0x168]` with `int*` base
(= `+0x5A0`); A5's correction holds and is re-confirmed by `a5_dis.py touches` (`007C99B7` read,
`007C99C7` write, `007C9CB3` compare — all `[esi+0x5a0]`). The wire carries proxies instead:
`contextId` (AIActor context), `curMvt`/`destMvt`, `humanGroundStage`. If the mode byte is ever synced,
send it as `CC+0x5A0`, one byte, per-event (it only selects whether `FUN_007c8100` runs at all).

## 3. Redundant / removable fields

| field | bytes | why it should not be on the wire as-is |
|---|---|---|
| `matrix` | 64 | derived container; receiver only uses xyz + 3×3. Send `CC+0x1A0` (12 B) + `CC+0x1C0` (16 B) = 28 B. |
| `ctx` (ContextBlock) | 128 | fixed 128 B union sent every frame; all-zero outside Swim. Gate on `contextId` (23.5 % of the packet). |
| `blendFactors[46]` | 184 | 33.8 % of the packet for a value that is only meaningful when the peer needs the exact gait; quantise to u8 or send only when `contextId != GROUND`. |
| `curSpeed` | 4 | the mod's own log says `m_CurSpeedRatio` reads 0 on this build (`phase1.cpp:981`); it sends a constant. |
| `sceneCellId` | 4 | captured (`phase1.cpp:974`), never read on the receive side. Diagnostic only. |
| `isTransitionAction` | 1 | capture diagnostic; Apply reads the puppet's own `+0x258` instead. |
| `blendCount` | 1 | receiver already clamps to its own `GetBlendFactorCount` (`phase1.cpp:1462`). |
| `sceneKey` | 4 | per-event; belongs in a hello/spawn packet, not every frame. |
| `builder id` | — | **not on the wire** and must stay off it: engine-assigned once (`HandleContainer::m_ObjectID`, `phase1.cpp:470`; archive ini `SpawnBuilderId = 0x7815F7672`). If peers must agree, once per spawn. |

## 4. Oracle reproduction

**(a) G3 oracle (a) — `FUN_007C88C0` consumes what `FUN_007c9970` produces: PASS as data flow, FAIL as
payload.** Re-ran `py a5_dis.py touches`; the true read count in the pair is **3 of 3**:
`007C99B7` and `007C9CB3` read `+0x5A0`, `007C9B2E` reads `+0x50`; `+0x40` is read **0 times** inside
`FUN_007C88C0`. `+0xA0` store count in the CC set is **12 of 12**: 9 in `FUN_007c8100`, 1 in
`FUN_007C88C0` (`007C8970`), 1 in `FUN_007c9970` (`007C9C85`), and 1 in `0x007C9CF0`
(`007C9E78`, the corpus-absent wrapper). Sizes and the `+0x40`/`+0x50` role are unchanged from A5, so
the 26 B payload stays withdrawn.

> Tool caveat found while reproducing: `a5_dis.py touches` labels `test byte [ecx+0x40],3` and
> `cmp byte [esi+0x5a0],0` as `STORE` (memop() treats operand 0 as a destination for every mnemonic),
> and it attributes `007C9E78` to `FUN_007c9970` because `iter_fn` runs to the next corpus marker.
> Both are exactly the two traps A5 §0 and C-006 warn about; count reads from the mnemonic, not the label.

**(b) CameraProxy `0x02ABE4D0` → `+0x1C` frame delta: PASS (read side only).** Reproduced:

```
0073730D  a1 d0e4ab02        mov eax, dword ptr [0x2abe4d0]
00737312  8b4804             mov ecx, dword ptr [eax + 4]
0073731D  f30f10410c         movss xmm0, dword ptr [ecx + 0x1c]
```

Writer still unidentified (A5 and G3 both say so); the value is machine-local, so it never goes on the
wire. Count: 1 of 1 read sites.

**(c) Entity 4×4 at `+0x10`, written at construction: PASS.** Reproduced (`py a5_dis.py dump 0x637AB0`):

```
00637B0A  0f2805a0e5ab02   movaps xmm0,[0x2abe5a0]   00637B11  0f294010   movaps [eax+0x10],xmm0
00637B15  0f2805b0e5ab02   movaps xmm0,[0x2abe5b0]   00637B1C  0f294020   movaps [eax+0x20],xmm0
00637B20  0f2805c0e5ab02   movaps xmm0,[0x2abe5c0]   00637B27  0f294030   movaps [eax+0x30],xmm0
00637B2B  0f2805d0e5ab02   movaps xmm0,[0x2abe5d0]   00637B32  0f294040   movaps [eax+0x40],xmm0
```

4 × 16 B = 64 B at `+0x10..+0x4F`, from the cached identity block seeded from `0x1E5A410..440`.
Count: **4 of 4** row stores; no tick in G3's 8-task closure rewrites them. This oracle passing is
*why* the mod's `matrix` source is wrong for a moving character: it is the construction default unless
`SetGlobalMatrixInternal` overwrites it.

## 5. Falsifier run (the check that would overturn §2)

Claim under test: "`+0x40`/`+0x50` are not the transform; `+0x1A0`/`+0x1C0` are." It would be falsified
by any access to `+0x1A0`/`+0x1C0` inside the three functions that own the `+0x40`/`+0x50` pair, or any
access to `+0x40`/`+0x50` inside `FUN_007c7da0`. `py b2_wire.py fields` output:

```
# fn	+0x40/+0x50 (r/w)	+0x1A0/+0x1C0 (r/w)
FUN_007c7da0  (transform push: CC -> [CC+0x510]+0x18)  	2/0		2/0
FUN_007c9970  (per-frame CC update, tail-calls 7da0)   	6/2		0/0
FUN_007C88C0  (history-ring pusher, vtable +0x74)      	3/0		0/0
FUN_007c8100  (+0xA0 accumulator producer)             	3/0		0/0
# TOTAL +0x40/+0x50 r/w = 14/2 ; +0x1A0/+0x1C0 r/w = 2/0
```

Reading the rows: **0 of 3** producer/consumer functions touch `+0x1A0`/`+0x1C0`; `FUN_007c7da0`
touches them twice and `+0x40`/`+0x50` never. The 14 "reads" include three different-object cases the
raw count cannot separate (`007C8A56 [ecx+0x50]` with `ecx=[esi+0x2C]`, `007C804B/8060 [edi+0x48/4c]`,
and the `+0x5C` handle field hits), which is why the per-site dump is printed by the script. The claim
survives: the payload pair is a sway/notify pair, the transform is `+0x1A0`/`+0x1C0`.

## 6. What this changes in the payload

Corrected minimal per-tick payload for a replicated character:

```
pos  CC+0x1A0  vec4   -> 12 B on the wire (or 16 B if you keep w)
quat CC+0x1C0  quat4  -> 16 B (i16 quat = 8 B)
mode CC+0x5A0  u8     -> 0 B today (per-event, only if it must be mirrored)
dirty CC+0x53D u8     -> 0 B on the wire: sender-side gate ("did it move"), not a recipient input
ground intent: contextId + destSpeed + heading + blendFactors (per-frame) + action event bundle
```

That is 28 B of transform instead of the 64 B matrix, and drops 128 B of `ctx` on non-swim packets:
560 B → ~396 B worst case, ~268 B on the common ground packet. The `+0x40`/`+0x50` pair and the `+0xA0`
accumulator must **not** be added to the wire at all — A5's `drive-only` test says writing them does not
move the character; feeding `+0x1A0`/`+0x1C0` (or the node matrix) does.

## 7. Open items (with the probe that settles each)

1. **Is `Entity+0x10` refreshed from the node matrix every frame?** 4-byte HW write BP on `Entity+0x40`
   for one walking frame; log the top of stack. If all hits are `FUN_007c7da0`→copy, the current source
   is merely one frame stale; if there are no hits while the player moves, the wire has been sending a
   construction-time position and only *appeared* to work via the apply path.
2. **Writer of `HumanGroundData::m_DestHeading`** (`*(Human+0x160)+0x30`). Not named here; it is an
   input field, so the "per-frame" label rests on the capture logs, not a named store. HW BP on that
   dword while running.
3. **`CC+0x1C0` vs the node matrix basis.** If a live read of `[[CC+0x510]+0x18]` differs from the
   `+0x1C0` quat under roll/lean (the shuffle soup blends the node's own `+0xA0..0xD8` when
   `+0x547==0`), read the node matrix instead: translation `node+0x30`, basis `node+0x00`.
4. **`blendFactors` in ground context.** A/B the puppet with 46 floats vs `destSpeed` only; if the FSM
   reconstructs the gait, 184 B/packet can go.

## 8. Files

* `data/b2_wire_fields.tsv` — 32-row ledger (field, source_offset, class, per-frame?, engine_written?, verdict, notes).
* `runtime/b2_wire.py` — `fields` (falsifier counts), `oracles`, `entity10` (561-function sweep).
