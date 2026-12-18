# ProxySkipWalk path — where `U`, `X` and `L` actually come from

Date: 2026-11-21 · Static only (`ref/ida/AC4BFSP.exe.i64`, imagebase `0x400000`) · No build, no game.
Corrects: `[Coop] ProxySkipWalk` in `proxy-update-crash-2026-11-21.md`, which assumed
`U == FindComponentByVtable(entity, VT_ACTION_COMPONENT)`. Live log that killed that assumption:

```
[ShipMirror] proxy=258B6BF0 U=00000000 skipWalk=0 (no ActionComponent on the clone)
```

Crash unchanged at `0x0035a1f8` (`= 0x75a1f8 - 0x400000`, same as dump `33104`).

**Headline: `U` is not a component and is not derived from an entity at all.** It is a per-view
render/scene object, a sub-object of an owner object `W`, and the value that actually null-faults
(`L`) is *not per node* — there is exactly **one** `L` per walk, taken from `X+0x134`.

---

## 1. The walk entry: `sub_65DDC0` (0x65DDC0, size 0xB5)

Quoted disassembly (IDA `disasm`, all addresses from the idb):

```
65ddc0  push ebp
65ddc1  mov  ebp, esp
65ddc3  push ecx
65ddc4  push esi
65ddc5  mov  esi, ecx              ; U = this
65ddc7  cmp  byte ptr [esi+159h], 0 ; <-- the gate byte
65ddce  jnz  loc_65DE70            ;     != 0  ->  whole walk skipped, ret
65ddd4  mov  ecx, [esi+4Ch]        ; A = *(U + 0x4C)      (scene-graph owner)
65ddd7  mov  edx, [esi+24h]        ; X = *(U + 0x24)      (camera, see §4)
65ddda  mov  eax, [edx+134h]       ; L = *(X + 0x134)
65dde0  push ebx
65dde1  mov  ebx, [ecx]            ; root = *(A)          (root node of the tree)
65dde4  lea  edi, [esi+200h]       ; record = U + 0x200   (inline node-record)
65dddec  mov  [ebp+var_4], eax
65ddef  call sub_495EE0            ; ecx = record  (record ctor)
65ddf4  mov  ecx, [ebp+var_4]
65ddf7  mov  [esi+204h], ecx       ; *(U + 0x204) = L     == record+4 = L
65ddfd  mov  edx, 1
65de05  mov  [edi], dx             ; record+0 = 1
65de08  call sub_4AD990            ; ecx = root, arg = record  -> the walk
65de0d  cmp  byte ptr [esi+159h], 0  ; re-check after the walk
65de18  mov  eax, [esi+8]          ; owner-ish: *(U+8) -> [+0x5C] -> [+0x8A0] float
65de22..65de29                     ;   (float read, no pointer validation)
65de47  cmp  byte ptr [esi+41h], 0 ; another gate byte (U+0x41)
65de52  mov  ecx, [esi+24h]
65de55  call sub_4260A0            ; X->Update()
65de60  lea  ecx, [esi+170h]
65de6b  call sub_658F50            ; per-frame float consumer at U+0x170
```

### How `U` is reached (the part the previous attempt got wrong)

`sub_65DDC0`'s only reference in the whole idb is **a data xref** (not a call):

```
xrefs_to 0x65DDC0 -> [ { addr: 0x58719A, type: "data", fn: sub_5863D0 } ]   (xref_count = 1)
```

Inside `sub_5863D0` the byte sequence
`C7 86 9C 12 00 00 C0 DD 65 00` (`mov dword ptr [esi+129Ch], offset sub_65DDC0`)
appears in the `0x5870C0–0x5871C0` window (`get_bytes`). Read together with the xref this says:
**`sub_5863D0` is `U`'s constructor and it installs `sub_65DDC0` as a member-function callback at
`U+0x129C`.** The walk is therefore invoked indirectly through `[U+0x129C]`; nothing else calls it.
*(Exact EA of the `mov [esi+129Ch]` instruction: IDA reports the reference at `0x58719A`; my byte
alignment puts it at `≈0x5871AD`. The instruction itself is verified; the exact EA is
`[UNPROVEN]`.)* `sub_5863D0` sizes `U` beyond `0x4800` (`[esi+4058h]`, `[esi+1018h]`,
`[esi+0F48h]`, `[esi+0x1258..0x1270]`, `[esi+129Ch]` all touched in it).

