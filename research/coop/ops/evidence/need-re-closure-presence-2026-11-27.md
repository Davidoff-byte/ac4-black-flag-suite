# NEED-RE closure — presence flags (2026-11-27)

Binary: `AC4BFSP.exe` (imagebase 0x400000), IDA session `4b0f0b4a` (read-only use; nothing renamed/patched).
MP: session `a779cbe8` named in the dispatch no longer exists (`idb_list`); used `754dc8cd`
(`D:\AC4-RE\ida-mp-heavy\AC4BFMP.exe.i64`) read-only for byte searches only.
All code below is quoted from `decompile`/`disasm` this session. No live run.

| # | Question | Verdict | Deciding addresses |
|---|---|---|---|
| 1 | PoseSyncApply consumer | **APPLY-VISIBLE** (later writers re-derive WORLD from LOCAL) | `0x42B970` publish, `0x431E90`, `0x8ECC20` consumer, `0x43AE00`/`0x762440` |
| 2 | PuppetChannels overlay release | `sub_4ADD10` = **hard reset, no blend**; a **real per-controller stop exists: `sub_4C7700`** | `0x4C7700`, `0x651FE0`, `0x652080`, `0x4ADD10` |
| 3 | WR-20 pad ids | candidate list = **exactly `{0}`**; pad tables are **8 slots (ids 0..7)**, unchecked writes | `0x76BF10`, `0xA0A790`, `0x7344E0`, `0x734530`, `0x1B0CC30` |
| 4 | Sight range `sub_18779F0` | **no lock in its body or its two direct callees**; two indirect vcalls unresolved → lock-free is **UNPROVEN beyond depth 1** | `0x18779F0`, `0x6F5F70`, `0x63D550` |
| 5 | Body capacity (3 extra) | **No hard cap below 8 found.** Hard caps: pad manager 8, per-world pad table 8 | `0x7344E0`, `0x1B0CC30`, `0x557580`, `0xA2D5A0` |

---

## Q1 — Pose apply consumer (`PoseSyncApply`, redirect at `0x45349C`)

### Per-frame driver order (verified)

`sub_453740` (SkeletonComponent vtable slot 44, sole data xref `0x1E41F08`), from
`spawned-body-animation.md` §3, re-read this session:

```c
sub_D587F0(this+0x104);  sub_431E90(0);  sub_453330(this);  sub_425E00(this);  sub_AC6580(this+0x104);
```

`sub_431E90` → `sub_42B970` **first**, i.e. before the compose:

```c
// sub_431E90
if ( *(_DWORD *)(a1 + 308) ) { LOBYTE(v4) = sub_42B970(a1); ... }
```

`sub_42B970` = **triple-buffer rotate + publish**, once per frame id:

```c
v2 = sub_45C1B0();                 // frame id
v3 = *(_DWORD *)(this + 708);      // +0x2C4 last-rotated frame
if ( v3 != v2 ) {
  ... *(this+312) cycles among *(this+316) / *(this+320) / *(this+324)   // +0x138 <- +0x13C/+0x140/+0x144
LABEL_10:
  if ( *(_DWORD *)(*(_DWORD *)(this + 8) + 176) ) {      // entity+0xB0 graphic node present
    v7 = sub_423260(*(_DWORD *)(this + 8));             // per-frame record (0x80 bytes)
    v8 = *(_DWORD *)(this + 312);
    *(_DWORD *)(v7 + 116) |= 4u;
    *(_DWORD *)(v7 + 100) = v8;                          // record+0x64 = the NEW +0x138
  }
  ...
  *(_DWORD *)(this + 708) = v2;
```

Then `sub_453330` tail (disasm):

```
453488 mov eax, [esi+138h]      ; dst = WORLD (the buffer just published)
45348e mov ecx, [esi+134h]      ; this = LOCAL
45349a push edx                 ; level = (+0x88 >> 6) & 7
45349b push eax
45349c call sub_769150
```

