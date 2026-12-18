# Wire audit — F4 (layout vs python model), X18 (incoming validation), X4 (versioning), X13 (entity kinds)

> **Correction banner (2026-11-08):** the claim below and in §3/§4 that the player lane "never compares `protoVer`" is **false** — the player lane is gated on `peerProto == NET_PROTO_VER` in `RecvThread` (`net.cpp:504-509`), counted in `g_rxProtoMismatch` and logged; the body is left unchanged, see `ops/evidence/ledger-claim-verification.md` §1.

Date: 2026-11-08 · static only (no game, no IDA). Sources read in full:

| file | what it is |
|---|---|
| `ref/AC4Coop/src/netstate.h` (183 lines) | struct layouts + constants — **the authority** |
| `ref/AC4Coop/src/HookMath.h` (lines 1–90) | `Transform` / `Vector4` alignment (the reason the layout is 560 and not 545) |
| `ref/AC4Coop/src/net.cpp` (605 lines) | the receive thread, the validator, encode/decode |
| `ops/tools/peer9.py` (586 lines) | the synthetic peer's independent python model |

Machine check: `ops/tools/wire_model_test.py` (new). Exit 0 = the three descriptions agree,
exit 1 = drift with the first divergent field printed. `--self-check` proves the comparator
fires on injected drift (size / order / offset / missing field).

```
py -3.14 ops/tools/wire_model_test.py
py -3.14 ops/tools/wire_model_test.py --self-check
```

---

## 1. Field diff — `netstate.h` vs `peer9.py`

### 1.1 Verdict

**`PlayerState`: 48 fields, 560 bytes, no wire-affecting mismatch.** Names, order, sizes and
byte offsets agree field for field. Computed from the header with MSVC rules
(`#pragma pack(1)` caps *natural* alignment at 1; an explicit `__declspec(align(16))` member
keeps 16), the layout is:

| # | field | C type | size | offset |
|---|---|---|---|---|
| 1 | magic | uint32_t | 4 | 0 |
| 2 | protoVer | uint32_t | 4 | 4 |
| 3 | seq | uint32_t | 4 | 8 |
| 4 | worldId | uint64_t | 8 | 12 |
| 5 | sceneKey | uint32_t | 4 | 20 |
| 6 | sceneCellId | uint32_t | 4 | 24 |
| — | *(implicit pad, 4 B, from `Transform`'s align(16))* | | | 28 |
| 7 | matrix | HookMath::Transform | 64 | 32 |
| 8 | curSpeed | float | 4 | 96 |
| 9 | destSpeed | float | 4 | 100 |
| — | *(implicit pad, 8 B, from `Vector4`'s align(16))* | | | 104 |
| 10 | heading | HookMath::Vector4 | 16 | 112 |
| 11–16 | isSet, sprint, breakHardOnEdge, breakHard, curMvt, destMvt | bool/bool/bool/bool/u8/u8 | 6 | 128 |
| 17–19 | contextId, subState, humanGroundStage | int32_t ×3 | 12 | 134 |
| 20–24 | weaponTotallyOut, isInTree, isOnShip, isOnOcean, doJumpToVoid | bool ×5 | 5 | 146 |
| 25–30 | stalkingZoneCount … disturbedZoneCount | int32_t ×6 | 24 | 151 |
| 31–33 | actionAlias, actionChannel, actionLayer | u32, u32, i32 | 12 | 175 |
| 34 | blendCount | uint8_t | 1 | 187 |
| 35 | blendFactors | float[46] | 184 | 188 |
| 36–39 | actionRatio, blendInLen, blendInStartFromEnd, blendInTargetStart | float ×4 | 16 | 372 |
| 40 | blendInFlags | uint16_t | 2 | 388 |
| 41 | isTransitionAction | uint8_t | 1 | 390 |
| 42 | timeScale | float | 4 | 391 |
| 43 | ctx | ContextBlock (union: `SwimBlock` = 108 B, `_reserve[128]`) | 128 | 395 |
| 44 | shipValid | bool | 1 | 523 |
| 45 | shipPos | float[3] | 12 | 524 |
| 46 | shipQuat | float[4] | 16 | 536 |
| 47 | shipHP | float | 4 | 552 |
| 48 | valid | uint8_t | 1 | 556 |
| — | *(tail pad to the struct's align(16))* | | 3 | 557 |
| | **sizeof** | | **560** | |

`peer9.py` reaches the identical table via two explicit pads (`_pad_scene 4x` at 28,
`_pad_speed 8x` at 104) and a 3-byte `_pad_tail`, so its `PLAYERSTATE_SIZE == 560` and every
offset match.

The 560 depends entirely on the two `align(16)` types — `HookMath.h:34`
`struct __declspec(align(16)) Vector4`, `HookMath.h:58` `struct __declspec(align(16)) Transform`.
Under a literal `pack(1)` with no explicit alignment the block would be 545 bytes and every
offset after `matrix` would shift by 4/12. The test encodes that rule, so a future change to
either alignment shows up as drift instead of a silent misread.

**Entity structures** (all `pack(1)`, no align(16) members):

- `EntityState` = 56 B: key 4@0, kind 1@4, dead 1@5, stage 1@6, `_pad` 1@7, pos 12@8, quat 16@20,
  actionAlias 4@36, hullHP 4@40, objId 8@44, hp 2@52, arch 2@54.
- `EntityPacket` = 7184 B = 16 B (magic, protoVer, seq, count) + 128 × 56.
- `EntityWireHeader` = 20 B = 5 × u32. Record fixed part = 16 B
  (`u32 key, u8 kind, u8 idKind, u16 mask, u64 wireId`), worst case 16 + 42 = **58 B**;
  `ENTITY_WIRE_RECORD_MAX` is 66 (see M6).
- Mask bits: `EF_ALL = 0x01FF`, `EF_OBJID = 0x100`, legal wire mask = `0x00FF` — identical on
  both sides. Emission order `POS, QUAT, ACTION, HULLHP, HP, ARCH, DEAD, STAGE` — identical.

### 1.2 Mismatches found (documentation vs code, plus one type contract)

**M1 — the Phase-2 wire prose in `netstate.h` describes a different, older record header.**
`netstate.h:156`:

> `//     u32 key, u8 kind, u16 fieldMask, then only the fields whose bit is set (fixed order below).`
> `// A field is omitted when it equals the sender's shadow copy, so a static NPC costs 7 bytes instead`
> `// of 56.`

`net.cpp:194-198` (the encoder):

```cpp
std::memcpy(out + o, &e.key, 4); o += 4;
out[o++] = e.kind;
out[o++] = idKind;
std::memcpy(out + o, &mask, 2); o += 2;
std::memcpy(out + o, &wireId, 8); o += 8;
```

16 bytes, not 7: there is an `idKind` byte and an 8-byte `wireId`. The comment's own neighbour
agrees with the code, not with the prose — `netstate.h:182`
`static const int ENTITY_WIRE_RECORD_MAX = 16 + 50;` and `net.cpp:184 size_t need = 16;`.
`peer9.py` models 16 (`struct.pack("<IBBHQ", ...)`). **The prose is stale; the code and both
models are 16.** A static NPC therefore costs ≥ 16 bytes, never 7.

**M2 — `EF_OBJID` is declared a field bit but is illegal in a mask.**
`netstate.h:169` `EF_OBJID = 1u << 8, // u64 objId`, and `EF_ALL = 0x01FF` includes it;
`net.cpp:295` rejects exactly that bit:

```cpp
if (mask & ~(uint16_t)(EF_ALL & ~EF_OBJID)) return false;
```

So `EF_ALL` is not a legal mask and objId never rides a field bit. `peer9.py:66`
(`EF_WIRE = EF_ALL & ~EF_OBJID`) documents this correctly. The enum is fine; a reader of
`netstate.h` alone would build an illegal packet.

**M3 — `kind` is documented twice, inconsistently, and value 0 is undefined.**
`netstate.h:122-123`:

> `// selects which list that index is into (0 = World::m_CharacterList, 1 = ships filtered`
> `// from m_EntityManager.m_Entities by vtable 0x01E4A128).`

`netstate.h:131`:

> `uint8_t  kind;         // 2 = guard (soldier), 1 = ship`

The first says 0 = character list and 1 = ships; the second says 1 = ship and 2 = guard, and
never mentions 0. No statement in `netstate.h` assigns a meaning to `kind == 0`, yet nothing
rejects it (§4).

**M4 — `kind == 3` (kill) is used but never declared in `netstate.h`.**
`net.cpp:41` `const uint8_t NET_KIND_KILL = 3;  // phase1.cpp:2379 KIND_KILL (wire value, unchanged)`;
`net.cpp:362` branches on it. `netstate.h`'s `EntityState` comment (`:131`) lists only 1 and 2.
`peer9.py:68-73` flags this itself:

> `kind=3 is KIND_KILL: ... Not enumerated in netstate.h's EntityState comment -- flagged.`

**M5 — the same hull-HP quantity is carried as two different C types on two lanes.**
`netstate.h:107` `float shipHP; // ship hull HP = *(float*)(GcLShip + 0xD0)`, verified against
`ops/evidence/hull-hp-found.md`; `netstate.h:138` `int hullHP; // ship hull HP (ships only; 0 for
guards) - host-authoritative damage`, and `netstate.h:164` `EF_HULLHP = 1u << 3, // i32 hullHP`.
Both are 4 bytes on the wire, so no size drift is possible — but the two lanes disagree on the
interpretation of GcLShip's hull value (float vs int). One of them must convert; which one is
not visible in these files (**UNPROVEN**, see §5). This is the exact bug class F4 exists to
catch, and the size-based test cannot catch it: it is a type-semantics mismatch, not a layout
mismatch.

**M6 — `ENTITY_WIRE_RECORD_MAX` over-reserves by 8 bytes.**
`netstate.h:182` `// key+kind+idKind+mask+id + every field (worst case)` = `16 + 50`. The 50
sums `pos 12 + quat 16 + action 4 + hullHP 4 + hp 2 + arch 2 + dead 1 + stage 1 + objId 8`, but
objId is already the record's `wireId` inside the 16-byte fixed part. True worst case is
16 + 42 = **58**. The constant is a safe upper bound; recorded so nobody "corrects" it below 58.

**M7 — `peer9.py` still prints proto 9 in three places while sending 10.**
`peer9.py:6` "Speaks the plugin's UDP wire protocol, NET_PROTO_VER = 9", `:409`
`description="AC4BF synthetic co-op peer (proto 9)"`, `:457`
`print("[peer9] bound ... proto=9 ...")`, against `:49 NET_PROTO_VER = 10` and `:47`'s
`# netstate.h:118 (10: float shipHP)`. Cosmetic — the constant on the wire is 10 and
`make_player_state` writes `"protoVer": NET_PROTO_VER` — but the banner will mislead anyone
reading a log during a version investigation. `--selftest` prints PASS either way.

**M8 — `peer9.py`'s hand-derivation comment is arithmetically stale.**
`peer9.py:99-101` derives `ctx ... 511`, `shipValid ... 544`, `valid 545`, while the field list
right below it (`_pad_scene`, `_pad_speed`, `_pad_tail`) yields 557 + 3. The **code** is correct
(560, asserted at runtime by `assert _o == PLAYERSTATE_SIZE`); the comment block is not, and it
is the block a future maintainer will trust. Same 4-byte shift at `matrix` (comment: 92,
reality: 96) and at `heading` (comment: 116, reality: 128).

---

## 2. Validation table (X18)

`net.cpp` is the only gate before state reaches `g_remote`. Everything else is the apply path
(`phase1.cpp`), which was not part of this audit.

### 2.1 What the receive path does enforce

| check | rule | where |
|---|---|---|
| player magic + exact length | `magic == 0x43344341 && n == sizeof(PlayerState)` (560) | `net.cpp:325` |
| entity magic + minimum length | `magic == 0x45344341 && n >= 20` | `net.cpp:326` |
| source address | `from.sin_addr == g_peer.sin_addr` (log once, then drop) | `net.cpp:329-339`, default `g_strictPeer = true` (`:26`), disabled by `SetStrictPeer` (`:569`) |
| entity version | `h.protoVer != NET_PROTO_VER → false` | `net.cpp:278` |
| entity count cap | `h.count > 128 → false` | `net.cpp:279`, `MAX_SYNC_ENTITIES` |
| record fixed part present | `o + 16 > len → false` | `net.cpp:288` |
| mask legality | `mask & ~(EF_ALL & ~EF_OBJID)` → false | `net.cpp:295` |
| per-field presence | `o + <field size> > len → false` for each bit | `net.cpp:301-308` |
| datagram buffer | `recvfrom(..., buf, 16384, ...)` — oversized datagrams are truncated by the OS, then fail the length checks | `net.cpp:319-322` |
| entity staleness | snapshot dropped after 3000 ms without a write | `net.cpp:528-537` |

Note the length checks are per-record and absolute against `len`, so a truncated final record
returns `false` and the **whole datagram** is discarded (no partial apply).

### 2.2 What is *not* enforced

`PlayerState` — accepted range "any bytes", because the only test is magic + size:

| field | accepted today | enforced? | note |
|---|---|---|---|
| `protoVer` | any u32 | **NO** | never compared — see §3 |
| `seq` | any u32; duplicates and regressions accepted, queued | NO | `net.cpp:346-352` |
| `worldId` | any u64 | NO | gating lives in `phase1.cpp` (UNPROVEN) |
| `sceneKey` | any u32, incl. 0 | NO | `netstate.h:37` says 0 = unknown |
| `matrix` | any 16 floats: NaN, Inf, ±1e30, all-zero | NO | `net.cpp:347` is a raw `memcpy` of the datagram; the synthetic peer's `pos=(0,0,0)` is accepted (X18's observation) |
| `curSpeed`, `destSpeed` | any float | NO | |
| `heading` | any 4 floats | NO | |
| `isSet`, `sprint`, `breakHardOnEdge`, `breakHard`, `weaponTotallyOut`, `isInTree`, `isOnShip`, `isOnOcean`, `doJumpToVoid`, `shipValid` | any byte; `bool` semantics = nonzero | NO | |
| `curMvt`, `destMvt` | any u8 | NO | |
| `contextId` | any i32; not restricted to the documented set `{2,5,6,7,8,10,30,31}` (`netstate.h:49-51`) | NO | `ctx` is then interpreted by `contextId` on the apply side |
| `subState`, `humanGroundStage` | any i32 | NO | |
| `stalkingZoneCount`, `stalkingZoneBlendedCount`, `stalkingClipCount`, `stalkingClipBlendedCount`, `stalkingClipAllowFastStalkingCount`, `disturbedZoneCount` | any i32, **including negative** | NO | if any consumer uses these as a loop bound the result is undefined (UNPROVEN) |
| `actionAlias` | any u32 | NO | |
| `actionChannel` | any u32 | NO | `netstate.h:70-73` explains 0xFFFF is a wrong value, not a rejected one |
| `actionLayer` | any i32 | NO | |
| `blendCount` | any u8; **not clamped to `BLEND_MAX` (46)** | NO | `netstate.h:76` calls it "clamped" — that clamp is on the sender |
| `blendFactors[46]` | any floats incl. NaN | NO | |
| `actionRatio` | documented `[0,1]` (`netstate.h:80`); any float accepted | NO | |
| `blendInLen`, `blendInStartFromEnd`, `blendInTargetStart` | any float; `<0 = unknown` documented (`netstate.h:86`) | NO | |
| `blendInFlags` | any u16 | NO | |
| `isTransitionAction` | any u8 | NO | |
| `timeScale` | any float, **including 0** — although `netstate.h:95` says "Default 1.0 (NEVER 0 — that freezes the anim)" | NO | the invariant is sender-side only |
| `ctx` | 128 opaque bytes | NO | |
| `shipPos[3]`, `shipQuat[4]` | any floats; quaternion not normalised | NO | |
| `shipHP` | any float incl. NaN / negative; no comparison against max HP | NO | |
| `valid` | any byte; `g_haveRemote = true` regardless | NO | `net.cpp:347` |

`EntityPacket` — beyond the packet-level checks above, per record:

| item | accepted today | enforced? | note |
|---|---|---|---|
| `key` | any u32; never bounded against the source list size | **NO** | `net.cpp:290`. Whether the apply path bounds it is UNPROVEN |
| `kind` | any u8; only `== 3` is special-cased | **NO** | `net.cpp:291`, `:362` — see §4 |
| `idKind` | any u8; `idKind == 0` → real objId, **everything else** → synthesised | NO | `net.cpp:298` `e.objId = (idKind == 0) ? wireId : 0;` — value 7 behaves like 1 |
| `wireId` | any u64 | NO | `net.cpp:294` |
| `pos`, `quat` | any floats incl. NaN | NO | `net.cpp:301-302` |
| `hullHP` | any i32 | NO | `net.cpp:304` |
| `hp` | any u16; the `0xFFFF = dead` sentinel (`netstate.h:140`) is not cross-checked against `dead` | NO | `net.cpp:305` |
| `arch` | any u16; no whitelist | NO | `net.cpp:306` |
| `dead`, `stage` | any u8 | NO | `net.cpp:307-308` |
| `epoch` | any u32; a new value wipes the rx shadow | NO by design | `net.cpp:281-284` |

### 2.3 Reject observability

There is **no reject counter and no reject log line** for a malformed or version-mismatched
entity packet. Worse, the counters and the liveness timer are updated on a path that includes
decoded-nothing:

```cpp
const bool entityOk = !entityPkt ||
    DecodeEntityPacket((const uint8_t*)buf, (size_t)n, decoded);
...
const bool heartbeatOnly = entityPkt && entityOk && decoded.count == 0;
if (!heartbeatOnly) g_lastRecvMs = GetTickCount64();   // liveness for the presence check
InterlockedIncrement(&g_rxPackets);
InterlockedAdd(&g_rxBytes, (LONG)n);
```
(`net.cpp:343-344`, `:378-381`)

`entityOk == false` makes `heartbeatOnly == false`, so a packet whose decode **failed** still
refreshes `g_lastRecvMs` and still counts in `rxPackets`/`rxBytes`. A peer sending nothing but
proto-9 entity packets looks alive in the presence check while every one of its snapshots is
dropped. The only reject that logs at all is the wrong-source-IP drop (`net.cpp:330-338`, first
occurrence only).

---

## 3. Version compatibility (X4): what happens today, both directions

### 3.1 Player lane — proto 9 is **accepted** by a proto-10 build

`net.cpp:325`:

```cpp
bool playerPkt = (magic == NET_MAGIC        && n == (int)sizeof(PlayerState));
```

That is the whole test. `protoVer` is carried (`netstate.h:34`, field 2 at offset 4) and **never
compared anywhere in `net.cpp`**. There is no other read of `protoVer` in the file for the
player lane.

Because proto 9 → 10 changed `shipHP` from `int32` to `float` (`netstate.h:118`
`// 10: float shipHP (GcLShip+0xD0); 9: compact per-field entity wire`; `peer9.py:158`
`("shipHP", "f"),   # float since PROTO 10`) **without changing its size**, `sizeof(PlayerState)`
stayed 560 and the size check cannot distinguish the two builds. A proto-9 peer's integer hull
HP is therefore reinterpreted as an IEEE-754 float at offset 552:

- old senders put e.g. `300` (0x0000012C) there → the proto-10 reader sees ≈ `4.2e-43`;
- the reverse direction (proto-9 reader, proto-10 sender) sees a small float's bit pattern as a
  huge integer.

Everything else in the struct is float/int in both versions, so position and animation state
survive; the corruption is silent and limited to `shipHP` (and to any *other* field whose type
changes in future, since nothing guards the interpretation).

Nothing is printed. The user sees a working puppet with a nonsense hull value and no log line.

### 3.2 Entity lane — proto 9 is **rejected**, silently

`net.cpp:278`:

```cpp
if (h.magic != NET_ENTITY_MAGIC || h.protoVer != NET_PROTO_VER) return false;
```

The datagram is dropped whole (`net.cpp:343-344` → `entityOk` false → neither branch at
`:346`/`:354` runs). No `dbg()` is called anywhere in `DecodeEntityPacket` (`net.cpp:274-313`),
so the log stays empty; per §2.3 the packet still bumps `rxPackets` and refreshes the presence
timer, which makes it *look* like traffic is being received.

`netstate.h:159` states the intent: "Old (proto 8) peers are rejected by the protoVer check
rather than mis-parsed." True for the entity lane — and only the entity lane.

### 3.3 Summary

| direction | player lane | entity lane | user-visible signal |
|---|---|---|---|
| peer 9 → build 10 | accepted, `shipHP` reinterpreted | rejected | none (no log; `rxPackets` still climbs) |
| peer 10 → build 9 | accepted, `shipHP` reinterpreted | rejected (same code) | none |
| peer 8 → build 10 | accepted (still 560?) — **UNPROVEN**, proto-8 layout not in the tree | rejected | none |
| peer 10 → build 10 | normal | normal | `[Net] wire codec selftest`, `[Net] entwire ...` (`net.cpp:268`, `:514`) |

There is no handshake, no negotiation, no version exchange outside the two packet headers, and
no log line on mismatch on either lane. A version mismatch is diagnosed only by observing the
behaviour.

---

## 4. Entity kinds (X13): what is handled, what happens to an unknown kind

Declared in `netstate.h`:

- `:131` `uint8_t kind; // 2 = guard (soldier), 1 = ship`
- `:122-123` `// selects which list that index is into (0 = World::m_CharacterList, 1 = ships ...)`

Handled in `net.cpp`:

- **kind 3** — the only value with a branch of its own. `net.cpp:41`
  `const uint8_t NET_KIND_KILL = 3;` and `net.cpp:360-370`:

  ```cpp
  for (uint32_t ki = 0; ki < decoded.count; ++ki) {
      const EntityState& ks = decoded.ents[ki];
      if (ks.kind != NET_KIND_KILL) { hadNonKill = true; continue; }
      ...
      g_killRing[g_killHead] = ks;
  ```

  A packet made only of kind-3 records does not touch `g_remoteEntities` (`net.cpp:371-374`)
  and is drained by `GetKillEntities` (`net.cpp:548-566`).

- **every other kind** — there is no whitelist. `net.cpp:291` reads the byte
  (`kind = in[o++];`), `:297` copies it into `e.kind`, `:310` stores the record in
  `out.ents[out.count++]`, and `:372` publishes the whole packet:

  ```cpp
  if (hadNonKill || decoded.count == 0) {
      g_remoteEntities = decoded; g_haveEntities = true;
      g_entitiesMs = GetTickCount64();
  }
  ```

  So an unknown kind (0, 4…255) is **forwarded to the apply path with the raw byte intact** —
  not rejected, not counted, not logged. `kind == 0` is the interesting case: `netstate.h:122`
  calls it the character list, `:131` never mentions it, and nothing on the receive side
  distinguishes it from 1 or 2.

What `ApplyShips` / `ApplyGuards` / `ProcessKillEvents` then do with a kind they do not know is
in `phase1.cpp`, which was **not** part of this audit — see §5. From `net.cpp` alone the answer
is: **unknown kinds are delivered, and the dispatch decision happens downstream.**

---

## 5. UNPROVEN

Stated so the next session does not read §2–§4 as complete:

1. **The apply path's kind dispatch.** `ApplyShips` / `ApplyGuards` / `ProcessKillEvents` live in
   `phase1.cpp` (referenced at `net.cpp:41`, `:155-156` comment). Whether an unknown `kind`
   is ignored, logged, or treated as a ship/guard index is not established here. X13's
   "make the apply path reject unknown kinds explicitly" is therefore **not done** — only the
   receive side is characterised.
2. **`key` bounds.** `net.cpp` never checks `key` against the size of the list it indexes
   (`netstate.h:121-124`: `key` is "the index in the host's enumeration"). An out-of-range key
   is delivered unfiltered. Whether the apply path bounds it is unverified.
3. **`worldId` / `sceneKey` gating.** `netstate.h:36-37` says the puppet is shown only when
   these match, but the comparison is not in `net.cpp` — the values are copied verbatim
   (`net.cpp:347`). The actual gate is elsewhere, unread.
4. **The effect of out-of-range player values.** `blendCount > 46`, negative `stalking*Count`,
   `timeScale == 0`, NaN in `matrix`/`blendFactors`, `contextId` outside the documented set:
   all are accepted by `net.cpp`. What a consumer does with them (OOB read, frozen anim, a
   teleported puppet) is unverified.
5. **`shipHP` float vs `EntityState::hullHP` int (M5).** Both claim to be `GcLShip+0xD0`.
   Which lane converts, and whether the entity lane's i32 is a stale pre-proto-10 encoding, is
   not determinable from these files.
6. **Proto-8 layout.** `netstate.h:159` mentions proto 8, but no proto-8 header is retained, so
   whether an 8 → 10 player packet is 560 bytes (and thus accepted, like proto 9) is unknown.
7. **That the shipped MSVC build matches this recomputation.** The test recomputes the layout
   from the declarations; it does not compile them. A `static_assert(sizeof(PlayerState) == 560)`
   in the build would close this, and would also pin M5's type question to the compiler. Not
   present in `netstate.h`.
8. **`ENTITY_WIRE_RECORD_MAX` intent (M6).** 66 is safe against a 58-byte worst case; whether
   the 8 bytes are deliberate headroom or the objId double-count is a comment question, not a
   behaviour one.