### `U`'s owner

```
sub_588CA0 (0x588CA0, the only caller of sub_5863D0; disasm):
588ca3  mov eax, [ebp+arg_0]
588ca9  mov [esi], eax            ; *(U + 0) = W       <-- back-pointer to the owner
588cb2  call sub_5863D0           ; U's ctor chain #2
588cb7..588ce3                    ; 7 further sub-initialisers (sub_587F70, sub_5883A0,
                                  ;  sub_584230, sub_588A10, sub_584DB0, sub_5887C0, sub_5724B0)
588cea  retn 4
```

and `sub_588CA0`'s single caller:

```
sub_729130 (0x729130):
72938a  result = sub_71D340(this)
72938f  v29 = *(_DWORD **)(this + 2068)      ; W+0x814
729399  if (v29) return sub_588CA0(v29, this) ; U = *(W+0x814), U[0] = W
```

`sub_729130` itself is referenced only once (data xref at `0x72B91A` inside `sub_72B8E0`), i.e. `W`
is initialised through a table entry, not from entity code.

**Verified ownership expression:**

```
W  = <owner object, ≥0x900 bytes; no global pointer to it located in the checks done [UNPROVEN]>
U  = *(W + 0x814)          ; sub_729130:72938F -> sub_588CA0
*(U) = W                   ; sub_588CA0:588CA9
X  = *(U + 0x24)           ; sub_65DDC0:65DDD7
L  = *(X + 0x134)          ; sub_65DDC0:65DDDA
   == *( *( *(W+0x814) + 0x24) + 0x134 )
```

**There is no `Entity* -> U` expression in this path.** No entity argument is taken by
`sub_729130`, `sub_588CA0`, `sub_5863D0` or `sub_65DDC0`; no component lookup, vtable scan or
`FindComponent` exists in any of them. `U` is created once per `W`, embedded in the render/scene
side, and is *shared*, not per-entity.

`EntityGroup::Duplicate` (`0x503600`) / `sub_5034B0` / the component-copy path `sub_52A980` were
**not examined** in this job — the mechanism above never touches a component, so the "does the
clone have that component's vtable" question is moot for `U`.

---

## 2. The walk body `sub_4AD990` (0x4AD990) — `L` is a single value, not per node

Quoted (head and tail; `esi` = tree node `a1`, `edi` = the incoming record):

```
4ad9ac  push edi
4ad9ad  mov  esi, ecx              ; esi = node
4ad9af  test byte ptr [esi+24h], 1 ; per-node gate bit
4ad9b4  jz   loc_4ADB2E            ;  -> skip this node
4ad9ba  mov  edi, [ebx+8]          ; edi = record (the caller's U+0x200)
4ad9bd  mov  ecx, [edi+4]          ; save rec+4  (== L)
4ad9c0  movzx eax, word ptr [edi]  ; save rec+0  (flags)
...
4ada04  movzx edx, word ptr [esi+4Ah]   ; child count #1
4ada16..4ada41:  child = ([esi+44h])[i]; call child->vfunc[+0x24](&tmp)     ; 4ada37: mov edx,[edx+24h]
4ada50..4ada66:  child = ([esi+44h])[i]; call child->vfunc[+0x7C]()          ; 4ada63: mov edx,[eax+7Ch]
...
4adae1  mov  ecx, [ecx+eax*4]      ; child node
4adae4  push edi                   ; SAME record passed down
4adae5  call sub_4AD990            ; recursion
4adaf1  cmp  ax, [esi+7Ah]         ; child count #2
4adaf7  cmp  dword ptr [esi+20h], 0 ; per-node "skip submit" flag
4adafd  test byte ptr [edi+70h], 1  ; rec+0x70 bit set at 4adac5 from v18[0x50]&3
4adb03  mov  ecx, [edi+4]           ; ecx = L
4adb06  lea  eax, [edi+20h]
4adb09  push eax
4adb0a  call sub_75A1F0             ; <-- the crash call site
4adb0f  test byte ptr [edi+70h], 2
4adb15  mov  ecx, [edi+4]           ; same L again
4adb18  lea  eax, [edi+10h]
4adb1b  push eax
4adb1c  call sub_75A1B0
4adb21  mov dx, [ebp-0Ch]           ; restore rec+0 ...
4adb28  mov [edi], dx
4adb2b  mov [edi+4], eax            ; ... and rec+4 from the saved copy
```

