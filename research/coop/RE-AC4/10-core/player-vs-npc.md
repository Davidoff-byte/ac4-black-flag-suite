# Player vs NPC — how the engine distinguishes the local player

**Date:** 2026-10-25 · IDB session `390094ed` · image base `0x400000`
**Status:** ❌ **NOT ANSWERED as an entity-local flag.** This document records what was
*ruled out*, what *is* proven, and the two hypotheses that remain — with the exact
evidence and the exact next step for each. Read the confidence column, not the prose.

---

## Bottom line for the puppet

There is **no proven "is player" bit on the `Human` / `AIActor` entity.** Every static
route to one failed, and the single candidate bit has **zero** literal setters anywhere in
a 27 MB code segment. That is a strong negative: it means player-ness is very unlikely to
be a per-entity boolean that you can flip on a spawned puppet.

The most probable mechanism (hypothesis, see H-2) is **controller ownership** — the engine
finds "the player" by asking *which entity is bound to the single local
`PlayerController` instance*, not by inspecting the entity. If that holds, the puppet must
be made player-like by **giving it a controller / registering it the way the real player
is registered**, not by setting a flag. Do not implement anything from this document until
one of the hypotheses is confirmed at runtime.

---

## 1. What was ruled out (proven negatives)

| # | Claim | Evidence | Confidence |
|---|---|---|---|
| N-1 | IDA holds **no** symbol for `World::GetPlayer`, `Human`, `AIActor`, or any player accessor | `func_query` over `*layer*`, `*orld*`, `*uman*`, `*Actor*` → 0 hits each (the only match was the unrelated import `CreateDXGIFactory1`). `survey_binary`: 363 named / 128,611 total = 127,332 unnamed. The binary is stripped; FLIRT matched ~916 runtime functions. | **verified** |
| N-2 | The literal `"Player"` string is **not** a discriminator | `"Player"` at `0x1E401F0` has 4 xrefs — `sub_41A930` and `sub_1502840` (both `std::string("Player")` constructors via `sub_407A00`), plus 2 in unclassified regions. Nothing compares an entity against it. | **verified** |
| N-3 | `"g_MainPlayerPosition"` cannot be turned into a global pointer by xref | String present at `0x2004037` **and** `0x2582277`; `xref_query` → **0** xrefs for both. It lives in the script-name pool, resolved by the scripting VM by hash at runtime, so statically there is no `push offset str` to follow. | **verified** |
| N-4 | `dword_2AC40F0` is not a player registry | **15,935** xrefs, 40+ of them from `_WinMain@16` and the `0x406xxx`/`0x407xxx` CRT+startup cluster, and it is called as `(*(**dword_2AC40F0 + 20))(obj, a, b)` in a destructor. It is a core engine singleton (allocator/env), not a place a "current player" pointer lives one hop deep. | **verified** |
| N-5 | Candidate player bit `+0xDC bit 0x10` has **no literal setter** | `find_bytes` for `80 8? DC 00 00 00 10`, `66 83 8? DC 00 00 00 10`, `83 8? DC 00 00 00 10` (OR byte/word/dword `[reg+0xDC], 0x10`) → **0 matches across the whole image**. `sub_734240` tests that bit but nothing in the binary sets it with those encodings. | **verified** (absence) |

N-5 is the key result. A bit that is read but never literally written is either set
through a computed/dword OR from a different base register, or **it is not a player flag at
all** — it is more likely a state bit owned by the anim/network layer.

## 2. What *is* proven about the player controller

A previously dumped artifact in `bf-coop/vt_player_ctl.txt` names a **player controller
vtable at `0x026FA898`** (0x27+ slots). That table was independently corroborated here:

* It is a real vtable: `xref_query` to `0x026FA898` → `sub_1863FD0` (`0x128`) writes it
  with `*this = &off_26FA898`, which is the standard MSVC destructor first statement.
* Its slot 1 is `0x009F0AB0` and slots 4/8/9 are `0x01243A70` / `0x01426100`-family
  no-ops — **exactly** the same base-class ports that appear in the `0x01E4A128` ship
  `EntityGroup` vtable. So the ship group and the player controller **share a base class**.
  That is a solid structural fact and is why `0x009F0B50` (the singleton wrapper adjacent to
  `0x9F0AB0`) is in the register.

**Proven layout of the player controller object** (from `sub_1863FD0`, `this` is `int*`):

