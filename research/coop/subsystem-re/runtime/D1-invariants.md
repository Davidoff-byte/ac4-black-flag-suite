# D1 — Runtime invariants for the objects co-op touches

**Purpose.** Turn silent corruption into a logged error. For every object the co-op code can read or
write, this file gives (a) a **static** invariant that identifies the object, (b) a **dynamic**
invariant that must hold between ticks, (c) the **exact cheap expression** to evaluate inside a hook,
and (d) the **failure action**. Machine-readable twin: `data/invariants.tsv` (18 rows).

Target: `AC4BFSP.exe`, VA space, base `0x400000`, 45,056,040 bytes on disk.
`.text = 0x00401000..0x01E39A00`, `.rdata = 0x01E3A000..0x02742800`, `.data = 0x02743000..0x04E41FE0`
(read out of the section table: `d1_probe.py secs`).

Provenance tags used below:
**[IMG]** value read out of the on-disk image · **[CORPUS]** Hex-Rays text · **[DIS]** capstone decode of
the PE · **[DERIVED]** algebra over [IMG]/[DIS] · **[POLICY]** a bound *we* impose, not an engine fact.

---

## 0. Helpers, and the one thing that is *not* an invariant

```c
typedef unsigned int u32; typedef unsigned char u8; typedef unsigned short u16;

static inline u32  rd32(u32 a)            { return *(volatile u32*)a; }
static inline bool in_text(u32 a)         { return a >= 0x00401000u && a < 0x01E39A00u; }
static inline bool is_vt(u32 o)           { return o && in_text(rd32(o)); }   /* obj[0] is code */
/* the 8-byte packed vector proven for Universe by data/a3b_writers.tsv:            */
/*   { T* base @+0 ; u16 cap @+4 (low 14 bits) ; u16 count @+6 }                    */
static inline u8*  vbase(u8* v)           { return *(u8**)v; }
static inline u16  vcap (u8* v)           { return *(u16*)(v+4) & 0x3FFFu; }
static inline u16  vcnt (u8* v)           { return *(u16*)(v+6); }
static inline bool vec_ok(u8* v)          { u16 n = vcnt(v); return n <= vcap(v) && (n == 0 || vbase(v)); }
/* intrusive ring with a sentinel node {next,prev,self} (ctor: [s]=s,[s+4]=s,[s+8]=s) */
static inline bool ring_ok(u8* s)         { return s && rd32(s+4) && rd32(rd32(s+4)) == (u32)s; }
static inline bool fin(float f)           { return (*(u32*)&f & 0x7F800000u) != 0x7F800000u; }
```

**Failure-action vocabulary.** `L1 skip-frame` = drop this frame's sync for that object, keep running.
`L2 disable-object` = stop touching that object for the session and log ERROR once. `L3 stop-mod` =
a structural precondition is broken; disarm netcode, log ERROR, never write.

> **Not claimed:** none of these checks proves the object is *semantically* the one we think it is;
> they prove it is still the object we bound to at boot (same allocation, same vtable, same
> self-relations) and that its containers are still internally consistent. That is what catches
> aliasing, rebinding, double-release and stale pointers — the three freeze/crash modes in the plan.

---

## 1. `Engine::Init` component block — `0x02ABECBC`, 0x770 bytes, vt `0x01E445A8`

**Static.** `0x02ABECBC` is a *cell holding a pointer*, not the block itself. Engine::Init does
`uVar4 = alloc(0x770, 0x10); uVar4 = FUN_0047f6d0(); DAT_02abecbc = uVar4;` [CORPUS
`part_00005.c:16175-16176`]. The ctor's first store is `mov [esi],0x1e445a8` **[DIS `0x0047F6D9`]**.

```c
u8* blk = *(u8**)0x02ABECBC;                       /* boot: pin this */
bool ok = blk && ((u32)blk & 0xF) == 0             /* 0x10-aligned alloc  */
       && rd32(blk) == 0x01E445A8u;                /* vtable dword at +0  */
```
**[IMG] independent confirmation of `0x01E445A8`:** the table is *one slot* long and is immediately
followed by the string `"::Engine::Init"` — an unambiguous fingerprint of this exact address:

