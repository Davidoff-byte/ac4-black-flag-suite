# "Naval Invisible" (`obj+0x54C`) — is it a render-hide seam?

Status: **static only, tree-based. No IDB session was opened for this note** (the decompiled tree
already contained every function quoted below, so IDA was not required; nothing was left open to
close). Source tree: `C:\Users\Administrator\ac4-decomp\<VA>.c`, built from
`AC4BFSP.exe.i64` (imagebase `0x400000`, 32-bit). Class names come from
`ops/evidence/class-info-map.tsv` (vtable → class id → name).

**Headline:**

| question | answer |
|---|---|
| Is the byte real state? | **Yes.** 3+ native writers plus a save/restore pair on the same object. |
| What object is it on? | The **per-ship entity object** returned by the handle→object deref `sub_FB3220(handle, 0)` — *not* `GcLShip` (§2). |
| Does it gate rendering? | **No evidence. n = 0 readers.** The only read of that byte is a save-for-later-restore (§3). |
| Does it gate simulation? | **No evidence. n = 0 readers.** |
| Usable hide seam? | **No.** F1 (the source ship stays visible) **stands**. |

---

## 1. The chain, re-read from the tree (confirms the prior note, `0x13CB520`)

```c
// 0x13CB520  sub_13CB520  size=140
if ( a2 )
{
  v3 = *(_DWORD *)(a2 + 12);                     // debug context -> entity/world
  if ( v3 )
  {
    v4 = *(_DWORD *)(v3 + 92);                   // entity + 0x5C
    v5 = v4 ? *(int ***)(v4 + 2292) : nullptr;   // (entity+0x5C) + 0x8F4  -> handle
    if ( v5 )
    {
      v6 = sub_105B470(v5);                      // ecx = handle ; deref
      if ( v6 )
      {
        v7 = sub_FB3220(v6, 0);                  // handle -> object
        if ( v7 )
        {
          v8 = *(_BYTE *)(v7 + 1356);            // byte at +0x54C
          if ( a1 )
          {
            if ( a1 == 1 )
              *(_BYTE *)(v7 + 1356) = v8 == 0;   // toggle
          }
          else if ( a3 )                         // a1 == 0 -> display the value
          {
            v9 = (_UNKNOWN **)&unk_25DEA64;
            if ( v8 ) v9 = &off_25DEA60;
            v10 = sub_A2A8D0((char *)off_26BA9B8, v9);
            sub_407A00(a3, v10);
          }
        }
      }
    }
  }
}
```

`sub_105B470` is the handle deref (unchanged from the prior note, re-read here):

```c
// 0x105B470  sub_105B470  size=27
v1 = *(this + 1437);                     // handle ptr at this+0x1674
if ( v1 == &dword_4DD5F8C ) return 0;    // empty-handle sentinel
else return (v1[2] >> 31) & *v1;
```

Note the debug item's **third state**: with `a1 == 0` it does **not** touch the flag — it only
renders `off_25DEA60` / `unk_25DEA64` (two strings) into the menu. So the menu can display the byte
without writing it, which is what a real state field looks like. It is not a one-shot event.

---

## 2. What `obj` actually is: the ship **entity**, not `GcLShip`

`sub_FB3220` returns the payload of a container of handles:

```c
// 0xFB3220  sub_FB3220  size=338   (a2 == 0 path)
v3 = sub_79B5E0();
sub_525590(a1, (int)v3, (int *)&v14);          // fill v14 = handle array
v16 = v14 + 4 * HIWORD(v15);                   // stride 4 = array of pointers
...
while ( 1 )
{
  if ( !a2 || (...range test against sub_79B5E0()...) )   // a2 == 0 -> body always runs
  {
    v9  = (*(int (__thiscall **)(int))(*(_DWORD *)(*(_DWORD *)v4 + 12) + 12))(*(_DWORD *)v4 + 12);
    v10 = *(_DWORD *)(v9 + 100);                // +0x64 of the entry's sub-object
    if ( v10 )
      if ( sub_F92210(*(void **)(v9 + 100)) )   // class-info range predicate
        break;                                  // -> return v10
  }
  v4 += 4;
  ...
}
```

`sub_F92210` is a **class-info range test**, not a vtable identity test:

```c
// 0xF92210  sub_F92210  size=88
v2 = sub_11E94C0();
v3 = (*(int (__thiscall **)(void *))(*(_DWORD *)this + 20))(this);   // slot 5 -> class-info
v4 = *(unsigned __int16 *)(v3 + 46) - *(unsigned __int16 *)(v2 + 46); // type_hi
...
return (range_lo_ok & range_hi_ok) == 1;
```

