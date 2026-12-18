# Negative-method audit - do the remaining "no X" claims rest on a method that can miss?

**Scope:** docs only. No IDB opened, no binary built, no decompile run for this note. Every method
characterisation below is quoted from the evidence file it audits; no claim is re-derived and **no claim
is asserted false**. The question asked of each is narrow: *could the method that produced this negative
have returned "nothing" for a reason other than "nothing exists"?*

**Why this note exists.** Three earlier verdicts in this project were wrong for method reasons, not
evidence reasons:

| verdict | method error | correct method |
|---|---|---|
| `spawn` "no class-info for X" | searched for a **stored pointer** to the class-info object | **enumerate the descriptor table**, then look |
| `pose` "indices unstable" | measured index stability **across** archetypes | measure **within** one archetype |
| `damage` "band unmappable" | read "no function" as "no code" | `define_func`, then decompile |

The audit tests each surviving negative against those three failure modes plus two more that showed up in
the corpus: **assembler-level sweeps that only cover one encoding family**, and **tooling failure reported
as absence** (broken index, expired session, decompiler error).

---

## 0. Scoreboard

| # | claim (short) | method that produced it (quoted) | false-negative channel | verdict |
|---|---|---|---|---|
| 1 | marker path is a 2-D map/compass icon, no 3-D world marker | read one icon producer chain (`0x14DB680 -> 0x14DB5A0 -> 0x14D8EA0`) + `find_regex` for `MapIcon_*` | one chain read, not an enumeration of marker systems; `MapIcon_Custom` "no emitting code path found" is a tree/xref absence | **FRAGILE** |
| 2 | no cone, no occlusion raycast, no stance/light test | five gate bodies read; "no dot product ... in any function read" | the read set is 5 functions; the doc itself says cone "may exist in the `0x176xxxx` cluster or in the unread `CSLineOfSight` request evaluator"; an **async LOS request** is structurally invisible to a predicate read | **FRAGILE** |
| 3 | no alert field; no transition writer found | class-id -> descriptor -> vtable -> ctor/dtor -> slot reads; tree grep for writers | ctor + a handful of slots; separately-allocated state sub-objects (`+0x1C/+0x20/+0x24`) unread; tree grep only covers Hex-Rays successes | **FRAGILE** |
| 4 | no name/hash table in the runtime skeleton | ctor disasm ("no loop, no count, no allocation sized by a bone number") + no decompiled reader of the 7-byte entry | both relevant functions **failed Hex-Rays** (`error at 0x449945`, `error at 0x45a882`); asset side "neither confirmed nor denied"; 4 arrays at `+0x50..+0x78` never dumped | **FRAGILE** |
| 5 | only one increment of `+0x3EE`; takes a pre-existing entity | `find_bytes` sweep over disp32 store encodings, + raw-byte decode of `0x109B500` | sweep covers **store-with-disp32** forms only - a `lea r,[r+3EEh]` base followed by `inc/dec [r]` has no `3EE` displacement; two writer sites admitted unexamined; the whole band has no function definitions | **FRAGILE** |
| 6 | identity of `v4` unproven | pointer-chain comparison + field-set/semantics match + symbol dump | self-declared UNKNOWN; nested negative "no RTTI found from IDA for that block" is a **coverage** statement about a generated dump, not a binary search | **UNKNOWN** |
| 7 | `WatercraftAttributes` `0x80..0xC4` / handles `0x90..0xCC` never read | live component census: 23 ids resolved by CRC against pinned image | enumeration method is the **right shape** (matches the `spawn` lesson) but one id (`3144731556`, 600 occurrences) is unresolved, and no field byte was ever sampled | **UNKNOWN** |
| 8 | `sub_106AA30` "failed to decompile", never retried | `decompile` returned `Decompilation failed at 0x106aa30 (address: 0x106aa41)` | this is the **damage** pattern verbatim: a decompile error recorded as a wall, in a band whose functions are undefined | **FRAGILE** |
| 9 | only reachable via an unchecked allocator failure (`0xA359FA`) | raw `ida.disasm` of the assign-id path; no live probe | nullability of `sub_A085B0`/`sub_4061F0` is a property of a custom pool, not of the call site; xref enumeration of writers cannot see an indirect/vtable writer (admitted) | **FRAGILE** |
| 10 | no render seam (zero hits SetEnabled/AddToScene/streamOut/dither) | `find_regex` string sweeps over 110,371 strings + `xrefs_to` | **string search for an internal offset write** - the doc states outright that "the engine can do it internally with an offset write and no string at all"; the one live lead could not be decompiled (`"No function at 0x58572e"`) | **FRAGILE** |
| 11 | no better fingerprint than maxHP; `WatercraftAttributes`/`ShipPhysicComponent` undecoded | vtable-slot arithmetic + a 6-instance live sample across 3 classes | the negative is a **sampling** negative over 3 classes / 6 instances, on objects that are "89 % unobserved"; within-class variance was never the measured axis | **FRAGILE** |
| 12 | no hull/distance compare anywhere | string census over the decomp tree (`gamedb strings`), no IDB opened | the caller search failed on a **broken index** (`functions.file_id` NULL for all rows, `edges.src_id/dst_id` NULL, no `rg.exe`), then absence was written down; `xrefs_to` was never run | **FRAGILE** |

`solid=0 fragile=10 unknown=2`