```
01E445A8  0047F920     <- slot0, in .text
01E445AC  6E453A3A     <- "::En"
01E445B0  656E6967     <- "gine"
01E445B4  6E493A3A     <- "::In"
01E445B8  00007469     <- "it\0\0"
leading_text_slots = 1   (so do NOT validate this one by slot count)
```

**Dynamic — the alias set.** The 14 members are constructed *in place* (`lea ecx,[esi+off]; call ctor`
for every one: `0x0047F6FA … 0x0047F7CE`) and each member ctor publishes **its own `this`** into a
global. So every `manager-owned` global is a pointer *into* this one allocation. That relation is the
invariant, and it is the single most valuable check in this file: rebinding any of these cells to a
"synced copy" (exactly what a naive co-op patch does) silently detaches it from its owner and its
siblings.

```c
#define ALIAS(cell, off) (rd32(cell) == (u32)blk + (off))
if (!(ALIAS(0x02ABE4D0,0x008) && ALIAS(0x02ABE4D4,0x2B4) && ALIAS(0x02ABE588,0x060)
   && ALIAS(0x02ABE58C,0x290) && ALIAS(0x02ABEB78,0x514) && ALIAS(0x02AC08A0,0x580)
   && ALIAS(0x02AC08B0,0x554) && ALIAS(0x02AC08B4,0x53C) && ALIAS(0x02AC08A4,0x6F0)
   && ALIAS(0x02AC08B8,0x4F4) && ALIAS(0x02AC08BC,0x560))) -> L3 stop-mod
```
Cost: 11 `cmp` against one cached `blk`. Run once per frame in the tick that already touches a member,
or once at boot plus after every scene load.

**Failure action:** `L3 stop-mod` at boot (wrong bytes/version); `L3` on any alias break at runtime —
if one breaks, every write through that cell is now going somewhere else.

---

## 2. CameraProxy — `0x02ABE4D0` (block `+0x08`), vt `0x01E5B190`

**Static.** [DIS `0x00647D0D`] `lea eax,[esi+4]; add eax,-4; mov [0x2ABE4D0],eax` then
`0x00647D1A mov [esi],0x1e5b190` (it first stores a base-class vptr `0x1E7F474`, then the real one —
so a hook that samples `[esi]` *during* construction sees the wrong value; sample after ctor return).

```c
u8* cam = *(u8**)0x02ABE4D0;
cam && rd32(cam) == 0x01E5B190u
```
**[IMG]** `01E5B190: 006485E0 01243A70 01243A70 006362E0 …` — slot0 `0x006485E0` ∈ .text.

**Dynamic.** `+0x34` is an intrusive ring sentinel allocated in the ctor
(`0x00647D4D..0x00647D61: [eax]=eax; [eax+4]=eax; [eax+8]=eax; byte[eax+0x1c]=1`).

```c
u8* s = *(u8**)(cam + 0x34);
ALIAS(0x02ABE4D0, 0x08)                 /* still the block member */
&& s && rd32(s) && rd32(s+4)            /* links non-null        */
&& rd32(rd32(s+4)) == (u32)s            /* prev->next == sentinel */
&& rd32(cam+0x04)                       /* state block ptr       */
&& fin(*(float*)(rd32(cam+0x04) + 0x1C)) /* frame dt is finite   */
```
`[cam+4]+0x1C` is the frame delta the camera tracker reads every frame (perframe_state ORACLE-b,
`0x00737300`). `[POLICY]` additionally bound it `0.0f < dt < 0.5f` if co-op ever writes it — today
nothing writes it through the literal, so treat a write as an alarm, not a value to repair.

**Failure action:** `L2 disable-object` (camera sync off), log ERROR; a broken ring sentinel means the
list was spliced by someone else and camera traversal will walk freed memory.

---

## 3. Event dispatcher — `0x02ABEAC4`, 0x48 bytes, **no vtable** (E12)

**Static.** There is no vtable dword to check: the object never installs a vptr. The identity is the
**self-referential container fingerprint** the ctor writes. [DIS `0x00450EA9 push 0x48`; `0x00450EC7
call 0xA062A0` on `+0`; `0x00450ECF/0x00450ED7 call 0xAC70E0` on `+8` and `+0x24`; `0x00450EE1
call 0xA062A0` on `+0x40`]:

```
0xA062A0 (ctor) : [eax]=0 ; [eax+4]=0                      -> {ptr,cap+count} pair zeroed
0xAC70E0 (ctor) : [esi]=esi+4 ; call(esi+4, 0x1000)        -> inline buffer, head = self+4
```

```c
u8* d = *(u8**)0x02ABEAC4;
d && rd32(d+0x08) == (u32)d + 0x0C          /* container A head = inline buffer */
  && rd32(d+0x24) == (u32)d + 0x28          /* container B head = inline buffer */
```
**Independent confirmation available in the image:** the alloc size `0x48` (`0x00450EA9`) and the frame
task thunk bytes `8B0DC4EAAB02` (`mov ecx,[0x2ABEAC4]`) recorded in `data/frame_tasks.tsv` row 22.
There is **no constant dword** to read for this object — saying otherwise would be invention. The
self-pointer pair above is the strongest available identity and it is free.

**Dynamic.** Task 22 = `0x0045C130 → jmp 0x00455AC0`. That body proves the layout:

| [DIS] | fact |
|---|---|
| `0x00455B01 cmp cx,[edi+0x46]` | dispatch list **count** = u16 at `+0x46` |
| `0x00455B15 mov esi,[edi+0x40]` | dispatch list **base** = ptr at `+0x40` |
| `0x00455B8F/0x455B92 lea ecx,[esi+esi*2]; add ecx,ecx; lea edx,[eax+ecx*8-0x30]` | element **stride = 0x30** |
| `0x00455BFA add word[edi+0x46],0xFFFF` | drain: count decremented per consumed entry |
| `0x00455BB2 lock xadd [eax+4],-1; test dword[eax+8],0xFFFFFF` | entries `+0x20`,`+0x24` are **refcounted**; refcount at `+4`, flags at `+8` |
| `0x00455C37 and eax,0x3FFF` | capacity field is 14-bit — same packed vector as Universe (§5) |

```c
u16 n = rd32(d+0x46) & 0xFFFF;              /* count  */
u8* a = *(u8**)(d+0x40);
if (n > (rd32(d+0x44) & 0x3FFF) || (n && !a)) -> L2            /* count <= cap, base present */
for (u32 i = 0, o = 0; i < n; i++, o += 0x30) {
    u8* e = a + o;
    u32 r1 = rd32(e+0x20), r2 = rd32(e+0x24);
    if (r1 && (rd32(r1+4) == 0 || rd32(r1+4) > 0x10000)) -> L2  /* refcount sane */
    if (r2 && (rd32(r2+4) == 0 || rd32(r2+4) > 0x10000)) -> L2
    if (rd32(e+0x28) > 1) -> L2                                 /* consume flag is 0/1 */
}
```
The refcount check is the important one for co-op: the tick does `lock xadd [obj+4],-1` and frees at
zero. If two peers' entries alias one object, or a duplicated packet is injected without an incref, the
count goes to 0 under the original owner and the *next* tick reads freed memory. `count<=cap` and
`base!=NULL` are the two states the drain loop assumes without checking (`je 0x455d1e` skips the loop
only when count is 0; a non-null count with a null base faults at `[0x40]+i`).

**Failure action:** `L2 disable-object` — do **not** clamp `n` down and continue: shrinking a queue the
engine is about to drain only defers the corruption. Snapshot `n`, base, and the first bad entry index
into the log.

---

## 4. DominoManager — `0x02AC08A0` (block `+0x580`), vt `0x01E5B1B0`

**Static.** [DIS `0x0064814D mov [0x2AC08A0],eax` where `eax=esi`; `0x0064815D mov [esi],0x1e5b1b0`]

```c
u8* dom = *(u8**)0x02AC08A0;
dom && rd32(dom) == 0x01E5B1B0u
```
**[IMG]** `01E5B1B0: 00648620 01243A70 01243A70 006371B0 …` slot0 `0x00648620` ∈ .text.

