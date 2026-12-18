> **STATUS: WITHDRAWN (2026-11-08)** — see `class-census.md` + `hull-hp-found.md`. The “no such class exists” negative below is WRONG: the scan searched code for class ids, which can never find a class (ids live in `.data` descriptors). Those classes exist.

# Ship runtime hull HP — evidence from the decompiled corpus

**Question.** Where is the *runtime* ship hull HP (the value that goes down when a hull is hit by
cannon fire), and how is it reached from a ship entity?

**Verdict: NOT-FOUND in the decompiled corpus** (`C:\Users\Administrator\ac4-decomp`, 128,340 `.c`
files). No function in that corpus decrements or compares a live hull value, and **no runtime consumer
of `ShipHealthData`, `DamageLevelThresholdTemplate` or `ShipCollisionData` exists in it** — all seven
hits are archetype/settings serializers or a component-id *installation* routine. Section 6 gives the
one live dump that settles it (a template/runtime value match), and Section 7 lists exactly what
remains unproven.

Date: 2026-11-08. Build: `AC4BFSP.exe` sha256 pinned by `tools/crc_names.py`
(`bc11ad79…ab5150`).

---

## 1. Method and coverage

Everything below is from the decompiled tree, not from inference. Two independent scans:

1. **Literal scan (3 forms).** A decompiler prints the same 32-bit id as unsigned decimal
   (`2036133539`), as signed negative (`-1265714583`), or as hex (`0x79656F09`). A first pass that
   matched only unsigned decimal silently missed ids; the reported table below re-scans all three
   forms with `-?\b0x[0-9A-Fa-f]{6,8}\b|-?\d{6,10}\b`.
2. **Name vocabulary.** 90 class/resource names matching
   `Health|Damage|Hull|Sink|Wreck|HitPoint|Vitality|Durab` were harvested from the printable-ASCII
   set of the pinned exe, hashed with `zlib.crc32`, and each id was searched in all three forms.
   This is what turns "the id is not in the tree" into "the *class* is not referenced by id anywhere".

Coverage: 128,340 files, 0 skipped, full-file reads.

---

## 2. Hits and classification

Serializer test used: presence of `sub_9FC0B0` / `sub_9F55C0` / `sub_A4F9F0` / `sub_9FDBB0` with an
`a2 + 20` / `a2 + 24` stream-cursor pattern (read a dword, advance the cursor).

| VA | File | id hits | Class | Classification |
|---|---|---|---|---|
| `0x1229DD0` | `1229DD0.c` | `2036133539` ShipPhysicComponent (+4 unnamed ids) | **runtime** | component-id mask build + install. Not HP. §3.1 |
| `0x19DCCE0` | `19DCCE0.c` | `1235051677` DamageLevelThresholdTemplate | serializer | §3.2 |
| `0x10B5110` | `10B5110.c` | `1262645193`, `1235051677` | serializer | §3.2 |
| `0x12D4CA0` | `12D4CA0.c` | `1262645193` | serializer | §2.1 |
| `0x14414F0` | `14414F0.c` | `1262645193` | serializer | §2.1 |
| `0x1453950` | `1453950.c` | `1262645193` | serializer (`sub_A4F9F0`) | §2.1 |
| — | — | `2962429172` ShipCollisionData | **zero hits in all 3 forms** | absent |

### 2.1 The `+0x68 / +0x74` figure, per file (corrected)

The dispatch cites `ShipHealthData` at `+0x68` / `+0x74`. The two figures come from **different
archetype classes**, not from one object. Verified offsets, one line each:

```
10B5110.c:  sub_9FC0B0((char *)a2, 1262645193, (volatile __int32 *)(this + 104), off_28BD93C[0]);   // +0x68
10B5110.c:  sub_9FC0B0((char *)a2, 1235051677, (volatile __int32 *)(this + 108), off_28BD940[0]);   // +0x6C
12D4CA0.c:  sub_9F55C0((char **)a2, 1262645193, (volatile __int32 *)(this + 228), (int)off_2915C80[0]); // +0xE4
14414F0.c:  sub_9F55C0((char **)a2, 1262645193, (volatile __int32 *)(this + 116), (int)off_296B314[0]);  // +0x74
1453950.c:  sub_A4F9F0(v2, 1262645193, (int *)(this + 116), (_BYTE *)off_296B314[0]);                    // +0x74
19DCCE0.c:  return sub_9FC0B0((char *)a2, 1235051677, (volatile __int32 *)(this + 72), off_2A5AAB4);   // +0x48
```

So: `+0x68` is the *player/one archetype's* template block (`10B5110`), `+0x74` is *another*
archetype's (`14414F0`, `1453950`), `+0xE4` a third (`12D4CA0`). All four are template tuning.
No live-HP field is produced by any of them.

