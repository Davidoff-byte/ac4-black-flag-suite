# `"FACTION"` → "is X hostile to Y": PC-side evidence

Binary: `AC4BFSP.exe`, sha256 `bc11ad79…5150`, base `0x400000`, no ASLR.
Decomp tree: `C:\Users\Administrator\ac4-decomp\` (one `.c` per function, filename = uppercase hex VA).
No source edits, no game launch. Everything below is quoted from the decompile tree; anything not
proven by those quotes is in **UNPROVEN** at the bottom.

---

## 1. What the faction value *is*

### 1a. The `{key, value}` store — `sub_986600` (0x986600, 365 B)

Both values are **heap strings**, 8 bytes per entry, 16-bit count.

```c
  v3 = this + 4;
  v4 = *(_DWORD *)(this + 4);
  v5 = v4 + 8 * *(unsigned __int16 *)(this + 10);     // base + 8*count  -> count is u16 at container+6
  ...
  v12 = *(unsigned __int16 *)(v3 + 6) + 1;
  *(_WORD *)(v3 + 6) = v12;                           // grow count
  v13 = (char **)(v9 + 8 * v12 - 8);
  ...
    sub_407A00(v13, v14);                             // entry[0] = strdup(key)
    v13[1] = nullptr;
    sub_407A00(v13 + 1, v15);                         // entry[1] = strdup(value)
  ...
    if ( !strcmp(v6, Source) )                        // lookup by key
      sub_407A00((char **)(v4 + 4), a3);              // overwrite value (entry+4)
```

So the map is `char* key -> char* value`. Container: `+0` = entry base, `+4` = cap|flags (`& 0x3FFF`),
`+6` = `u16` count. **No integer payload exists in this map.**

### 1b. Publisher A — `sub_15DF6E0` (0x15DF6E0, 348 B)

```c
  v13 = sub_133A4C0(a4);
  if ( v13 )
  {
    v14 = *(char **)(v13 + 8);          // faction + 8 == char*  (a STRING)
    if ( !v14 )
      v14 = (char *)byte_1E3E570;       // "" fallback
    sub_986600(a2, "FACTION", v14);
  }
```

### 1c. Publisher B — `sub_1070CA0` (0x1070CA0, 976 B)

```c
  v12 = *(_DWORD *)(a4 + 36);                       // faction handle on the ship record (offset 0x24)
  if ( v12 )
  {
    v13 = *(char **)(v12 + 8);                      // same +8 -> char*
    if ( !v13 ) v13 = (char *)byte_1E3E570;
    sub_986600(a3, "FACTION", v13);
  }
  else
  {
    v32 = nullptr;
    sub_407A00(&v32, "INVALID");                    // literal string "INVALID"
    ...  sub_986600(a3, "FACTION", v14);
  }
```

**Conclusion (proven by 1b/1c):** the `"FACTION"` *published* value is a **display name string**
(`*(char**)(faction + 8)`), plus the sentinel `"INVALID"` when the ship record has no faction.
It is **not** an id, not a pointer, and not the thing to compare. The comparable identity is the
faction object pointer itself (section 2).

### 1d. The FactionSelector — `sub_1C6FA90` (0x1C6FA90, 39 B)

```c
char __thiscall sub_1C6FA90(_DWORD *this)
{
  const char *v1;

  if ( ((*(int *)(*(this + 8) + 8) >> 31) & *(_DWORD *)*(this + 8)) != 0 )
    return 1;
  v1 = sub_A03540();
  sub_A2A8D0("%s does not have a FactionSelector set up", v1);
  return 0;
}
```

Idiom: `selector = *(this+8)`; faction pointer = `*selector` (selector+0); validity = sign bit of
`*(int*)(selector+8)`. Same mask idiom appears at every call site, e.g. `13AFA30`:
`**(_DWORD **)(dword_4DE6D48 + 244) & (*(int *)(*(_DWORD *)(dword_4DE6D48 + 244) + 8) >> 31)`.

---

## 2. The Faction object and the ally/enemy arrays

### 2a. Entity → Faction* — `sub_133A4C0` (0x133A4C0, 125 B)

```c
int __cdecl sub_133A4C0(int a1)
{
  v1 = a1;
  if ( !a1 ) return 0;
  v3 = (_DWORD *)sub_6F5F70(a1);
  v4 = v3;
  if ( v3 && sub_F916A0(v3) )
    return v4[41];                       // +0xA4  ->  Faction*  (direct path)
  v5 = sub_11DDD60(&a1, v1);             // fallback: smart-handle cell
  v6 = (_DWORD *)*v5;
  v7 = *(_DWORD *)(*v5 + 8);
  v8 = a1;
  v9 = *v6 & (v7 >> 31);                 // selector->faction, masked by sign bit
  if ( !_InterlockedDecrement((volatile signed __int32 *)(a1 + 4)) && (*(_DWORD *)(v8 + 8) & 0xFFFFFF) == 0 )
    sub_A094D0(byte_4DD5FA0, v8);        // release temp ref
  return v9;
}