**Dynamic.** Task 9 = `0x006476E0`. Fields proven by that body (perframe_state rows 7-15) plus the ctor
(`0x006481C4..0x00648257`), which zero-inits **four** 8-byte packed vectors at `+0xFC, +0x104, +0x10C,
+0x114` (each `{base, u16 cap, u16 count}` — same `0xA062A0` ctor as Universe) and builds one ring
sentinel at `+0x124`:

```c
ALIAS(0x02AC08A0, 0x580)
&& vec_ok(dom + 0x0FC) && vec_ok(dom + 0x104)
&& vec_ok(dom + 0x10C) && vec_ok(dom + 0x114)        /* count<=cap, base if count */
&& *(int*)(dom + 0x11C) >= 0                          /* countdown, step only decrements when >0 */
&& ring_ok(*(u8**)(dom + 0x124))
/* and, for every non-null element of the +0x10C / +0x114 arrays: */
for (i<n) { u8* e = *(u8**)(vbase(dom+0x10C) + 4*i); if (e && !is_vt(e)) -> L2 }
```
`+0x11C` matters because the step is `if (0 < *(int*)(this+0x11C)) this->f11C--`. A negative value is
sticky: the countdown never re-arms and domino/scripted events stop for the session — a freeze that
produces no crash dump. `>= 0` is the cheapest detector of that.

**Failure action:** `L1 skip-frame` for the vector/tripwire checks (domino state is engine-owned, we
only read it); `L2 disable-object` if an element pointer fails `is_vt` — that array is walked
unconditionally every frame and a stale element is an immediate crash.

---

## 5. Universe — `0x02AC1F70`, vt `0x01E5C6E8`, class id `0x98435A63`

**Static.** Created as `DAT_02ac1f70 = FUN_005f1700(0x83b, 0, 0x98435a63)` [DIS `0x0066E666 push
0x98435a63`; `0x0066E677 mov [0x2AC1F70],eax`]. The id is the registry **key**, not a field, so the
runtime identity is the vtable written by the ctor `0x006689A0` [DIS `0x006689B3 mov [esi],0x1e5c6e8`]:

```c
u8* u = *(u8**)0x02AC1F70;
u && rd32(u) == 0x01E5C6E8u
```
**[IMG]** `01E5C6E8: 006661F0 009F0AB0 00668930 00660750 …` slot0 `0x006661F0` ∈ .text;
`0x00668930` in slot2 is the ctor itself, which is a second, independent confirmation of the address.

