# Deck placement — the "GameplayPosition" family (plan item **X2**, last piece)

Question: how does the engine place a character (crew, boarder) on a ship's deck — is there a
`ship + local offset` object, a deck index, or a world-composition query we can reuse?

**Short answer, and it is a negative one with a positive structural payload:**

1. The `*GameplayPosition` classes are **data records**: a full 4×4 `Transform` at `+0x10`
   (initialised to identity) plus a `Transform*` at `+0x50` that the base ctor points at a **global
   identity transform**, plus (subclasses only) a few handles/flags. **There is no deck index, no
   deck name, and no ship handle inside the base class.**
2. Their vtables are **reflection / serialization** (property-descriptor registration), not runtime
   transform queries. **No `GetWorldPosition`-like virtual was found on any of them.**
3. **No function that composes one of these into world space was located.** `world = shipM * local`
   is therefore **not quoted from the engine** — it is a *data-layout match*, marked UNPROVEN, and the
   recommendation below rests on the layout plus the earlier negative result in
   `entity-child-list.md` (no engine-side parent exists to carry a body with the deck).

Everything quoted below was read this session from the pinned PC IDB
(`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe.i64`, imagebase
`0x400000`, session `ff4307ea`). Anything not quoted is labelled **UNPROVEN**.

---

## 1. Class identity (all four leads resolved to VA + ctor)

Class-info struct layout, established from the dumps below (`class-info-map.tsv` column 2 is the
class-info VA, column 1 is the **vtable**, whose first dword is the scalar deleting destructor):

| offset | meaning | evidence |
|---|---|---|
| `+0x0C` | pointer to the class name string | `0x2918D60+0xC = 0x026AA064` → `"NavalGameplayPosition"` |
| `+0x10` | **base class id** | `0x2ADB8BEF` for NavalGameplayPosition (matches `id_names.tsv` col 5) |
| `+0x14` | own class id | `0xE15F64E0` |
| `+0x18` | instance size | `0x00000060` |
| `+0x30` | **constructor / factory** | `0x012C16A0` — confirmed, it writes the matching vtable |

| class | class id | size | base id | vtable | class-info | **ctor** |
|---|---|---|---|---|---|---|
| `ShipEntityPosition` | `0x2A202BD0` | `0x60` | `0x95BB2D25` | `0x2696F30` | `0x28CA0C8` | **`0x111C530`** |
| `NavalGameplayPosition` | `0xE15F64E0` | `0x60` | `0x2ADB8BEF` | `0x26AC510` | `0x2918D60` | **`0x12C16A0`** / `0x12B3780` |
| `NavalCrewGameplayPosition` | `0xB10DCB1F` | `0x70` | `0xE15F64E0` | `0x26E3B30` | `0x29D4270` | **`0x16B1690`** |
| `NavalCrewReferenceGameplayPosition` | `0x32CE2276` | `0x60` | `0xE15F64E0` | `0x26E3B68` | `0x29D43F0` | **`0x16A34F0`** |
| `NavalBoardingGameplayPosition` | `0x3C02FA13` | `0x90` | `0x2A202BD0` | `0x268C9D0` | `0x28A6DA8` | **`0x10344C0`** |
| `WatercraftElement` | `0xB9E01F36` | `0x34` | `0xCB0F23F4` | `0x26EE630` | `0x29E3208` | `0x1744E80` |

Class-info dump for `NavalGameplayPosition` (`get_bytes 0x2918D60`, dwords):

```
+00: 0x00000000  +04: 0x00000000  +08: 0x00000000  +0c: 0x026aa064
+10: 0x2adb8bef  +14: 0xe15f64e0  +18: 0x00000060  +1c: 0x00000000
+20: 0x00000000  +24: 0x00000000  +28: 0x00000000  +2c: 0x7fff7fff
+30: 0x012c16a0  +34: 0x00000000  +38: 0x00000000  +3c: 0x00000000
```

`get_string 0x026AA064` → `"NavalGameplayPosition"`; `0x2695ED0` → `"ShipEntityPosition"`;
`0x26E252C` → `"NavalCrewGameplayPosition"`; `0x26E24AC` → `"NavalCrewReferenceGameplayPosition"`;
`0x268A960` → `"NavalBoardingGameplayPosition"`; `0x26EBE00` → `"WatercraftElement"`.

