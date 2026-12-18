# Perception predicate — what decides "AI entity A can perceive entity B" (plan item E5)

**Job type:** static RE, read-only. Binary `AC4BFSP.exe` (`D:\SteamLibrary\steamapps\common\Assassin's Creed IV
Black Flag\AC4BFSP.exe.i64`), base `0x400000`.
**Sources used:** IDA MCP (idalib) for `0x6608A0`, `0x66F630`, `0x1766BC0`, `0x14C3C90`, `0x101CE90`,
`0x103EC30`, `0x1038E90`, `0x10251F0`, `0x103EC30` slots; and the pre-decompiled tree
`C:\Users\Administrator\ac4-decomp\<VA>.c` for the functions Hex-Rays refuses on this IDB
(`0x6626C0`, `0x1712270`, `0x171A4C0`, `0x1720710`, `0x17241C0`, `0x17255D0`, `0x103D5A0` — the IDB has
**no function defined** at several of these, so the tree is the only quotable body; the tree file's own
header line carries the VA and size, and every quote below reproduces it verbatim).

**Bottom line:** the `+0x54` dispatch in `0x6608A0` is **not** perception — it is a
"this entity joined the world" broadcast to the Universe's weak observer list. The real perception work is
an **AI update step registered as `Ai::UpdatePerceptionManager`** whose per-pair gates are
**filter-chain → faction enemy → distance (radius², no cone found) → entity-state bits**, plus a
`CSLineOfSight` client-request result map. **No cone/FOV test, no occlusion raycast, no stance/light test
was found in any function read** — see UNPROVEN.

---

## 1. `0x6608A0` — the `+0x54` dispatch: "entity joined", not perception

`disasm 0x6608A0` (IDA, verbatim, abridged to the dispatch):

```
6608a0 push ebp
6608a1 mov  ebp, esp
6608a3 mov  eax, [ebp+8]          ; a2 = entity
6608a9 push edi
6608aa mov  edi, ecx              ; this = Universe (dword_2AC1F70)
6608ac test eax, eax
6608ae jz   loc_66098F
6608b4 mov  ecx, [eax+880h]       ; entity+0x880 = state
6608ba cmp  ecx, 1
6608bd jz   short loc_6608C7
6608bf test ecx, ecx
6608c1 jnz  loc_66098F            ; only when state ∈ {0,1}
...
6608e4 call sub_15DFF10           ; "already in strong table?"
6608e9 test al, al
6608eb setz bl                    ; bl = newly added
...
660933 call sub_1401BB0           ; insert into Universe+0x18 (strong table)
...
660959 mov  eax, edi
66095b mov  esi, [eax+8]          ; Universe+0x08 = weak array base
66095e movzx eax, word ptr [eax+0Eh]   ; Universe+0x0E = u16 weak count
660962 lea  edi, [esi+eax*4]      ; end pointer
660965 cmp  esi, edi
660967 jz   short loc_66098D
660970 mov  ecx, [esi]            ; raw handle
660972 mov  eax, [ecx+8]
660975 mov  ecx, [ecx]
660977 sar  eax, 1Fh
66097a and  ecx, eax              ; resolve weak handle -> object
66097c jz   short loc_660986
66097e mov  edx, [ecx]
660980 mov  eax, [edx+54h]        ; <-- vtable slot +0x54
660983 push ebx                   ; argument = the entity that just joined
660984 call eax
```

**It is a lifecycle broadcast, not a perception query.** It is called from `0x7224F0` (entity
*activation*), writes `*(entity+0x880)=1`, inserts the entity into the Universe strong table, and tells
**every** object in the weak array "this entity now exists". There is no target, no owner, no test, and no
return value consumed. The same slot is dispatched from `0x66F630` (entity *creation*, backfill loop) —
consistent with `ops/evidence/perception-route.md`.

**Consequence:** hooking `+0x54`/`0x58` gives you a world-membership log, not a visibility answer. Do not
use it as the stealth gate.

---

## 2. Where the perception step actually is: `Ai::UpdatePerceptionManager`

### 2.1 The AI global-update table (`0x6626C0`, AI engine ctor)