**Dynamic.** Universe owns **three** packed vectors at `+0x08, +0x10, +0x18` (ctor `0x006689AC..0x6689CD`).
The tick (#8, `0x00651040`) only walks the one at `+0x10`:

| [DIS] | fact |
|---|---|
| `0x00651041 movzx eax,word[ecx+0x16]` | **count** u16 at `+0x16` |
| `0x00651045 mov esi,[ecx+0x10]` | **base** at `+0x10`, stride 4 |
| `0x00651050/0x651052` | `e=[base+i]; if(!e) skip;` then `[e+8]&~3`, `call [e+0xC]` |

```c
ALIAS? no (Universe is not a block member)
vec_ok(u + 0x10)                                  /* count<=cap, base non-null when count>0 */
for (i = 0; i < vcnt(u+0x10); i++) {
    u8* e = *(u8**)(vbase(u+0x10) + 4*i);
    if (e && !in_text(rd32(e+0xC))) -> L2         /* the inline callback the tick will call */
}
```
`+0x14` is the cap and is explicitly masked `& 0x3FFF` by the shared realloc `FUN_00A09AB0`
(`data/a3b_writers.tsv` rows 3,5,6,8) — so `count <= (cap & 0x3FFF)` is a real engine relation, not a
policy bound. Any non-null element with `[e+0xC]` outside `.text` is exactly the corruption that makes
`0x00651061 call eax` jump into garbage.

**Failure action:** `L2 disable-object` (stop Universe-driven sync). Never repair the array by trimming
the count — the tick uses `count` as its bound, so lowering it hides elements rather than fixing them.

---

## 6. CharacterController and the `[[CC+0x510]+0x18]` transform path

There is no global for CC: instances are per-entity, identified by vptr **`0x01E6EE10`**
[CORPUS `part_00043.c:13321/17165 *in_ECX = &PTR_FUN_01e6ee10`, ctor `FUN_007b8cf0`].

**Static.**
```c
cc && rd32(cc) == 0x01E6EE10u
```
**[IMG]** `01E6EE10: 007C08D0 009F0AB0 007ACD90 007B3100 …` slot0 `0x007C08D0` ∈ .text, and slot 93 of
this table is the shared stub `0x00F17A13` (A5 §4) — the notify that is *not* a transform write.

**Dynamic — the matrix.** [DIS] the only writer of the live node matrix is `0x007C809C`:
```
007C807C  eax = [esi+0x510]          ; CC -> scene node
007C8082  test eax,eax / je 7C80A3   ; NULL-CHECKED (writer already handles null)
007C8086  eax = [eax+0x18]           ; node -> matrix  (NOT null-checked)
007C8089  movaps [eax]      ,xmm0
007C8090  movaps [eax+0x10] ,xmm0
007C8094  movaps [eax+0x20] ,xmm2
007C8098  movaps [eax+0x30] ,xmm3    ; 64 bytes = the whole 4x4
007C809C  mov byte [esi+0x53D],1     ; dirty raised
```
So the crash point co-op must guard is **the matrix pointer, not the node pointer**:

```c
u8* node = *(u8**)(cc + 0x510);
if (node) {
    u8* m = *(u8**)(node + 0x18);
    if (!m || ((u32)m & 0xF)) -> L2                 /* movaps #GP on unaligned/null */
    for (int i = 0; i < 16; i++)
        if (!fin(((float*)m)[i])) -> L1 log "NaN transform", skip write
}
if (rd32(cc + 0xAC) != 0) -> L2                     /* lane 3 of the +0xA0 accumulator */
```

**Dynamic — the dirty pair (`+0x53D`).** Producer `FUN_007c9970` raises it (`0x007C9CAC`); consumer
`FUN_007C88C0` clears it (`0x007C8BFB`). It is **not** unconditionally cleared — two exits leave it at 1:

```
007C89AA  cmp byte [esi+0x53D],0 ; jne 7C89E2    ; the early-out path REQUIRES dirty==0
007C8BD6  call 0x00BAA790                         ; monotonic/NaN sanity gate
007C8BDD  test al,al / je 7C8C02                  ; gate failed -> epilogue, +0x53D NOT cleared
007C8BFB  mov byte [esi+0x53D],0                  ; clear (the only store of 0 in the CC)
```
Therefore the exact, provable invariant is not "cleared after the consumer" but:

> **`+0x53D == 1` when `FUN_007C88C0` returns  ⟺  `0x00BAA790` rejected this frame's transform.**

```c
/* hook at 0x007C8C02 (epilogue) */
if (rd32(cc+0x53D) & 0xFF) { if (++stale[cc] > 8) -> L2 "transform rejected 9 frames"; }
else stale[cc] = 0;
```
This turns a rejected/poisoned transform (bad quaternion, NaN, non-monotonic offset — the typical result
of shipping a peer's raw `+0xA0` offset into a local basis) into one ERROR line per entity, with the
8-frame threshold as the only `[POLICY]` number.

Also proven and free: `+0xA0` lane 3 is forced to 0 by both the producer (`0x007C9C75 andps` mask
`{1,1,1,0}`) and the consumer (`0x007C8970`), and `+0x160` is the snapshot copy. A 16-byte write that
sets `+0xAC` (or `+0x16C`) non-zero is a co-op bug with a one-dword detector.

**Failure action:** `L1 skip-frame` on NaN (the frame's transform is dropped, next frame retries);
`L2 disable-object` on a null/unaligned matrix pointer or 9 consecutive rejected transforms.

---

## 7. The 0x94-byte block (vt `0x0268AF20`), ProjectileFactory, DamageData

The block has **no cell of its own**; it is located through its `+0x10` member, whose cell is proven:
[DIS `0x00FFC49B mov [esi],0x268af20`; `0x00FFC498 lea ecx,[esi+0x10]; call 0x1883520`;
`0x01883588 mov [0x4E1E2D0],eax` with `eax=ecx`].

```c
u8* b = *(u8**)0x04E1E2D0 - 0x10;          /* DERIVED: the factory cell points at block+0x10 */
rd32(b) == 0x0268AF20u
&& rd32(b+0x84) == 0                        /* zeroed once, in the ctor          */
&& rd32(b+0x88) == 5 && rd32(b+0x8C) == 0x14 && rd32(b+0x90) == 100   /* ctor constants */
```
**[IMG]** `0268AF20: 00FFFDD0 01243A70 01008BD0 00FFFE10 …` slot0 `0x00FFFDD0` ∈ .text;
ctor constants read straight out of `0x00FFC4B6/0x00FFC4C0/0x00FFC4CA` (`5`, `0x14`, `0x64`).

**Dynamic.**
```c
rd32(b) == 0x0268AF20u
&& rd32(0x04E1E2D0) == (u32)b + 0x10           /* factory alias */
&& rd32(0x04E259B8) == (u32)b + 0x70           /* damage  alias */
&& rd32(0x04E1E2D0) && rd32(0x04E259B8) && rd32(b+0x84) == 0
```
`+0x88/+0x8C/+0x90` are budgets/counters in the same struct and may legitimately change; they are a
**boot-time** fingerprint only (the `[IMG]` line above), not a per-frame assertion.

**Failure action:** `L3 stop-mod` on the boot fingerprint (wrong build); `L2 disable-object` on an alias
break (a projectile fired through a detached factory uses the wrong damage table).

---

## 8. Objects deliberately **not** protected (and why)

| object | why no cheap check |
|---|---|
| `0x02AC3FB0` fire manager (task 14) | class `UNRESOLVED`; the descriptor `PTR_PTR_027BE478` is not size-shaped (journal §6), so there is no vtable dword and no ctor fingerprint to assert. The only dwords I can name are its per-frame scratch (`+0x20` active gate, `+0x180` rewritten every frame **either way**) — asserting on them would fire on normal frames. |
| `0x02AC08C0` online manager (task 15) | parent object stores a child pointer at `+0` with no vptr of its own; `FUN_00A19B30`'s table is unnamed. Nothing to compare against. |
| `0x04DD992C` global LCG | 8-byte holder, no vtable, no record. Every value is legal; there is no invariant beyond "it changed", which is not a corruption check. |

`0x02ABE588` (block `+0x60`) is protected for **identity only**: its alias and vtable are proven, but its
tick callee `0x004F75C0` has no corpus body, so its field-level invariants are `UNVERIFIED`.

---

## 9. Corrections this pass produced

1. **`0x02AC08A4` is not "DominoManager+4".** `perframe_state.tsv` row 48 labels it `DominoManager base
   (+0x04 = 0x02AC08A4)`. It is written only by `FUN_00547540` [CORPUS `part_00015.c:1247`
   `DAT_02ac08a4 = in_ECX`], which is the ctor called on `lea ecx,[esi+0x6F0]` in `FUN_0047F6D0`
   (`0x0047F7C3`). So it aliases **block+0x6F0**, a `{ptr,cap,count}` holder, not the Domino sub-object.
   The two cells are 4 bytes apart in `.data`; that adjacency is a coincidence, not an alias.
2. **`0x02ABECBC` holds a pointer, not the block.** Any check of the form
   `*(void**)0x02ABECBC == 0x01E445A8` is wrong and always reads 0 in the image (`.data` is BSS for
   these cells — verified: `d1_probe.py dwords 0x02ABECBC … 0x02AC1F70` returns `00000000` for all 15).
3. **`+0x53D` is not always cleared** by the consumer — see §6; the honest invariant is the
   gate-failure equivalence, not "dirty==0 after the tick".
4. **Universe has two component vectors**, not one: `+0x08` (count `+0x0E`, walked by the initialiser
   `FUN_0066E660`) and `+0x10` (count `+0x16`, walked by the tick `0x00651040`). The two offsets in
   `perframe_state.tsv` row 2-3 (`+0x10/+0x16`) and the ctor (`+8/+0xE`) are both correct, for different
   vectors.

---

## 10. ORACLE

**Count.** `data/invariants.tsv` = **18 objects, 18 with both a static and a dynamic invariant**
(§§1-7), plus the 3 objects in §8 that are named as unprotected and therefore not counted.
Reconciliation is machine-checked by `runtime/d1_verify.py` (reads the TSV, re-reads the image):

```
$ py d1_verify.py
rows=18  with_static=18  with_dynamic=18  static_confirmed_in_image=18  -> PASS
```

**Per-static-invariant confirmation.** Every `static_expected` in the TSV is either (a) a vtable VA whose
slot 0 I read *out of the image* and checked is inside `.text` (`d1_probe.py vts`, 16/16 vtables), or
(b) a ctor immediate I decoded *out of the image* (`mov [esi],imm32` / `push imm32`), or (c) a
self-referential container dword the ctor computes. No expected value is quoted from a journal without
being re-read here.

Pasted `py d1_probe.py vts …` (slot 0 of every vtable named in the TSV, read from the PE):

```
01E445A8  slots[0..3]=0047F920 6E453A3A 656E6967 6E493A3A  leading_text_slots=1   slot0_in_text=True
01E5B190  slots[0..3]=006485E0 01243A70 01243A70 006362E0  leading_text_slots=16  slot0_in_text=True
01E5B1B0  slots[0..3]=00648620 01243A70 01243A70 006371B0  leading_text_slots=8   slot0_in_text=True
01E5C6E8  slots[0..3]=006661F0 009F0AB0 00668930 00660750  leading_text_slots=16  slot0_in_text=True
01E6EE10  slots[0..3]=007C08D0 009F0AB0 007ACD90 007B3100  leading_text_slots=16  slot0_in_text=True
0268AF20  slots[0..3]=00FFFDD0 01243A70 01008BD0 00FFFE10  leading_text_slots=16  slot0_in_text=True
026FCC7C  slots[0..3]=01883590 01243A70 018833B0 018781F0  leading_text_slots=8   slot0_in_text=True
0270D994  slots[0..3]=019B46D0 01243A70 019B7580 019B4890  leading_text_slots=8   slot0_in_text=True
01E52004  slots[0..3]=0058A030 009F0AB0 01426140 0056B240  leading_text_slots=14  slot0_in_text=True
01E4A000  slots[0..3]=005025A0 009F0AB0 004F0580 004FF6F0  leading_text_slots=16  slot0_in_text=True
01E5DDEC  slots[0..3]=006942D0 01243A70 01243A70 0067AF00  leading_text_slots=9   slot0_in_text=True
01E6DBF8  slots[0..3]=007A6750 01243A70 01243A70 0079D0A0  leading_text_slots=8   slot0_in_text=True
01E5866C  slots[0..3]=0060D780 01243A70 01243A70 0060BDD0  leading_text_slots=14  slot0_in_text=True
01E43A74  slots[0..3]=0045F130 009F0AB0 01426140 0064D760  leading_text_slots=16  slot0_in_text=True
01E43AAC  slots[0..3]=0045F160 009F0AB0 01426140 0064D760  leading_text_slots=14  slot0_in_text=True
01E4A344  slots[0..3]=00505ED0 3E4CCCCC 00507170 01243A70  leading_text_slots=1   slot0_in_text=True
```

Note `0x01243A70` recurring in slot 1/2: it is a shared stub **inside `.text`**, so a naive
"slot0 must be code" test cannot distinguish it from a real method — this is why the checks in §1-§7 pin
the *address of the vtable*, not just "the object's first dword is executable".

**What would falsify this whole file:** one object whose `static_expected` dword is *not* at the stated
address in a live process, or a session where the alias block of §1 holds at boot and a manager still
behaves as if detached. The first is caught at boot by design; the second is the experiment in
`runtime/A5-drive-vs-warp.md` §5 applied to a manager rather than the controller.

**Cheapest first run.** Instrument only three sites: the boot-time block/alias check (§1), the
dispatcher entry (§3), and the CC epilogue at `0x007C8C02` (§6). Those three cover the objects every
other row is reached through, and they are ~40 instructions of work per frame.
