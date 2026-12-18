> **STATUS: SUPERSEDED (2026-11-08)** — see `ghost-identity-by-proxy.md`. The fix route changed from rebuilding identity on a duplicate to duplicating a *different* present ship. The `sub_7FE9A0 = SendEvent` correction and the identity analysis still stand.

# Ghost ship identity — what makes an entity "the player's ship" (static RE, plan item D1)

Binary: `AC4BFSP.exe` (imagebase `0x400000`), IDB `AC4BFSP.exe.i64`.
Method: IDA Pro 9.3 (idalib) via `ida` MCP. Everything below is a quoted decompile/disasm
from that session; anything I could not quote is listed in **UNPROVEN** at the end.

---

## 0. Correction to an earlier project note

The note said *"`sub_7FE9A0` is the marker dispatch"*. That is **wrong**.
`sub_7FE9A0` is the **event sender** (`SendEvent`). Its first basic block hashes/looks up the
event name and it carries the debug string:

```
7fe9a0  push ebp
7fe9a6  sub esp, 44h
...
7fe9c5  call sub_ABFE50                     ; hash/probe event name
...
7fea3c  mov eax, offset aSendSendevent      ; "[SEND] : SendEvent(\""
7fea41  mov dx, [eax]
...
```
(disasm `0x7FE9A0`, string at `0x1E7344C`).

Signature: `sub_7FE9A0(eventNameW, nargs, argsArray, ...)` — every marker function below is a
**caller of it**, not a callee. That is the whole marker/HUD seam: markers are *events*, not
an entity-flag lookup.

Three marker emitters found (same class, adjacent vtable slots):

| function | event sent | arg count | args |
|---|---|---|---|
| `sub_117D1D0` (base) | `L"MARKER_ADD"` | 4 | `{this+72, <handle-string>, <kind constant>, <label-string>}` |
| `sub_1223620` | `L"MARKER_FACTION_ADD"` | 3 | `{this+72, <faction-id string>, <id string>}` |
| `sub_1223790` | `L"PLAYER_MARKER_ADD"` | 2 | `{this+72, <handle string>}` |

Quotes:

```c
// sub_117D1D0
result = sub_7FE9A0(a2, L"MARKER_ADD", 4, v15);
...
*(this + 68) |= 1u;
result = v11(this);                       // vtable[96](this) -> marker handle
*((_DWORD *)this + 12) = result;          // +0x30 = marker handle
*((_DWORD *)this + 16) &= 0xFF81FFFF;     // +0x40 flags
*(_WORD *)(this + 69) = 25600;           // +0x45=0x00, +0x46=0x64
*((_DWORD *)this + 13) = v13;            // +0x34 = copy of this[14]
```

```c
// sub_1223620
result = sub_7FE9A0(a2, L"MARKER_FACTION_ADD", 3, v10);
```

```c
// sub_1223790  (the player-marker emitter)
v13[0] = this + 72;
v13[1] = v6;                              // v6 = this[29]+72 if set, else a fresh {1,0,2} blob+12
result = sub_7FE9A0(a2, &off_26A37A8, 2, v13);
if ( a3 )
{
  v8 = *(int (__thiscall **)(char *))(*(_DWORD *)this + 96);
  *(this + 68) |= 1u;
  result = v8(this);
  *((_DWORD *)this + 12) = result;
  ...
  *((_DWORD *)this + 16) &= 0xFF81FFFF;
  *(_WORD *)(this + 69) = 25600;
}
```

`off_26A37A8` is **not** a descriptor pointer — it is the UTF-16 literal itself:

```
// get_bytes @ 0x26A37A8 (96 bytes)
50 00 4c 00 41 00 59 00 45 00 52 00 5f 00 4d 00 41 00 52 00 4b 00 45 00 52 00 5f 00 41 00 44 00 44 00
                    = "PLAYER_MARKER_ADD"
```

