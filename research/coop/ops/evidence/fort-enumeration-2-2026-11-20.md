# Fort enumeration, pass 2 — how the engine actually resolves a `GcLNavalFort` (2026-11-20)

**Binary:** `ref/ida/AC4BFSP.exe.i64`, imagebase `0x400000`, pin `cddbc41`.
**IDA session this pass:** `a7a4797d` (`idb_open` -> `idb_close(save=true)`).
**Static only.** No build, no game run, nothing in `ref/AC4Coop*` touched.

**Question answered here and nowhere else:** how does the engine find a fort at runtime, and what would
a mod call to enumerate them.

---

## 0. Verdict first

**`(C)` for the container — with the accessor PROVEN.**

What is now *proven by bytes*:

1. The **only** code in the whole image that resolves a `GcLNavalFort` does **not** search a container
   for fort components. It takes an **entity**, pulls that entity's **`GameplayCoordinatorComponent`**,
   and reads the fort pointer out of a field of an object reached through that component
   (`comp+0xC -> vtbl[3] -> +0x64`). Chain: `sub_11D9380(entity, 0)`.
2. Consequently the old instruction "enumerate a fort through its entity's component array, comparing
   each component's class descriptor to `0x02A18520`" describes *nothing the engine does* — no code in
   the image compares a component's descriptor to the fort descriptor while walking a component array.
   The live census (`0` hits for `GcLNavalFort`, `GcLNavalTowerACGA`, `FortTowerManager` over 3,269
   entities / 6,594 components) is therefore **consistent**: a fort is not a component of any entity in
   that manager, because the code that needs a fort never looks for one there.
3. **No static container of forts exists in `AC4BFSP.exe`**: the fort vtable has exactly two references
   (its own ctor and its own destructor), the fort descriptor literal exists exactly once (the registry
   slot), and the clone ctor is referenced only from vtable slot 3. See §4 (METHOD/COVERED/NAMES).

What is **not** proven, and why this is `(C)` and not `(B)`: I did not identify the owning container of
the fort instances (nothing static names it), and I did not identify the class of the object whose
`+0x64` field holds the fort. §6 lists the exact checks that would close it.