Zero SOLID is not a rubber stamp; section 4 explains what the two strongest methods were and the one
specific hole in each that kept them out of SOLID.

---

## 1. Claim-by-claim: (a) claim, (b) method, (c) miss channel, (d) cheapest re-test, (e) verdict

### 1. `marker-api.md` - "the marker path is a 2-D map/compass icon, no 3-D world marker"

**(a)** "the call sequence below is **implementable**, but the icon it produces is a **2-D map/compass
icon** refreshed per frame, with no Z and no user-chosen name. A 3-D world marker for a remote player is
not what this path provides." Section 7.6: "**No Z.** The whole chain is two floats (`v18 = *a5; v19 =
a5[1];`) ... A 3D world marker cannot be produced through this path as it stands."

**(b)** Single-chain decompile, plus a targeted name sweep. Evidence: "The `0x14DB680 -> 0x14DB5A0 ->
0x14D8EA0` chain is the map/compass icon path, not a 3D world marker. Its own call site supplies
`L"setMap"` and its icon names are `L"MapIcon_Player"` / `L"MapIcon_Custom"`." Method is well handled
otherwise: tree quotes were re-checked against the IDB ("`disasm 0x14D8EA0` -> label `sub_14D8EA0` at the
same EA").

**(c)** Yes, in three ways. (i) The negative is scoped to *one producer chain*; the generalisation to "no
3-D world marker" is a claim about the whole HUD/UI layer. (ii) `MapIcon_Custom` is listed in UNPROVEN as
"no emitting code path found" - that phrasing is an **absence in the tree/xref index**, which section 5
shows is a weak form. (iii) A world marker need not be an "icon" at all: the live ship census in
`ship-components-live.md` lists `POIComponent` (1303865978) on every captured ship, and `boarding-trigger.md`
records a `"Boarded Ship"` class as "an objective/marker type". Neither is a `MapIcon`; neither was
enumerated. The method could not have found a world-space marker that does not use the icon API.

**(d)** One script: enumerate the class registry for marker-shaped classes - `find_regex (?i)marker|waypoint|
poi|objective|beacon` over the string cache (**not** over the decomp tree), then for each hit
`xrefs_to` the vtable/class-info to see whether a **world-space** (3-float) or **screen/map-space**
(2-float) consumer exists. Then `xrefs_to 0x26E1978` (`MapIcon_Custom`) to finish the doc's own open item.
Settles: whether a non-icon world-marker system exists. Does **not** settle whether it is reachable from a
mod - that is a second question.

**(e) FRAGILE.**

---

### 2. `perception-predicate.md` - "no cone, no occlusion raycast, no stance/light test"

**(a)** "**No cone/FOV test, no occlusion raycast, no stance/light test was found in any function read**".
UNPROVEN 2 adds: "**FOV/cone**: not found. No dot product between a forward vector and the A->B vector in
any function read. A cone may exist in the `0x176xxxx` cluster (`CSFightPerception`, vtable `0x026F0AB0`)
or in the unread `CSLineOfSight` request evaluator. **Not refuted, simply not read.**"

**(b)** Five gate functions read (the filter chain, faction predicate, radial distance, entity-state bits,
capability bit), by decompile/disasm. The doc is explicit that the read set is five functions and that the
vtable families supplying the state (`CSDanger` 0xE0 bytes, `CSFightPerception` 0xA0 bytes) are "bodies
still unread".

**(c)** Yes - and this is the cleanest structural miss in the corpus. **Occlusion is the one item whose
method cannot see it.** The document itself describes a `CSLineOfSight` client-request **result map** being
fed at `0xF8`. An async line-of-sight query means the raycast executes in a *different* function from the
predicate that consumes its answer; a read of the predicate will never contain the raycast, nor a dot
product (the cone may be evaluated by the same LOS service, or by the physics query's shape). A negative
produced by reading consumers is therefore not a negative over the producers. Second miss channel: the
`0x176xxxx` cluster is named in the doc as unexamined, and `CSFightPerception` is exactly the class a
"fight perception" cone would live in.

**(d)** Two steps, static only: resolve `0x026F0AB0` (`CSFightPerception`) and `0x026DDD28` (`CSDanger`)
from `class-info-map.tsv`, walk every slot, `decompile` each, and grep the bodies for a `fmul`/`fcomp` pair
over two 3-vectors (dot product) and for any call that takes two entity/position pointers and returns a
bool. Settles cone + occlusion. The doc's own live step (breakpoint at `0x17255D0`, log `a3+0xC`'s resolved
entity against the puppet) settles a *different* question - the candidate list - and should not be used as
the cone test.

**(e) FRAGILE.**

---

### 3. `ai-alert-state.md` - "no alert field; no transition writer found"

**(a)** "There is **no proven single alert dword** on the guard." UNPROVEN: "**The transition writers were
not located.** No function reading `CSDanger`/`CSFightPerception` and writing an `AIComponent` field was
identified."

**(b)** Stated: "**Method:** class-id -> descriptor (`ops/tools/class_size.py`) -> class-info/vtable table
(`ops/evidence/class-info-map.tsv`) -> vtable literal -> ctor/dtor -> vtable slots read from the tree."
So: descriptor enumeration (the right shape), then **ctor reads**, then a tree-wide search for writes to the
two candidate dwords.

**(c)** Yes, three channels. (i) A tree grep for `*(this+0x18)=...` is defeated by any function that reaches
the same field through a **different base pointer expression** (component pointer held in a local, a
sub-object at `+0x1C`, an offset recomputed as `obj + 24`), which is exactly what this component does - the
doc records "sub-object delegation (fields `+0x1C`, `+0x24`)" and "reflection-bound property objects
(`+0xF0`, `+0xF4`, `+0xF8`)". (ii) The state may not be a scalar at all: shape (c) in the doc ("state-machine
object with invariants") is the one it says is "consistent with every body read" - and that object's methods
were never enumerated. (iii) "No function reading CSDanger/CSFightPerception and writing an AIComponent
field" is an absence over **two unread class bodies**; the doc admits `CSDanger`'s ctor was not located.

**(d)** The doc's own step 7 is already the cheapest and it is live, not static: read `+0x18`, `+0x34`,
`+0x54`, `+0xBC`, `+0xFC` and the pointers at `+0xF0..+0xF8` on a guard, force it to notice the player,
re-read. One breakpoint. A cheaper *static* first step exists too: the ctor never initialises `+0x34`
(compared to `1` at `0x5500F0`), which means something else writes it - `xrefs_to` the read site's
enclosing function and walk callers upward.

**(e) FRAGILE.**

---

### 4. `skeleton-map.md` - "no name/hash table in the runtime skeleton"

**(a)** "**Answer: indices are NOT stable across archetypes. No bone-name or hash table exists in the
runtime skeleton.**" Support: "**Nothing in the ctor builds a bone table** - no loop, no count, no allocation
sized by a bone number."

**(b)** `SkeletonComponent` ctor disassembly, `Anim::SkeletonComponentInitialize` body, a live hierarchy head
dump, and the 7-byte entry layout **inferred from the data**. No decompiled reader of the 7-byte entry was
found.

**(c)** Yes, and it is the `damage` pattern plus a scope gap. (i) **Both construction-relevant functions
failed to decompile**: "Hex-Rays failed at `sub_4498F0` (`error at 0x449945`) and `sub_45A830` (`error at
0x45a882`), so neither could be quoted as C." A ctor that cannot be decompiled past `0x449945` is a ctor
with an unread tail - the "no loop, no allocation" statement is made over the readable prefix. (ii) The
asset side is explicitly unexamined: "no skeleton asset was opened, so the asset-side name table is
**neither confirmed nor denied**". Bone names normally live in the *asset* (bind pose/skeleton resource) and
need not survive into a 7-byte runtime table - so "no name table in the runtime skeleton" may be true and
irrelevant to the question that matters. (iii) Four arrays at hierarchy `+0x50`, `+0x58`, `+0x68`, `+0x70`,
`+0x78` are "unidentified ... their contents were never dumped" - one of them is `{ptr,1065,1065}`.

**(d)** Two cheap static steps: re-attempt `decompile 0x4498F0` (and `define_func` the boundary if the error
persists) so the ctor's tail is readable, and `get_bytes` the unidentified arrays at `+0x50..+0x78` for one
233-bone rig - a 1065-entry array is not a bone table (233 bones) but its *contents* decide whether it is an
index/hash side table. Asset side: open one forge skeleton and check for a bone-name block; that is the only
route to "names exist but are dropped at bind", which is a different answer from "no names exist".

**(e) FRAGILE.** Note separately: the *cross-archetype instability* half of the claim is measured the wrong
way for the case the project needs ("within one archetype" - the `pose` lesson), but the project does not
depend on that half, since it already ships per-rig maps.

**RE-TESTED 2026-11-10 → the negative is REFUTED.** `ops/evidence/ac4-bone-name-map.md`. The claim survived
because it was checked against the **wrong structure with a blind channel**: the table is keyed by a 32-bit
`crc32(HumanIK name)` and lives in the **rig descriptor reached from the rig object at `+0x128`**, not in the
7-byte per-bone entry array and not as a string. A hash-keyed table is invisible to both a
`{parent, count-1, index, depth}` layout read and a printable-string sweep — the two methods (b) lists.

Found: sorted 8-byte entries `{u32 crc32(name), u8 bone index, 3 pad}` at `desc+0x28`, u16 count `desc+0x2E`,
`0xFF` = absent, resolved by `sub_44DB80` (lower_bound `sub_1C67DF0`, `(end-begin)>>3`, 54 xrefs). Engine call
sites pass hardcoded hashes (`0x530EC1CB` Spine in `sub_450560`, `0x2C52CBB0` Reference in `sub_4A3100`) —
positive evidence the map is *used*, not merely present. Probe counts with a positive control
(`crc32("Bone")` = 2507411529 = a registered class id): `Head` 53, `Reference` 40, `LeftHand` 36, `Hips` 23,
`RightHand` 23.

**What this costs the audit's own thesis:** the re-test queue was right, and the miss channel it named ("one of
those unidentified arrays decides it") was wrong in *location* but right in *kind*. The generalisable form:
when a negative is about a **named/identity-keyed** structure, a string sweep and a fixed-layout read are not
coverage — enumerate hash-keyed arrays and the object that owns them.

Consequence: `STATUS-TRUTH.md` §2 row 6 requalified; pose/animation parity moves from *impossible* to a
candidate feature.

---

### 5. `naval-insert-path.md` - "only one increment of `+0x3EE`; takes a pre-existing entity"

**(a)** "**Result: exactly ONE increment site exists in the image - `0x109B607`.** No `inc word ptr
[r+3EEh]`, no `add word ptr [r+3EEh], 1` (imm8 or imm16), no `66 01` with a positive count, anywhere."
Verdict section: "**ENTITY MUST COME FROM THE WORLD - class is NOT choosable at the insertion seam.**"

**(b)** Byte-pattern sweep. Quoted: "`find_bytes` for `66 FF 80..8F`, `66 41 FF ..` (not applicable -
32-bit), SIB forms `66 FF 84 24 / 8C 24`, `66 83 /0 /5`, `66 81 /0 /5`, `66 01`, `66 29`, `66 89`,
`66 C7` - each with **every** ModRM `0x80..0xBF` (mod=10, disp32). Readers: `0F B7` with every ModRM
`0x80..0xBF`." Body decoded from `get_bytes` because "IDA has **no function definitions in these
regions**".

**(c)** Yes - this is the strongest method in the corpus and it still has a named hole. (i) **The sweep is
defined over "a disp32 `0x3EE` on a struct base"** - i.e. the displacement must appear *in the store*. The
canonical x86 alternative is `lea eax, [ecx+3EEh]` followed by `inc word ptr [eax]` / `add word ptr [eax],1`
/ `66 FF 00`: the displacement `0x3EE` appears **once, in the lea**, and the sweep only lists `66 FF` with
ModRM `0x80..0xBF`. Any `lea`-materialised base evades the pattern set entirely. (ii) Two sites are admitted
unexamined: `0x134508A` ("not examined") and `0x16B4A01` ("constant store"), both writing the same offset.
(iii) The whole band is undefined code, so nothing here can be cross-checked by a decompiler - the doc says
so and prescribes its own fix ("A `define_func` pass over `0x109B500, 0x12350A0, 0x1236130, 0x107D1D0,
0x12353B0`"). (iv) The "class is not choosable" half rests on one body with a single stack argument, which is
a strong local observation - but the tail (`0x109B787`, the "already present" branch) is "not decoded", so the
argument set is proven only for the append path.

**(d)** Sweep v2, one script: `find_bytes` for `8D 8x EE 03 00 00` and `8D 9x EE 03 00 00` (lea r32,
[r32+3EEh]); for every hit, read the next 32 bytes and look for `FF 0x`/`FF 4x` (inc/dec), `83 0x 01`,
`83 4x 01`, `66 FF 0x` with ModRM mod=00/01 - i.e. displacement-free accesses through the materialised base.
Plus `define_func` on the two unexamined writers and on the insertion chain, then re-read
`0x134508A`/`0x16B4A01` to see whether they belong to a different container instance. Settles: whether
"exactly one increment" survives; if it does not, the "no class arg" conclusion needs a second look at
whichever new site is an insertion.

**(e) FRAGILE.**

---

### 6. `ship-type-object.md` - object identity of `v4` "unproven"

**(a)** "**Which class owns that packed `+0x9C` field is UNPROVEN** - it is *not* `GcLShip`'s encoding ...
so this is not yet a chain from any pointer the mod has." Plus UNPROVEN 1 (S's class name), 6 ("The
`0x26ABEAC` vtable's owning class name (no RTTI found from IDA for that block)").

**(b)** Pointer-chain derivation across four methods of one family (`*(x+0x0C)`), field-set/field-semantics
comparison, plus a **symbol dump lookup** (`RE-AC4/symbols/classes.jsonl`, `class-info-map.tsv`) to see
whether the vtable block is named.

**(c)** The claim is honest and self-limiting - this is a labelled UNKNOWN, not an overreach. But the nested
negatives are fragile: "no RTTI found from IDA for that block" is a statement about **one generated dump's
coverage**, and the same pattern as the `spawn` error - the class-info/vtable table is a *table to be
enumerated*, and "not in the table" was read as "no RTTI". Two of the document's own facts contradict the
absence reading: `0x121F3E0` **is** resolved as `GcLShip` slot 43 via `classes.jsonl`, and slot-arithmetic
already places the block (`0x26ABEAC - 0x26A34E8 = 0x7C4`) in a populated .rdata region.

**(d)** One static check: scan `.rdata` for a dword run whose slot 43 (offset `+0xAC`) equals `0x121F3E0`
and read its base VA - if the base is `0x26A34E8` (`GcLShip`), UNPROVEN 4 closes and `v4`'s identity
collapses to a known class; if not, read the class-info record for the true base from
`class-info-map.tsv`. Cost: a few hundred bytes of `find_bytes`/`get_bytes`, no probe.

**(e) UNKNOWN** (correctly labelled as such; re-test is cheap enough that leaving it open is a choice).

---

### 7. `ship-components-live.md` - `WatercraftAttributes` `0x80..0xC4`, handles `0x90..0xCC` never read

**(a)** The note never claims the bytes are empty; it lists what was captured (component **class ids** only)
and says next probe is to "Dump each ship component's **instance pointer + vtable**", then float-snapshot
`WatercraftAttributes` around one cannonball. Its enumerative negative: "**No component is named
`ShipHealth*`**".

**(b)** Live census: 23 distinct component class ids, "every one resolved with `tools/crc_names.py` against
the pinned image except one". That is the **descriptor-enumeration shape** - the method that fixed `spawn`.

**(c)** Moderate. (i) One id is unresolved: `3144731556`, "no string hashes to it", 600 occurrences,
described as "likely an engine-internal or template id". Resolution by **name hashing against the tree** has
a hole that descriptor **enumeration** does not: a class whose name string is absent from the tree (built at
runtime, or in a resource not walked) cannot be found by hashing. The doc's own candidate for it is "a class
whose name string is built at runtime". (ii) Byte-level: no field was ever sampled, so "hull HP is not a
component of its own" is true while `WatercraftAttributes` remains a black box - the two are not in tension,
but the negative has been used as if it closed the field question.

**(d)** Two cheap steps: (1) look up `3144731556` **by id** in the class registry/descriptor table
(`class-info-map.tsv` or a descriptor walk) rather than by hashing names - one lookup, and it is the exact
`spawn` fix; (2) the doc's own 2-minute probe: dump the 0xC4 bytes of `WatercraftAttributes` per ship before
and after damage, de-duplicate by class.

**(e) UNKNOWN** as stated (coverage gap, honestly declared). The *field-level* negative built on top of it is
FRAGILE for the reasons in #11.

---

### 8. `ship-spawn-path.md` - `sub_106AA30` "failed to decompile", never retried

**(a)** UNPROVEN 1: "The registration wrapper `sub_106AA30` **failed to decompile**
(`Decompilation failed at 0x106aa30 (address: 0x106aa41)`), so the call-site argument order that makes `a3`
the bag is read from the handler bodies only."

**(b)** One `decompile` call, failure recorded, body never re-attempted by another route.

**(c)** Yes - **this is `damage` again, verbatim.** `0x106AA30` sits inside the band the same corpus
describes as having no function definitions (`naval-insert-path.md`: `lookup_funcs` returns "Not a function"
across `0x105xxxx`-`0x134xxxx`). A decompile error at a defined-but-mistyped function is often fixed by
re-declaring the function (`define_func`, or adjusting the frame/`__userpurge` shape) - the failure message
names an *address inside* the function (`0x106aa41`), which is the signature of a stack-frame disagreement,
not of missing code. Worse, this one function gates a semantic claim: **which argument is the bag**. If the
wrapper shuffles differently than inferred, "the bag is an event payload" changes meaning.

**(d)** `define_func 0x106AA30` then `decompile 0x106AA30`; if it errors again, `disasm` the 40 bytes around
`0x106AA41` and read the stack adjustment by hand (it is a wrapper - tens of bytes, not thousands). Settles
the bag-ownership claim outright. Note also UNPROVEN 6 in the same file: "Only string reads were searched; a
numeric ship-type field on an entity that never becomes a string would not appear."

**(e) FRAGILE.**

---

### 9. `resolver-shortcircuit.md` - "only reachable via an unchecked allocator failure"

**(a)** "It needs an array entry with a null `+8` to fire, and the only writer that can produce one is the
null-object path of `sub_A20230` (`0xA20230`), reached only when its sole caller's wrapper allocation
returns 0." UNPROVEN 1: "Whether `sub_A085B0`/`sub_4061F0` (`0xA359E9`/`0xA359F2`) can return 0 in a live
process. The code at `0xA359FA` does not check; no live probe was run. **If they can never fail, the trigger
is unreachable.**"

**(b)** Live `ida.disasm` only - "Every instruction quoted below was read live in this session with
`ida.disasm` - **not** decompiled (`0xA1E8D0`, ... all report `<no function>` in this IDB; raw disassembly
was used)." Reachability then argued from xref completeness: one append site, one erase site.

**(c)** Yes, two channels. (i) **Reachability-by-absence-of-writers** is an xref argument, and the document
itself concedes the hole: "An indirect/vtable writer to `registry+0x10` cannot be excluded by xrefs alone;
the field also has one *data* xref at `0x1E323B2`, not inspected." A vtable slot or a computed index
produces an entry exactly as well as a direct call. (ii) The allocator question is answered by the
allocator's **contract**, not by the call site: a pool allocator that is `noreturn`-on-OOM and one that
returns 0 are indistinguishable at `0xA359FA`. Nothing was read of `sub_A085B0`'s failure path.

**(d)** Cheapest static: read the tail of `sub_A085B0` and `sub_4061F0` - does any path `xor eax,eax; ret`
or call a "out of memory" reporter? That is 2 `disasm` calls and settles nullability without a process.
Cheapest dynamic: a read-only breakpoint at `0xA359FA` logging `eax` for a session (the doc's own
"`[ShipSync] ghost entity gone`" log discriminator is the downstream test but it is a much weaker signal
than the allocator's return value).

**(e) FRAGILE.** This is a good document: it separates "structurally real" from "normally triggered" and
labels the hazard. The fragility is confined to the reachability half.

---

### 10. `entity-hide-seams.md` - "no render seam" (zero hits for SetEnabled/AddToScene/streamOut/dither)

**(a)** "**Result in one line: no usable hide seam was found.**" Verdict: "**No usable hide exists today.**
No supported, quotable call was found that makes one entity stop drawing". Honest counterweight in the same
section: "It is *not* proven that hiding is impossible."

**(b)** "Method: IDA `find_regex` string sweeps + `xrefs_to` + `get_bytes` on the registration sites" - with
the table of nine patterns and their zero counts.

**(c)** Yes - **string search is the weakest possible method for this question**, and the document says so
itself: "That does not prove entities cannot be hidden - the engine can do it internally with an offset
write and no string at all". The query "is there an API named SetEnabled" is answered correctly by the sweep;
the question "does the render traversal consult a per-entity flag" cannot be answered by it at all. Second
channel, and it is the `damage` pattern: the one live lead - the `Graphic::UpdateEntitiesCullingFlags` family
at `0x1E514FC`-`0x1E51C94` - was never read because the enclosing function was not defined: "`analyze_function
@0x58572E` -> `\"No function at 0x58572e\"`". The doc's own next step is a probe on those registration
targets; the cheaper step is `define_func` on the constructor that contains `0x585716/0x58572E/0x5857F4/0x585800`.