The only reference to that literal in the whole image is the immediate in `sub_1223790`:

```
// find_bytes "A8 37 6A 02"  ->  0x122380e     (n=1)
```

So **`sub_1223790` is the sole emitter of `PLAYER_MARKER_ADD`** in `AC4BFSP.exe`. A second
"player" icon on the minimap can only come from a second call to this function.

---

## 1. The duplicate API used by `SpawnGhostShip`, and exactly what it copies

`SpawnGhostShip` (`ref/AC4Coop/src/phase1.cpp:1894`) calls `DuplicateShip` (`:1816`), which makes
one call into the engine:

```cpp
dup = (void*)(*(EGroupDupFn*)(*(uintptr_t*)shipEnt + 0x0C))(shipEnt, nullptr, (void*)1);
// EntityGroup vtable[3] = FUN_00503600, arg2=0, arg3=1 (dup flag), inside DuplicationManager::Begin/End
```

### 1a. `FUN_00503600` (0x503600) — full body

```c
int __userpurge sub_503600@<eax>(int a1@<ecx>, int a2@<ebp>, int a3, int a4)
{
  v5 = sub_A38120(off_275AFD0, a3);              // alloc + copy object from the duplication pool
  memset(v7, 0, sizeof(v7));
  sub_A2DBD0(v7);
  sub_A2DAE0(v5, sub_5034B0, &unk_27F6A44, v7);  // register the duplicate callback (see 1b)
  sub_52A980(v5, a4);                            // copy the secondary object (see 1c)
  sub_616640(v5 + 320, *(unsigned __int16 *)(a1 + 326), *(_DWORD *)dword_4DD5EE0);  // child array resize
  sub_4F9870(*(_DWORD *)(v5 + 320), *(_DWORD *)(a1 + 320), *(unsigned __int16 *)(a1 + 326), a4); // copy children
  *(_OWORD *)(v5 + 256) = *(_OWORD *)(a1 + 256);   // 64 bytes copied verbatim
  *(_OWORD *)(v5 + 272) = *(_OWORD *)(a1 + 272);
  *(_OWORD *)(v5 + 288) = *(_OWORD *)(a1 + 288);
  *(_OWORD *)(v5 + 304) = *(_OWORD *)(a1 + 304);
  *(_BYTE *)(v5 + 328) = *(_BYTE *)(a1 + 328);     // one flag byte copied
  return v5;
}
```

Fields the duplicate **does** carry over, and that are identity-relevant:

* `+0x100..+0x13F` (4 × `_OWORD`) — 64 bytes copied verbatim from the source group.
  These are **not** zeroed, so whatever the engine stores there (name / id / GUID / transform —
  contents not proven, see UNPROVEN-1) is inherited by the ghost.
* `+0x148` (`_BYTE` at +328) — a single flag byte copied verbatim.
* `+0x140` / `+0x146` — the **child (sub-entity) array**: pointer + `u16` count, deep-copied
  (`sub_4F9870` = ref-counted pointer-array copy). Hull, masts, sails *and every other child
  entity of the ship* are therefore re-created for the ghost.
* `+0x5C`, `+0x78`, `+0xE8` are **not** touched by `FUN_00503600` — `DuplicateShip` fills them
  itself (`phase1.cpp:1838-1846`): `+0x5C` is **shared** with the source world, `+0x78` and
  `+0xE8` are cloned through the component's own `vtable[3]` with `arg3 = 1`.

### 1b. `sub_5034B0` (0x5034B0) — the duplicate callback: **it re-parents every child**