**Practical answer for a mod (the game's own call):**

```c
typedef void* (__cdecl *FortForEntityFn)(void* entity, char reserved);   // 0x0011D9380
void* fort = ((FortForEntityFn)0x11D9380)(entity, 0);   // 0 -> entity has no fort
```

Enumerate by walking every entity you can reach and asking each one; de-duplicate by pointer. There is
no repository call to make, because in this binary there is no repository.

---

## 1. Lead 1 — every reference to the getter `0x18770C0`

`xrefs_to 0x18770C0` -> **2** (one code, one data):

| site | kind | what it is |
|---|---|---|
| `0x026FD414` | data | `GcLNavalFort` vtable **slot 5** — the class's own `GetClassDescriptor` |
| `0x011C15B4` | code, in `sub_11C15B0` (0x58 bytes, `0x11C15B0..0x11C1608`) | the **only** code in the image that reads the fort descriptor |

The getter itself, decompiled:

```c
_UNKNOWN **sub_18770C0() { return off_2A12C4C; }   // 0x18770C0: mov eax, ds:2A12C4C ; ret
```

This matches `component-type-ranges.md` §1: the accessor is `A1 <global>; C3` (one deref), not an
immediate — so anything comparing the *return value* must compare the pointer `*(void**)0x2A12C4C`
(= `0x02A18520`).

### 1.1 The one caller, and where its candidate comes from

`sub_11C15B0(this)` is a **predicate over an already-obtained object**, not a lookup:

```c
BOOL __thiscall sub_11C15B0(void *this)
{
  v2 = sub_18770C0();                                        // 0x11C15B9  fort descriptor
  v3 = (*(int (**)(void*))(*(DWORD*)this + 20))(this);       // 0x11C15C2  slot 5 -> candidate's descriptor
  v4 = *(u16*)(v3 + 46) - *((u16*)v2 + 23);                  // 0x11C15E2  +0x2E compare
  return ...  (u16 pair at +0x2C/+0x2E of the two descriptors) ... == 1;
}
```

`xrefs_to 0x11C15B0` -> **1**: `0x011D9449` inside `sub_11D9380` (`0x11D9380..0x11D94D2`).

`sub_11D9380` disassembled (`0x11D9380`, 110 instructions, read with `disasm`):

```
11d9395  push 1
11d939a  call sub_FA3AA0                       ; allocator/scope guard
11d939f  cmp  [ebp+arg_4], 0
11d93a3  jz   loc_11D93B4
11d93a5  mov  eax, [esi]                       ; flag != 0: esi->vtbl[26](&arr)
11d93a7  mov  edx, [eax+68h]
11d93ad  push ecx
11d93ae  mov  ecx, esi
11d93b0  call edx
11d93b2  jmp  loc_11D93C5
11d93b4  lea  eax, [ebp+var_10]                ; flag == 0  <-- the only path any caller uses
11d93b7  push eax                              ;   out: SmallArray<void*>
11d93b8  call sub_79B5E0                       ;   eax = *(0x27AF364) = 0x027AFEF0
11d93bd  push eax                              ;   key = GameplayCoordinatorComponent descriptor
11d93be  mov  ecx, esi                         ;   this = arg0 (an ENTITY)
11d93c0  call sub_525590                       ;   collect components of entity matching key
...
11d9433  mov  ecx, [ebx]                       ; ecx = candidate component
11d9435  mov  edx, [ecx+0Ch]                   ; edx = *(comp+0xC)  -> vtable of an interface subobject
11d9438  mov  eax, [edx+0Ch]                   ; eax = that vtable's SLOT 3
11d943b  add  ecx, 0Ch
11d943e  call eax                              ; v9 = (comp+0xC)->vtbl[3](comp+0xC)
11d9440  mov  esi, [eax+64h]                   ; fort = *(v9 + 0x64)      <-- the fort pointer
11d9443  test esi, esi
11d9445  jz   loc_11D9452
11d9447  mov  ecx, esi
11d9449  call sub_11C15B0                      ; predicate: is this a GcLNavalFort?
```

**Where the entity comes from:** `arg0` is supplied by the caller. All four callers pass an
entity-like object they already hold; none of them looks a fort up:

| caller | site | how `arg0` was obtained |
|---|---|---|
| `sub_11DDD60` (`0x11DDD60`, 0xB7) | `0x11DDDD7` | `a2`, the function's 2nd argument, after a flags test on `*(BYTE*)(a2+156)` and `sub_1092CD0(a2,0)`. Builds a refcounted handle from the result's `+0x138` (`0x11DDDE3`). |
| `sub_11DDE20` (`0x11DDE20`, 0x7A) | `0x11DDE7C` | `a1`, its own argument (`if (!sub_1092CD0(a1,0) && (sub_11D9220(a1,0) || sub_11D9380(a1,0)))`). |
| `sub_1CA9C40` (`0x1CA9C40`, 0xF6) | `0x1CA9CFD` | `v4 = this->vtbl[19](this)` (`0x1CA9C4D`), i.e. the object returned by the caller object's slot 19; the same `v4` is passed to `sub_5200C0(v4, key)` (Entity::GetComponent) in the branch above. |
| `0x15C1041` (no function boundary in the idb) | `0x15C1041` | **not read** — [UNPROVEN] (rule 2 band; the site is a `call` with no `define_func` around it). |

So: **entity -> its GameplayCoordinatorComponent -> an interface subobject at `comp+0xC` -> slot 3 ->
`+0x64` = fort.** Two indirections past the component; the fort is *referenced*, never *contained*.

### 1.2 How the component is found (`sub_525590`)

```c
// 0x00525590  (this = entity)
sub_521370(&v11, *(this+96), *(this+96) + 4*(u16)*(this+102), &key, key);   // 0x5255B1
// this+0x60 = component array base, +0x66 = count (u16)  -- the documented Entity layout
// then every *v4 in the returned range is appended to the caller's SmallArray.
```

`sub_521370` = `equal_range` (`sub_519E40` lower bound, `sub_51A8A0` upper bound) whose comparator is
`sub_512390`, which reads the u16 pair at `+0x2C/+0x2E` of three descriptors. Key =
`*(void**)0x27AF364` = `0x027AFEF0` = **`GameplayCoordinatorComponent`** (base `Component
0xCB0F23F4`, size `0x80`, project path `ops/tools/known.py 0x1D566A63` and `cidump 0x027AFEF0`).

### 1.3 The comparison this path uses is a **range containment**, not an identity — and it is unbounded

`sub_512390` computes `contained(elemDesc, keyDesc) || contained(keyDesc, keyDesc2) && lo(elem) < lo(key)`
over the u16 pair at `+0x2C/+0x2E`. Per `component-type-ranges.md` §`The result`, **all 6,342 class
infos in the image ship `(32767, 32767)`**, the unbounded sentinel. Therefore, in the shipped static
image:

* the range test in `sub_11C15B0` returns **true for every component** (`sub_101A430` semantics), i.e.
  the "is this a fort" test degenerates to a **non-null check** unless the pairs are stamped after load;
* the filter inside `sub_11D9380` (`0x11D93F8..0x11D9431`, same pair, same test) is likewise a no-op.

**Consequence for a mod:** never test "is this a fort" by the `+0x2C/+0x2E` pair, and never build an
enumeration on it. Compare the **pointer** returned by a component's slot 5 with
`*(void**)0x2A12C4C` (`0x02A18520`). That comparison is discriminating in the shipped build; the
engine's own range comparison is not. (The earlier evidence file recommended exactly the pair-based
fallback — that recommendation is unsafe; corrected here.)