**(d)** `define_func` at the region start (`xrefs_to 0x1E51518` gives the push sites; walk back to a prologue
or force `define_func 0x585600`-ish), then `decompile`; the goal is one offset - the field the
`+0x354`-builder node writes per entity. One decompile of a known-size constructor, no game launch.

**(e) FRAGILE.**

---

### 11. `ghost-identity-by-proxy.md` - "no better fingerprint than maxHP"; attributes/physics "undecoded"

**(a)** "F2 (the fingerprint is a bucket)"; UNPROVEN 8: "**`WatercraftAttributes` (`0xC4`) and
`ShipPhysicComponent` (`0x8C0`) field semantics** - no field-level decoding exists; `ShipPhysicComponent` is
89 % unobserved." Also UNPROVEN 4: "That `12000` uniquely identifies the Jackdaw/frigate class - it
demonstrably covers at least one AI ship and the player ship."

**(b)** Three-part: `xrefs_to` on the max-hull setter/getter with vtable-slot arithmetic (a genuine
completeness argument for *direct* calls), plus a **6-instance live sample** ("Six instances grouped exactly
by class value: two at 350, two at 12000, two at 52000"), plus a duplicate-field-copy diff (the `+0xB4`/`+0xD0`
absence from the copy list is a solid local fact).