So the buffer composed at `0x45349C` **is the pointer stored in the frame record at record+0x64**.

### The consumer (verified)

`sub_423260` records live in `dword_4DD2170` (stride 0x80), allocated by `sub_8EE860`
(`"::Graphic::Init::GraphicNodeUpdater"`, two 0x60000 tables = 3072 records each).
`sub_8ECBC0` swaps current/previous at frame end (`dword_4DD2170 <-> dword_4DD2178`, `++dword_4DD2180`).
`sub_8ECC20` consumes the **previous** table:

```c
v3 = *(_DWORD *)(v2 + dword_4DD2178 + 96);              // record+0x60 = graphic node
if ( v3 ) {
  v4 = &qword_4DCF1A0[20 * (*(_DWORD *)(v3 + 36) & 0xF)];
  (*(void (__thiscall **)(int, int))v4)(*((_DWORD *)v4 + 1) + v3, v2 + dword_4DD2178);   // handler(node, record)
}
```

Swap call `0x46FF1E` and consume call `0x46FFB5` are both in the frame code at `sub_46FDF0`'s range
(xrefs). The handler table `qword_4DCF1A0` was **not** decoded → that the handler reads record+0x64 is
UNVERIFIED (the write at `sub_42B970` with flag `|=4` at +0x74 is the only writer seen).

### Later writers of `+0x138` this frame

| writer | reached from | what it does | effect on mod's LOCAL writes |
|---|---|---|---|
| `sub_43AE00` | IK job `sub_455590` (chunk at `0x453780`, `0x45383B`; job registered as data at `0x5882A5` in `sub_587F70`) and `sub_442460` (`0x44278E`) | `ecx=[esi+138h]` → `sub_759250(0, root)` writes **bone 0** of WORLD; then `sub_762440(0, WORLD=[esi+138h], LOCAL=[esi+134h], level)` **recomposes WORLD from LOCAL** | **kept** (recomposed from the same LOCAL) |
| `sub_43AE80` | `sub_488A10`, `sub_788060` | only if `(+0x88 & 0x38)==0` (compose level 0): `sub_42B970` then `sub_769150(LOCAL, WORLD, 5)` | **kept** (from LOCAL) |
| `sub_42B8B0` (inside `sub_42B970`) | rotate | `sub_769420(+0x138, +0x134, 5)` | runs **before** the compose at `0x45349C`; irrelevant |
| foot IK `sub_4CF4A0` | `sub_455590` when `+0x4C != 0` | 358 lines; calls `sub_4BBA30`, `sub_4A63E0`, `sub_4CB450`, `sub_49B540` | **UNVERIFIED** (bone store not traced) |

`sub_43AE00` disasm:
```
43ae0b mov ebx, [esi+138h]
43ae11 mov eax, [esi+134h]
43ae25 mov ecx, ebx
43ae2d call sub_759250
43ae35 push edi ; level
43ae36 push edx ; LOCAL
43ae37 push ebx ; WORLD
43ae38 push 0   ; start bone
43ae3a call sub_762440
```

**Verdict: APPLY-VISIBLE.** The redirect composes into the exact buffer published to the
GraphicNodeUpdater record; the only later WORLD writers found recompose from LOCAL `+0x134`, so LOCAL
rotations written before `0x45349C` survive. `sub_762440` callers also include `0x4A2760..0x4A2C10`
(8 small leg/limb-IK-like wrappers, reached from `sub_4B7630`, `sub_63EAC0`, `sub_63E5A0`, `sub_4AED10`,
`sub_432270`, `sub_4BB2B0`, `sub_17ACDD0`) — these also take `(WORLD, LOCAL)` but whether they overwrite
specific bones after a solve was not read.

**Implementer:** keep writing **LOCAL** (`+0x134`), never WORLD directly — a direct WORLD write would be
lost to `sub_43AE00`'s recompose. Requires entity `+0xB0` non-null (publish gate) — log it once.
Oracle: hash `[+0x138]` bones after the frame vs the sent rotations (differential, two frames).