```
CLAIM:   in AC4BFSP.exe the descriptor id pair is a containment range, unbounded for all 6342
         classes, so no code can discriminate classes by it at rest.
METHOD:  decompile 0x512390 (comparator), 0x519E40 (lower bound), 0x521370 (equal_range),
         0x5200C0/0x520020/0x519E40 chain (prior pass); component-type-ranges.md measured the pair on
         all 6342 descriptors; cidump 0x027AFEF0 shows (32767,32767) for the key itself.
COVERED: all 6342 static descriptors (prior measurement), the 4 comparator functions (this pass).
NOT covered: the post-load stamping site, if any (never found). The runtime value is [UNPROVEN].
NAMES:   n/a (byte/field work).
```

---

## 2. Lead 2 — the clone ctor `0x18A2030` / `call [reg+0xC]`

`xrefs_to 0x18A2030` -> **1**, data, `0x026FD40C` = the fort vtable's **slot 3** (`Clone`). No code
calls the clone ctor directly, and no dispatch site whose object could be shown to be a fort was found:
searching for `call [reg+0xC]` sites is not addressable with the available tools without first knowing
the object's class, and the class is only knowable via `slot 5`, which only `sub_11C15B0` does. Path
closed as a source of a container. [UNPROVEN as a negative for the MP binary, see §4.]

Related, and negative: `xrefs_to 0x026FD400` (the fort vtable) -> **2**, `0x189CACF` (ctor) and
`0x1897ECD` (`sub_1897EC0` = the **destructor**: writes the vtable, releases the handle arrays, ends
`sub_648E40(this)`). `xrefs_to 0x189CAC0` (ctor) -> 2 thunks at `0x189FCB8` / `0x189FD07` (read as
raw bytes: `55 8B EC 8B 4D 08 5D E9 ..` family), i.e. class boilerplate, not a spawner.

## 3. Lead 3 — `sub_1A66EA0`'s registration

`0x1A6C345` is one `mov ecx, off_2A12C4C` inside a long run of descriptor loads — a **descriptor table
init**, the same table `sub_79B5E0`-style globals point into. It is not the list `GetComponent`
searches (that one is per-entity, at `entity+0x60`, `count` at `entity+0x66`, §1.2). So the
registration answer does not yield a fort container. Not re-walked this pass beyond confirming the
prior reading; [UNPROVEN] which structure `sub_1A66EA0` writes, and that was not needed: no code reads
that table to look for forts (§4).

## 4. The negative that matters (rule 6)