**(c)** Yes - and it is the `pose` pattern in a different costume: **the negative was measured on the wrong
axis.** "No better fingerprint than maxHP" is a claim about *discriminative power*, which needs
**within-class variance** (two ships of the same class differing somewhere) - that is exactly the dimension
never sampled. The corpus is 3 classes / 6 instances, so a field that varies by cargo, crew, upgrade state
or damage history inside a class is invisible by construction. The 89 %-unobserved admission is the same
fact stated numerically: you cannot rank fingerprints over objects you have not read. Also note the doc's own
caveat that the *duplicate* does not copy `+0xB4`, so the ghost's max is set by an "**UNPROVEN**" init path -
meaning even the one fingerprint in use has an unread producer.

**(d)** Live, ~2 minutes, no new RE: take the 8-ship list **at a moment when two ships share a class**, dump
the full 0xC4 bytes of `WatercraftAttributes` plus the candidate `ShipPhysicComponent` block for each, and
diff **within class**. Any offset with two distinct values inside one class is a better fingerprint than
maxHP by definition. This is the doc's own "Next probe" in `ship-components-live.md`, aimed at a different
target than it was written for.

**(e) FRAGILE.**

---

### 12. `boarding-trigger.md` - "no hull/distance compare anywhere"

**(a)** "No literal containing `BoardingDistance`, `BoardingHealth`, `BoardingRange`, `Grapple` or any
threshold-style property name exists anywhere in the tree." And: "The exact polled predicate ... is **not
proven**"; "`sub_1235600` is a reporter, and its caller could not be located because the index is
incomplete".