COVERED: xrefs of `0x769150` (3: `0x4134E1`, `0x43299F`, `0x45349C`), `0x42B970` (3), `0x43AE00` (2),
`0x43AE80` (2), `0x762440` (8), `0x4DD2170/78/7C/80` (all). NOT covered: `+0x138` reads through
`[reg+138h]` on other registers (no full operand sweep), handler table `qword_4DCF1A0`, foot-IK stores,
job ordering of `sub_455590` vs slot 44 within a frame. NAMES: none used.

---

## Q2 — PuppetChannels overlay release

### `sub_4ADD10` (what the mod calls today) — hard reset

```
4add12 mov esi, ecx
4add14 push 0
4add16 lea ecx, [esi+44h]
4add19 call sub_4ACC10           ; destroy every evaluator in ctrl+0x44 (vt+0x10 dtor + free), count=0
4add26 mov [esi+10h], cx         ; current index = 0
4add2a mov [esi+28h], ecx        ; current action/evaluator = 0
4add37 cmp byte ptr [eax+0D4h], 4 ; (only if a list entry remains)
4add45 retn
```

No blend, no transition object. Engine uses it only in **"reset all controllers of a kind"** paths:
`sub_64E940` (ctrl `+0x20 == 2`), `sub_64E990` (`+0x20 == 1`), `sub_658D80` (all, then immediately
`sub_651C20(v9, 0,0,0,3,0,0)` re-targets an action). Callers of those: `sub_652080(a2=1)`/`sub_6521A0(a2=1)`.

Controller identity: DWARF (`logs\dwarf`) has `Array<Array<ActionController>>` and
`SortedArrayMap<unsigned int, ActionController*>` in ActionComponent; SP code iterates by-value
controllers with stride **124** at `*(ac+0x4C)` (3 layer arrays, `i < 0x18; i += 8`) and the key map
is at `ac+0x64` (`sub_666BB0`). That the map pointer points into those arrays is consistent with the
DWARF types but **UNVERIFIED** in SP code (map builder not read).

### The real per-controller stop: `sub_4C7700` (verified)

Engine soft path: `sub_652080(a2=0)` → for each i `sub_651FE0(i, 0, 0)`:

```
65201c mov edi, [ecx+4Ch]        ; layer arrays
652043 imul esi, 7Ch             ; ctrl = layer1.base + 124*j
65204b call sub_495700           ; ctrl's action id = *(*(ctrl+0x28)+0x2AC)
652050 cmp [ebp+arg_0], eax
65205b push edx ; arg_8
65205c push eax ; arg_4
65205d mov ecx, esi
65205f call sub_4C7700
```

`sub_4C7700` (`__thiscall(ctrl, char a3, int a4)`, `retn 8`; the `@<edi>` in the decompile is an artefact —
`push edi` at `0x4C7724` precedes any use):

```c
v5 = *(_DWORD *)(a1 + 40);                    // current action
if ( v5 ) {
  ...
  v8 = sub_4ADFB0(v5, v7, (unsigned __int8)a3 != 0 ? 2 : 0, a4, ...);   // pick exit transition
  if ( v8 ) {
    sub_4ADD50(a1);
    ... alloc 736 (sub_4BAD00) and/or 576 (sub_4ED990) blend evaluators, push, vt+0x14 init ...
    *(_WORD *)(a1 + 16) = ...;  *(_DWORD *)(a1 + 40) = 0 / new;  sub_4ADB40(a3);
  } else {
    sub_4ACC10(a1 + 68, 0); *(_WORD*)(a1+16)=0; *(_DWORD*)(a1+40)=0; ...     // == sub_4ADD10 body
  }
}
```