```c
int __thiscall sub_5034B0(int this, int a2, int a3)
{
  if ( (!a2 || a2 == 2) && sub_639E00() )
    sub_4FBAE0(this, 1);
  result = sub_527270(this, a2, a3);            // base duplicate
  if ( !a2 || a2 == 2 )
  {
    *(_OWORD *)(this + 256) = *(_OWORD *)(this + 16);   // +0x100.. from +0x10..
    *(_OWORD *)(this + 272) = *(_OWORD *)(this + 32);
    *(_OWORD *)(this + 288) = *(_OWORD *)(this + 48);
    *(_OWORD *)(this + 304) = *(_OWORD *)(this + 64);
    ...
    do {
      v6 = *(_DWORD **)(*(_DWORD *)(this + 320) + 4 * v5);   // each child pointer
      if ( (*v6 & (mask | (v6[2] >> 31))) != 0 )
        *(_DWORD *)((*v6 & (mask | (v6[2] >> 31))) + 0x58) = this;   // child+0x58 = new parent
      ...
    } while ( ... );
  }
}
```

**`child + 0x58` is the sub-entity's back-pointer to its owning EntityGroup**, and the duplicate
rewrites it to the *ghost*. Every cloned child therefore believes it belongs to the ghost,
including any child that carries HUD/marker identity.

### 1c. `sub_52A980` (0x52A980) — copies the secondary object bit-for-bit

```c
sub_5130E0(v3);
v5 = sub_A38120(off_275E670, v3);
sub_A2DBD0(v56); sub_A2DAE0(v5, &sub_527270, &unk_27F6A44, v56);
sub_647120(v5, a3);
sub_A385C0(v5 + 96, 1);
sub_F9FFB0(v5 + 96, *(unsigned __int16 *)(this + 102));
sub_A27550(*(_DWORD *)(v5 + 96), *(_DWORD *)(this + 96), a3, *(unsigned __int16 *)(this + 102));
v6 = *(_DWORD *)(v5 + 84);
*(_DWORD *)(v5 + 80) = *(_DWORD *)(v5 + 80) & 0xFFFFFFFE | *(_BYTE *)(this + 80) & 1;
...
```

This is a per-bit copy loop of the 64-bit **flag word at `this+80`** (and of the second array at
`this+96` / count at `this+102`) into the duplicate. Whatever ownership/visibility bits live in
that word, they are **copied from the player's ship to the ghost**. (Bit semantics not proven —
see UNPROVEN-2.)

---

## 2. The marker-component field layout (verified across all three emitters)

Offsets are byte offsets in the component object; all three functions agree.

| off | name (mine) | evidence |
|---|---|---|
| `+0x00` | vtable | `*(_DWORD *)this` in all three |
| `+0x26` | **marker kind / icon enum** (byte) | `v8 = (unsigned __int8)*((_WORD *)this + 19); if ( v8 == 1 \|\| v8 == 39 \|\| v8 == 3 \|\| v8 == 2 \|\| v8 == 38 \|\| v8 == 31 \|\| v8 == 42 \|\| v8 == 43 \|\| v8 == 32 ) v16 = &String; else v16 = &word_1E3E1BC;` (`sub_117D1D0`), also `sub_169E8B0((unsigned __int8)*(this + 19))` in `sub_1223620` |
| `+0x28` | state dword | `*((_DWORD *)this + 10) = dword_2ABEB94;` |
| `+0x2C` | state dword | `*((_DWORD *)this + 11) = v9;` (from `dword_2ABEB98`) |
| `+0x30` | **marker handle** (registration result) | `*((_DWORD *)this + 12) = result;` right after `vtable[96](this)` |
| `+0x34` | copy of `+0x38` | `*((_DWORD *)this + 13) = v13;` (`v13 = *((_DWORD *)this + 14)`) |
| `+0x38` | **owner/target id** fed to the string builder | `v14 = *((_DWORD *)this + 14); ... sub_724130(&v18, v14, 30);` |
| `+0x40` | flags dword | `*((_DWORD *)this + 16) &= 0xFF81FFFF;` |
| `+0x44` | **"marker registered" bit 0** | `*(this + 68) \|= 1u;` in all three, only on the `a3` (activate) path |
| `+0x45/+0x46` | word `0x6400` | `*(_WORD *)(this + 69) = 25600;` |
| `+0x48` | **subject pointer** = arg0 of every marker event | `v13[0] = this + 72;` (`sub_1223790`), `v15[0] = this + 72;` (`sub_117D1D0`), `v10[0] = this + 36;` (`_WORD*` → `+0x48`, `sub_1223620`) |
| `+0x74` | optional override source | `v4 = *((_DWORD *)this + 29); if ( v4 ) v6 = v4 + 72;` |

