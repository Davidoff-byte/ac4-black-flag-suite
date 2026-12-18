# Character-on-ship transforms — what the engine actually does (plan item **X2**)

Question: when a body stands on a ship, is its transform **ship-relative** or **world-space**?
If ship-relative, syncing world positions for a passenger misplaces it as the ship moves and rolls.

**Short answer: the engine HAS a father→child transform push, and we found the code that does it
(`0x528200`). What is NOT proven — and must not be assumed — is whether a *walking human* is
registered as a child of the ship entity. That single fact decides X2, and it needs one live probe
(recipe at the end, §7). Until then the passenger path stays ship-relative-by-construction.**

Everything below is quoted. Anything not quoted is marked **UNPROVEN**.

Imagebase `0x400000`, pinned PC build. Static text from `C:\Users\Administrator\ac4-decomp\<VA>.c`
and the reconstructed Scimitar headers in `ref/AC4Coop/src/Scimitar/`. PS3 symbol names from
`ops/evidence/ps3_structs/index_funcs.tsv` (PS3 DWARF — names only, **no PC VA**).

---

## 1. The attach / parent mechanism

### 1.1 `Entity::SetGlobalMatrixInternal` — `sub_528200` @ **0x528200** (size 139)

Full decompile (`ac4-decomp/528200.c`), verbatim:

```c
// 0x528200  sub_528200  size=139
int __thiscall sub_528200(char *this, int a2, int a3)
{
  int v4; // ecx
  _BYTE *v5; // eax
  int result; // eax
  _DWORD *v7; // edi
  _DWORD *v8; // ebx
  char *v9; // esi

  sub_63C2D0(a2, a3);
  v4 = *((_DWORD *)this + 21);
  *((_DWORD *)this + 20) |= 0x20000u;
  *((_DWORD *)this + 21) = v4;
  v5 = (_BYTE *)sub_520F80((unsigned __int8 *)this + 225, (int)this);
  if ( v5 )
    sub_423470(v5);
  result = (*(int (__thiscall **)(char *, int))(*(_DWORD *)this + 128))(this, a3);
  if ( (_BYTE)a3 )
  {
    v7 = (_DWORD *)sub_5269A0(this + 219, (int)this);
    result = sub_526A60(this + 219, (int)this);
    v8 = (_DWORD *)result;
    if ( v7 != (_DWORD *)result )
    {
      v9 = this + 16;
      do
      {
        result = (*(int (__thiscall **)(_DWORD, char *))(*(_DWORD *)*v7 + 188))(*v7, v9);
        ++v7;
      }
      while ( v7 != v8 );
    }
  }
  return result;
}
```

Read as fields (offsets confirmed by the header layout in §1.2):

| decompile term | byte offset | meaning |
|---|---|---|
| `*((_DWORD *)this + 20) \|= 0x20000u` | `this+0x50` | dirty/"matrix changed" flag word |
| `sub_520F80(this + 225, this)` | `this+0xE1` | container accessor (unknown purpose) |
| `(*(...)(*(_DWORD *)this + 128))(this, a3)` | vtable **slot 32** | per-class matrix push (skeleton/render) |
| `sub_5269A0(this + 219, this)` / `sub_526A60(this + 219, this)` | `this+0xDB` | **begin / end of the child list** |
| `v9 = this + 16` | `this+0x10` | **`&this->m_GlobalMatrix`** |
| `(*(*(_DWORD *)*v7 + 188))(*v7, v9)` | vtable of `*v7`, **slot 47** | **child gets the father's world matrix** |

So: **when a parent's global matrix is set with `updatePhysics = true`, every registered child is
called with a pointer to the parent's `m_GlobalMatrix` (slot 47).** That is the father→child
transform propagation — it is driven by the *parent's world matrix*, not by a per-child world write.

> Correction to `names.md` row `0x528200`: it records the child call as
> `(*(vtable+188))(*child, this+4)`. The decompile passes **`this+16`**, i.e. `&m_GlobalMatrix`,
> not `this+4`. The decompile is the authority here.

What slot 47 *does* with that matrix is per-class; we did not decompile a child override (**UNPROVEN**:
whether it does `world = local * fatherWorld` or only nudges a render node).

### 1.2 The field layout it relies on

`ref/AC4Coop/src/Scimitar/Entity.h:24-26`:

```cpp
	Hierarchy* m_Hierarchy;
	CustomFlags m_CustomFlags;
	HookMath::Transform m_GlobalMatrix;	// translation in M41..M43
```