Quoted lines (tree `6626C0.c`, `// 0x6626C0 sub_6626C0 size=1761`):

```c
  sub_A0E6D0("Ai::UpdatePathManager");
  sub_A10250("PathManager");
  sub_A0E6C0(0);
  v5 = (_QWORD *)(*(int (__thiscall **)(int, __int64 *))(*(_DWORD *)dword_2AC1E88 + 140))(dword_2AC1E88, &v9);
  *(_QWORD *)(a1 + 1012) = *v5;
  *(_QWORD *)(a1 + 1020) = v5[1];
  sub_A0E6D0("Ai::UpdatePerceptionManager");
  sub_A10250("PerceptionManager");
  sub_A0E6C0(0);
  *(_DWORD *)(a1 + 1456) = sub_1712270;
  sub_A0E6D0("Ai::AIGlobalUpdateStep2");
  sub_A10250("AIEngineGlobalUpdateStep2");
  sub_A0E6C0(0);
  ...
  *(_DWORD *)(a1 + 1672) = sub_64A680;
  sub_A0E6D0("Ai::AIGlobalUpdateStep3");
```

So the step node that carries `PerceptionManager` is the one at `a1+1244` (`off_1E50B20`/`off_1E50D84`), its
profiling names are the two strings above, and **its callback is `sub_1712270` stored at `a1+1456`**. Order
within the frame: `PathManager` → **`PerceptionManager`** → `AIGlobalUpdateStep2` → `AIGlobalUpdateStep3`
→ coordinator updates. (Registered, not necessarily run in that order in one frame — the scheduler that
consumes these nodes was not read.)

### 2.2 `0x1712270` — the step callback is a virtual thunk

Tree `1712270.c`:

```c
// 0x1712270  sub_1712270  size=5
int __thiscall sub_1712270(void *this)
{
  return (*(int (__thiscall **)(void *))(*(_DWORD *)this + 8))(this);
}
```