**(b)** String census over the decomp tree ("`gamedb strings` / raw SQL over `.gamedb/index.sqlite`"),
explicitly **without IDA**: "IDA MCP was **not** used; no IDB was opened, so nothing needs closing."

**(c)** Yes - **tooling failure recorded as absence**, the most dangerous variant. The doc documents the
breakage precisely: "`functions.file_id` is **NULL for all rows** and `edges.src_id`/`dst_id` are **NULL**,
so `gamedb graph` and callers-by-join return empty for every symbol (verified against `functions` sample rows
and `pragma table_info(edges)`). No `rg.exe` on PATH either." A caller query that returns empty for **every
symbol in the binary** carries zero information about `0x1235600`. Separately, the string-census negative is
a negative over *property names*, and Anvil property names are frequently bound by id/CRC, not literal (the
doc says so: "The Anvil class property names are therefore not present as strings"); and `0x1235600` sits in
the `0x12xxxxx` band, next to `0x12353B0` which `naval-insert-path.md` records as `"Not a function"` in the
IDB - so even a working tree-graph would have had a hole exactly there.

**(d)** One call: `xrefs_to 0x1235600` in IDA (plus `xrefs_to 0x107EC20`). This is what the doc's own closing
section asks for; it was never run. A second cheap step: `define_func 0x1235600` if the caller's body is
wanted, since the band is undefined. Settles whether a caller exists at all - currently unknown by
construction, not by evidence.