`Hierarchy` (`ref/AC4Coop/src/Scimitar/Hierarchy.h`) is, in our reconstruction,
`{ HookMath::Transform Matrix; bool SetGlobalMatrix(HookMath::Transform*); }` — a physics hierarchy
node whose matrix sits at `hierarchy+0`. **The `Hierarchy*` at `entity+0` is a second matrix**, and it
is *not* the same object as `m_GlobalMatrix` at `entity+0x10`. Which one a human's slot-47 handler
writes is **UNPROVEN**.

That `m_GlobalMatrix` really is at `+0x10` is confirmed by the live wire path,
`ref/AC4Coop/src/phase1.cpp:8026-8029`:

```cpp
    // wire: Entity+0x10 (m_GlobalMatrix), 16 floats - exactly what the snapshot
    // sends today.
    if (ent && tpInRange(ent, TP_ENTITY_LEN) && readable(&ent->m_GlobalMatrix, sizeof(HookMath::Transform))) {
```

### 1.3 The engine's father/local API, by name (PS3 DWARF)

`ops/evidence/ps3_structs/index_funcs.tsv` (each name is instantiated once per translation unit, hence
the repeats):

```
0x3A753F  GetLocalMatrix
0x3A755C  SetLocalMatrix
0x3A79CA  ComputeLocalMatrixInternal
0x52B222  SetLocalMatrixWithComponent
0x52B2AF  GetLocalMatrixWithComponent
0x52B410  GetFatherEntitySpacePosQuatWithComponent
0x3A783F  GetHighestParentEntity
0x1C2FD5B GetSkipGroupMatrixUpdate
0x1C2FD78 SetSkipGroupMatrixUpdate
0x1C36903 GetFatherEntityID
0x1C364FC GetFatherEntity_Callback
0x3A79CA  (GetFatherEntity / GetFatherEntityAtStart also present)
```

The engine therefore models exactly three quantities — **global matrix, local matrix (relative to the
father), father entity** — plus a dedicated "position/quaternion **in the father entity's space**"
query (`GetFatherEntitySpacePosQuatWithComponent`). It also has a *group* matrix with a skip bit:

`ref/AC4Coop/src/Scimitar/Entity.h:74` `uint64_t m_SkipGroupMatrixUpdate : 1;` (bit 0 of
`Entity::Flags`), and `:166` `BaseEntity* GetHighestParentEntity();`.

**No PC VA is known for any of these** — the addresses above are the PS3 ELF. Calling them from the
PC build requires pattern scanning and verification first (**UNPROVEN**).

---

## 2. What `kShipPassengerDeckOffset` is

`ref/AC4Coop/src/phase1.cpp:109-112`, verbatim:

```cpp
// [Coop] ShipPassenger: deck offset, in the LOCAL ship's local space (metres), where the peer's puppet is
// placed when BOTH peers are aboard their own ships. Axes are a first guess for this build (X right,
// Y up, Z fore/aft) - tune this ONE constant; the rotation is applied from the ship's global matrix below.
static const float kShipPassengerDeckOffset[3] = { 0.0f, 2.0f, -3.0f };
```

It is **ours, invented, a placeholder** — the comment says "a first guess" and "tune this ONE
constant". It is **not** read from the engine, not from `WatercraftElement`, not from a bone, and it is
a single fixed point (one deck spot for every passenger), not the peer's actual position on deck.

Its only use, `phase1.cpp:8931-8945`:

```cpp
                                HookMath::Transform sm = ((BaseEntity*)ship)->m_GlobalMatrix;
                                float ox = kShipPassengerDeckOffset[0];
                                float oy = kShipPassengerDeckOffset[1];
                                float oz = kShipPassengerDeckOffset[2];
                                float wx = sm.M41 + ox*sm.M11 + oy*sm.M21 + oz*sm.M31;
                                float wy = sm.M42 + ox*sm.M12 + oy*sm.M22 + oz*sm.M32;
                                float wz = sm.M43 + ox*sm.M13 + oy*sm.M23 + oz*sm.M33;

                                PlayerState pr = remote;   // copy: never mutate the shared interpolated state
                                pr.matrix.M41 = wx; pr.matrix.M42 = wy; pr.matrix.M43 = wz;
                                // Adopt the ship's heading so the puppet faces along the deck.
                                pr.matrix.M11 = sm.M11; pr.matrix.M12 = sm.M12; pr.matrix.M13 = sm.M13;
                                pr.matrix.M21 = sm.M21; pr.matrix.M22 = sm.M22; pr.matrix.M23 = sm.M23;
                                pr.matrix.M31 = sm.M31; pr.matrix.M32 = sm.M32; pr.matrix.M33 = sm.M33;
```