```
CLAIM:   no static container in AC4BFSP.exe holds a GcLNavalFort pointer or references its vtable,
         and no code enumerates forts. The only fort-resolution path is the coordinator chain in §1.
METHOD:  xrefs_to 0x18770C0 -> 2 (0x026FD414 vtable slot 5, 0x11C15B4 in sub_11C15B0);
         xrefs_to 0x11C15B0 -> 1 (0x11D9449 in sub_11D9380);
         xrefs_to 0x11D9380 -> 4 (sub_11DDD60, sub_11DDE20, sub_1CA9C40, 0x15C1041);
         xrefs_to 0x026FD400 -> 2 (ctor 0x189CACF, dtor 0x1897ECD);
         xrefs_to 0x189CAC0 -> 2 (thunks 0x189FCB8, 0x189FD07);
         xrefs_to 0x18A2030 -> 1 (vtable slot 3 0x026FD40C);
         xrefs_to 0x027AFEF0 -> 1 (global 0x27AF364);
         find_bytes "f0 fe 7a 02" -> 1 (0x27AF364);
         find_bytes "20 85 A1 02" -> 1 (0x2A12C4C);  find_bytes "b8 71 c8 df" -> 3 (prior pass);
         decompile 0x11D9380 / 0x11C15B0 / 0x525590 / 0x521370 / 0x512390 / 0x519E40 / 0x1897EC0 /
         0x7A35D0 / 0x79B5E0 / 0x18770C0; disasm 0x11D9380 (110 insns); get_bytes 0x27AF364,
         0x027AFEF0, 0x189FC80.
COVERED: whole image, exact-immediate family only (descriptor, class hash, vtable, ctor, clone,
         component key). The 12 `*Fort*`-named classes (no manager among them). SP binary only.
NOT covered: (a) a `GcLNavalFort*` stored at runtime into a field of some object — such a store leaves
         no literal in the image, so this method cannot see it by construction; (b) pointers obtained
         by class hash at runtime through the registry; (c) **AC4BFMP.exe** (rule 4 — every claim here
         is SP-only); (d) the 0x15C1041 call site (no function boundary).
NAMES:   `*Fort*` named functions = 0 (proves a name is absent only, rule 5); 12 `*Fort*` classes in
         the 6,342-row map, none of which is a container of forts (prior pass, re-read this pass).
VERDICT: NEGATIVE for a static container in AC4BFSP.exe; `UNPROVEN` for the engine as a whole.
```

## 5. What a mod should do — ordered by robustness

1. **Use the game's own function.** `fort = ((void* (__cdecl*)(void*, char))0x11D9380)(entity, 0)`.
   This is literally the code the HUD/gameplay path runs and it needs no descriptor, no key and no
   range test. Enumerate = call it per entity and de-duplicate the returned pointers.
2. **If you must classify objects yourself**, compare *pointers*:
   `slot5 = *(void*(**)(void*))((*(uint32_t*)obj) + 0x14); if (slot5(obj) == *(void**)0x2A12C4C) ...`
   — never the `+0x2C/+0x2E` pair (§1.3).
3. **Do not** walk `m_Entities` expecting to find a fort component. The 2026-11-20 census (3,269
   entities, 6,594 components, 93 distinct vtables, at a fort the player was standing at) found none,
   and §1 shows why: no code puts one there.

Fields on the fort once you have it: `+0x60 Self(ObjectPtr<Entity>)`, `+0x64 TowerSetup(SmallArray<Handle>
cls=Entity)`, `+0x6C TargetShip(Handle)`, `+0x118 TowersAlive`, `+0x138` a refcounted handle used by the
callers in §1.1, `+0x120 CurrentFortPhase`, `+0x1DC FortPhases` (62 reflected props).

## 6. Verdict, and the exact checks that would close it

**`(C)` — undetermined container. Completed:** all four leads; the full call chain from the descriptor
getter to the fort pointer; every static reference to the fort vtable/ctor/clone/descriptor; the class
identity of the search key (`GameplayCoordinatorComponent`).

**Not completed / [UNPROVEN]:**

* the class of `v9` (the object returned by `(comp+0xC)->vtbl[3]`), whose `+0x64` is the fort pointer —
  i.e. *who owns the fort*;
* whether `GameplayCoordinatorComponent+0xC` is a common `Component` interface subobject (it must be,
  for this code to be safe on every component, but that is an inference — unverified);
* the 0x15C1041 caller; the MP binary.

**The check that settles it (one live read, no build):** at a fort, read the player entity's
`GameplayCoordinatorComponent` (`cidump` key `0x027AFEF0`), take `v9 = ((void*(__thiscall*)(void*))
(*(void**)(comp+0xC))[3])(comp+0xC)`, read `v9+0x64`, then read `*(uint32_t*)v9` (its vtable). Look that
vtable up in `class-info-map.tsv` — that names the owner. Then read `fort+0x60` (Self entity) and ask
whether that entity pointer is inside `World::m_EntityManager.m_Entities`; the answer decides between
(A) a different container and (B) not an entity at all.

---

## 7. Correction to `fort-ownership-2026-11-20.md`

Its §3/§6 verdict — *"(A) a fort is an entity-attached object; enumerate it through the entity's
component array, comparing each component's class descriptor to `0x02A18520`"* — is **superseded**:
no code does that, the live census found no fort component, and the engine's only fort resolution is
the coordinator chain in §1 above. Its §5 fallback advice (compare the `+0x2C/+0x2E` pair) is unsafe
(§1.3). Its descriptor/factory/ctor facts (§1, §2) stand and were not contradicted.
