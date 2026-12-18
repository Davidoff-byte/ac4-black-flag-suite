# OBJECTIVE_START / OBJECTIVE_STOP — event payload decode

**Task:** decode the payload of the objective events so a grow-only `(missionId, objectiveId)` union
(decision D-003) can be driven from them.
**Binary:** `AC4BFSP.exe`, sha256 `bc11ad79…5150` — re-verified at probe time
(`sha256 ok: True bc11ad79…`, base `0x400000`, no ASLR).
**Method:** static only. Bodies read from `C:\Users\Administrator\ac4-decomp\`; vtable and
immediate references read out of the pinned PE with a section-mapped dword scan. No game launch,
no source edits.

**Verdict: PARTIAL.** The *envelope* is fully decoded (record layout, delegate layout, call shape,
subscriber map, registration path). The *payload* is **not** a struct: it is
`(record*, int32 a3)` for `OBJECTIVE_START` and `(record*, int32 a3, int32 a4)` for `OBJECTIVE_STOP`.
No mission id and no objective id are present in any observed raise. Details in §7.

---

## 1. The two entry points, quoted

`9CD730.c` (VA `0x9CD730`, size 123) — **1 payload int**:

```c
int __thiscall sub_9CD730(const char ***this, int a2, int a3)
{
  v4 = this + 7;
  sub_D587F0(this + 7);                                   // enter critical section
  v5 = (int *)sub_9CAB80(this + 33, (char **)&a2);        // map lookup, key = a2 (a char*)
  if ( v5 ) v6 = *v5; else v6 = 0;                        // v6 = record*
  result = ((int (__thiscall *)(const char ***))(*this)[9])(this);   // bus-enabled gate
  if ( (_BYTE)result )
  {
    if ( v6 )
    {
      result = (*(int (__cdecl **)(int, unsigned int, int, int))(*(_DWORD *)(v6 + 12) + 16))(
                 *(_DWORD *)(v6 + 12) + 4,                         // arg1: delegate+4
                 *(_DWORD *)(*(_DWORD *)(v6 + 12) + 12) & 0xFFFFFFFC, // arg2: delegate+12, low 2 bits cleared
                 v6,                                                // arg3: the record
                 a3);                                               // arg4: payload int
      if ( (_BYTE)result )
        result = sub_9CD110(this, (char **)v6);                // finaliser
    }
  }
  if ( v4 ) return sub_AC6580(v4);                          // leave critical section
  return result;
}
```

`9CD6B0.c` (VA `0x9CD6B0`, size 127) — **2 payload ints**, byte-for-byte the same body with one
extra argument:

```c
int __thiscall sub_9CD6B0(const char ***this, int a2, int a3, int a4)
{
  ...
  v6 = *v6ptr;   // record, looked up from this+33 by name a2
  ...
      result = (*(int (__cdecl **)(int, unsigned int, int, int, int))(*(_DWORD *)(v7 + 12) + 16))(
                 *(_DWORD *)(v7 + 12) + 4,
                 *(_DWORD *)(*(_DWORD *)(v7 + 12) + 12) & 0xFFFFFFFC,
                 v7,
                 a3,
                 a4);
      if ( (_BYTE)result )
        result = sub_9CD110(this, (char **)v7);
```

`a2` is typed `int` by the decompiler but is a **`const char*` name**: it is passed by address to
`sub_9CAB80`, whose first act is `v3 = *a2; v4 = **a2;` and then a character walk — i.e. it hashes a
C string. Confirmed by every external call site passing a string literal.

`this + 33` (dwords) = **`this + 0x84`** = the name→record hash map. Lookup is also exposed
standalone:

```c
// 9CBB00.c  sub_9CBB00(this, char* a2)
v2 = sub_9CAB80(this + 33, &a2);
if ( v2 ) return *(_DWORD *)v2; else return 0;
```

---

## 2. The event record — 16 bytes, `sub_98A170` (VA `0x98A170`, size 44)

```c
int __thiscall sub_98A170(int this, char *Source, int a3)
{
  *(_DWORD *)this = 0;
  sub_407A00((char **)this, Source);   // assign/duplicate string  -> field +0
  sub_A062A0(0);
  *(_DWORD *)(this + 12) = a3;         // -> field +12
  return this;
}
```

| off | width | field | status |
|-----|-------|-------|--------|
| `+0x00` | 4 | `char* name` — the event name (`"OBJECTIVE_START"`, …), heap copy | **PROVEN** (`sub_407A00` on `this`) |
| `+0x04` | 8 | not written by `sub_98A170` | **UNPROVEN** — `sub_A062A0(0)` is called with a single literal `0`, so nothing here is demonstrably initialised by this function |
| `+0x0C` | 4 | `delegate*` — the bound handler object | **PROVEN** (`*(_DWORD *)(this + 12) = a3`) |

Allocation is `sub_4061F0(16, 4, sub_A085B0(16, 4, dword_4DD5EE0))` inside `sub_9CBA90`
(see §3) — i.e. exactly 16 bytes.

The map value returned by `sub_9CAB80` is `record*`; the raise path then dereferences
`*(record + 12)` to reach the delegate. That is only coherent with `+12 = delegate*`, which the
`sub_98A170` store confirms directly.

### Subscriber map internals (bonus, proven by `sub_9CA940` insert + `sub_9CAB80` lookup)

`sub_9CA940` (VA `0x9CA940`, size 315) is the insert. Node = 12 bytes
`{char* key@0, int value@4, node* next@8}`; hash is `i = 33*i + c` over the string (djb2 family);
bucket = `i % capacity`; capacity at `map+0x10`, bucket array at `map+0x14`, count at `map+0x0C`.
With `map = bus + 0x84`, that is bus `+0x90` count, `+0x94` capacity, `+0x98` buckets — quoted:

```c
v12 = i % *(this + 4);                                    // capacity
v13 = *(_DWORD *)(*(this + 5) + 4 * v12);                 // bucket chain
...
v14 = sub_4061F0(12, 4u, *this);
*(_QWORD *)v14 = v20;            // {char* key, int value}
*(_DWORD *)(v14 + 8) = 0;        // next
++*(this + 3);                   // count
```

---

## 3. The delegate — 20 bytes, created by the content table

`sub_9CBA90` (VA `0x9CBA90`, size 112) is **subscribe**:

```c
_DWORD *__thiscall sub_9CBA90(int *this, char *Source, int a3)
{
  v4 = this + 7;
  sub_D587F0(this + 7);
  v5 = sub_A085B0(16, 4, dword_4DD5EE0);
  v6 = sub_4061F0(16, 4u, v5);
  if ( v6 ) a3 = sub_98A170(v6, Source, a3);   // fill the 16-byte record
  else      a3 = 0;
  result = sub_9CA940(this + 33, &Source, &a3); // insert into map at +0x84
  if ( v4 ) return (_DWORD *)sub_AC6580(v4);
  return result;
}
```

Callers of `sub_9CBA90` build the handler as a **20-byte** object and pass it as `a3`.
Verbatim from `1622D70.c` (the `OBJECTIVE_START` registration is at line 662):

```c
  v176 = (int (__stdcall *)(int))sub_160D7E0;
  v101 = sub_A085B0(0x14u, 4u, dword_4DD5EE0);        // 0x14 = 20 bytes
  v102 = sub_4061F0(20, 4u, v101);
  if ( v102 )
  {
    v103 = (_QWORD *)sub_463CB0((int)v175, this, &v176);
    v104 = v103[1];
    *(_QWORD *)(v102 + 4)  = *v103;      // +4..+11
    *(_DWORD *)v102        = off_1E42DF4; // +0: static table used by every delegate of this class
    *(_QWORD *)(v102 + 12) = v104;       // +12..+19 written as ONE 8-byte value
  }
  else { v102 = 0; }
  sub_9CBA90((int *)dword_4DD2FE0, "OBJECTIVE_START", v102);
```

and `OBJECTIVE_STOP` two blocks later (line 678) with `sub_10C8790` / `sub_1613220`.
(`FACTION_USE`, `GADGET_USED`, `PLAYER_KILL`, `PLAYER_LOOT`, `BUILDING_UNLOCK`, `AWARD_UNLOCK`,
`SEQUENCE_START`, `ACTIVITY_STOP`, … are registered the same way in the same function.)

| off | width | field | status |
|-----|-------|-------|--------|
| `+0x00` | 4 | `off_1E42DF4` — shared static table for all delegates of this class | **PROVEN** (store in `1622D70.c`) |
| `+0x04` | 4 | bound object (`v103[0]`) — becomes **argument 1** of the call | **PROVEN** by shape (`*(record+12)+4`) |
| `+0x08` | 4 | second half of the same 8-byte factory value; **not** read by the raise path | **PROVEN** unread by raise; meaning UNPROVEN |
| `+0x0C` | 4 | low dword of an 8-byte pair; passed as **argument 2**, masked `& 0xFFFFFFFC` | **PROVEN** (mask visible in both raisers) |
| `+0x10` | 4 | high dword of that pair; **the call target** (`*(delegate+16)`) | **PROVEN** (indirect call through `*(v6+12)+16`) |

The raise is therefore, exactly:

```
delegate_fn( delegate+4 , *(delegate+12) & ~3 , record , a3 [, a4] )
```

The `{+12,+16}` qword is written as one 8-byte unit and one half is used as a call target and the
other as a masked integer argument — that is consistent with a pointer-to-member / vtable-thunk pair,
but the *interpretation* is **UNPROVEN**; only the mechanics above are proven.

---

## 4. Who raises the objective events

`OBJECTIVE_START` / `OBJECTIVE_STOP` have dedicated thunks. Both subtract 4 from `this`, so the
event-raise interface is a **secondary base**: the object passed in is the interface pointer, and
`this - 4` recovers the object that `sub_9CD730`/`sub_9CD6B0` expect.

```c
// 9CE570.c  (size 24)
int __thiscall sub_9CE570(const char ***this, int a2)
{ return sub_9CD730(this - 4, (int)"OBJECTIVE_START", a2); }

// 9CE590.c  (size 28)
int __thiscall sub_9CE590(const char ***this, int a2, int a3)
{ return sub_9CD6B0(this - 4, (int)"OBJECTIVE_STOP", a2, a3); }
```

Sibling thunks in the same table: `9CE5B0` → `"ACTIVITY_STOP" (a2,a3)`, `9CE5D0` →
`"SEQUENCE_START" (a2)`, `9CE5F0` → `"SEQUENCE_STOP" (a2,a3)`, `9CE610` → `"AWARD_UNLOCK" (a2)`,
`9CE560` → `sub_9CE4D0(this-4,"GAME_STOP")` (no payload), `9CE050` → `"FRIENDS"`, `9CE4D0` variants
`"GAME_LOC"`, `"CONFLICT_FORT_STOP"`, `"HARPOONING_STOP"`.

### The raising vtable, read from the binary (not inferred)

An imm32 scan of the pinned PE for `0x9CE570` / `0x9CE590` returns exactly **one** reference each —
a contiguous table of function pointers in `.rdata`:

```
0x025A210C  0x009D20C0     ; slot 0
0x025A2110  0x009D3660     ; slot 1
0x025A2114  0x009CE550     ; slot 2
0x025A2118  0x009CE560     ; slot 3  GAME_STOP
0x025A211C  0x009CE570     ; slot 4  OBJECTIVE_START
0x025A2120  0x009CE590     ; slot 5  OBJECTIVE_STOP
0x025A2124  0x009CE5B0     ; slot 6  ACTIVITY_STOP
0x025A2128  0x009CE5D0     ; slot 7  SEQUENCE_START
0x025A212C  0x009CE5F0     ; slot 8  SEQUENCE_STOP
0x025A2130  0x009CE610     ; slot 9  AWARD_UNLOCK
0x025A2134  0x009C5770     ; slot 10
0x025A2138  0x00D1B650     ; slot 11
```

Immediately before the table (`.rdata`) sit the plain strings `PEC\0`, `HERO\0`, `UPGRADES\0`,
`SAVEGAME\0`, `GAMELOC\0` — the same name space the raisers use.

`0x25A210C` occurs as an immediate only twice in the whole image: `0x009D18A0` and `0x009D20EF`.
`0x9D18A0` lies inside `sub_9D1850` (VA `0x9D1850`, size **2156**), which is also the function that
appends `"OBJECTIVE_START"`, `"OBJECTIVE_STOP"`, `"SEQUENCE_START"`, … into the object's name array
and interns each into the global string-id manager:

```c
  Source = nullptr;
  sub_407A00(&Source, "OBJECTIVE_START");
  ...
  v16 = (char **)(v14 + 4 * v15 - 4);        // *(this+31) array, count *((_WORD*)this+65)
  ...
    sub_407A00(v16, v17);
  ...
    v18 = sub_80AC30(dword_2AC40F4, (unsigned int)Source);
    (*(void (__thiscall **)(_DWORD, char *, int))(**(_DWORD **)dword_2AC40F0 + 20))(
      *(_DWORD *)dword_2AC40F0, Source, v18);
```

So the object at `dword_4DD2FE0` is constructed by `sub_9D1850`: it carries the raise vtable
`0x25A210C`, the name array at `+0x7C` (count `+0x82`, capacity `+0x80`), the critical section at
`+0x1C`, the name→record map at `+0x84`, and a callback hook at `+0xA0`.
Layout reading: `+0` = primary vtable (used by `(*this)[9]` / `[10]` in the 9CD7xx/9CBB30 bodies),
`+4` = the raise interface (`0x25A210C`) — which is exactly why the thunks subtract 4. The *store
offset* of `0x25A210C` was not quoted line-by-line (**UNPROVEN at field level**, implied by the
`this-4` adjustors and the primary-vtable slot indexing).

---

## 5. Observed payload values

Direct, inline dispatch — `1600F80.c` (size 219), the queue-drain path. This is the fullest literal
example, and it shows the whole sequence without helper indirection:

```c
      v2 = **(int ***)(v1 + 292);
      v4 = *v2;
      v5 = v2[2] >> 31;
      ...
      v7 = sub_9CBB00(v3, "OBJECTIVE_STOP");
      if ( ((unsigned __int8 (__thiscall *)(const char ***))(*v3)[9])(v3)
        && v7
        && (*(unsigned __int8 (__cdecl **)(int, unsigned int, int, int, int))(*(_DWORD *)(v7 + 12) + 16))(
             *(_DWORD *)(v7 + 12) + 4,
             *(_DWORD *)(*(_DWORD *)(v7 + 12) + 12) & 0xFFFFFFFC,
             v7,
             v5 & v4,      // a3
             5) )          // a4
      {
        sub_9CD110(v3, (char **)v7);
      }
```

`v5 = v2[2] >> 31` is an arithmetic shift, so `v5 & v4` is `v2[0]` when `v2[2] >= 0`, else `0`.
`1601260.c` is the same loop shape and passes `*(_DWORD *)(this + 32)` as `a4`:

```c
      v4 = *(_DWORD *)(v2 + 32);
      v6 = *v3;
      v7 = v3[2] >> 31;
      v9 = v4;
      ...
             v7 & v6, v9);