Note what this does: it converts a **ship-local** offset to **world** with the ship's basis
(`world = shipPos + offset * R`, row-vector convention), then **throws away the peer's own rotation**
and overwrites all nine basis floats with the ship's. So today the puppet on deck is a mannequin at a
fixed local point facing the ship's heading — not the peer's deck position. That is the current
limitation, and it is a consequence of never having known a ship-local position to transmit.

---

## 3. Transform space of a passenger

What is **proven**:

- `m_GlobalMatrix` (`entity+0x10`) is written by `SetGlobalMatrixInternal` from a caller-supplied
  4x4 (`a2`), and the mod's whole position/teleport path reads row 4 of it as absolute position
  (`Entity.h:35-50`, `GetPosition()` returns `M41..M43` unchanged — no father transform applied).
- A parent pushes *its* matrix down to children (`§1.1`), i.e. the composition, if any, happens in the
  **child's** slot-47 handler at the moment the parent moves.
- A human carries a *gameplay* ship reference, `Human.h:796-797`:

```cpp
	bool m_IsOnShip;
	Handle m_IsOnShipEntity;
```

  with a vehicle fallback used by our own capture path, `phase1.cpp:1245`:
  `if (!ship) ship = handleResolve(h->m_Data.m_Vehicle);`.
  This is "which ship am I on", **not** "which entity owns my transform". Nothing we read shows this
  handle being used to compose a matrix.

What is **UNPROVEN** (and is the crux):

- Whether a human standing on a moving ship is entered in that ship's child list at `ship+0xDB`.
- Consequently, whether a passenger's `m_GlobalMatrix` is composed by the engine each frame or stays
  whatever the last writer put there.
- Unverified hypothesis (labelled, not fact): the child list at `+0xDB` is populated by explicit
  attachment (ragdoll parts, cloth, held props, mounted riders), not by "standing on the deck", which
  would mean a passenger's `m_GlobalMatrix` is already world-space and syncing world is correct.
  **Do not build on this until §7 is run.**

Why it matters either way: if the engine *does* compose the passenger's world matrix from the ship's,
then writing a world position into `m_GlobalMatrix` every frame is still fine (the next engine update
overwrites it, and the ship is the same ship on both clients only if both hosts own a copy of it — they
do not). If it does not compose it, a world position is correct for a body that is standing still but
wrong the moment either ship moves between snapshots.

---

## 4. Conversion recipe

**Row-vector convention** throughout (`world = local * M`, `M41..M43` = translation row).
For a ship entity `S` with `M = S->m_GlobalMatrix` (rotation orthonormal, so inverse rotation = transpose):

ship-local → world (this is what the mod already does, minus the missing Y/rotation faithfulness):

```
w.x = M.M41 + l.x*M.M11 + l.y*M.M21 + l.z*M.M31
w.y = M.M42 + l.x*M.M12 + l.y*M.M22 + l.z*M.M32
w.z = M.M43 + l.x*M.M13 + l.y*M.M23 + l.z*M.M33
wRot = lRot * R            (quaternion multiply, R from M)
```

world → ship-local (needed to *send* a passenger position, and not implemented anywhere in the mod yet):

```
d   = w - shipPos                      (d = {w.x-M.M41, w.y-M.M42, w.z-M.M43})
l.x = d.x*M.M11 + d.y*M.M12 + d.z*M.M13     (d · row0)
l.y = d.x*M.M21 + d.y*M.M22 + d.z*M.M23     (d · row1)
l.z = d.x*M.M31 + d.y*M.M32 + d.z*M.M33     (d · row2)
lRot = wRot * R^-1                     (conjugate R)
```

i.e. `l = (w - t) * Rᵀ`. That is the full inverse of the formula at `phase1.cpp:8935-8937`; no engine
call is required for it, and it is exact because `R` is a rotation (the ship's basis in
`m_GlobalMatrix` is orthonormal — **assumed, not asserted by a check**; sample checks may be needed).

If an engine call is preferred, the engine-side primitives are
`GetLocalMatrix` / `SetLocalMatrix` / `GetFatherEntitySpacePosQuatWithComponent`
(`§1.3`) — but only after their PC VAs are found and verified, which they are not.

---

## 5. What to transmit for a passenger

