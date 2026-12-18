# AC4BFMP.exe — the registration mechanism, in detail (second pass)

Date 2026-11-10. Analyst @medium. Static RE only; MP exe opened from `D:\AC4-RE\ida\AC4BFMP.exe.i64`
(session `35aa86c1`, closed), SP from `D:\AC4-RE\ida\AC4BFSP.exe.i64` (session `96c580f6`, closed).
No file was copied into the repo.

**Headline: the first pass's "MP spawns by class name and registers" is wrong in one important way.**
`sub_B3B57B` is not a class-table spawner. It is a **named-child factory on a self-similar node tree**:
the "class name" is *stored as data* (pointer + 32-bit hash), never looked up in a class table. The
registration it performs is *append to the owner's child list under a mutex*, plus an id-eviction sweep
of two 20-byte-entry lists. That distinction changes the transferability verdict (§5).

---

## 1. `sub_B3B57B` in full

Decompiled (verbatim, `0xB3B57B`, 0x127 bytes):

```c
int __thiscall sub_B3B57B(int this, int a2, char a3, int a4)
{
  v11 = this + 40;
  sub_D8D6F3();                              /* lock(this+40) */
  v5 = sub_53E167();                          // allocator singleton
  if ( sub_401000(v5, 4, 132) )               // alloc(pool, align 4, size 132)
    v6 = sub_75C411(a2, a3);                  // construct in place
  else
    v6 = 0;
  v7 = *(_BYTE *)(this + 8) == 0;
  v12 = v6;
  if ( !v7 )                                  // registration enabled flag (this+8)
  {
    v15 = 0;
    *(_DWORD *)(v6 + 12) = a4;                // +12 = id
    *(_BYTE  *)(v6 + 9)  = 1;                 // +9  = alive
    if ( (*(_WORD *)(this + 122) & 0x3FFF) != 0 ) { /* sweep list A */ }
    if ( (*(_WORD *)(this + 130) & 0x3FFF) != 0 ) { /* sweep list B */ }
  }
  *(_BYTE  *)(v6 + 110) = 1;                  // +110 = 1
  *(_DWORD *)(v6 + 16)  = this;               // +16  = owner
  sub_8FC2B7(&v12, 1, dword_1B03E9C);         // append 1 ptr to Vector @ this+0x14
  sub_D8D644(v11);                            /* unlock(this+40) */
  sub_404919(v6);                             // addref
  return v6;
}
```

Raw byte confirmation of the two parts the decompiler renders ambiguously:

```
C7 86 8C 0B 00 00 C4 7C 38 01   mov  [esi+0B8Ch], off_138C7C4   ; (caller sub_76B3AC)
E8 25 67 E7 FF                  call sub_5E247F
8B 4D 08                        mov  ecx, [ebp+8]
83 CF FF / 57 / 6A 00 / 68 B4 35 39 01   push -1; push 0; push "SessionInfos"
E8 0E F8 3C 00                  call sub_B3B57B
...
C6 43 6E 01                     mov  byte [ebx+6Eh], 1        ; +110
89 73 10                        mov  [ebx+10h], esi           ; +16 = owner
FF 35 9C 3E B0 01               push dword_1B03E9C
8D 45 FC                        lea  eax, [ebp-4]             ; &v12  (= src)
6A 01 / 50                      push 1; push eax              ; n = 1, src
8D 4E 14                        lea  ecx, [esi+14h]           ; *** Vector this = manager+0x14 ***
E8 25 0C DC FF                  call sub_8FC2B7
8B 4D F8 / E8 AA 1F 25 00       mov ecx,[ebp-8]; call sub_D8D644  ; unlock(manager+40)
8B CB / E8 78 92 8C FF          mov ecx,ebx; call sub_404919      ; addref
```

**The allocation size is a literal, not a field.** `push 84h` (132) and `push 4` (alignment) go straight
into `sub_401000(allocator, 4, 132)`. There is no descriptor-supplied size on this path — every object
this factory makes is 132 bytes.

**Fields written:**