---

## 3. Quoted bodies

### 3.1 `sub_1229DD0` — the only *runtime* consumer of the ShipPhysicComponent id

Not a health routine. It builds a growable u32 array of component class-ids on the stack
(`v30`/`v31` = base/meta, `sub_A09AB0` = grow, `sub_A09B60` = move), pushing
`2036133539`, then `-1265714583`, `-2094962274`, `-1937071715`, `-1049110782`, then installs the
array into a descriptor object at `+16`:

```c
int __thiscall sub_1229DD0(int **this, int a2)
{
  ...
  v3 = *(this + 3);
  v4 = (volatile signed __int32 *)v3[41];              // *(entity + 0xA4)
  v5 = *(void (__thiscall **)(volatile signed __int32 *, int, int))(*v4 + 116);
  v5(v4, a2, 1);                                       // vtable+0x74 call on *(entity+0xA4)
  v35 = (*(int (__thiscall **)(int *))(*v3 + 148))(v3); // entity vtable+0x94 -> flags
  if ( v35 )
  {
    v6 = sub_5E8170();                                 // allocate descriptor
    sub_A062A0(&v30, 0);
    ...
    *(_DWORD *)(v30 + 4 * HIWORD(v7)) = 2036133539;     // ShipPhysicComponent
    ...
    *(_DWORD *)(v30 + 4 * HIWORD(v10)) = -1265714583;
    *(_DWORD *)(v30 + 4 * HIWORD(v13)) = -2094962274;
    *(_DWORD *)(v30 + 4 * HIWORD(v16)) = -1937071715;
    *(_DWORD *)(v30 + 4 * HIWORD(v19)) = -1049110782;
    *(_DWORD *)(v6 + 8) = (_BYTE)a2 != 0;
    if ( (unsigned int *)(v6 + 16) != &v30 )
      sub_A09B60(v6 + 16, (int)&v30, 4, dword_4DD5EE0); // move mask into descriptor+0x10
    ...
  }
  ...
  result = *((_DWORD *)v4 + 58);                       // *(v4 + 0xE8)
  if ( result && !(_BYTE)a2 )
  {
    if ( *((_BYTE *)v2 + 16) )
    {
      v29 = v2[6];
      *(_DWORD *)(result + 84) = v2[5];                // +0x54
      *(_DWORD *)(result + 92) = v29;                  // +0x5C
    }
  }
  return result;
}
```

**Field compared/decremented: none.** The only "comparison" is `if (v35)` (an entity flag) and the
only writes are two pointer-sized dwords to `result+0x54` / `result+0x5C`. The five ids pushed
together are a *component requirement set* — i.e. this is a "which components must exist / install
component pointers" pass, the same layer as the archetype serializers, not the damage pool.

The four unnamed ids (`3029252713`, `2200005022`, `2357895581`, `3245856514`) have **no name match**
in the exe printable-string set — UNPROVEN; they are not hull HP by any evidence, only co-listed.

### 3.2 `sub_19DCCE0` — DamageLevelThresholdTemplate serializer (template, not live)

Full body, 43 lines. Note the count is a `u16` at `+26` over a float/dword array at `+20`, and ten
more dwords at `+32…+68`:

```c
signed __int32 __thiscall sub_19DCCE0(int this, int a2)
{
  unsigned int i; int v5; _DWORD *v6; int v8;

  sub_9FC0B0((char *)a2, -2119999809, (volatile __int32 *)(this + 4), off_2A5AA94[0]);
  sub_9FDBB0((int **)a2, (int *)(this + 8), off_2A5AA98[0]);
  if ( (unsigned int)(*(_DWORD *)(a2 + 20) + 8) > *(_DWORD *)(a2 + 24) )
    sub_9F0990(a2);
  *(_DWORD *)(this + 12) = **(_DWORD **)(a2 + 20);
  *(_DWORD *)(a2 + 20) += 4;
  *(_DWORD *)(this + 16) = **(_DWORD **)(a2 + 20);
  *(_DWORD *)(a2 + 20) += 4;
  sub_105DDB0((int **)a2, this + 20, off_2A5AAA4);
  for ( i = 0; i < *(unsigned __int16 *)(this + 26);
        sub_9F54F0((char **)a2, -888200204, (volatile __int32 *)(*(_DWORD *)(this + 20) + 4 * i++), (int)off_2A5AAA4) )
    ;                                                  // element array + u16 count at +26
  *(_DWORD *)(this + 28) = **(_DWORD **)(a2 + 20);
  *(_DWORD *)(a2 + 20) += 4;
  v5 = *(_DWORD *)(a2 + 20);
  v6 = (_DWORD *)(this + 32);
  v8 = 10;
  do {                                                 // exactly 10 dwords: +32..+68
    if ( (unsigned int)(v5 + 4) > *(_DWORD *)(a2 + 24) ) sub_9F0990(a2);
    *v6 = **(_DWORD **)(a2 + 20);
    *(_DWORD *)(a2 + 20) += 4;
    v5 = *(_DWORD *)(a2 + 20);
    ++v6; --v8;
  } while ( v8 );
  return sub_9FC0B0((char *)a2, 1235051677, (volatile __int32 *)(this + 72), off_2A5AAB4);
}
```