Note the class **names are not referenced by any code** (`xrefs_to` on all six name strings: `n=0`) —
they exist only for tooling/debug, which is why nothing in the binary can be found "by class name".

---

## 2. The ctors — what is actually stored

### 2.1 Root: `GameplayPosition` ctor `sub_7780E0` @ **0x7780E0** (the only real initialiser)

This is the one that writes fields. Disassembly, verbatim (`disasm 0x7780E0`):

```
7780e0  mov eax, ecx
7780e2  mov ecx, 1
7780e7  mov dword ptr [eax+4], 0
7780ee  mov dword ptr [eax], offset off_1E6C0E0
7780f4  test byte ptr dword_2ABE5E0, cl          ; lazy init of a static identity Transform
...
778103  or dword_2ABE5E0, ecx
778109  movaps xmmword_2ABE5A0, xmm0            ; 0x2ABE5A0..0x2ABE5DF := identity (4 rows)
...
77813a  movaps xmm0, xmmword_2ABE5A0
778141  movaps xmmword ptr [eax+10h], xmm0      ; <- 4x4 Transform at +0x10
778145  movaps xmm0, xmmword_2ABE5B0
77814c  movaps xmmword ptr [eax+20h], xmm0
778150  movaps xmm0, xmmword_2ABE5C0
778157  movaps xmmword ptr [eax+30h], xmm0
77815b  movaps xmm0, xmmword_2ABE5D0
778162  movaps xmmword ptr [eax+40h], xmm0      ; <- 4th row ends at +0x4F
778166  test byte ptr dword_2AC3740, cl          ; lazy init of a SECOND static identity
...
7781f6  mov dword ptr [eax+50h], offset xmmword_2AC3700   ; <- Transform* at +0x50 = &identity
7781fd  retn
```

Field map, straight off the instructions:

| offset | type | value set by the root ctor |
|---|---|---|
| `+0x00` | vtable | `off_1E6C0E0` (root; each subclass overwrites it) |
| `+0x04` | dword | `0` |
| `+0x10 .. +0x4F` | **`Transform` (16 floats, 4×4)** | identity |
| `+0x50` | **`Transform*`** | address of `xmmword_2AC3700`, a 64-byte static identity |

The static it copies from, `0x1E6BFD0` (64 bytes = 16 dwords, quoted):

```
+00: 0x3f800000 +04: 0x00000000 +08: 0x00000000 +0c: 0x00000000
+10: 0x00000000 +14: 0x3f800000 +18: 0x00000000 +1c: 0x00000000
+20: 0x00000000 +24: 0x00000000 +28: 0x3f800000 +2c: 0x00000000
+30: 0x00000000 +34: 0x00000000 +38: 0x00000000 +3c: 0x3f800000
```