// sub_6F5F70 (0x6F5F70, 29 B)
int __cdecl sub_6F5F70(int a1)
{
  if ( a1 && (v2 = *(_DWORD *)(a1 + 232)) != 0 )   // entity+232 (0xE8) -> manager
    return *(_DWORD *)(v2 + 28);                   // manager+28 -> actor
  else return 0;
}
```

`sub_133A4C0` is the single accessor: **entity handle → Faction\***, resolving either
`*(actor + 0xA4)` or the embedded FactionSelector. 40 files call it — this is the faction surface:

```
1032990 1047800 11D41A0 122B0F0 1402C10 1413680 143C810 1461970 15104F0 156D040 1596960
15C5D10 15CFF50 15CFF90 15DF6E0 15E50F0 15F0290 16156F0 167F0A0 16F97A0 1711480 17114C0
1711500 1719FF0 171A040 1738780 175BC60 176C410 17DF880 17DF970 189C260 18BDDF0 1988030
19BD440 1A340C0 1B52050 1C95DA0 1CE8730 1CF3380 (+ 133A4C0 itself)
```

### 2b. Membership test — `sub_15DFF10` (0x15DFF10, 129 B)

```c
char __thiscall sub_15DFF10(unsigned __int16 *this, int *a2)
{
  v2 = *(_DWORD **)this;
  v3 = *(_DWORD *)this + 4 * *(this + 3);      // this+0 base, u16 count at this+6
  if ( *(_DWORD *)this == v3 ) return 0;
  ...
    while ( *a2 != *v2 ) { if ( (unsigned int)++v2 >= v3 ) return 0; }
  ...
  return 1;
}
```

**It is a linear array of 4-byte keys, not a bitset.** The container format is the same
`{ptr at +0, cap|flags at +4, u16 count at +6}` as `sub_986600`'s map — so `Faction+12` and
`Faction+20` are inline **arrays of faction handles** (4 B each).

### 2c. Relation queries — `sub_19017C0` / `sub_1906170`

```c
// 0x19017C0 (93 B): "is key a1 present in array a2"
char __stdcall sub_19017C0(volatile signed __int32 *a1, unsigned __int16 *a2)
{
  if ( !a1 ) return 0;
  v3 = sub_A0BDE0(byte_4DD5FA0, 0, a1);       // temp ref on the key
  a1 = v3;
  v4 = sub_15DFF10(a2, (int *)&a1);           // array scan
  ...
  return v4;
}