Every store is *from the stream into `this`* — there is no arithmetic, no comparison, no
subtraction. This is deserialization of tuning data. It **cannot** be the hull HP.

`sub_10B5110` (29 lines, full) has the same shape at the archetype level: two raw dwords at `+12`
/`+16`, `sub_9FBBE0` to `+128`, then twelve `sub_9FC0B0` blocks including `1262645193` at `+104`
and `1235051677` at `+108`. Pure load path.

### 3.3 `sub_164C130` — the only component-id resolution pattern in the corpus

This is the reusable *reach* idiom, and the one worth copying into a probe. It walks a component
container (array pointer at `this + 104`, `u16` count at `this + 110`) and matches with the
already-proven class-id accessor `sub_A1D0D0`:

```c
unsigned int __thiscall sub_164C130(int this)
{
  v2 = *(void ***)(this + 104);
  for ( i = &v2[*(unsigned __int16 *)(this + 110)]; v2 != i; ++v2 )
  {
    if ( sub_A1D0D0(*v2) == 1271254080 ) break;
  }
  v4 = *(void ***)(this + 104);
  for ( j = &v4[*(unsigned __int16 *)(this + 110)]; v4 != j; ++v4 )
  {
    if ( sub_A1D0D0(*v4) == -521018858 ) break;        // 3773948438
  }
  ...                                                  // repeated for
  if ( sub_A1D0D0(*v8) == 2007701940 ) break;          // CSDamage
  ...                                                  // then the same over this + 112
```