**(e) FRAGILE.** This one is the highest-value re-test in the whole list and it costs one tool call.

---

## 2. Cross-cutting check A - address-band coverage

The dispatch's second band (`0x12xxxxx`) is a subset of the first (`0x105xxxx`-`0x134xxxx`). Below I also
flag `0x101xxxx`-`0x103xxxx`, where `perception-predicate.md` reports the same phenomenon - the stated band
is not the full extent of it. `naval-insert-path.md` states the condition directly: "the whole
`0x105xxxx`-`0x134xxxx` band (naval manager methods, remover, add, callers) has **no function definitions**:
`decompile` fails, `lookup_funcs` returns \"Not a function\". All statements above rest on raw-byte decoding,
not Hex-Rays output."

| # | addresses the claim rests on | in band? | consequence |
|---|---|---|---|
| 5 | `0x109B500`, `0x109B607`, `0x107D1D0`, `0x12350A0`, `0x1236130`, `0x12353B0`, `0x1348325`, `0x134508A` | **yes** (both bands) | the negative is a negative **over undefined code**. Raw decode is the only evidence available; no decompiler cross-check is possible until `define_func`. |
| 6 | `0x12D16F0`, `0x12FD2E0`, `0x12FEB00`, `0x1302B30`, `0x1307F00` | **yes** (`0x12xxxxx`) | bodies came from the pre-decompiled **tree**, not live decompile - so they exist, but "S's class name not in `classes.jsonl`" is a claim about the *same* band's symbol coverage. |
| 7 | `0x1229DD0` (the only known `ShipPhysicComponent` consumer) | **yes** | the "only id with a known runtime consumer" statement is derived from a band with no defs. |
| 8 | `0x106AA30` | **yes** (`0x105xxxx`) | the decompile failure is *expected* in this band; the failure was recorded as a wall and never retried. Prime `damage`. |
| 11 | `0x121F2F0`, `0x120FD80` | **yes** (`0x12xxxxx`) | xref-only reasoning for the max-hull writer sits in undefined code. |
| 12 | `0x1235600` | **yes** (`0x12xxxxx`, next to the explicitly "Not a function" `0x12353B0`) | the missing caller is exactly where the IDB has no functions **and** the graph index was broken. Two independent reasons for an empty result. |
| 2 | `0x103D5A0`, `0x10380D0`, `0x10251F0`, `0x101CE90` | **just below** band start | same phenomenon, one hex digit out: "no function defined ... Those quotes come from `disasm` or the tree". |
| 1 | `0x14D8EA0`, `0x14DB5A0`, `0x139FBD0` | no | outside the band; the gap here is a *choice* ("the producer ... was not decompiled"), not an IDB limitation. |
| 3 | `0x49CF90`, `0x55DC60`, `0x5500F0` | no | outside; bodies are real decompiles, so band coverage does not explain this negative - the read-set scope does. |
| 4 | `0x4498F0`, `0x45A830` | no | outside; different channel - **Hex-Rays error at a defined function**, not a missing definition. Worth listing separately in any future audit: three distinct "no code" causes exist (no def, decompiler error, no tree file). |
| 9 | `0xA1E8D0`, `0xA20230`, `0xA359FA` | no (third band, `0xAxxxxx`) | all report `<no function>` per the doc - the phenomenon is image-wide, not band-specific. |
| 10 | `0x585716`, `0x58572E`, `0x586C38` | no (third band, `0x5xxxxx`) | `"No function at 0x58572e"` - same phenomenon again, in the constructor that holds the only hide lead. |