`+44`/`+46` is the `type_lo`/`type_hi` pair of the class-info record (the same two columns the class
map is built from). So `sub_FB3220(handle, 0)` = *"deref this handle and return the object if it is
of the requested class range"*.

**Two independent facts place the returned object on the entity side, not on `GcLShip`:**

1. A caller reads a **component-class bitset** off it:

```c
// 0x1095AB0  sub_1095AB0  size=135
v2 = *(int **)(this + 5748);                        // the same +0x1674 handle
v3 = (v2 == &dword_4DD5F8C) ? 0 : (*v2 & (v2[2] >> 31));
result = sub_FB3220(v3, 0);
if ( *(_BYTE *)(this + 1061)
  || result
  && (result = *(_DWORD *)(result + 64),           // +0x40 -> bitset
      ((1 << (*((_WORD *)off_28EA634 + 33) & 0x1F))
       & *(_DWORD *)(result + 4 * (*((unsigned __int16 *)off_28EA634 + 33) >> 5))) != 0) )
```

`*(obj+0x40)` indexed by `4 * (class_id >> 5)`, one bit per class id, is the object's
**component-class bitset** — the thing an *entity* carries, not a component.

2. Another caller takes a **separate hop** from it to the ship's health, which lives in the
   `0x121xxxx` (GcLShip) region:

```c
// 0x12FC4F0  sub_12FC4F0  size=71
v3 = (_DWORD *)sub_FB3220(a2, 0);
if ( *(this + 31) )
{
  a2 = sub_121F3E0(v3);            // entity -> ship data, an extra hop
  if ( (unsigned __int8)sub_15DFE50(&a2) ) return true;
}
```

3. `GcLShip` itself is a **component** with a known class record and ctor:

| field | value | source |
|---|---|---|
| vtable | `0x026A34E8` | `class-info-map.tsv` |
| class id | `1961215795` (`crc32("GcLShip")`) | same |
| size | `0xB70` | same |
| ctor | `0x121E8E0`, `*(_DWORD *)this = &off_26A34E8;` | `121E8E0.c:56` |

**`0x121E8E0` contains zero occurrences of `1356`** — the `GcLShip` ctor never touches `+0x54C`.
By contrast the large multi-handle ctor `0x1AB4800` does initialise it:

```c
// 0x1AB4800  sub_1AB4800  size=1405
*(this + 80) = &dword_4DD5F8C;      // +0x140 handle sentinel (the entity handle layout)
...
*((_BYTE *)this + 1356) = 0;        // line 212  <- +0x54C initialised to 0
```

**Conclusion:** `obj` is the **per-ship entity (clone) object**, size > `0x550`, carrying handles and
a component-class bitset. `+0x54C` is an **entity-level byte**. It is not a `GcLShip` field, so a
hide written here would have to be honoured by the entity, not by the hull component.

*Not proven:* the entity object's own vtable / class name (the caller passes a vtable in at
`0x1AB4800`, and the deref goes through a class-info range, so no single vtable can be read off this
path). See UNPROVEN-1.

---

## 3. Every access to `+0x54C` in the tree, sorted by which object it belongs to

Method: `Select-String -Pattern '\+ 1356\)'` over all `*.c` (62 hits, complete list) plus a literal
`0x54C` sweep (no hex-form offset expressions exist) plus a bare-`1356` sweep for offset tables
(only function addresses and a `case 1356:` state-machine id — `9F2550.c:81`, an id, not an offset).

### 3a. On the entity object — writers, and **one read that only saves the value**

```c
// 0x19F3860  sub_19F3860  size=80    "apply"
v2 = (*(int (__thiscall **)(_BYTE *))(*(_DWORD *)this + 76))(this);   // slot 0x4C -> handle
result = sub_FB3220(v2, 0);                                           // same reach as 13CB520
if ( result )
{
  v4 = *(this + 32);                        // new value
  *(this + 34) = *(_BYTE *)(result + 1356); // <-- READ: save the old value
  *(_BYTE *)(result + 1356) = v4;           // write the new value
  v5 = sub_10828B0();                       // pool-alloc 224 bytes (0x418A80(...,224,16))
  *(_DWORD *)(v5 + 52) = 40;                // message id 40
  *(_BYTE *)(v5 + 215) = *(this + 33);
  return sub_64D8C0((void *)v5, v2);        // vtbl+36 -> sub_423C10(msg, handle)
}
```