The **event name is the identity**, not a field: `sub_1223790` is the function whose event is
`PLAYER_MARKER_ADD`. Whatever calls that vtable slot makes its subject `+0x48` the player's
marker. The `a3 != 0` path is what *registers* the icon (it stores the returned handle at `+0x30`
and sets `+0x44 |= 1`), and `DuplicateShip` passes `arg3 = 1` to exactly this style of
"duplicate/activate" entry point (`phase1.cpp:1827`, `:1845`).

---

## 3. Minimal set of fields/markers to clear on the ghost

Ordered by confidence. The principle: the ghost must **never emit `PLAYER_MARKER_ADD`**, and any
handle already minted during duplication must be removed.

1. **Do not register the marker on the clone.** Before/around the duplicate, suppress the
   activate path on the ghost's cloned marker component(s) (`arg3 = 1` → `sub_1223790` takes the
   `if (a3)` branch). Concretely: after `DuplicateShip` returns, walk the ghost's child array
   (`ghost+0x140` ptr, count `u16 @ ghost+0x146`), and for each child whose vtable is the marker
   component's (vtable page containing `0x1223790`, i.e. `0x26A26xx..0x26A27xx`) clear:
   * `+0x26` (byte) — marker kind enum → neutral value (not in `{1,2,3,31,32,38,39,42,43}`)
   * `+0x44` (byte, bit 0) — "registered" → `&= ~1`
   * `+0x30` (dword) — stale marker handle → `0`
   * `+0x38` (dword) — owner/target id → `0`
   * `+0x48` (ptr) — subject pointer → `0`
   * `+0x74` (ptr) — override source → `0`
   Verified layout quoted in §2. **Which** child is the marker component is UNPROVEN (UNPROVEN-3).