So the engine's own way to get a component from a container is: `ptr = container[i];
if (sub_A1D0D0(ptr) == crc) → component`. Whether `this + 104` is the **ship entity's** container or
a sub-system's is UNPROVEN (see §7).

---

## 4. What the name vocabulary proves (the useful negative)

90 health/damage/hull names exist in the exe. Only **nine** of their crc ids occur anywhere in the
128,340-file corpus (all three literal forms):

```
2007701940  CSDamage                     3 files   155FA00, 164C130, 1933300
1475276487  CSrvNPCHealth                4 files   1371140, 155FA00, 164C130, 1933340
4196532175  CSrvPlayerHealth             2 files   155FA00, 1933340
1235051677  DamageLevelThresholdTemplate 2 files   10B5110, 19DCCE0
4189728177  FortDamageModifiers          1 file    17DD770
3907349943  HealthBarComponent           1 file    1497970
1529536034  PlayerHealthChangeEvent     1 file    19A20A0
2582413703  PlayerHealthCriticalEvent   1 file    14AD320
1262645193  ShipHealthData               4 files   10B5110, 12D4CA0, 14414F0, 1453950
```

**Zero occurrences, in any form,** of the ship-damage layer that must exist for hull HP to be
applied and shown:

`ActionShipHealth`, `ActionShipDamage`, `ActionShipDamageState`, `ActionSink`, `Sink`,
`SinkingTemplate`, `Sinking Ship`, `NavalDamageZone`, `NavalDamageZoneSettings`,
`NavalDamageZoneDataPack`, `ShipDamageEvent`, `ShipHealthCondition`, `ShipDamageCondition`,
`NavalHealthBarComponent`, `HealthService`, `HealthSettings`, `CSrvHealth`, `ShipCollisionData`,
`ExplosionDamageEvent`, `VolleyDamage`, `NPCVolleyDamage`, `PlayerVolleyDamage`.

Interpretation (bounded): the hull-damage system is not entered through a CRC-id lookup anywhere in
this corpus, **or** the functions that do it are not in this corpus. Those two cases are not
distinguishable from the tree alone — hence NOT-FOUND rather than "does not exist".

The related service files (`1371140` CSrvNPCHealth, `1933340`, `155FA00`, `164C130`) are
*npc/player* health and a component-gather routine; none touches a ship.

`sub_1933300` in full (49 bytes) shows the shape of the "register these ids" helpers:

```c
int __stdcall sub_1933300(_DWORD *a1)
{
  sub_59A8D0(a1, 1271254080, dword_4DD5EE0);
  return sub_59A8D0(a1, 2007701940, dword_4DD5EE0);   // CSDamage
}
```

---

## 5. Ruled out (with the evidence that rules it out)

| Candidate | Ruled out because |
|---|---|
| `*(ship+0x5C)+0x84` | already disproved before this pass (regenerating repair/physics); §3.1 also shows `+0x5C` is written as a *pointer* install, not a scalar pool |
| `ShipHealthData` block in an archetype (`+0x68` / `+0x74` / `+0xE4`) | all four sites are `sub_9FC0B0`/`sub_9F55C0`/`sub_A4F9F0` load-path calls; no arithmetic (§2.1, §3.2) |
| `DamageLevelThresholdTemplate` | same; `sub_19DCCE0` is a pure deserializer, ten dwords + `u16` array count (§3.2) |
| `ShipCollisionData` (2962429172) | zero hits in the entire corpus, all three literal forms |
| `ShipPhysicComponent` as the pool | its only consumer, `sub_1229DD0`, builds an id mask and installs two pointers; no float math (§3.1) |
| Any crc-id-addressed ship health component | of 90 health/damage/hull names in the exe, none of the ship-damage ones appear as an id in the corpus (§4) |

---

## 6. Verdict, and the single decisive dump

**NOT-FOUND** — the runtime hull HP is not in this decompiled corpus, and it is not reachable
through any of the three ids in the dispatch. What *is* established:

- The template holds tuning only (`ShipHealthData` max/damage tuning + `DamageLevelThresholdTemplate`
  ten levels). Confirmed against four independent serializers.
- The engine reaches components by `sub_A1D0D0(component) == crc` over a container
  (`array at +0x68`, `u16 count at +0x6E`, per `sub_164C130`).
- The hull pool is therefore a plain C++ member of a ship sub-object, not a reflected component,
  in every code path present here. (Stated as the reading of the evidence, not as fact — §7.)

**The one live dump that settles it** — a value-identity test against the template, which needs no
guess about offsets:

1. Freeze a solo naval fight with one AI brig in range. Resolve its entity `S` and assert
   `*(void**)S == 0x01E4A128`.
2. Snapshot, for `S` and for every pointer at `S+0x00 … S+0x100` (one level of indirection), all
   dwords in `+0x00 … +0x200`, interpreting each as both `u32` and `float`.
3. Fire **exactly one** cannonball; snapshot again immediately. Keep the fields that changed.
4. The hull HP is the field that (a) decreased by a constant amount matching the cannon's damage,
   (b) decreases again by the same amount on the next identical hit, (c) is `> 0` while the ship
   floats, and (d) started at a value **equal to a float inside the archetype's `ShipHealthData`
   block** (`archetype+0x68` for the `sub_10B5110` class, `+0x74` for the `sub_14414F0`/`sub_1453950`
   class).
5. Confirm by writing `0.0`: the sink sequence must start. That is the oracle — it cannot be passed
   by a coincidental float.

If step 4 yields two candidates, the template value match in 4(d) is the discriminator.

---

## 7. UNPROVEN (do not cite as fact)

- Whether `this + 104 / +0x6E` in `sub_164C130` is the **ship entity's** component container or a
  sub-system object's. The pattern is proven; the ownership is not.
- Whether the archetype's `ShipHealthData` block is the *only* place max hull HP is stored, and
  therefore whether a runtime pool exists at all — the corpus contains no reader of that block.
- The four unnamed ids co-listed with `ShipPhysicComponent` in `sub_1229DD0`
  (`3029252713`, `2200005022`, `2357895581`, `3245856514`): no name match in the exe string set; no
  claim made about them.
- Whether the damage/sink functions exist in the binary but were never decompiled into this tree.
  The negative in §4 is a statement about the corpus, not about the game.
- `sub_1229DD0`'s write to `result+0x54` / `result+0x5C`: the *identity* of `result`
  (`*((_DWORD *)v4 + 58)`, `v4 = *(ship+0xA4)`) is a pointer read, not proven to be a ship sub-object.
- No live probe was run in this pass. Nothing here is verified against a running game.

## 8. Reproduction

```
# 3-form id scan + 90-name vocabulary (temp script, not committed)
py -3.14 C:\Users\Administrator\AppData\Local\Temp\opencode\shipscan3.py
py -3.14 C:\Users\Administrator\AppData\Local\Temp\opencode\shipscan6.py

# id -> name, from the pinned exe
cd projects\assassins-creed\bf-coop
py -3.14 ref\AC4Coop\tools\crc_names.py 1262645193 1235051677 2036133539
```