i.e. `this->vtable[+0x08](this)` on the perception-manager object. **The concrete class is not identified**
(UNPROVEN #1). Its neighbourhood in `.text` is the AI utility cluster that holds both proven faction
predicates (`0x17114C0` B-enemy-of-A, `0x1719FF0` enemy-of-owner) and the per-pair gates below.

### 2.3 Per-pair gates found in that cluster

#### (a) `0x14C3C90` — the filter chain (gate 1)

```c
char __thiscall sub_14C3C90(int this, int a2, int a3)
{
  v3 = *(_DWORD **)(this + 48);            // this+0x30 = array
  v4 = &v3[*(unsigned __int16 *)(this + 54)];   // this+0x36 = u16 count
  if ( v3 == v4 ) return 1;                 // no filters -> pass
  while ( !*v3 || (*(unsigned __int8 (__thiscall **)(_DWORD))(*(_DWORD *)*v3 + 64))(*v3) )
  {
    if ( ++v3 == v4 ) return 1;
  }
  return 0;
}
```

Contract: **returns 1 iff every filter object in `this+0x30` accepts** (each is asked through its vtable
`+0x40`). One rejection ⇒ the pair is dropped. 21 callers; it is the universal pre-gate
(`0x1766BC0`, `0x17241C0`, and the `*Fault`/`*Filter` functions in the same cluster).

#### (b) `0x1766BC0` — "is B an enemy target of A" (faction + presence)

```c
char __stdcall sub_1766BC0(int a1, int a2)
{
  if ( a1
    && a2
    && (unsigned __int8)sub_14C3C90(a1, a2)                                   // (a) filter chain
    && (v2 = (*(int *)(*(_DWORD *)(a2 + 8) + 8) >> 31) & **(_DWORD **)(a2 + 8)) != 0  // B resolves
    && (unsigned __int8)sub_17114C0(a1, v2)                                   // B enemy of A
    && ((v3 = *(_DWORD *)(a1 + 92)) == 0 ? (v4 = 0) : (v4 = *(_DWORD *)(v3 + 2272)), v4) )  // A has +0x8E0
  {
    return sub_101CE90(a2 + 8);
  }
  return 0;
}
```

* `sub_17114C0(A, B)` = **B is an enemy of A** — already proven in
  `ops/evidence/faction-and-roles.md`.
* `v3 = *(A+0x5C)`; `v4 = *(v3 + 0x8E0)` — a **non-null pointer required on the observer**: without it the
  pair is rejected outright, before any geometry.

#### (c) `0x17255D0` — the proximity test (gate 3), with the only geometry in the whole job

```c
char __userpurge sub_17255D0@<al>(int a1@<ecx>, int a2@<ebp>, int a3)
{
  v3 = *(_DWORD *)(a1 + 12);                                     // perception-filter object
  v4 = (int *)(a3 + 12);                                         // target handle at a3+0x0C
  if ( sub_15DFF10((unsigned __int16 *)(v3 + 100), (int *)(a3 + 12)) )     // "target already known" -> out
    goto LABEL_10;
  LOBYTE(v5) = sub_15DFF10((unsigned __int16 *)(*(_DWORD *)(v19 + 8) + 48), v4);  // second known-set
  if ( (_BYTE)v5 ) goto LABEL_10;
  if ( !*(_DWORD *)(v3 + 116) && *(int **)(v3 + 144) != &dword_4DD5F8C )   // secondary source present
  {
    v5 = *(_DWORD *)*v4 & (*(int *)(*v4 + 8) >> 31);             // resolve target entity
    v6 = (__int32 *)v5;
    if ( v5 )
    {
      LOBYTE(v5) = sub_1719FF0(v5);                              // target is enemy of my owner
      if ( (_BYTE)v5 )
      {
        sub_413460(v6, &v18);                                    // target position
        v7 = *(_DWORD **)(v3 + 92);                              // observer position source
        v20 = (float)(*(float *)(v3 + 112) + 1.0) * (float)(*(float *)(v3 + 112) + 1.0);  // (r+1)^2
        v8 = sub_413460(v7, &v17);                               // observer position
        v9 = _mm_sub_ps(v18, *v8); v10 = _mm_mul_ps(v9, v9);
        v11 = _mm_add_ps(_mm_shuffle_ps(v10, v10, 78), v10);
        v17 = _mm_add_ps(_mm_shuffle_ps(v11, v11, 17), v11);      // squared distance
        if ( v20 > v17.m128_f32[0]
          || (v12 = *(_DWORD **)(v3 + 144), v5 = (int)v12[2] >> 31, (v5 & *v12) != 0)
          && (v5 = (int)sub_413460((_DWORD *)(v5 & *v12), &v17), ... v20 > v17.m128_f32[0]) )
        {
LABEL_10:
          LOBYTE(v5) = sub_A014A0(*(void **)(v19 + 12), dword_4E1785C, 0);   // profiler marker
        }
      }
    }
  }
  return v5;
}
```

Read literally: **`distance²(A_pos, B_pos) < (r + 1.0)²`** where `r = *(float*)(obj+0x70)` (offset 112)
and `obj = *(perceptionCtx + 12)`. Positions come from `sub_413460(posSource)`. If the primary source at
`obj+0x5C` fails, the **same radius test is repeated from a second source at `obj+0x90` (144)**.
`obj+0x74` (116) is read as a "no secondary" flag.

There is **no dot product, no cosine, no angle, no raycast** anywhere in this function — the only spatial
test on the pair is radial distance. That is quotable; whether a cone is applied elsewhere is UNPROVEN #2.

#### (d) `0x17241C0` — the exclusion test (returns false to reject a candidate)

```c
bool __thiscall sub_17241C0(void *this, int a2, int a3)
{
  result = false;
  if ( sub_14C3C90((int)this, a2, a3) ) {
    if ( !a2
      || ((v4 = *(_DWORD *)(a2 + 92)) == 0 ? (v5 = 0) : (v5 = *(_DWORD *)(v4 + 2272)), !v5 || sub_101CE90(v5, a2 + 200)) )
    {
      v6 = *(_DWORD *)(a2 + 156);          // entity state dword
      if ( (v6 & 7) != 2 )  return true;
      if ( (v6 & 0x1F8) != 0x98 ) return true;
      v7 = sub_133EFF0(a2);  if ( !v7 ) return true;
      if ( (v7[32] & 3) != 0 ) return true;
      v8 = (*(int *)(*(_DWORD *)(a3 + 8) + 8) >> 31) & **(_DWORD **)(a3 + 8);
      if ( !v8 ) return true;
      if ( (*(_DWORD *)((*(int *)(*(_DWORD *)(a3 + 8) + 8) >> 31) & **(_DWORD **)(a3 + 8)) + 0x9C) & 7) != 1 )
        return true;
      v9 = sub_18460E0(v8);
      if ( !v9 || !sub_169B2E0(v9) ) return true;
    }
  }
  return result;
}
```

The negative branch is a **narrow exception** (state `(e+0x9C)&7 == 2` **and** `(e+0x9C)&0x1F8 == 0x98`
**and** two more sub-object conditions). Everything else passes. This is the "do not perceive *this*
special state" filter (candidate: a carried/scripted/knocked-out pose), not a visibility test.

#### (e) `0x101CE90` — the tail check reached by (b)

```c
bool __usercall sub_101CE90@<al>(int a1@<ecx>, int a2@<edi>, int a3, int a4)
{
  result = false;
  if ( *(_BYTE *)(a1 + 32) )
  {
    v5 = *(_DWORD *)(a1 + 28);
    v6 = *((unsigned __int16 *)off_29F0604 + 33);
    v7 = *((_WORD *)off_29F0604 + 33) & 0x1F;
    if ( ((1 << v7) & *(_DWORD *)(*(_DWORD *)(v5 + 64) + 4 * (v6 >> 5))) == 0 )
      return true;
    if ( !sub_10160B0(&v8) ) { if ( HIBYTE(savedregs) ) return true; }
  }
  return result;
}
```

Reads a **bitmask** at `*(*(a1+28)+64)` selected by `off_29F0604+0x42` (a global capability/flag word) and
falls through to `sub_10160B0`. The meaning of the bit is UNPROVEN #3; the shape (a flag word indexed by a
global offset) is a **capability/state test on the target**, not geometry.