2. **Undo a marker that was already registered** by the duplicate call. Because the `a3` branch
   runs *inside* the duplicate (`vtable[96]` is called and the handle stored at `+0x30` before
   `FUN_00503600` returns), clearing fields afterwards may leave the icon in the marker manager.
   The engine has a matching remover: the wide string `MARKER_REMOVE` at `0x269B3E0`
   (`find_regex "^marker"`), and the base add uses `MARKER_ADD` at `0x269C60C`. Sending
   `MARKER_REMOVE` with the stale handle (or letting the component's destroy path run) is the
   correct undo. The exact arg shape of `MARKER_REMOVE` is UNPROVEN-4.
3. **Child back-pointer `+0x58`** — `sub_5034B0` sets every cloned child's `+0x58` to the ghost.
   If the marker component resolves its subject through `+0x58` (instead of its own `+0x48`),
   pointing that child back at the real Jackdaw would make it re-register the *original* marker —
   do **not** do that; leave it at the ghost (or 0) so the marker resolves to nothing.
4. Nothing in `FUN_00503600` needs undoing for a plain ship look: the 64 bytes at `+0x100..+0x13F`
   and the byte at `+0x148` are inherited from the source ship, which is what you want for
   "renders as a ship". They are *not* the marker identity (see UNPROVEN-1).

---

## 4. UNPROVEN — exactly what is missing and what would settle it

* **UNPROVEN-1 — semantics of the 64 bytes at `EntityGroup+0x100..+0x13F` and byte `+0x148`
  copied by `FUN_00503600`.** No type information in the IDB; I only proved they are copied
  verbatim. *Settles it:* find the writers of `+0x100` (xrefs on a `mov [reg+100h]` pattern near
  the group constructor) or a live probe diffing the 64 bytes between the Jackdaw and the ghost.
* **UNPROVEN-2 — semantics of the flag word at `this+80` copied bit-by-bit by `sub_52A980`.**
  Could contain an "is player vehicle" style bit; could be pure render flags. *Settles it:* dump
  the bit list from the constructor that initialises `+80`, or diff Jackdaw vs ghost at runtime.
* **UNPROVEN-3 — that the player-marker component is a *child* of the ship EntityGroup** (which
  is what makes the ghost inherit it through `sub_5034B0`). I proved the marker functions exist,
  their layout and that only `sub_1223790` emits `PLAYER_MARKER_ADD`, but not which object hosts
  them. *Settles it:* dump the ghost's and the Jackdaw's child arrays (`+0x140`/`+0x146`) and
  compare each child's vtable against the page range `0x26A26xx-0x26A28xx`; the marker component
  will show up in the Jackdaw's list and, as a clone, in the ghost's.
* **UNPROVEN-4 — the `MARKER_REMOVE` argument shape and its dedupe key** (is it the `+0x30`
  handle, the `+0x48` subject, or the `+0x38` id?). *Settles it:* find the code that sends
  `MARKER_REMOVE` (`find_bytes` for the pointer `E0 B3 69 02` → sites, then decompile) and
  compare with `sub_117D1D0`'s 4 args.
* **UNPROVEN-5 — the minimap/HUD predicate itself.** I did **not** find a per-frame "is this the
  player's vehicle" test. What exists is marker *registration by event*
  (`PLAYER_MARKER_ADD`), so the HUD is data-driven off the marker manager, not off
  `world->GetPlayer()->m_Data.m_Vehicle`. *Settles it:* breakpoint `sub_1223790` and the
  `PLAYER_MARKER_ADD` handler, then walk who consumes the marker (the icon draw code). Until
  then, the safest statement is: **the ghost gets a player icon because a duplicated component
  registers a `PLAYER_MARKER_ADD` marker, not because any field makes the entity *be* the
  player's ship.**
* Also unproven: the identity of the constants passed as args 2/3 of `MARKER_ADD`
  (`&String` = `0x1E3E1E4`, `&word_1E3E1BC` = `0x1E3E1BC`). The bytes at those addresses are
  `31 00 00 00 20 00 00 00 "ProductID"...` / `30 00 00 00 "HighProfileToggle"...`, i.e. the
  Hex-Rays labels are data labels, **not** marker icon names. Do not quote them as icon strings.

---

## 5. Address index (all verified this session)

| VA | meaning |
|---|---|
| `0x503600` | `EntityGroup::Duplicate` (ship vtable[3]) — the duplicate API |
| `0x5034B0` | duplicate callback — copies `+0x10..` → `+0x100..`, sets `child+0x58 = new group` |
| `0x52A980` | copies the secondary object + 64-bit flag word at `this+80` |
| `0x616640` / `0x4F9870` | child-array resize / ref-counted element copy |
| `0x7FE9A0` | **`SendEvent`** (string `"[SEND] : SendEvent(\""` @ `0x1E7344C`) |
| `0x117D1D0` | base marker add → `MARKER_ADD` |
| `0x1223620` | faction marker add → `MARKER_FACTION_ADD` |
| `0x1223790` | **player marker add → `PLAYER_MARKER_ADD`** (literal @ `0x26A37A8`, only ref @ `0x122380E`) |
| `0x269C60C` | `"MARKER_ADD"` (ASCII literal, debug/event table) |
| `0x26A3780` | `"MARKER_FACTION_ADD"` |
| `0x269B3E0` | `"MARKER_REMOVE"` |
| `0x269BB48` | `"marker_%s_mc"` — icon resource name template |
| `0x26A2770` | vtable slot holding `0x1223790` (data xref) |