The record pointer is the *same* for parent and all children (`push edi` at `0x4ADAE4`), and
**`[edi+4]` is never written by any node** — only by `sub_65DDC0` (`0x65DDF7`) and restored from
the saved value (`0x4ADB2B`). Consequence, and it is the key result of this job:

> **`L` is one value for the entire walk. It is not per-node, so no proxy node can "have its own
> `L`", and the contents/identity of the proxy node cannot change `L`.**

### The fault is exactly `L == 0`

`sub_75A1F0` is a thunk:

```
75a1f0  ...            ; thiscall, ecx = L (set at 0x4ADB03)
75a1f8  mov  ecx, [ecx+0A0h]     ; <-- reads [L+0xA0]; L == 0 -> AV at 0x75a1f8
75a209  call sub_5D55C0
```

Live crash `0x0035a1f8` == `0x75a1f8` exactly. So the crash is fully explained by
`*(X + 0x134) == 0`, i.e. `*(*(*(W+0x814)+0x24)+0x134) == 0`, **independent of the node tree's
contents**. Whether the `DuplicateShip` clone is what zeroes that camera field is
**`[UNPROVEN]`** — nothing in this walk or its caller references an entity.

---

## 3. What `X` is (and where the old `*(entity+0x7C)` note came from)

`sub_4260A0` (called on `X` at `0x65DE55`) is a camera update by its field use:

```
4260ca  test word ptr [a1+88h], 200h   ; active flag
4260d7  mov al, [a1+336h] & 8          ; -> a1+292h float * a1+256 ...
426105  call sub_75A1D0                ; make view matrix
426114  call sub_75A210                ; make proj matrix
426147  call sub_5BF500(..., [a1+124h], ..., a1+2D0h)  ; build view
426199  call sub_5BFBE0(..., [a1+124h], ..., [a1+170h]) ; build view alt
42614f  movaps [a1+150h], ...          ; view matrix
42615d  movaps [a1+160h], ...          ; proj matrix
4261ca  call sub_5B5A30([a1+124h])     ; default/identity path
```

So `X = *(U+0x24)` is the view's **camera** (class name not available: unnamed in this idb —
`[UNPROVEN]` as a name, verified as behaviour). `X+0x134` is therefore the camera's
level/render instance.

**`X` is not `*(entity+0x7C)`.** Nothing in `sub_65DDC0` touches `+0x7C`. The likely origin of that
note is `0x4ADA63  mov edx, [eax+7Ch]` in `sub_4AD990`, where `eax` is a **vtable pointer**
(`mov eax,[ecx]` at `0x4ADA61`) — offset `0x7C` of a vtable, not of an entity. *(Hypothesis about
the origin of the earlier note: `[UNPROVEN]`.)* On a clone, `+0x7C` was never checked here because
it is not part of this path.

---

## 4. Alternatives, with evidence

**(a) Keep the proxy out of the walked structure.** The walked structure is a **node tree**, not a
component list: root `= *(*(U+0x4C))` (`0x65DDE1`), children array `[node+0x44]`, child counts
`[node+0x4A]` and `[node+0x7A]`, per-node gate `[node+0x24] & 1` (`0x4AD9AF`), per-node submit flag
`[node+0x20]` (`0x4ADAF7`), children dispatched virtually at vtable slots `+0x24` and `+0x7C`.
The **insert function (writer of `[node+0x44]`/`[node+0x7A]`) was not located** in this job
(`[UNPROVEN]`), and whether `DuplicateShip` adds a node there is likewise `[UNPROVEN]`.
Note this route does **not** help: the fault is independent of tree contents (§2).