#### (f) `0x1720710` / `0x171A4C0` — target state classification

```c
// 0x1720710
int __thiscall sub_1720710(int *this, int a2)
{
  v3 = *(this + 2);
  if ( (*(_DWORD *)(v3 + 156) & 7) == 1 ) { *(this + 20) = 8; return 8; }
  result = sub_6F6010(*(this + 2));
  if ( result ) {
    if ( sub_1719FF0(v3) ) { *(this + 20) = 1; return 1; }
    result = 3 - sub_171A040(v3); *(this + 20) = result;
  } else *(this + 20) = 0;
  return result;
}
// 0x171A4C0 (same ladder, no side effect)
if ( (*(_DWORD *)(v1 + 156) & 7) == 1 ) return 8;
if ( !sub_6F6010(*(this + 2)) ) return 0;
if ( sub_1719FF0(v1) ) return 1;
return 3 - sub_171A040(v1);
```

Perception **class** per target: `8` (state `(e+0x9C)&7 == 1`), `0` (no `sub_6F6010`), `1` (enemy of
owner), else `3 - sub_171A040(e)` — i.e. a 4-value enum where the values 1..3 are "how hostile". This is
what feeds the state the behaviour consumes; `sub_171A040` is the neutral/friendly predicate (UNPROVEN #4).

---

## 3. `CSLineOfSight` — the client-request result map (`0x103EC30` / `0x103D5A0` / `0x10251F0`)

`CSLineOfSight` (class id `1534791178`, vtable `0x0268D130`, class-info `0x028A4F28`, size `0x130`) is
**not** the evaluator; it is the *service side* of a request/answer: strings `"CSLineOfSight"`,
`"CSLineOfSightTargetEntry"`, `"CSLineOfSightClientRequest"` sit at `0x268AC78/0x268AC40/0x268AC5C`
(no code xrefs — they live in a class-name table). Its per-frame body publishes results:

```c
// 0x103EC30
v2 = *(_DWORD *)(this + 32);
v3 = sub_702660(v2);                                  // entity from this+0x20
*(_DWORD *)(this + 120) = v3;
v4 = v3 ? (int *)(*(_DWORD *)(v3 + 92) + 2184) : nullptr;   // position pair at (entity+0x5C)+0x888
*(_DWORD *)(this + 292) = v4;
*(_DWORD *)(this + 264) = *v4;  *(this + 268) = v4[1];
*(this + 272) = v4[0];          *(this + 276) = v4[1];
...
if ( *(_BYTE *)(this + 261) )  result = sub_103D5A0(this, this, 0, 1);
// 0x103D5A0 -> 0x10251F0 : map<target, bool> at component+0xF8 ; then sub_1039070 -> notify
```

`0x10251F0` is a plain 12-byte-stride container insert (count `+0x0E`, array `+0x08`), keyed by the
target and storing a bool at entry `+0`; the request object itself is a 0x14-byte allocation seeded with
two weak refs taken from `*(entity+0xC8)` (`0x103D5A0`), flag word at `+0x10` (bit `0x200` set at
creation, bit `0x40` read before notifying).

**So the "can I see it" answer that other systems consume is a cached per-target bool in a component map**, and
the component is resolved on the entity through the standard service-getter idiom
(`0x1370EC0` for `CSLineOfSight`, cf. `ops/evidence/ship-health-crc.md`, same idiom as `0x1371140` in
`ops/evidence/character-health-setter.md`). What *feeds* that map with `true` was not reached — the
`sub_103D5A0(this, this, 0, 1)` call publishes "self", not a pair (UNPROVEN #5).

---

## 4. The predicate, in order of evaluation (as read)

For a candidate pair (observer `A`, target `B`) evaluated by the perception cluster:

| # | Test | Reads | Where | Evidence |
|---|------|-------|-------|----------|
| 0 | A valid, B resolves | `A != 0`, `B` handle → entity | `0x1766BC0` head | quoted §2.3b |
| 1 | **Filter chain** — all filters on A accept | `A+0x30` array, `A+0x36` u16 count, each filter's `vtbl+0x40` | `0x14C3C90` | quoted §2.3a |
| 2 | **Observer presence** — A has `*(*(A+0x5C)+0x8E0) != 0` | `A+0x5C` → `+0x8E0` | `0x1766BC0` | quoted §2.3b |
| 3 | **Faction** — B is an enemy of A (and, in the proximity path, of A's *owner*) | `sub_17114C0(A,B)` / `sub_1719FF0(B)` | `0x1766BC0`, `0x17255D0` | §2.3b,c; predicate proven in `faction-and-roles.md` |
| 4 | **Not already known** — B not in A's known-set(s) | container `ctx+0x64`, container `*(ctx+0x08)+0x30` | `0x17255D0` | quoted §2.3c |
| 5 | **Distance** — `|A_pos − B_pos|² < (r+1.0)²`, `r = *(float*)(ctx+0x70)`; retried from the secondary source `ctx+0x90` | `sub_413460(posSource)`; `ctx+0x5C`, `ctx+0x70`, `ctx+0x74`, `ctx+0x90` | `0x17255D0` | quoted §2.3c |
| 6 | **Exclusion/state** — reject only if `(B+0x9C)&7 == 2` **and** `(B+0x9C)&0x1F8 == 0x98` **and** `sub_133EFF0(B)` bytes `&3 != 0` **and** the second entity's `(e+0x9C)&7 == 1` **and** `sub_18460E0`→`sub_169B2E0` holds | `B+0x9C`, `sub_133EFF0(B)+0x20` | `0x17241C0` | quoted §2.3d |
| 7 | **Capability bit** — target's flag word bit at `off_29F0604+0x42` | `*(*(B+0x1C)+0x40)`, `sub_10160B0` | `0x101CE90` | quoted §2.3e |
| 8 | **Class** — 8 / 0 / 1 / `3−sub_171A040` | `B+0x9C & 7`, `sub_6F6010`, `sub_1719FF0`, `sub_171A040` | `0x1720710`, `0x171A4C0` | quoted §2.3f |

**Not present in any read function:** FOV/cone (no dot product, no cosine), occlusion raycast (no physics
query call in `0x17255D0`, `0x17241C0`, `0x1766BC0`, `0x14C3C90`, `0x101CE90`), stance/crouch height
compare, light level, `+0x8F4` style entity flags, and any "is player" test. All are UNPROVEN, not refuted.

### What a mod can read directly
- **Radius**: `float` at the perception-filter object `+0x70`; the comparison is `(r+1)²` — so `r` is
  metres and `+1` is the slack term.
- **Observer position source**: `*(ctx+0x5C)`; **secondary**: `*(ctx+0x90)`; resolved through
  `sub_413460`.
- **Known-set**: container at `ctx+0x64` (`sub_15DFF10` membership test).
- **Faction**: `sub_1719FF0(target)` — `__cdecl`, one argument, proven.
- **Result map**: `CSLineOfSight` component `+0xF8` container, stride 12, bool at entry `+0`.
- **Class**: the 4-value ladder of `0x171A4C0` is a callable `__thiscall` with the perception ctx as
  `this` — cheap to observe per target.

---

## 5. Verdict for a remote body that exists as a real entity

**UNKNOWN — but not blocked by any "is player" test.**

Everything read is generic: the gates are a filter chain, a faction predicate, a radial-distance test, an
entity **state** dword, and a capability bit. **No function read tests "is the player", "is local",
"has network id", or "has a `VisualTargetingComponent`"** — so if the guest body is a genuine entity in the
host's world with a valid faction and no `(state&7)==2 && (state&0x1F8)==0x98` configuration, nothing in
§4 rejects it on identity grounds. What remains open is whether the *candidate iteration* (the loop that
hands `B` to these gates) enumerates all world entities or only a registered target list — the loop itself
was **not read** (UNPROVEN #6). That single fact decides the guest's visibility.

Practical next probe (one breakpoint, no code change): break at `0x17255D0` entry with the puppet spawned,
and log `a3+0xC`'s resolved entity vs the puppet. If the puppet never arrives, the gate is the candidate
list, not the predicate.

---

## 6. UNPROVEN

1. The concrete class behind `sub_1712270`'s `vtable[+8]` (the perception-manager object). The step is
   registered, the object is not identified.
2. **FOV/cone**: not found. No dot product between a forward vector and the A→B vector in any function
   read. A cone may exist in the `0x176xxxx` cluster (`CSFightPerception`, vtable `0x026F0AB0`) or in the
   unread `CSLineOfSight` request evaluator. **Not refuted, simply not read.**
3. Meaning of the capability bit selected by `off_29F0604+0x42` in `0x101CE90`, and of
   `sub_10160B0`'s out-flag.
4. `sub_171A040` (the neutral predicate used as `3 - sub_171A040(e)`).
5. Which function feeds `CSLineOfSight`'s `+0xF8` map with `true` (the `sub_103D5A0` call site seen passes
   `this`, not a target — the pair-producing caller was not located). Whether `sub_103D5A0`'s map is the
   same information the behaviour consumes, or only a client cache.
6. **The candidate iteration** — the loop that supplies `B`. This is the deciding unknown for §5.
7. Whether stance/crouch, light level, or a `+0x8F4`-style visibility flag participates anywhere; none was
   seen in the five gate functions. `0x17255D0`'s `ctx+0x74` read is only a "no secondary source" flag as
   decompiled, not a stealth modifier — **interpretation, not proven**.
8. `CSDanger`'s and `CSFightPerception`'s slot semantics (vtables dumped in `perception-route.md`; bodies
   still unread). The `CSLineOfSight → CSFightPerception → CSDanger` chain remains a project note, not a
   read sequence.
9. IDB coverage gap: Hex-Rays produced nothing for `0x103D5A0`, `0x10380D0`, `0x6608A0`, `0x662B79` region
   and `0x10251F0` (no function defined). Those quotes come from `disasm` or the tree; the tree's
   `bad sp value` / `__userpurge` annotations mean register-level argument order in `0x17255D0` is
   compiler-shape, not ABI truth.