| option | payload | correct when | failure mode |
|---|---|---|---|
| **A. ship-local** (recommended) | `{localPos[3], localRot[4], shipKey}` where local is `(w-t)*Rᵀ` against **that client's own** copy of the ship | both clients run the same ship *pose* stream, so the ship's world pose differs but is known | needs a **stable ship identity across peers** — object ids are not guaranteed equal; a wrong key puts the puppet on the wrong hull. Also degrades to "mannequin at origin" if the local ship can't be resolved (`handleResolve` fails) — guard it |
| **B. world + ship id** | `{worldPos[3], worldRot[4], shipKey}` | trivial to implement; receiver places directly | the peer's ship is at a **different world point** (§`phase1.cpp:8915-8918`: "the two ships sit at different world coords, so the raw position would drop the puppet in the sea") — needs the receiver to re-express through *its* ship, which is exactly option A plus a round trip; raw world is only correct if both peers literally share the ship |
| **C. today's behaviour** | `shipKey` only, fixed `kShipPassengerDeckOffset` | never, as anything but a stopgap | mannequin pinned to one deck point, ship heading forced, peer's real position lost (§2) |

Recommendation: **A**, with the ship key being whatever the existing ship list already matches on
(`[ShipSync] ship list count=8 captured=7 withObjId=7`, `ops/evidence/ship-components-live.md:3` —
i.e. `m_ObjId` is already captured per ship and is the only cross-peer handle in hand). Transmit
`isOnShip` + ship key + local transform; keep the world transform in the packet as a fallback for the
first frames after a transition, when the local ship may not be resolved yet.

---

## 6. What this does to X2

Not closed, but reduced to **one measurement**. The mechanism (father→child matrix push, `0x528200`)
is real and quoted; the open question is only *membership*: is the passenger in the ship's child list?

## 7. The decisive probe (needs the game at sea, ~2 minutes)

Read-only, no writes:

1. On the local ship entity `S`, read the child-list begin/end from `S+0xDB` — the two accessors are
   `sub_5269A0` / `sub_526A60` at VAs `0x5269A0` / `0x526A60`; call them as
   `f(this = (char*)S + 0xDB, ecx-arg = (int)S)` and log `(end-begin)`, plus each `*v7` pointer and
   `*v7`'s vtable (to identify the class). **Prediction: 0 children, or only non-human classes.**
2. With the player standing still on deck, log `player->m_GlobalMatrix.M41..M43` and
   `S->m_GlobalMatrix.M41..M43` in the same frame, twice, ~0.5 s apart while the ship is under way.
   If the player's delta equals the ship's delta, the engine is composing (or the physics moves the
   body); if it drifts, it is not. Combine with step 1 for the answer.
3. Repeat with the player in mid-air over the deck (jumping) — a parented child would not get the
   ship's delta while airborne; a physics body would.

Writes go nowhere near the engine; all three are reads, and step 1 is a pure `__thiscall` accessor
call on a live entity.

---

## UNPROVEN list

1. **Whether a human standing on a ship is a child of the ship entity** (`ship+0xDB` list). The whole
   item rests on this. §7 step 1 settles it.
2. Whether a child's slot-47 handler composes `world = local * fatherWorld` or only touches the render
   node. No child override was decompiled.
3. Whether the human's world matrix lives in `m_GlobalMatrix` (`+0x10`) or in `Hierarchy::Matrix`
   (`*(entity+0) + 0`) after a father push; both matrices exist.
4. `sub_63C2D0(a2, a3)` at the head of `0x528200` — not decompiled; presumably the copy of `a2` into
   `entity+0x10`, but not verified.
5. `sub_520F80(this+0xE1, this)` and `sub_423470` — purpose unknown.
6. **PC VAs** for `GetLocalMatrix` / `SetLocalMatrix` / `GetFatherEntitySpacePosQuatWithComponent` —
   only PS3 DWARF names exist here; no PC mapping.
7. Whether the ship's `m_GlobalMatrix` basis is orthonormal in all states (sinking, beached) — the
   transpose-inverse in §4 assumes it.
8. Whether the ship key used by `[ShipSync]` (`m_ObjId`) is stable and equal on both peers — asserted
   by existing code, not verified here.
9. Nothing in this document was verified live. No build, no probe, no in-game run was performed for
   this evidence file — it is static reading only.

---

## CORRECTION — this file's core verdict is refuted by a later PC finding (2026-11-20)

`entity-child-list.md` (lines 220-224) proves that **`entity+0xDB` is a component cache, not a child
list**, and that the engine applies no parent transform. That contradicts §1.1 and §3 of this file
("`+0xDB` is a child list", "every registered child is called"). The PS3 names cited here are correctly
labelled `NAME-ONLY` and none of them is what broke: the **PC structural claim** was wrong.

Read `entity-child-list.md` for the current position. Do not cite §1.1/§3 of this file as standing.