So `sub_4C7700` **blends the controller out** through an exit transition when one exists and falls back
to exactly the `sub_4ADD10` hard reset otherwise. 30 callers of `sub_651FE0`, 5 of `sub_652100` (layer 2
variant) — it is the engine's normal stop.

Whether a hard-reset controller **freezes the pose** is runtime-only (no evaluator → no contribution is
the expected reading, but the pose blender was not read) → **UNVERIFIED**.

**Implementer:** in `PchanApply` replace `((void(__thiscall*)(void*))0x004ADD10)(ctrl)` with
`((void(__thiscall*)(void*, char, int))0x004C7700)(ctrl, 0, 0)` — the args the engine's bulk stop
passes (`sub_652080` → `sub_651FE0(i,0,0)`). Keep `sub_666BB0` for lookup. Oracle: puppet controller's
`GetCurrentAction` alias → 0 within N frames, **and** a 2-frame `+0x134` hash for the overlay's bones
changes (not frozen). Control: same run with `0x4ADD10`.

COVERED: xrefs `0x4ADD10` (3), `0x4ACC10` (4), `0x64E940` (1), `0x64E990` (6), `0x658D80` (1),
`0x651FE0` (30), `0x652100` (5), `0x652080` (6). `known.py ActionController` = 0 hits; `ActionComponent`
= class `0x01E5CD10`. NOT covered: ActionComponent vtable slots (not walked), `sub_4ADFB0` transition
choice, pose blender. NAMES: DWARF type names only (PS3 build).

---

## Q3 — WR-20 pad ids

```
76bf10 mov eax, 1
76bf15 retn                                  ; sub_76BF10: modulus is literally 1 (not a thunk)
```

`sub_A0A790` (`ecx = dword_4DD5EDC`, disasm):

```
a0a7a7 call sub_76BF10          ; n = 1
a0a7ac mov edi, [edi+4]         ; start = [mgr+4]
a0a7af mov ebx, edi
a0a7b7 cmp ebx, edi
a0a7b9 jz  short loc_A0A7C8     ; first id: no filter
a0a816 mov [ecx+eax-1], bl      ; append id
a0a81a lea eax, [ebx+1]
a0a81f div [ebp+var_8]          ; id = (id+1) % 1 = 0
a0a824 cmp ebx, edi
a0a826 jnz short loc_A0A7BB     ; loop until id == start
```

With n = 1 the next id is always 0, so the loop terminates only when `start == 0`; for `start >= 1` it
never exits (derived from the code; consistent with the game not hanging at player registration, so at
every observed call `start == 0` — the value of `[dword_4DD5EDC+4]` was not read statically: UNVERIFIED).
**The list is exactly one byte: `{0}`.** `sub_A0D3C0` (filter, `retn 4`, ignores its id) is never reached.

`GetUnusedPadID` (`0x744CF0`): `cmp dword ptr [edi+ebx*4], 0` → when slot 0 is occupied it returns `al=0`
(`0x744D67 xor al, al`) without writing `*out`; caller `sub_18317F0` pre-zeroes → **pad 0**.

Pad tables:

```c
// sub_7344E0  PlayerPadManager ctor: 8 dwords
*this = 0; ... *(this + 7) = 0;
// sub_734530  find id of entity: loop bound 8
while ( *(this + result) != a2 ) { if ( (unsigned int)++result >= 8 ) return 0; }
// sub_734500  register (only caller sub_18317F0): *(this + a3) = a2;   -- no bound check
// sub_734510  unregister: if (*(this+a3)==a2) *(this+a3)=0;
// sub_1B0CC30 per-entity(world) record: 40 bytes = vtable + 8 slots + owner(a1) at +0x24
// sub_1B06CE0 *(_DWORD *)(result + 4 * a3 + 4) = a2;  -- slot k at +4+4k, no bound check
```