| Offset | Type | Test in disassembly | Meaning |
|---|---|---|---|
| `+0x000` | vptr | `*this = &off_26FA898` | vtable `0x026FA898` |
| `+0x280` | `ptr` | `v5 = *(this+160)`; if non-null → `sub_80AC30(v5)` then `(*dword_2AC40F0)->vtbl[+0x14](..., v5, v6)` | **registration handle** — released through the engine singleton on teardown |
| `+0x284` | `WORD` | `if ( (*(this + 161) & 0x8000) == 0 )` | **bit 15 = "registered / owned" flag**. Destructor skips unregistering when already set. |

That `& 0x8000` test at `0x186406F` is the closest thing to a proven "player-ness" state
machine found in this pass — but it is a flag **on the controller**, not on the entity, and
it means "registered", not "is the local player". Do **not** present it as an `IsPlayer`.

Also proven: the controller is **heap-allocated and owned elsewhere** — no module-level
global stores the instance in the destructor path, so the owner is at least two hops away.

## 3. Proven layout of the character anim state object

This is the `Human`-side structure the register's `0x679xxx`/`0x681xxx` cluster touches. It
is **animation state**, and nothing in it was shown to encode ownership.

| Offset | Type | Proven by |
|---|---|---|
| `+0x000`, `+0x004` | `float` | `sub_679220` compares them: `a >= b - 5e-4` |
| `+0x015` | `BYTE` | `sub_679220` tests `& 2` → true, `& 4` (+state 5) → false; `sub_6817C0` clears bits 0 and 2 with `&= 0xFA` |
| `+0x0FC` | `WORD` | low 3 bits = motion-state enum (`0`, `5`, `6` observed); bits 6–7 = sub-mode `(v >> 6) & 3`; bit 3 tested at `0x681880` |
| `+0x114` | `ptr` | `sub_6817C0` → `sub_733FB0(*(this+0x114))`; **this is the field behind the identity bytes `mov ecx,[esi+114h]`** |
| `+0x118` | `ptr` | second handle, same treatment |

`+0x114`/`+0x118` are the most interesting fields in the object and are the natural place
to look for an owner back-pointer — `sub_733FB0` resolves them to an object whose
`dword[+0x244]` indexes a **656-byte-stride** array bounded by a `WORD[+0x2B6]`, i.e. a
clip/entity group. That is a lead, **not** a conclusion.

## 4. Hypotheses (clearly labelled — do not treat as fact)

**H-1 — `+0xDC` bit `0x10` = player-controlled.** *(confidence: LOW — contradicted by N-5)*
`sub_734240` routes anim updates differently when that bit is set. But no literal setter
exists. If it is a player bit it is written through a computed path. **Test:** set a
hardware watchpoint on `byte[human+0xDC]` on the real player and on an NPC; compare.

**H-2 — player-ness is controller ownership.** *(confidence: MEDIUM — best fit for all
negatives)*
The player is "the entity bound to the single `PlayerController` (`vtbl 0x026FA898`)". This
explains why there is no entity-local flag, why `"Player"` is only a display string, and why
the controller even has a *registered* bit. **Test:** locate the controller instance at
runtime (scan `.data`/heap for a pointer whose first dword is `0x026FA898`), then walk its
fields for a back-pointer to the `Human`. That back-pointer is the answer.

**H-3 — `+0xFC` low-3-bit state enum encodes ownership.** *(confidence: LOW)*
Values 0/5/6 are observed and 6 triggers a distinct branch in `sub_6817C0`. But the same
field is used for movement state on NPCs, so ownership would have to be a *value* none of
the examined NPC paths take. **Test:** log `word[human+0xFC]` for player and NPCs over 60 s.

## 5. What a follow-up worker should do (in order)

1. **Runtime first.** Static analysis has been pushed about as far as it goes without
   symbols. Attach to a live session, scan for `0x026FA898` as a heap vptr, and get the
   controller instance. Everything else follows from that one pointer.
2. Once the controller is found, xref `sub_1863FD0`'s sibling **constructors** — the
   constructor (not the destructor) is where the allocator stores the instance and where
   ownership is set.
3. If a `Human*` is found inside the controller, that field *is* the player-vs-NPC
   discriminator: `entity == controller->human` is a one-instruction test you can hook.
4. Only then decide how to make the puppet player-like — expect it to be "attach a
   controller and register it", not "set a bit".

## 6. Honest caveats

* No decompilation of the `Human`/`AIActor` class hierarchy itself was performed; the
  register's functions are anim-state code that *operates on* a character, not the entity
  class.
* `0x1E47678`'s four leading no-op slots leave open that the table starts `+0x10` earlier
  than assumed (see `ground-truth-register.md`). If so, the anim object's field offsets are
  still valid but the slot numbering used above shifts by 4.
* The claim "no entity-local player flag exists" is a **negative** supported by named-symbol
  absence plus one bit-pattern scan. It is not a proof of non-existence.