```c
// 0x19F38B0  sub_19F38B0  size=73    "revert"
v2 = (*(int (__thiscall **)(_BYTE *))(*(_DWORD *)this + 76))(this);
result = sub_FB3220(v2, 0);
if ( result )
{
  *(_BYTE *)(result + 1356) = *(this + 34); // restore the saved value
  v4 = sub_10828B0();
  *(_DWORD *)(v4 + 52) = 40;
  *(_BYTE *)(v4 + 215) = *(this + 33) == 0;
  return sub_64D8C0((void *)v4, v2);
}
```

This pair is a **scoped override**: set on action start, restore on action end, and each time
dispatch message id `40` (`*(msg+52)`) to the entity (`sub_64D8C0` → vtable slot 9 → `sub_423C10`).
It is the only code that *reads* the byte, and it reads it solely to preserve it. It does not branch
on it, draw anything, or call a streamer.

Two more probable same-object writers (entity-shape `this`: `+0x140`-region fields, `+0x204`/`+0x20C`
action state, naval ids via `sub_1070B40(mgr, id, 1)`):

```c
// 0x1962290  sub_1962290  size=849
LOBYTE(v8) = sub_1070B40(v40, v12, 1);       // naval membership test, v40 = naval manager
...
if ( v8 != (int *)5 ) goto LABEL_14;
if ( v43 ) { *(_BYTE *)(a1 + 1356) = 1; }    // <- set on the "ship/boarding" branch
```

```c
// 0x1976130  sub_1976130  size=1700
*(_BYTE *)(this + 1356) = 0;                 // line 165  <- clear
```

### 3b. On `CharacterController` — the *other* `+0x54C` byte (do not confuse them)

`CharacterController` = vtable `0x01E6EE10`, class id `4024897656` (`class-info-map.tsv`), and its
ctor is `0x7C0420`:

```c
// 0x7C0420  sub_7C0420  size=1200
sub_74F700((int)this);
*(_DWORD *)this = &off_1E6EE10;              // CharacterController vtable
...
*(this + 1356) = 0;                          // line 156
```