Ids **0..7** are the legal range; id 8 writes past the manager (0x20 bytes) and onto the record's owner
field `+0x24`. Registering id k (`sub_18317F0`): creates a `"local"` pad record if `sub_79E120(k,0)` misses
(`sub_7A2840`, growable array, no cap), writes behaviour `+63 = k`, world table slot k, manager slot k.
`sub_1B06D30` (19 callers) resolves "behaviour for pad id `*(x+252)`" from the world table.
XInput only polls 0..3 (`pad-and-input.md` §5) — ids 4..7 have no device behind them, which is fine for
puppets that are not meant to read input.

**Answer:** with no listed pad free the list still holds `{0}` and the original returns 0 → pad 0.
`PadIdPreferOffered=1` therefore can only ever offer pad 0 (only when the player is not registered yet,
e.g. during load) — it **cannot** produce a guest id and is harmful in that window.

**Implementer:**
1. Drop `PadIdPreferOffered` (or hard-wire it off).
2. Forced scan must start at **i = 1** (today `for (int i = 0; ...)` will hand a puppet pad 0 if the player
   is not registered yet) and stop at **i < 8**.
3. If 1..7 are all full, **fail the spawn** instead of falling through to the original (which yields 0).
4. Guests 1/2/3 → pads 1/2/3 (or any of 1..7); keep the "never serve local id" XInput guard.

MP: SP patterns `8B 7F 04 8B DF 89 45 F8 89 7D 08` (SP hit `0xA0A7AC`, control) and `83 3C 9F 00 74`
(SP hits `0x744D2A`, `0x133FD0F`) → **0 hits in MP**; MP's pad manager not located (different codegen).
MP has `MaxPlayers`/`NbPlayers` strings. MP claim: UNPROVEN.

---

## Q4 — Sight range `sub_18779F0`

```
18779f0 push ebp / mov ebp, esp / push ecx
18779f4 mov eax, [ebp+arg_0]       ; __cdecl, 1 arg: guard entity G
18779f9 jnz short loc_1877A0D
18779fb mov eax, dword_4DE6D48
1877a00 mov eax, [eax+840h]
1877a06 add eax, 20h                ; default: *(globals+0x840) + 0x20
1877a0e call sub_6F5F70             ; *(*(G+0xE8)+0x1C)
1877a2b call sub_63D550             ; per-entity override -> out
1877a37..1877a43                    ; null -> default
1877a49 retn                        ; caller cleans
```

`sub_6F5F70`: `if (a1 && (v2 = *(a1+232))) return *(v2+28); return 0;` — no lock.
`sub_63D550` (`retn 4`):
```
63d559 mov ecx, [eax+20h]
63d55e mov edx, [eax+30h]
63d568 call edx                     ; vcall #1 (unresolved)
63d56a movzx ecx, byte ptr [esi+35h]; index = *(u8*)(dword_2AC1EE0+0x35)
63d570 mov ecx, [edx+ecx*4]
63d57a mov eax, [eax]
63d57d jmp eax                      ; vcall #2 tail, writes *out (unresolved)
63d57f mov eax, 3
```

No `EnterCriticalSection`, no `sub_D587F0`, no `lock`-prefixed instruction in `0x18779F0`, `0x6F5F70`,
`0x63D550` (full disasm read). The two vcalls were not resolved → **lock-free is UNPROVEN below depth 1.**

Returns a **pointer to a per-guard perception-settings struct, never null** (global default fallback),
not a value and not per (guard,target) pair. Fields used by perception (`guard-perception-of-puppet`
L6/L7): `+0x1C` range (compared to `d²`), `+0x0C` above / `+0x10` below.

**Implementer:** call as `const float* s = ((const float*(__cdecl*)(void*))0x18779F0)(G);`
`range = *(float*)((char*)s + 0x1C)`. Since lock state is UNPROVEN, call it only from the game thread
where the engine itself calls it (11 callers incl. `sub_1039070`, `sub_100D2B0`) or cache per guard once.
Resolve the two vcalls by a single live read of `*(*(*(G+0xE8)+0x1C)+0x20)` vtable if lock-freedom matters.