// 0x1906170 (133 B): tri-state relation, this = Faction*
char __thiscall sub_1906170(int this, volatile signed __int32 *a2, int a3)
{
  switch ( a3 )
  {
    case 1:  // neither ally nor enemy  -> NOT allied AND NOT hostile = "unrelated"
      result = !sub_19017C0(a2, (unsigned __int16 *)(this + 12))    // +0x0C
            && !sub_19017C0(a2, (unsigned __int16 *)(this + 20));   // +0x14
      break;
    case 2:  // self or ally list
      result = a2 == (volatile signed __int32 *)this || sub_19017C0(a2, (unsigned __int16 *)(this + 12));
      break;
    case 3:
      result = sub_11A03D0((char *)this, (int)a2);                  // not inspected
      break;
    default: result = 0;
  }
  return result;
}
```

### 2d. The two-argument predicates (the usable API)

```c
// 0x17114C0 (64 B) — bool sub_17114C0(entityA, entityB)
BOOL __cdecl sub_17114C0(int a1, int a2)
{
  v2 = sub_133A4C0(a1);                       // Faction*
  v3 = sub_133A4C0(a2);
  return v2 && v3 && (unsigned __int8)sub_19017C0(v3, v2 + 20);   // is B in A's ENEMY array
}

// 0x1711500 (68 B) — bool sub_1711500(entityA, entityB)
BOOL __cdecl sub_1711500(int a1, int a2)
{
  v2 = sub_133A4C0(a1);
  v3 = sub_133A4C0(a2);
  return v2 && v3 && (v3 == v2 || (unsigned __int8)sub_19017C0(v3, v2 + 12));  // same faction OR ally array
}

// 0x1711480 (58 B) — with an explicit relation mode
char __cdecl sub_1711480(int a1, int a2, int a3)
{
  if ( sub_133A4C0(a1) && (v4 = sub_133A4C0(a2)) != 0 )
    return sub_1906170(v4, a3);               // mode 1 = unrelated, 2 = ally, 3 = sub_11A03D0
  else return 0;
}

// 0x1719FF0 (72 B) — bool sub_1719FF0(entity)  [player-relative ENEMY]
BOOL __cdecl sub_1719FF0(int a1)
{
  v1 = sub_6F6010(a1);                        // *(entity+92) -> sub_70E810  == "owner/player ref"
  v2 = sub_133A4C0(a1);                       // Faction*(entity)
  v3 = sub_133A4C0(v1);                       // Faction*(owner)
  return v2 && v3 && (unsigned __int8)sub_19017C0(v3, v2 + 20);
}

// 0x171A040 (76 B) — bool sub_171A040(entity)  [player-relative ALLY]
BOOL __cdecl sub_171A040(int a1)
{
  v1 = sub_6F6010(a1);
  v2 = sub_133A4C0(a1);
  v3 = sub_133A4C0(v1);
  return v2 && v3 && (v3 == v2 || (unsigned __int8)sub_19017C0(v3, v2 + 12));
}