i.e. exactly `1.0f` on the diagonal — the **identity Transform**, row-vector convention (last row is
the translation row, matching `HookMath::Transform` and `RE-NOTES.md:129` "`+0x10` 4x4 matrix
(row 3 at `+0x40` = feet)").

**This is the single most relevant fact in the whole note:** the class stores
`Transform m_Local (+0x10)` and `const Transform* m_pParent (+0x50)` whose default is a global
identity. That is the same `local-under-a-parent` shape the mod already uses for a body — the engine's
own data model says *"this position is the child of some transform, identity if none"*.

### 2.2 `NavalGameplayPosition` ctor @ **0x12C16A0** (and its twin `sub_12B3780` @ 0x12B3780)

`0x12B3780` (the form both subclasses call), verbatim:

```
12b3780  push esi
12b3781  mov esi, ecx
12b3783  call sub_7780E0                 ; root ctor: identity Transform +0x10, &identity +0x50
12b3788  mov dword ptr [esi], offset off_26AC510   ; NavalGameplayPosition vtable
12b378e  mov eax, esi
12b3790  pop esi
12b3791  retn
```

`0x12C16A0` is byte-equivalent with the standard prologue (`push ebp / mov ebp,esp / mov esi,[ebp+8]`
→ `call sub_7780E0`, `mov [esi], offset off_26AC510`, `retn`) — same class, complete-object form.

**Added fields: none.** The ctor only swaps the vtable. So `NavalGameplayPosition` is
`{ vtable, int, Transform (0x10..0x4F), Transform* (0x50) }` in a `0x60` allocation.

### 2.3 `NavalCrewGameplayPosition` ctor @ **0x16B1690**

```
16b1690  push ebp
16b1691  mov ebp, esp
16b1693  push esi
16b1694  mov esi, [ebp+8]
16b1697  mov ecx, esi
16b1699  call sub_12B3780                          ; NavalGameplayPosition ctor
16b169e  mov dword ptr [esi+60h], offset off_26E71BC
16b16a5  mov dword ptr [esi], offset off_26E3B30   ; own vtable
16b16ab  mov dword ptr [esi+60h], offset off_26E3B20
16b16b2  mov dword ptr [esi+64h], 1
16b16b9  pop esi
16b16ba  pop ebp
16b16bb  retn
```

Added state = a **second base sub-object at `+0x60`** (own vtable `off_26E3B20`, `+0x64 = 1`).
No deck index, no ship handle.

### 2.4 `NavalCrewReferenceGameplayPosition` ctor @ **0x16A34F0**

```
16a34f0  push ebp
16a34f1  mov ebp, esp
16a34f3  push esi
16a34f4  mov esi, [ebp+8]
16a34f7  mov ecx, esi
16a34f9  call sub_12B3780                          ; NavalGameplayPosition ctor
16a34fe  mov dword ptr [esi], offset off_26E3B68   ; own vtable
16a3504  pop esi
16a3505  pop ebp
16a3506  retn
```

**Added fields: none.** A pure "reference to a crew position" — a `0x60` object identical in layout to
`NavalGameplayPosition`, distinguished only by vtable.

### 2.5 `ShipEntityPosition` ctor @ **0x111C530** and its base `sub_6DD880` @ 0x6DD880

```
111c530  push ebp
111c531  mov ebp, esp
111c533  push esi
111c534  mov esi, [ebp+8]
111c537  mov ecx, esi
111c539  call sub_6DD880
111c53e  mov dword ptr [esi], offset off_2696F30
111c544  pop esi
111c545  pop ebp
111c546  retn
```

```
6dd880  push esi
6dd881  mov esi, ecx
6dd883  call sub_7780E0                 ; root ctor
6dd888  mov dword ptr [esi], offset off_1E64644
6dd88e  mov eax, esi
6dd890  pop esi
6dd891  retn
```

Chain: `GameplayPosition (0x1E6C0E0) → 0x1E64644 → ShipEntityPosition (0x2696F30)`. **Again, no new
fields at either level** — `ShipEntityPosition` is a `0x60` record that is layout-identical to
`NavalGameplayPosition` (same Transform `+0x10`, same `Transform* +0x50`).

### 2.6 `NavalBoardingGameplayPosition` ctor @ **0x10344C0**

```
10344c0  push ebp
10344c1  mov ebp, esp
10344c3  push ebx
10344c4  push esi
10344c5  mov esi, [ebp+8]
10344c8  mov ecx, esi
10344ca  call sub_11156D0                          ; ShipEntityPosition ctor (0x11156D0)
10344cf  mov dword ptr [esi+60h], offset off_26E71BC
10344d6  xor ebx, ebx
10344d8  push ebx                                  ; arg 0
10344d9  lea ecx, [esi+64h]
10344dc  mov dword ptr [esi], offset off_268C9D0   ; own vtable
10344e2  mov dword ptr [esi+60h], offset off_268C9C0
10344e9  call sub_A062A0                           ; handle ctor at +0x64
10344ee  push ebx
10344ef  lea ecx, [esi+6Ch]
10344f2  call sub_A062A0                           ; handle ctor at +0x6C
10344f7  mov [esi+74h], ebx
10344fa  mov [esi+80h], bl
1034500  mov [esi+78h], ebx
1034503  mov [esi+7Ch], ebx
1034506  pop esi
1034507  pop ebx
1034508  pop ebp
1034509  retn
```

`0x60` base + second base sub-object at `+0x60`, two 8-byte handles at `+0x64`/`+0x6C`, three
pointers cleared at `+0x74`/`+0x78`/`+0x7C`, one bool at `+0x80` — total `0x90`. This is the richest
class in the family and it still holds **no deck index and no ship handle**; its handles are
gameplay-data links (they are null at construction).

---

## 3. Is there a query that produces a world transform? — **No, not found**

What the vtables actually are (decompiled this session):

`NavalGameplayPosition` vtable `0x26AC510` (dwords):

```
+00: 0x012c16c0  +04: 0x009f0ab0  +08: 0x01115730  +0c: 0x012c16f0
+10: 0x01243a70  +14: 0x012b3770  +18: 0x006c7780  +1c: 0x00408ba0
+20: 0x01243a70  +24: 0x01243a70  +28: 0x0169eb60  +2c: 0x01243a70
+30: 0x006c7780  +34: 0x017591a0  +38: 0x012c2d80  +3c: 0x01243a70
+40: 0x012c2cf0  +44: 0x012c2dc0  +48: 0x01243a70  +4c: 0x012b3ed0
+50: 0x006c7780  +54: 0x012b3f40  +58: 0x012c2e50  +5c: 0x012b3f60
```

(`0x1243a70` repeats five times = the shared "return 0" stub; `0x6c7780` is a shared void stub.)

The slots that are not stubs are **serialization / reflection**:

`sub_12C2CF0` @ 0x12C2CF0 (deserializer: reads a dword then two reflected handles):

```c
  *(this + 1) = **(_DWORD **)(a2 + 20);            /* stream read */
  v3 = sub_6F5CF0(this + 2, off_2916134[0]);       /* property descriptor */
  sub_9FBBE0(a2, v3);
  v4 = sub_6F5CF0(this + 8, off_2916138[0]);
  return sub_9FBBE0(a2, v4);
```

`sub_12C2DC0` @ 0x12C2DC0 (serializer/clone, `sub_A275A0` = field copy by descriptor):

```c
  v4 = sub_A38120(off_291613C, a2);                 /* create instance of the class-info */
  sub_A2B630(this, v4);
  *(float *)(v4 + 4) = *(this + 1);
  v5 = sub_6F5CF0(v4, this);
  sub_A275A0(v5, v4 + 8, this + 2, a3);
  v6 = sub_6F5CF0(v8, v9);
  sub_A275A0(v6, v4 + 32, this + 8, a3);
```

`sub_12B3ED0` @ 0x12B3ED0: `return off_291613C;` — a **class-info getter**, not a transform query.
`sub_12B4000` @ 0x12B4000: `return off_2916164;` — same.

There is **no vtable slot that reads `+0x10` and returns a matrix**, and no `GetWorldPosition`-like
virtual on `0x1E6C0E0` / `0x1E64644` / `0x2696F30` / `0x26AC510` / `0x26E3B30` / `0x26E3B68` /
`0x268C9D0` (every non-stub slot decompiled to a ctor/dtor/serializer/reflection stub — §2 and above).

What was searched for the consumer of the `+0x10`/`+0x50` pair and came back empty:

- `xrefs_to 0x2AC3700` (the static identity that `+0x50` is initialised to): **2 hits, both inside
  `sub_7780E0`** — no other code compares or reads that address, so `+0x50` is only ever reached
  through a runtime register.
- `find_bytes` for the two-level dereference idioms that a matrix composition would produce
  (`8B 4? 50 0F 28`, `8B 5? 50 0F 28`, `8B 7? 50 0F 28`, `8B 4? 50 66 0F`, `8B 5? 50 66 0F`):
  **0 matches each**.
- `search_text "+50h"` in the ctor's own translation-unit range (`0x12B3000..0x12C4000`): 7 hits,
  all single-float copies or the ctor's own store — none is a matrix parent.
- Class-id literals for `NavalGameplayPosition` / `ShipEntityPosition` / `NavalCrewGameplayPosition`
  appear **only inside class-info structs** (`find_bytes "E0 64 5F E1"` → 3 hits, all class-info
  `+0x14`/`+0x10` fields; `"1F CB 0D B1"` → 2 hits, class-info only). Code never queries these types
  by id, so there is no `GetComponentByType<NavalCrewGameplayPosition>` call site to follow.
- Class **names have zero code xrefs** (§1), so nothing can be found by name.
- The IDB carries **no symbol names** for these classes (`lookup_funcs "NavalGameplayPosition"` →
  `Not found`; `search_text "GameplayPosition"` → 0).

**Rejected hypothesis (recorded so it is not repeated):** `sub_12C1720` @ 0x12C1720 sits in the same
translation unit and deserializes a 4×4 at `+0x10..+0x4F`, which *looks* like
`NavalGameplayPosition`. It is **not**: it also reads two `ObjectShape` handles (class id
`0x5A5D1303`, `id_names.tsv` → `ObjectShape`) and an `ElevatorSoundSet` reference
(`0xE06B3C16`), and it writes `+0x50`/`+0x54` as plain dwords, contradicting the `Transform*` the
root ctor put there. It belongs to an elevator/door-like class. **Do not cite it as gameplay-position
evidence.**

---

## 4. What this means mechanically

What is proven:

- A gameplay position is a **`Transform` (local, `+0x10`) with a `Transform*` parent (`+0x50`) that
  defaults to identity**, plus per-subclass gameplay handles. That is a *saved/local* transform, not a
  world one, and not a deck index.
- `ShipEntityPosition` — the base of `NavalBoardingGameplayPosition` — adds nothing to that layout,
  and its name asserts exactly the relationship we need: *a position belonging to a ship entity*.
- The engine has **no entity→entity transform propagation** to fall back on (`entity-child-list.md`
  §2/§5: `entity+0xDB` is a component cache, `Entity` has no child container).
- `Human::m_IsOnShip` / `m_IsOnShipEntity` exist but are gameplay flags; nothing read in this project
  composes a matrix from them (`on-ship-transforms.md` §3).

What is **UNPROVEN**: whether anything actually multiplies `position->+0x10` by
`*(position->+0x50)` (or by a ship entity's `m_GlobalMatrix`) to obtain a world transform. The layout
*says* it should; **no code doing it was located**, so the formula below is a shape match, not a
quotation.

### 4.1 Answer for the mod

**Yes — transmit `ship-local transform + ship id` and compose locally.** Concretely:

1. Sender: `l = (w - t) * Rᵀ` against **its own** ship copy, where `R`/`t` come from the ship's
   `m_GlobalMatrix` at `entity+0x10` (translation row `M41..M43` = `+0x40..+0x4C`). That is exactly the
   inverse of `phase1.cpp:8935-8937` and is already written out in `on-ship-transforms.md` §4.
2. Receiver: `w' = l * R' + t'` with **its own** ship copy's matrix. Same 12 multiplies the mod already
   performs at `phase1.cpp:8935-8937`.
3. Keep the world transform in the packet as the fallback for transition frames (§5 of the prior note).

**Is `entity+0x10` (`M41` at `+0x40`) the right parent transform? Yes, with one caveat.**
`m_GlobalMatrix` at `entity+0x10` with translation in the 4th row is the only world matrix a body or a
ship is known to carry: `Entity.h:24-26`, the live wire path (`phase1.cpp:8026-8029` reads
`&ent->m_GlobalMatrix` as 16 floats), `RE-NOTES.md:129` ("`+0x10` 4x4 matrix (row 3 at `+0x40` = feet
- write this to move the"), and the ship-pose path in `authority-model.md:42`
(`HookMath::ToMatrix → SetGlobalMatrixInternal`). The caveat is the one already logged in
`on-ship-transforms.md` UNPROVEN 7: the basis is *assumed* orthonormal, which the transpose-inverse in
step 1 requires — true for a rigid ship, unverified when sinking/beached. A cheap runtime check
(`|RᵀR − I| < ε`, so a scale/identity guard on the send side) is worth adding before trusting it.

The engine's own tie-breaker for "which transform is the parent" is unavailable to us by name:
`GetFatherEntity` / `SetLocalMatrix` / `GetFatherEntitySpacePosQuatWithComponent` exist in the PS3
DWARF but **have no PC VA**. The `+0x50` field is the closest PC-side analogue and it is *the same
idea* — so matching it with matrix maths mirrors the engine's data model rather than inventing one.

---

## 5. What is missing, and the probe that would settle it

Missing: the **consumer**. Somewhere a spawn/AI path must read a gameplay position and put a body
there. It was not reached because (a) the types are never queried by id in code, (b) the class names
have no code xrefs, and (c) the vtables are reflection tables with no transform accessor. Finding it
statically needs one of:

- an xref chain from the ship's component list to a `NavalCrew*`/`NavalBoarding*` instance (requires a
  live ship pointer, i.e. a probe), or
- the `GetDisplayGameplayPositions` debug-draw code (DWARF names exist:
  `GetDisplayNavalCrewGameplayPositions`, `GetDisplayNavalShipEntityPositions`,
  `GetDisplayNavalBoardingGameplayPositions`, `opts/evidence/ps3_structs/index_funcs.tsv`), whose
  PC VA is not mapped — *that draw path must compose local→world and would answer §4 in one
  decompile.*

Cheap live probe (read-only, ~2 min, supersedes `on-ship-transforms.md` §7):

1. On the local player's ship `S`, read `S->m_GlobalMatrix` (`S+0x10`, 16 floats) and the player's
   `m_GlobalMatrix` in the same frame, twice ~0.5 s apart, **standing still on deck under way**.
   Equal deltas ⇒ the player's body is carried by the ship (physics or a `Hierarchy` parent);
   a drifting delta ⇒ nothing carries it and our own composition is mandatory.
2. Optional, decisive for §4: dump the ship's components (`entity+0x60` array, count at `+0x66`,
   walked with the class-info of each element) and check whether any element's class-info `+0x14` id
   is `0xB10DCB1F` / `0x3C02FA13` / `0xE15F64E0`. If yes, the gameplay positions are **components of
   the ship entity**, and their `+0x10` Transform is ship-local *by construction* — which closes X2
   without ever finding the composition function: the mod's `w' = l * R' + t'` is then the same
   space, parented to the same matrix the engine keeps on that entity.
3. Repeat step 1 mid-jump: an airborne body that does **not** get the ship's delta confirms there is
   no parent link and that deck placement is entirely ours.

---

## UNPROVEN

1. **The world-composition function itself.** `world = *(+0x50) * m_Local(+0x10)` (or
   `shipM * local`) is inferred from the field layout in §2.1. No code performing it was located;
   searches listed in §3 returned nothing. This is the one claim the note does **not** quote.
2. Whether `+0x50` ever holds anything other than the global identity for a live object. No writer
   was found (only `sub_7780E0` writes it, by address). Candidates were searched structurally
   (`xrefs_to 0x2AC3700`, two-level deref byte patterns) — all empty. It is possible the field is
   vestigial in this build.
3. `+0x04` (the dword cleared after the vtable in the root ctor) — meaning unknown.
4. What the second base sub-object at `+0x60` (`off_26E3B20` / `off_26E71BC`, `+0x64 = 1`) is; it is
   shared by `NavalCrewGameplayPosition` and `NavalBoardingGameplayPosition`, so it is likely a
   common naval-base interface, not proven.
5. Whether these gameplay positions are components of the ship entity at runtime (§5 step 2).
6. Whether the base class is properly named `GameplayPosition` — `off_1E6C0E0` was never resolved to
   a class-info/name string (only the derived names are proven).
7. The `WatercraftElement` lead was resolved to a ctor/vtable/size (`0x1744E80`, `0x26EE630`,
   `0x34`, id `0xB9E01F36`) but **not decompiled**; nothing here says whether it holds a deck frame.
8. Nothing in this note was verified live. It is static reading of the pinned IDB only; no build, no
   probe, no in-game run. `define_code` was called on the five ctor addresses (it reports
   `length: 1` per call, i.e. it only marked a byte as code, it did not analyse a function), and the
   later `idb_close` returned `Session not found: ff4307ea` — the headless worker had already gone, so
   **nothing was written back to the `.i64`**.