```

Raises via the convenience wrappers (grep of the tree, quoted as-is):

| file:line | call | a3 | a4 |
|---|---|---|---|
| `1601260.c:53` | `sub_FE8B70(dword_4DD2FE0, "OBJECTIVE_START", 0)` | 0 | — |
| `16014F0.c:26` | `sub_FE8B70(dword_4DD2FE0, "OBJECTIVE_START", 0)` | 0 | — |
| `164E4A0.c:53` | `sub_FE8B70(dword_4DD2FE0, "OBJECTIVE_START", 0)` | 0 | — |
| `1601260.c:52` | `sub_12DECD0(dword_4DD2FE0, "OBJECTIVE_STOP", 0, *(_DWORD *)(v2 + 32))` | 0 | caller field |
| `16014F0.c:33` | `sub_12DECD0(dword_4DD2FE0, "OBJECTIVE_STOP", 0, 29)` | 0 | 29 |
| `160D7E0.c:39` | `sub_12DECD0(dword_4DD2FE0, "OBJECTIVE_STOP", 0, 29)` | 0 | 29 |
| `164E4A0.c:52` | `sub_12DECD0(dword_4DD2FE0, "OBJECTIVE_STOP", 0, v6)` | 0 | v6 |
| `1601060.c:41` | `sub_12DECD0(v13, "OBJECTIVE_STOP", v11 & v10, v12)` | masked int | v12 |
| `1601060.c:49` | `sub_12DECD0(v7, "OBJECTIVE_STOP", 0, v8)` | 0 | v8 |
| `F9F930.c:17` | `sub_12DECD0("OBJECTIVE_STOP", result, 4)` | (3 args only) | 4 |
| `F9F9D0.c:35` | `sub_12DECD0("OBJECTIVE_STOP", v5, 30)` | (3 args only) | 30 |

**Caveat, stated plainly:** `sub_12DECD0` is called with **3 and 4 arguments at different sites** and
with a non-`dword_4DD2FE0` first argument at `1601060.c`. Its true signature is therefore *not*
established by the decompiler, and the argument mapping in those table rows is **UNPROVEN**. Only
`sub_FE8B70(bus, name, int)` has a consistent shape at all of its sites. The two rows that are
mechanically certain are the inline dispatches in §5's code blocks.

What the payload demonstrably is *not*: a struct. There is no second-level dereference of `a3`/`a4`
anywhere in `9CD730`/`9CD6B0` — they are forwarded verbatim into the delegate call as plain 32-bit
values. Whatever they mean, they are values, not pointers to a mission/objective record.

---

## 6. The finaliser `sub_9CD110` — a formatting/notification chain

```c
int __thiscall sub_9CD110(const char ***this, char **a2)
{
  v8 = 0;
  sub_981100((int)a2, (char **)&v8);            // derive a second string from the record
  v3 = (const char *)v8;
  if ( !v8 ) v3 = byte_1E3E570;                 // default: ""
  v4 = *a2;                                     // record->name  (field +0)
  if ( !*a2 ) v4 = (char *)byte_1E3E570;
  sub_9CBB30(this, v4, (int)v3, *(_DWORD *)(dword_4DD5EDC + 4));
  ...
  if ( v8 )
  {
    v7 = sub_80AC30(dword_2AC40F4, v8);         // intern string -> id
    return (*(int (__thiscall **)(_DWORD, int, int))(**(_DWORD **)dword_2AC40F0 + 20))(
             *(_DWORD *)dword_2AC40F0, v6, v7);
  }
```

and `sub_9CBB30` looks the name up in the `+0x7C` name array, formats, then fires the hook at
`+0xA0`:

```c
      v6 = sub_4248D0(this + 31, (const char **)&v12);   // name array lookup
      ...
      if ( v8 )
      {
        sub_DCD5F0(a3);
        sub_DCD5F0(Source);
        v11 = a4;
        sub_E08080();
        sub_E07560(&a3, &v12, v11);                      // format(name, secondString, a4)
        ...
      }
      result = (int (__cdecl *)(char *, int))*(this + 40);   // +0xA0 hook
      if ( result )
        return (int (__cdecl *)(char *, int))result(Source, v10);
```

`sub_981100` (VA `0x981100`, size 278) derives the second string from the record; its body is a
string builder and was **not** decoded — **UNPROVEN** what that string is (it is *not* `record+0`,
which is used separately as `v4`).

---

## 7. Verdict

**PARTIAL.**

**Proven**

1. `OBJECTIVE_START` → `sub_9CD730(bus, "OBJECTIVE_START", int32)` → delegate gets `(record, int32)`.
2. `OBJECTIVE_STOP` → `sub_9CD6B0(bus, "OBJECTIVE_STOP", int32, int32)` → delegate gets
   `(record, int32, int32)`.
3. The record is 16 bytes: `{char* name@0, ?@4..11, delegate*@12}`.
4. The delegate is 20 bytes: `{table@0, boundObj@4, ?@8, ctx@12, fn@16}`; called as
   `fn(delegate+4, *(delegate+12) & ~3, record, a3[, a4])`.
5. The bus object is `dword_4DD2FE0`, built by `sub_9D1850`: raise vtable `0x25A210C` (slots 4/5 =
   the two objective thunks), name array `+0x7C`, name→record map `+0x84`, hook `+0xA0`.
6. Every observed direct raise passes `0` for `OBJECTIVE_START`'s single payload int, and
   `(0, <small int>)` for `OBJECTIVE_STOP`, where the small ints observed are `4, 5, 29, 30` or a
   caller-side field (`*(this+32)`).
7. The payload never carries a pointer: `a3`/`a4` are forwarded as raw 32-bit values.

**Not present / not decodable from this event**

* **No `missionId`. No `objectiveId`.** No call site encodes a mission/objective identity into the
  payload; the only string involved is the constant event name itself. The events are notifications
  ("an objective chapter started/stopped") on an interface that also carries `GAME_STOP`,
  `SEQUENCE_START/STOP`, `AWARD_UNLOCK`, `ACTIVITY_STOP`, `BUILDING_UNLOCK`, `PLAYER_KILL` — a
  UI/telemetry/notification facade, not a mission-state container.
* Consequence for **D-003**: a grow-only `(missionId, objectiveId)` union **cannot be driven from the
  `OBJECTIVE_START`/`OBJECTIVE_STOP` payload as observed**. It must be read from
  `::Ai::Mission::MissionManager` (`dword_2AC1E8C`, accessor `0x61EDC0`), with these events usable at
  most as a *timing trigger*, not as the key source.

**UNPROVEN (explicit)**

1. Meaning of the `int32` payload(s). Small values `4, 5, 29, 30` look like a stop/reason code, and a
   `*(this+32)` field is passed once, but no code was read that consumes them.
2. Record fields `+0x04 .. +0x0B` — not written by `sub_98A170`; `sub_A062A0(0)` takes a single
   literal and was not decoded.
3. Delegate field `+0x08`, and whether the `{+12,+16}` qword is a pointer-to-member-function pair or
   a `{context, thunk}` pair.
4. Whether the *store* of vtable `0x25A210C` lands at bus `+0` or `+4` (only the imm32 sites
   `0x9D18A0` / `0x9D20EF` and the `this-4` adjustors are proven).
5. `sub_FE8B70` / `sub_12DECD0` / `sub_9CE4D0` bodies — arity only. `sub_12DECD0`'s 3-vs-4-argument
   inconsistency means the wrapper call-site table in §5 is indicative, not authoritative.
6. `sub_981100`'s derived second string, and therefore what `sub_9CBB30` formats and hands to the
   `+0xA0` hook.
7. All callers of vtable slots 4/5 (`call dword ptr [reg+0x10]` / `[reg+0x14]`) were not enumerated.
   The thunk signature `(int a2)` leaves open that *some* caller passes a real objective handle;
   every *observed* caller passes `0`.

## 8. The one next probe

Enumerate **callers of vtable slots 4 and 5** and flatten the `sub_12DECD0` prototype, then read
whatever consumes the payload ints (the delegate bodies: `sub_160D7E0` for STOP, `sub_463CB0`'s
target for START):

```
py -3.14 ops\tools\pe_probe.py 0x160D7E0 30        # STOP delegate — what does it do with a3/a4?
py -3.14 ops\tools\pe_probe.py 0x9CE570 8 --bytes  # confirm thunk bytes / adjustor
```

If `sub_160D7E0` (and its START counterpart) only feeds a banner/HUD/sound path, the events are
confirmed to be presentation-only and D-003 must be driven from `MissionManager` exclusively.