Readers on this class (all gate the controller's own per-frame work behind "is the controlled
entity visible"):

```c
// 0x7AD090  sub_7AD090  size=48
if ( *(_BYTE *)(this + 1356) )
{
  v2 = sub_6F5F70(*(_DWORD *)(this + 8));
  if ( v2 && (*(unsigned __int8 (__thiscall **)(int))(*(_DWORD *)v2 + 52))(v2) )
    return true;
}
```

```c
// 0x7C88C0 (and identically 0x7C97F0, 0x7CB7E0)
if ( !*(_BYTE *)(a1 + 1356)
  || (v5 = sub_6F5F70(*(_DWORD *)(a1 + 8))) == 0
  || !(*(unsigned __int8 (__thiscall **)(int))(*(_DWORD *)v5 + 52))(v5) )
{
    ... controller update body ...
}
```

Writers on this class (all via `sub_52B180()` = the controller, proven by the shared `+0x15C` write
and the `+0x15` byte pair):

```c
// 0x49A600  sub_49A600  size=119
v5 = sub_52B180(v4);                 // -> CharacterController
...
*(_BYTE *)(v5 + 21) = a2 == 0;
*(_BYTE *)(v5 + 1356) = a2;
```

```c
// 0x4CA5E0  sub_4CA5E0:114   /   0x4CAE80  sub_4CAE80:64
v15 = sub_52B180(v14);  ... *(_BYTE *)(v15 + 21) = 0; *(_BYTE *)(v15 + 1356) = 1;
v7  = sub_52B180(v6);   ... *(_BYTE *)(v7  + 21) = 1; *(_BYTE *)(v7  + 1356) = 0;
```

`7C88C0` writes `*(__m128 *)(a1 + 160)`; `49A600` writes `*(_OWORD *)(v5 + 160) = 0`. Same object —
this is one class, and it is **not** the ship.

### 3c. Everything else at `+1356` is a different field on a different class

All remaining hits are `_DWORD`/`float`/array accesses: `128CA10` (`sub_873FE0(this+1356)`),
`13B8D50`, `13D7CE0`, `144DAB0`, `15C54B0`, `15C7F90` (a vtable *slot* number `+1356`), `15D01A0`,
`1624C50`, `1626AB0`, `1930ED0`, `193C530` (`float`), `19D4200`/`19EDCD0`/`19EE110`/`19EE1B0`
(bitfield dword `<< 22 >> 26`), `1A66EA0`/`58AAC0` (`v3[1356] = off_...`, a vtable array index),
`8721D0`, `8C7180`, `8CCFB0`, `8D60F0`, `8DA000`, `8DE0D0`, `8E14E0`, `8E6EB0` (`= 15`, small
struct), `961AD0`, `B7BCF0`, `B8BFE0`, `D63D10`, `D67D20`, `D6F5E0`, `D7E290` (`float` at `+1356`
next to `+1700`/`+3400`/`+6816`, i.e. big physics objects). None of them is a byte on the entity.

---

## 4. Verdict

* **The flag is real state, not a dead menu entry.** The debug item writes the same byte that a
  gameplay action pair (`0x19F3860` / `0x19F38B0`) saves, overwrites and restores, and that
  `0x1962290` / `0x1976130` set and clear.
* **It has no consumer.** Across every decompiled function, the byte at `+0x54C` on that object is
  read exactly once — to save it for restore. No draw call, no visibility list, no streamer, no
  LOD/alpha field, no AI/perception test, no physics read. **n = 0 readers that act on the value.**
* Therefore it **cannot** be shown to gate rendering, and it **cannot** be shown to gate simulation
  either. Calling "Naval Invisible:" a *hide* is unsupported by the binary. F1 stands.

The two mechanisms that could still produce an effect are both **out of tree** and unproven:
the dispatched message id `40` (`*(msg+52)`, `0x19F3860`), and a generic property/offset table that
would read `+0x54C` without a static `+ 1356` expression (no such table found — §3 preamble).

**"Dead toggle" is the verdict for the hide question: the byte is writable state whose effect is
unobservable from native code.**

---

## 5. Would a mod call be usable? — No (candidate only, must not ship as a hide)

If the F0-a in-game probe is ever run, this is the exact write, and it is the *only* one supported by
the evidence:

```c
/* UNSAFE AS A HIDE — no consumer proven. Candidate for probe F0-a only. */
/* entity = sub_FB3220(handle, 0);  // handle from entity+0x5C -> +0x8F4 (see §1)      */
/* -- same object that 0x13CB520 toggles and 0x19F3860 saves/restores --              */
unsigned char* pFlag = (unsigned char*)(shipEntity + 0x54C);
unsigned char  old   = *pFlag;      /* save: this is exactly what 0x19F3860 does      */
*pFlag = 1;                         /* "invisible"                                     */
/* revert: *pFlag = old;             // 0x19F38B0 restores the saved byte             */
```

Guards a mod would need, all implied by the code above:

1. `shipEntity != 0` and it is the object the *handle deref* returned (not `GcLShip`, not
   `CharacterController` — the two `+0x54C` bytes are different fields, §3b).
2. Save the previous byte before writing (`0x19F3860`'s own discipline) — the value is not a
   write-only latch; `0x19F38B0` exists precisely to put it back.
3. Expect **no** visual change: nothing in the tree consumes the value. Any claim of hiding needs
   the in-game probe, not this write.

**Reversible: yes, mechanically** (restore the saved byte; also the debug menu's toggle `a1 == 1`
flips it back). **Effective: unknown, and natively unsupported.**

---

## 6. UNPROVEN (do not build on these)

1. **The entity object's class name / vtable.** The deref (`0xFB3220`) filters on a class-info
   *range*, not a vtable, and the ctor `0x1AB4800` takes its vtable as an argument. It is proven to
   be a large multi-handle object with a component-class bitset at `+0x40` and an initialised byte at
   `+0x54C`; it is proven **not** to be `GcLShip` (whose ctor never touches `+0x54C`) and **not**
   `CharacterController`. "Entity"/"EntityGroup" is an inference from shape, not from a vtable.
2. **What message id `40` does.** `0x19F3860`/`0x19F38B0` dispatch `*(msg+52) = 40` through
   `sub_64D8C0` → `sub_423C10`. The handler for id 40 was not located; if it reads `+0x54C`, it is
   not a native `+ 1356` expression in the tree.
3. **Whether a property/offset table exposes `+0x54C` to script/XML.** A generic get/set-by-offset
   system would carry `1356` as *data*, which no code grep can find. Not found; not excluded.
4. **Whether `0x1962290` / `0x1976130` write the same object.** They write a byte at `+0x54C` on
   their own `this`, which has the entity-shape field layout (`+0x140`-region, naval manager via
   `sub_1070B40`), but their class was not pinned (out of scope for the hide question).
5. **Any in-game effect whatsoever.** Untested. Probe F0-a in `ghost-identity-implementation.md` §7
   remains the only way to settle it, and it must now be run against the expectation "nothing
   changes".
6. **Tree completeness.** "No reader" means *no reader in `ac4-decomp`*. The tree is the full
   function dump used by this project, but no count-to-binary cross-check was made in this pass.