// 0x6F6010 (27 B)
int __cdecl sub_6F6010(int a1)
{
  if ( a1 && (v2 = *(_DWORD *)(a1 + 92)) != 0 ) return sub_70E810(v2);   // entity+0x5C -> owner
  else return 0;
}
```

**Faction object layout (as used by the code above):**

| offset | type | meaning | evidence |
|---|---|---|---|
| `+0x08` | `char*` | display name | `15DF6E0`, `1070CA0` (`"FACTION"` value) |
| `+0x0C` | array `{ptr,cap,u16 cnt}` | **allies** (own faction *not* stored here) | `1711500`, `1906170 case 2` |
| `+0x14` | array `{ptr,cap,u16 cnt}` | **enemies** | `17114C0`, `1719FF0`, `1906170 case 1` |

Identity of a faction == the pointer itself (`v3 == v2` in `1711500`/`171A040`; `a2 == this` in
`1906170 case 2`; equality against `Faction*` in `143C810`/`189C260`).

---

## 3. The hostility path that already runs in-game

### 3a. `CLConflict` — `sub_13AFA30` (0x13AFA30, 829 B)

String literals embedded in this function (PC binary, not PS3):

```
'CLConflict_EnterFight_Illegal'                      line 81
'CLConflict_EnterFight'                              line 105
'CLConflict::EnterFightAsFirstFighter() (Enemy)'     line 120
'CLConflict::EnterFightAsFirstFighter() (Ally)'      line 152
```

Faction selection inside it (same masked-handle idiom, then `sub_14A08B0` = start fight):

```c
  v6 = **(_DWORD **)(**(_DWORD **)(v5 + 8) + 20) & (*(int *)(*(_DWORD *)(**(_DWORD **)(v5 + 8) + 20) + 8) >> 31);
  v26 = sub_15C56A0(v24);
  v27 = 0;
  if ( v6 ) v27 = v6 == v24;                     // <-- faction comparison is POINTER equality
  ...
  v14 = (*(int *)(*(_DWORD *)(dword_4DE6D48 + 244) + 8) >> 31) & **(_DWORD **)(dword_4DE6D48 + 244);
  if ( v14 ) { ... sub_14A08B0(v14, v7, "CLConflict::EnterFightAsFirstFighter() (Enemy)", ...); }
  ...
  v16 = **(_DWORD **)(dword_4DE6D48 + 248) & (*(int *)(*(_DWORD *)(dword_4DE6D48 + 248) + 8) >> 31);
  if ( v16 ) { ... sub_14A08B0(v16, v7, "CLConflict::EnterFightAsFirstFighter() (Ally)", ...); }