**(b) Give each proxy its own `L`.** **Structurally impossible in this path** (verified negative):
`[edi+4]` is written only at `0x65DDF7` by the caller, and restored at `0x4ADB2B`; no
node-derived write exists anywhere in `sub_4AD990`. There is one `L` per walk by construction.

**(c) Other early-outs.** Two exist, both on *tree nodes*, both verified:
`0x4AD9AF test byte ptr [esi+24h], 1` (skip the node entirely) and
`0x4ADAF7 cmp dword ptr [esi+20h], 0` (skip the submit for that node). Plus the walk-level gate
`0x65DDC7 cmp byte ptr [esi+159h], 0` on `U` itself — an engine-supported state (the engine's own
"skip the walk" branch, taken again at `0x669429` in `sub_669420`).

---

## 5. Cheapest, safest fix

The cheapest correct guard is at the **consumer**, not at `U`, not at the tree, not per proxy —
because the only precondition of the fault is `L == 0`:

**Guard `sub_75A1F0` (and its sibling `sub_75A1B0`) for a null `this`:**

```
0x75A1F0   ; called at 0x4ADB0A with ecx = L, and at 0x4ADB1C via sub_75A1B0
           ; patch: test ecx,ecx ; jz <ret>   -> return 0 when L == 0
0x75A1B0   ; same guard (same ecx = [edi+4])
```

This is behaviour-neutral for every valid node (vanilla never passes `L == 0`: the idb's only
callers of `0x75A1F0` are `0x4ADB0A` and the `sub_4260A0` path, both with real cameras), needs no
`U`/`W`/entity lookup, and cannot desynchronise the walk because the record is restored
unconditionally at `0x4ADB21–0x4ADB2B`.

If a mod instead wants to fix the *cause*, the field to inspect/set is **`*(X+0x134)`**, reachable
only as `*(*(*(W+0x814)+0x24)+0x134)`; copying the value from a camera belonging to a healthy view
is the option — but the writer of `X+0x134` was **not** enumerated here, so that route is
`[UNPROVEN]` and is not recommended blind.

The engine's own switch — `*(BYTE*)(U+0x159) = 1` — is also safe and cheap (it is the exact branch
the engine takes at `0x65DDC7`) but it disables the **entire** walk for that view, i.e. nothing in
that view renders. Use only as a last resort.

---

## 6. Verdict

**(B)** — clones cannot reach `U`.

* `U` is **not** an entity component. It is a per-view render/scene object, owned by `W`:
  `U = *(W+0x814)`, `*(U) = W` (`0x72938F` → `0x588CA0`), with `sub_65DDC0` installed as the
  per-frame callback at `U+0x129C` by `sub_5863D0`.
* `X = *(U+0x24)` is that view's camera; `L = *(X+0x134)` is the camera's level/render instance.
* `L` is **one value per walk**, not per node (§2) — so a per-proxy `U`/`L` is not the design, and
  the previous `ProxySkipWalk` premise ("skip the walk for the proxy's `U`") has no referent.
* Crash `0x0035a1f8` ⇔ `L == 0` ⇔ `*(*(*(W+0x814)+0x24)+0x134) == 0`.

**Checks done:** caller chain `sub_729130 → sub_588CA0 → sub_5863D0 → [U+0x129C]`; full
`sub_65DDC0`; head/mid/tail of `sub_4AD990` incl. both submit sites and the record save/restore;
`sub_75A1F0`; `sub_X = sub_4260A0`; `xrefs_to 0x65DDC0`, `0x5863D0`, `0x588CA0`, `0x729130`.
**Not done:** writer/insert functions for the node tree, writer of `X+0x134`, the
`EntityGroup::Duplicate`/`sub_52A980` component-copy comparison, and any global pointer to `W`
(needed only if a mod must write `U+0x159` or `X+0x134` directly).