| Off | Write | Meaning (verified) |
|---|---|---|
| `+0` | `*(_DWORD*)this = a2` (in `sub_75C411`) | name `char*` (the literal string address) |
| `+4` | `sub_404858(a2, 32)` (in `sub_75C411`) | **32-bit hash of the name** — `h = (61*h) ^ (c-32)` per char |
| `+8` | `a3` | the factory's `char` parameter |
| `+9` | `1` (factory) / `0` (ctor) | alive byte |
| `+12` | `a4` | **id** |
| `+16` | `this` | **owner** |
| `+20` | ctor zeroes | begin ptr of owner's child `Vector<ptr>` (`+22` = count word, `+24` = packed count/cap) |
| `+40` | `sub_D8D5E7` | inner object (own lock/vector) — 68 bytes follow |
| `+108..+112` | 0 | flags |
| `+110` | `1` (factory) | "constructed" flag |
| `+116,+120,+124,+128` | 0 | two further 8-byte containers (same shape as the manager's swept lists) |

**The two sweeps.** List A: begin `[this+0x74]` (=116), count `*(_WORD*)(this+0x7A) & 0x3FFF`, stride
`0x14`; match is `entry[0xC] != 0 && entry[4] == id`. List B: begin `[this+0x7C]` (=124), count
`*(_WORD*)(this+0x82) & 0x3FFF`, same test. On match: `sub_B34534(index)` then `--index`, `ptr -= 0x14`.

**Removal, not overwrite.** `sub_B34534` is `Vector::erase(index)`:

```c
if ( (*(this + 1) & 0x40000000) != 0 ) return sub_494F08(a2);   // element has a destructor
else                                   return sub_B2D29E(a2);   // POD erase/memmove
```

i.e. bit 30 of the packed count/cap word is the "non-trivial element" trait, and the element is removed
and the tail compacted. The loop re-tests the *same* index after the erase (`dec v15`, `sub [ebp+arg_0],14h`),
so multiple same-id entries in one list are all removed.

**Locking is real.** `sub_D8D6F3` / `sub_D8D644` are a recursive mutex pair on `this+40`:
`GetCurrentThreadId`, a recursion counter (`this+7` owner thread, `this+8`/`+10` counters) and
`_InterlockedCompareExchange` wakeups. The whole allocate→construct→sweep→insert is inside it.

**Insert semantics.** `sub_8FC2B7` is `Vector<DWORD>::append(this, src, n, alloc)`:

```c
v5 = a3 + (HIWORD(*(this + 1)) & 0x3FFF);          // count + n
if ( v5 > (*(this + 1) & 0x3FFFu) ) { ... sub_B5875D(cap, alloc); }   // grow
*(this + 1) ^= (*(this + 1) ^ (v5 << 16)) & 0x3FFF0000;               // count := v5 (high word)
for ( result = (_DWORD *)(*this + 4 * (v5 - a3)); v7 < a3; ...) *result = src[v7];
```

Container layout: **`+0` = begin, `+4` = packed (count:16 high | capacity:16 low), 14-bit fields**.
Element width here is **4 bytes** (pointer), so this is **not** the 20-byte-entry list.

---

## 2. The two registries — and what they are *not*

`this+0x74` / `this+0x7C` are two `Vector<T>` of **20-byte entries**, count masked `0x3FFF`, and the
entry test is `entry[+4] == id` guarded by `entry[+0xC] != 0`. `sub_B3B57B` only *sweeps* them; it does
not append to them — it appends to a **third**, different container at `this+0x14` (4-byte pointers).
So the 20-byte lists are populated by some other path (not resolved in this pass), and `sub_B3B57B`'s
role toward them is purely eviction.

Verified: they are not the insert target, they are not the object list, and their entry type differs from
the child list. Their *purpose* is **[UNPROVEN]**; the two candidate readings, both labelled hypotheses:

* H1 — two provenance indexes over the same id space (locally created vs replicated child), which is why
  both must evict a colliding id before the new node joins the child list. Fits MP's master/replica split.
* H2 — two scope levels (per-session vs per-player).

Nothing read so far distinguishes them; the appending writer must be found by `xrefs_to_field`-style
search on `+0x74`/`+0x7C` (see §7).

### Comparison with the SP `HandleManager`

SP opened for this pass (`AC4BFSP.exe.i64`, session `96c580f6`). Quoted:

```c
// SP lookup  sub_A1E8D0
v5 = *(unsigned __int16 *)(this + 22);        // count: plain u16, NO 0x3FFF mask
v7 = *(_DWORD **)(this + 16);                 // begin at this+16
while ( v8[2] != a2 && (*v8 != a3 || v8[1] != a4) ) { ++v6; v8 += 4; ... }   // stride 16 bytes

// SP insert  sub_A1EAE0
v6 = sub_A5B4F0(*this, a3, 0);                // two-level: key a3 -> sub-table
... *(_DWORD *)sub_A61E10(this, a3, 0) = v7;  // create sub-table
... *(_DWORD *)sub_A61E10(v7, a2, 0) = a4;    // sub-table[a2] = value
```

| | MP `sub_B3B57B` registration | SP `sub_A1EAE0` / `sub_A1E8D0` |
|---|---|---|
| key | **id** at entry `+4`, plus `entry[+0xC]` live byte | three ints: entry `[+8]`, `[+0]`, `[+4]` |
| entry width | **20 bytes**, flat vector | **16 bytes**, flat inline array |
| count | `*(_WORD*)(base+6) & 0x3FFF` (packed count/cap word) | `*(_WORD*)(this+22)`, unmasked u16 |
| base | `[this+0x74]`, `[this+0x7C]` (two lists) | `[this+16]` (one list) + paged map at `this+4` |
| shape | flat vector of records | two-level map (key → sub-table → value) |
| on duplicate id | **evict (erase) then append** | overwrite value (`= a4`), no eviction |
| lock | recursive mutex at `this+40` | global `dword_4DD601C` (`sub_D587F0`/`sub_AC6580`) |

**Answer to "does SP already have this container under a different name": NO — not the same container.**
SP has a *capability-equivalent* id-keyed registry (`sub_A1EAE0` insert / `sub_A1E8D0` lookup, the
`ObjectID` handle map, mint `sub_A200D0`), but the container differs in entry width (16 vs 20), count
encoding (u16 at +22 vs 14-bit high word of a packed dword), structure (two-level paged map vs flat
vector) and duplicate policy (overwrite vs evict-then-append).

The MP container is a **generic `Vector<T>` template** (`+0` begin, `+4` count:16|cap:16, bit 30 =
non-trivial elements). Whether SP carries that same template elsewhere was **not** verified in this pass
(scope: two functions). Do not assert it either way.

---

## 3. `sub_75C411` — what it actually constructs

```c
char *__thiscall sub_75C411(char *this, int a2, char a3)
{
  *(_DWORD *)this = a2;                     // +0  = name string pointer
  *(this + 8) = a3;                         // +8  = a3
  *(_WORD *)(this + 9) = 0;                 // +9 alive=0, +10 pad
  *((_DWORD *)this + 4) = 0;                // +16 owner
  ... (+5..+9 -> +20..+36 zeroed)
  sub_D8D5E7(this + 40);                    // inner at +40
  *(this + 108..112) = 0;
  *((_DWORD *)this + 29..32) = 0;           // +116, +120, +124, +128
  if ( a2 ) *((_DWORD *)this + 1) = sub_404858(a2, 32);   // +4 = hash(name)
  return this;
}
```

**This is not a class constructor and there is no vtable, no COL, no class descriptor, no archetype.**
It is a *value initialiser* for one fixed 132-byte class. `a3` is copied to `+8` as a byte — not used as
a descriptor pointer. The name is resolved twice: stored verbatim at `+0`, and hashed (32-bit,
`h = (61*h) ^ (c-32)`) into `+4`. Since nothing holds a pointer into a descriptor table (the first pass's
`find_bytes` for descriptor→string pointers returned 0, and §6 below confirms the *name strings have no
xrefs at all*), object kind is identified by **hash**, not by vtable.

Consequence: `LocalPlayerExt`, `RemotePlayerExt`, `SessionInfos`, `Playerlist`, … are all **the same
132-byte class**, differentiated only by the string/hash at `+0`/`+4`. "Spawn by class name" was an
over-read of the first pass.

---

## 4. Callers of `sub_B3B57B` — 71 xrefs, 67 distinct sites

`xrefs_to 0xB3B57B` → `xref_count: 71`, `more: false` (full enumeration, so this is a complete caller set).

Two families:

1. **Known gameplay/slot callers** (first pass): `sub_74DF89` → `("RemotePlayerExt", 0, 0)`;
   `sub_74DFF3` → `("LocalPlayerExt", 0, -1)` (stored at `+239` = 0xEF) and `("RemotePlayerExt", 0, a2)`
   (stored at `+479` = 0x1DF).
2. **The online-services facade constructor `sub_76B3AC`** (0x1e2d bytes, 23 of the 71 sites). It
   installs `off_138C7C4` at `[esi+0xB8Ch]` and then creates 21 named children in sequence. The names are
   pushed as literals (bytes `68 imm32`; see the renderer caveat in §8). Full list, in creation order:

   `SessionInfos`, `MatchmakingInfos`, `GameplayInfosList`, `Playerlist`, `NPClist`, `TeamInfo`,
   `PlaylistsList`, `MapVote`, `FriendsWars`, `FriendsLeague`, `Leaderboard`, `TemplarProfile`,
   `FriendDares`, `NewsFeed`, `Notifications`, `ExtraContent`, `TokenPacks`, `EventInfoTree`,
   `EndGameResults`, `ClanInfo`, `ClanInvitations`

   ids cycle 0,1,2,… with `-1` for the singleton. (Address literals: `0x13935B4`, `0x13CAAAC`,
   `0x13AC5EC`, `0x138E878`, `0x13CAAA4`, `0x13ABF04`, `0x138CC9C`, `0x13CAAA4`… — all resolved with
   `get_string`, not guessed.)

So the factory's real job is **"the manager's named-child registry"**: session/player/service *facades*,
not world actors. No caller in the 71 reads a spawn message and hands over a class name — the names are
compile-time literals at every site examined. **There is no "spawn from message" through this function.**

---

## 5. Transferability verdict

**(a) Call MP-only code — impossible.** Two separate PE images; `AC4BFSP.exe` (43 MB) and
`AC4BFMP.exe` (28.9 MB) have different addresses for different code. Nothing establishes a shared address
space, and the gamenet classes are absent from SP (first pass, still UNPROVEN per rule 6 because it rests
on `class-info-map.tsv`).

**(b) Reimplement the sequence against SP objects — realistic, and now cheaply specified.** The whole of
`sub_B3B57B` reduces to five steps, each of which SP either has or can do with its own primitives:

| Step | MP | SP side |
|---|---|---|
| allocate+construct | `sub_401000(alloc,4,132)` + `sub_75C411` | `0xA38120` (allocate+construct, already mapped) |
| tag (name/hash, id, owner) | `+0/+4/+12/+16` | plain field writes on the SP object |
| evict same-id | sweep + `Vector::erase` | needs the SP target list identified |
| append to owner's live list | `Vector<ptr>::append` @ `owner+0x14` | the corresponding SP list at `+0x??` |
| mutate under a lock | recursive mutex @ `this+40` | global lock `dword_4DD601C` (`sub_D587F0`/`sub_AC6580`) is the SP idiom |

**(c) "SP already has the container, only the call is missing" — partially true, and it is the cheap
variant.** For *ObjectID-keyed* registration SP has the exact primitive pair: `sub_A1EAE0`(obj, k1, k2,
value) / `sub_A1E8D0`(key…) with mint `sub_A200D0`. If the object to be registered in SP is handle-keyed
(the normal case for SP gameplay objects), then "registration" is one call to `sub_A1EAE0` — no MP code,
no reimplementation of a container. What SP verifiably **lacks** is the *duplicate-id eviction* semantics;
`sub_A1EAE0` overwrites instead. Whether overwrite is sufficient depends on whether SP consumer code
tolerates a stale handle — that is a testable question, not an architectural one.

**Verdict: (b) for the node-tree factory, (c) for handle-keyed objects.** (c) is the cheap path and should
be tried first; (b) is only needed if the target object graph is the name-node tree, which for a co-op
player body it probably is not.

SP-side offsets a mod would need — status in `ops/evidence/`:

| Need | Offset/addr | Known in evidence? |
|---|---|---|
| SP allocate+construct | `0xA38120` | **yes** — prior passes |
| SP id-keyed insert / lookup / mint | `0xA1EAE0` / `0xA1E8D0` / `0xA200D0`, table at `this+16`, count `this+22`, stride 16 | **yes** (this pass, quoted) |
| SP global registry lock | `dword_4DD601C`, `sub_D587F0` / `sub_AC6580` | **yes** (this pass) |
| SP live-list the object must enter | not identified | **NO** |
| SP field slots for id / owner | not verified | **NO** |

---

## 6. The puppet path — what is and is not established

Verified message-class names exist in MP (`find_regex "^Puppet"` → 9 hits):

```
0x138ef18 PuppetTurnOnSpotEventSeed   0x138ef34 PuppetTurnOnSpotEvent
0x138ef4c PuppetLookAtEventSeed       0x138ef64 PuppetPlayActionEventSeed
0x138ef80 PuppetPlayActionEvent       0x138ef98 PuppetLookAtEvent
0x138efac PuppetControlEvent          0x13a2d84 PuppetActionData
0x13a2d98 PuppetAction
```

The `*Seed`/non-`Seed` pairing (Seed = the serialised/queued form, non-Seed = the applied form) plus the
master/replica message catalogue from the first pass describes the shape: the master serialises a
`PuppetControlEvent`/`PuppetPlayActionEvent` and the replica consumes it by **playing the action on the
remote body instead of simulating it** — which is why `RemotePlayerExt` exists per player id (§4) and why
`NetSoundReplicator`, `PuppetLookAtEvent` and `PuppetTurnOnSpotEvent` are separate classes (pose/aim and
idle-turn are replicated as data, not derived). That is the shape a mirror would want.

**But the concrete consumer is NOT resolved in this pass, and here is the negative, properly formed:**

```
CLAIM: no code references the puppet event name strings by pointer
METHOD: xrefs_to on all 9 addresses above (batch call, one idb)
COVERED: whole-idb xref index of AC4BFMP.exe.i64; all 9 strings examined, 0 xrefs each
NAMES: irrelevant (not a name-based claim); positive control — the same call batch returned 71 xrefs
       for 0xB3B57B, so the index demonstrably returns non-empty
VERDICT: NEGATIVE for pointer references -> the names are resolved by 32-bit hash (sub_404858), not by
         address; locating the consumer requires hashing "PuppetControlEvent" and searching the immediate,
         which was NOT done. Consumer identity: UNPROVEN.
```

---

## 7. RE targets discovered (for the next pass, in priority order)

1. **The appender to `manager+0x74` / `manager+0x7C`.** `sub_B3B57B` only erases. Find the writer and the
   20-byte entry's `+0/+8` fields — that decides H1 vs H2 in §2 and whether the eviction is even
   load-bearing.
2. **The hash→object resolver.** `sub_404858(name,32)` is the key function. Hash `"PuppetControlEvent"`,
   `"RemotePlayerExt"`, `"LocalPlayerExt"` and search those immediates; that reaches the type registry and
   the puppet consumer without needing pointer xrefs.
3. **`this+8` (registration-enabled flag).** Set by a different function; when it is 0 the object is
   created but never gets an id or the alive byte. That is the switch between "exists" and "registered" —
   the exact lever the SP mod wants.
4. **`sub_76B3AC`'s caller** — who builds the online-services facade, and whether gameplay objects ever
   reach `sub_B3B57B` through a second registry instance (a different `this` with the same layout).
5. **SP-side**: the live list a constructed object must join (the §5 gap), and whether SP carries the
   `Vector<T>` template with the `0x3FFF` packed count (would make (b) nearly free).

## 8. Method notes / caveats (read before trusting a listing)

- **`search_text` silently omits `push offset <string>` lines** in this idb. A region rendered as
  `mov ecx,[ebp+8]; or edi,-1; push edi; push 0; call sub_B3B57B` actually contains
  `68 B4 35 39 01` (`push "SessionInfos"`). Byte layout proved it (`get_bytes`), and the first "no name is
  pushed at this site" conclusion was wrong because of it. **Always `get_bytes`-check a call site's pushes
  before concluding which arguments are passed.** This is rule 1/rule 3 in practice.
- `decompile` renders `__thiscall` call sites without the implicit `this`, so `sub_B3B57B(x, y, z)` in a
  caller's decompile means `(this, name, a3, id)` — three visible args, four real ones.
- SP and MP were both opened and closed in this pass; SP's `sub_A200D0` carries the project's own header
  comment (ObjectID path 1–4), i.e. its notes are already in `ops/evidence/`.