```

`dword_4DE6D48 + 244 / +240 / +248 / +236` are four *different* global FactionSelector slots
(enemy-listed, ally-listed, …) — i.e. the conflict system already selects a faction to fight as/with.

### 3b. The debug "Nuke" path *proves the polarity of `sub_1719FF0`*

`sub_13D2CB0` (0x13D2CB0, debug menu) registers four handlers that differ **only** in two flags
`a6` = ally/enemy and `a7` = land/naval:

```c
sub_1B0D250(0, 3, "Nuke Enemies",                (int)sub_13C8650, ...);
sub_1B0D250(1, 2, "Nuke Allies",                 (int)sub_13C8670, ...);
sub_1B0D2F0(0, 1, 3, "Naval Incapacitate nearby Enemy ships", (int)sub_13C86F0, ...);
sub_1B0D2F0(1, 2, 3, "Naval Incapacitate nearby Ally ships",  (int)sub_13C8710, ...);
```

```c
sub_13C8650 -> sub_13C1040(a3, ..., /*a6*/0, /*a7*/0);   // Enemy, land
sub_13C8670 -> sub_13C1040(a3, ..., /*a6*/1, /*a7*/0);   // Ally,  land
sub_13C86F0 -> sub_13C1040(a3, ..., /*a6*/0, /*a7*/1);   // Enemy, naval
sub_13C8710 -> sub_13C1040(a3, ..., /*a6*/1, /*a7*/1);   // Ally,  naval
```

And inside `sub_13C1040` (0x13C1040, 1009 B), land branch (`case 2`, no naval manager):

```c
        v24 = (_DWORD *)((*(int *)(*(_DWORD *)(v50[0] + 4 * v23) + 8) >> 31) & **(_DWORD **)(v50[0] + 4 * v23));
        if ( v24 )
        {
          v26 = true;
          if ( !sub_1311FB0(v24 + 39) && !sub_FFFF20(v24 + 39) || !(unsigned __int8)sub_1719FF0(v24) )
          {
            v25 = v24[39];
            if ( (v25 & 7) != 2 || (v25 & 0x1F8) != 0x98 )
              v26 = false;
          }
          if ( a6 )
          {
            if ( !v26 )
            {
LABEL_28:                       // <-- actually kills/incapacitates v24
              ...
            }
          }
          else if ( v26 )
          {
            goto LABEL_28;
          }
```

`a6 == 0` ("Nuke Enemies") kills when `v26` is **true**; `a6 == 1` ("Nuke Allies") kills when `v26`
is **false**. Since `sub_1719FF0` is the only relation call in the condition, `v26 == sub_1719FF0(v24)`
means **"is an enemy"** — i.e. `sub_1719FF0` is the PC `IsEnemyOfThePlayer` equivalent
(`sub_171A040` is its `IsAllyOfThePlayer` twin; note the extra `v3 == v2` self-faction term).

The naval branch delegates the same choice to the naval manager:

```c
      if ( a7 )  sub_1096740(v18, (int)v62, v20, ArgList, a6);
      else       sub_10964F0(v18, (int)v62, v19, ArgList, a6);   // a6 = ally/enemy filter
```

### 3c. PS3 name map

No PC string or symbol for `CLConflict::CanDoConflict_PlayerEnemyHandler_IsEnemyOfThePlayer_PlayerPerceptionMonitor`
exists in the tree. Full-text search of the 12 572-row `strings` table for `IsEnemyOfThePlayer`,
`PlayerPerceptionMonitor`, `Hostile` → **zero** rows. `Perception` yields only
`Ai::UpdatePerceptionManager` / `PerceptionManager` in `6626C0.c`. So the PC predicate cannot be
located by name; it is located **by call-graph/semantics** (3b), which is what the quoted code does.

---

## 4. Verdict

**FEASIBLE-VIA-`sub_17114C0` (0x17114C0) for generic A-vs-B, and FEASIBLE-VIA-`sub_1719FF0` /
`sub_171A040` for player-relative, with one unresolved input (player identity) that needs a probe.**

Co-op "is X hostile to Y", per player entity handle `hX`, `hY`:

```
FX = sub_133A4C0(hX)          // 0x133A4C0  entity -> Faction*
FY = sub_133A4C0(hY)
hostile_XY = (FX != 0 && FY != 0) && sub_19017C0(FY, FX + 0x14)   // == sub_17114C0(hX, hY)
ally_XY    = (FX != 0 && FY != 0) && (FY == FX || sub_19017C0(FY, FX + 0x0C))  // == sub_1711500(hX,hY)
neutral_XY = sub_1906170(FX, FY, 1)                              // == sub_1711480(hX, hY, 1)
```

Player-relative (the co-op-relevant one, no second handle needed):

```
isEnemyOfPlayer = sub_1719FF0(hEntity)     // 0x1719FF0
isAllyOfPlayer  = sub_171A040(hEntity)     // 0x171A040
```

Either call one of the wrappers directly, or reimplement in-place: resolve both factions with
`sub_133A4C0`, then scan `FX + 0x14` with `sub_15DFF10` semantics (4-byte handle array, `u16` count
at `container+6`). No allocation, no side effects; `sub_19017C0` only takes/releases a temp ref on
the key handle.

Minimal hook sequence for an "is X hostile to Y" oracle in the co-op mod:

1. Obtain entity handles (already available from your existing entity enumeration).
2. `call 0x133A4C0` on each → `Faction*` (0 = no faction → treat as hostile-to-nobody / neutral).
3. Compare `Faction*` for equality first (same faction ⇒ never hostile, per `1711500`'s `v3 == v2`).
4. Else `call 0x19017C0(otherFaction, selfFaction + 0x14)`.
5. For player-relative checks `call 0x1719FF0` / `0x171A040` on the entity.

---

## 5. UNPROVEN (do not treat as fact)

1. **`sub_6F6010(h)` returns *the local player*.** Proven: it returns `sub_70E810(*(h + 0x5C))`.
   Not proven: that this resolves to the local player rather than a squad/owner/faction-leader.
   The debug-menu polarity (3b) implies "the reference entity whose enemy list decides 'enemy'",
   but the identity itself is unverified. → needs one runtime probe (read the returned pointer for
   a known player pawn vs a known NPC in the same session).
2. **`sub_6F5F70` / `sub_F916A0` semantics.** Proven: `*(*(entity+0xE8)+0x1C)` then a
   two-`u16` comparison against `sub_15295E0()`'s object. Not proven: whether `sub_F916A0` means
   "registered/alive", "same world", or an ordering test (its body is a sign-bit comparison of
   `u16` fields at `+44/+46`). If it is an ordering test, `sub_133A4C0`'s direct path may be
   conditional.
3. **Directional semantics of the +0x14 array.** The code proves `sub_19017C0(Faction(B),
   Faction(A)+0x14)` is the exact test used by "Nuke Enemies". It is *not* proven whether enemy
   lists are symmetric (A lists B ⇔ B lists A); a co-op test should OR both directions unless a
   probe shows symmetry.
4. **`Faction + 0x08` is *always* the name string.** Proven only in the two publisher sites
   (`15DF6E0`, `1070CA0`) where `"FACTION"` is written, and `0` falls back to `""`. If some faction
   subtype stores something else at +8, the name read would be wrong (`"FACTION"` only).
5. **`sub_1906170` case 3 (`sub_11A03D0`)** and **`sub_1311FB0` / `sub_FFFF20`** in `13C1040`
   were not inspected. Case 3 is unknown relation mode; the two calls in `13C1040` only gate a
   type check (`v24[39] & 7 == 2 && & 0x1F8 == 0x98`).
6. **`dword_4DE6D48 + 236/240/244/248`** are read as FactionSelector slots by `13AFA30`; their
   individual roles (which is "player", "enemy", "ally", "neutral") were not resolved.
7. **The PS3 symbol** `CLConflict::CanDoConflict_PlayerEnemyHandler_IsEnemyOfThePlayer_PlayerPerceptionMonitor`
   (≈`0x01650f60` PS3) has **no** PC counterpart found by name. `sub_1719FF0` is an equivalence
   argument from behaviour, not a name match.

## 6. Files / VAs cited

| VA | size | file | role |
|---|---|---|---|
| 0x986600 | 365 | `986600.c` | `{char*,char*}` key/value map |
| 0x15DF6E0 | 348 | `15DF6E0.c` | publishes `"FACTION"` = `*(faction+8)` |
| 0x1070CA0 | 976 | `1070CA0.c` | publishes `"FACTION"` from ship record `+0x24`, `"INVALID"` fallback |
| 0x1C6FA90 | 39 | `1C6FA90.c` | FactionSelector validity check |
| 0x133A4C0 | 125 | `133A4C0.c` | entity → Faction* |
| 0x6F5F70 | 29 | `6F5F70.c` | `*(*(e+0xE8)+0x1C)` |
| 0xF916A0 | 88 | `F916A0.c` | actor validity/ordering test |
| 0x6F6010 | 27 | `6F6010.c` | entity → owner handle (`+0x5C` → `sub_70E810`) |
| 0x15DFF10 | 129 | `15DFF10.c` | array membership scan (`u16` count at `+6`) |
| 0x19017C0 | 93 | `19017C0.c` | `isInArray(faction, array)` |
| 0x1906170 | 133 | `1906170.c` | relation mode 1/2/3 |
| 0x1711480 | 58 | `1711480.c` | (A,B,mode) relation |
| 0x17114C0 | 64 | `17114C0.c` | **A considers B enemy** |
| 0x1711500 | 68 | `1711500.c` | **A considers B ally** |
| 0x1719FF0 | 72 | `1719FF0.c` | **is enemy of player(ref)** |
| 0x171A040 | 76 | `171A040.c` | **is ally of player(ref)** |
| 0x13AFA30 | 829 | `13AFA30.c` | `CLConflict_EnterFight` / `EnterFightAsFirstFighter` |
| 0x13C1040 | 1009 | `13C1040.c` | debug nuke: `v26 = sub_1719FF0(...)`, `a6` polarity |
| 0x13C8650/70 | 29 | — | Nuke Enemies / Allies thunks |
| 0x13C86F0/8710 | 29 | — | Naval Enemy / Ally thunks |
| 0x13D2CB0 | 6316 | `13D2CB0.c` | debug menu registration strings |