**Reading:** six of twelve claims (5, 6, 7, 8, 11, 12) rest wholly or partly on code in the undefined band,
and claim 2 on its immediate neighbour. For those, "not found" is not a statement about the binary - it is a
statement about the IDB's function list. The `damage` lesson applies unchanged.

---

## 3. Cross-cutting check B - named-function base rate

**6,109 of 133,761 functions are named (4.6 %).** The consequences differ by method, and the distinction
matters more than the number:

- **`xrefs_to` is not limited by the base rate.** IDA's xref database is byte-driven; references *from* and
  *to* undefined code are recorded. Two of the audited files prove it on themselves:
  `naval-insert-path.md` gets a code xref **into** `0x109B500` ("Reached from a single code xref:
  `xrefs_to(0x109B500) -> { addr: 0x12350C2, type: code }`") although that address is not a function; and
  `entity-hide-seams.md` records xrefs from `0x58572E` while reporting `"No function at 0x58572e"`. So a
  negative from a *failed* xref query means something is wrong with the query, not with the naming.
- **Name filters and the decomp tree *are* limited.** `ship-spawn-path.md`'s reproduction section includes
  `func_query filter="*Ship*"  # 0 results - no named ship factory` - that is a negative over 4.6 % of the
  image and should not appear in a reproduction recipe without that caveat. The decomp tree
  (`128,340` `.c` files against `133,761` functions) is a tree of Hex-Rays *successes* only: any grep over it
  (claim 3's writer search, claim 4's "no decompiled reader of the 7-byte entry", claim 12's string census)
  is silent about functions the decompiler failed on or never saw.
- **"No caller" is weaker than it reads.** A claim of the form "nothing calls X" has three separate holes:
  127k unnamed functions mean a *name*-based caller hunt finds nothing by construction; a caller inside the
  undefined band is only reachable by `xrefs_to`; and an indirect call (vtable slot - the dominant idiom in
  this engine, per `class-info-map.tsv`) leaves **no code xref at all**. `ghost-identity-by-proxy.md`
  demonstrates the right handling of the third case: it resolves `vtable[3]` by reading the slot dword
  (`0x1E4A134: 00503600`) instead of looking for a call.

Claims resting on an absence-of-xref or absence-of-name result: **1, 3, 8, 9, 10, 12** (and the
`func_query "*Ship*"` line inside 8). Of these, 9 and 10 state the indirect-writer caveat themselves; 12's
absence has no information content at all (the index returned empty for every symbol).

---

## 4. Where the method did fit, and why it still fell short

Two methods in this corpus are the *right shape* and should be the template for the rest:

- **`naval-insert-path.md`** enumerated **all writers of a field** by encoding family rather than searching
  for a name - the same move as enumerating descriptors instead of searching for a pointer. It fails only at
  the edges of its own pattern set (`lea`-based bases) and at the two sites it explicitly parked.
- **`ship-components-live.md`** enumerated the **actual component set** of real ships and resolved every id
  by CRC against a pinned image - the method that fixed `spawn`. It fails only on the single id whose *name*
  is not in the tree, which is a name-hashing artefact, not an enumeration failure.

Everything else in the table either (i) searched for a name where the thing has no name, (ii) read consumers
where the mechanism lives in a producer or a service, (iii) measured a variance/coverage property on the
wrong axis, or (iv) recorded a tool failure as a fact about the binary.

---

## 5. Ranked re-test queue (cheapest high-value first)

Ranked by (information gained) / (cost). "Cost" is tool calls or game minutes, not effort.

| # | re-test | closes | exact command / IDA call | cost |
|---|---|---|---|---|
| 1 | Boarding caller | **12** (and reopens "no hull/distance compare") | `xrefs_to 0x1235600`; then `xrefs_to 0x107EC20`. If empty, `define_func 0x1235600` first - the address is in an undefined band | **1-2 calls** |
| 2 | Registration wrapper | **8** (bag ownership, arg order) | `define_func 0x106AA30` then `decompile 0x106AA30`; on re-error `disasm 0x106AA20`-`0x106AA60` and read the frame by hand | 2 calls |
| 3 | `+0x3EE` sweep v2 | **5** ("exactly one increment") | `find_bytes` for `8D 8x EE 03 00 00` / `8D 9x EE 03 00 00`; in each 32-byte window scan `FF 0x`/`FF 4x`, `83 0x 01`, `83 4x 01`, `66 FF 0x` with ModRM mod<=01. Then `define_func` + `decompile` `0x134508A`, `0x16B4A01` | 1 script + 4 calls |
| 4 | Unresolved component id | **7** (the 600-occurrence hole) | look up `3144731556` **by id** in the class registry / `class-info-map.tsv` descriptor walk - do **not** re-hash names | 1 script |
| 5 | Hide-seam implementation | **10** (the only real lead) | `define_func` the constructor containing `0x585716`/`0x58572E`/`0x5857F4`/`0x585800`, `decompile`, then read the `+0x354` node's per-entity write | 2-3 calls |
| 6 | Perception producers | **2** (cone + occlusion) | resolve `0x026F0AB0` (`CSFightPerception`) and `0x026DDD28` (`CSDanger`) from `class-info-map.tsv`, `decompile` every slot, grep bodies for a 3-vector dot product and for a 2-position -> bool call | 1 script, ~20 decompiles |
| 7 | Skeleton ctor tail + side tables | **4** | `decompile 0x4498F0` (retry; `define_func` if the error persists), `decompile 0x45A830`, `get_bytes` hierarchy `+0x50/+0x58/+0x68/+0x70/+0x78` for a 233-bone rig | 3-4 calls |
| 8 | `v4`'s owning class | **6** (UNPROVEN 4/6) | `find_bytes` over `.rdata` for a 0x2B0-byte block whose dword at `+0xAC` == `0x121F3E0`; read its base; else read `class-info-map.tsv` at `0x26ABE80` | 1-2 calls |
| 9 | Guard state words | **3** | live: break, read `+0x18/+0x34/+0x54/+0xBC/+0xFC` and `+0xF0..+0xF8`, force notice, re-read | 1 breakpoint, ~2 min |
| 10 | Within-class fingerprint | **11** | live at sea: for two same-class ships, dump `WatercraftAttributes` `0xC4` bytes + `ShipPhysicComponent` block, diff **within** class | ~2 min |
| 11 | Marker system enumeration | **1** | `find_regex (?i)marker\|waypoint\|poi\|objective\|beacon` over the string cache, then `xrefs_to` each class-info for a 3-float vs 2-float consumer; finish with `xrefs_to 0x26E1978` (`MapIcon_Custom`) | 1 script, ~6 calls |
| 12 | Allocator nullability | **9** | `disasm` the tail of `sub_A085B0` / `sub_4061F0` looking for a zero-return or an OOM reporter; cheapest dynamic alternative is a read-only breakpoint at `0xA359FA` logging `eax` | 2 calls or 1 breakpoint |

**If only three are run:** #1, #2, #3. They are 5-6 tool calls in total, each closes a claim that currently
gates a route decision (boarding trigger, ship spawn/bag ownership, naval insertion), and all three sit in or
beside the band where a negative currently means "no function definition" rather than "no code".

---

## 6. What this audit does *not* say

- It does not say any claim in the twelve files is false. Every verdict above is about the **method's
  reach**, not the truth of the result.
- It does not say the negatives are worthless. Several are models of care (`resolver-shortcircuit.md`
  separates "structurally real" from "normally triggered"; `entity-hide-seams.md` states outright that
  hiding is *not* proven impossible). The problem is that the caveats live in UNPROVEN sections while the
  headline sentence is what later documents cite.
- One housekeeping item worth fixing in the source files rather than here: any headline negative whose
  supporting addresses sit in `0x105xxxx`-`0x134xxxx` should carry "(no function definitions there - raw
  bytes only)" inline, not in a trailing section.

---

`solid=0 fragile=10 unknown=2`