---

## Q5 — Body capacity (3 extra Edward bodies)

| table | size | evidence | cap for N extra |
|---|---|---|---|
| PlayerPadManager slots | **8** | `sub_7344E0` zeroes 8; `sub_734530` `>= 8` | 7 extra (incl. player = 8) |
| per-world pad table (`sub_1B0CC30`) | **8** | 40-byte record, slot `+4+4k` | same |
| player list `dword_2AC16A0` | growable (u16 count) | `sub_557580` grow `v1/3+v1` or `+4`; all readers bound-checked (`sub_550B70`, `sub_557610`, `sub_69B1E0`, `sub_558530`) | none |
| main-player index `dword_2767724` | 1 | `sub_557580`: set to first registered if `-1`; `sub_557610` on removal of main → `0`; `sub_550B90` re-elects by `entity+92 == *(dword_2AC1630+80)` | **risk, not a cap** |
| pad records `dword_2AC08B0` | growable | `sub_7A2840` | none |
| GraphicNodeUpdater records | 3072 / frame | `sub_8EE860` (0x60000 / 0x80) | not binding |
| DuplicationManager stack (per thread, TLS+24) | 2032 B, 252-byte frames, **no bound check** | `sub_A2D5A0`: `++*(v3+2016); v6 = v3 + 252 * depth` | ~7 **nested** Begins; sequential Begin/End is fine |
| World::AddEntity | wrapper | `sub_70E860` → `sub_5A8A80(this, a2, 0xFFFF, 0)` | not read further |

**Verdict:** no fixed cap below 8 player-type registrations found on SP; 3 extra bodies fit the pad
tables (ids 1..3). Hard cap = 8 (pad id width). Risks: (a) `g_blockReg` window + forced scan from 0
(Q3); (b) if the host's body is removed while puppets are registered (reload), `sub_557610` sets the main
index to 0 = whichever body is first in the list — `sub_550B90` re-elects by `+92`, so a puppet with the
same `+92` could be elected (UNVERIFIED which `+92` a puppet carries); (c) DuplicationManager must be
`End`ed per spawn (no nesting across spawns).

**Implementer:** allow up to 3 guests; assert pad id in 1..7 and `End` after each `Duplicate`; after any
reload log `sub_550B90()` result vs the host entity.

COVERED: SP xrefs of the player list (13/14 refs), main index (all listed refs, first 19 read by name),
pad tables, DuplicationManager Begin. NOT covered: memory/streaming budget, per-Human managers beyond the
player list (crowd, AI perception target lists), MP. Absence of other caps: **UNPROVEN** (no exhaustive
sweep for `cmp reg, 2/4` bounds in human managers).

---

## Status

All five questions have a verdict. None is UNFINISHED. These are the next concrete steps for the open parts:
- Q2: run one live differential, `0x4C7700(ctrl,0,0)` vs `0x4ADD10`.
- Q4: read the vtable of `*(*(*(G+0xE8)+0x1C)+0x20)` in a live session to resolve vcall #1/#2.
- Q5: read the `+92` value of a puppet entity after a reload.

## UNVERIFIED list

1. Q1: handler `qword_4DCF1A0` reads record+0x64; order of IK job `sub_455590` vs slot 44; foot-IK stores; the 8 `sub_4A27xx` writers.
2. Q2: hard-reset controller freezes vs releases (runtime-only); key-map pointers point into the `ac+0x4C` arrays.
3. Q3: `[dword_4DD5EDC+4] == 0` (derived from the non-terminating loop for `start >= 1`); MP pad manager.
4. Q4: vcalls in `sub_63D550` (lock state below depth 1).
5. Q5: puppet `entity+92` value; caps outside the tables listed.
6. MP: no Q1/Q2/Q4/Q5 check; Q3 byte patterns 0 hits (positive control in SP).
