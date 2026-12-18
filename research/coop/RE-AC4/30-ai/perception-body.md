# perception-body.md — what is actually at `0x01712270`, and where the perception tick really is

**Status:** the "missing link" is not a missing function. `0x01712270` is a **2-instruction virtual
forwarding thunk with no body of its own**. There is no loop and no filter inside it, so the
perception filters cannot be enumerated from it. Everything below separates *proven* (quoted from
IDA in this session) from *unproven*.

IDB: `AC4BFSP.exe.i64`, session `390094ed`, image base `0x400000` (all addresses are VAs, the
units already established in `10-core/address-unit-audit.md`).

---

## 0. Headline corrections to the corpus

| Prior claim | What the bytes say |
|---|---|
| "perception update body is a raw code label `LAB_0172270`" | `0x172270` contains **48 bytes of `0x00`** — it is not code and not in any segment. The address in the note is off by one nibble: the real item is **`0x1712270`** (`8B 01 FF 60 08`). |
| "it has no decompiled body" | Correct, and it never will: it is `mov eax,[ecx]; jmp dword ptr [eax+8]`. A 5-byte tail-jump through the receiver's vtable. |
| "it is stored at `[ecx+0x16c]` by registrar `0x006626C0`" | No store to `+0x16C` exists. `search_text("16Ch")` over `sub_6626C0` returns **0 hits**, and the complete xref list for `0x1712270` is 6 data sites, none of them `+0x16C`. The install inside `sub_6626C0` is at **`[esi+0x5B0]`**, address `0x662BB5`. |
| `0x006626C0` == `Ai::UpdatePerceptionManager` (`00-targets/ai-targeting.md` candidate #1) | Those are **profiler scope strings** created inside the function, not its identity. `sub_6626C0` is a one-time **step-graph registration / setup** routine (it installs 1.7 KB of step records) — not the per-frame tick. |

---

## 1. The function at `0x1712270` — real extent, callers

### 1.1 Extent

```
0x1712270  mov     eax, [ecx]          ; receiver -> vtable
0x1712272  jmp     dword ptr [eax+8]   ; tail-call vtable slot index 2
```

- IDB function record: `sub_1712270`, size **`0x5`**, 2 instructions, `int __thiscall(void *this)`.
- `ret` count: **0** (tail jump). No stack frame, no locals, no arguments beyond `ecx`.
- Instruction bytes: `8B 01 FF 60 08`, padded with `CC`.
- `lookup_funcs(0x01712270)` → `sub_1712270`; there was **no need to call `define_func`** — IDA
  already had it as a 5-byte function. It is *not* buried inside a larger function.
- `lookup_funcs(0x172270)` → `"Not a function"`; `get_bytes(0x172270, 48)` → all zeros.

### 1.2 What it does each frame

**Nothing per-frame.** It reads exactly one thing (`[ecx]`, the receiver's vtable pointer) and
writes nothing. There is:

- no field read except the vtable pointer,
- no field written at all,
- no loop, no candidate list, no stride, no count field,
- no filter of any kind (no distance, no dot-product, no raycast, no faction byte, no LOD test,
  no handle-validity test),
- no callees (`jmp`, not `call`).

Any table claiming "filters inside the perception body" for this address would be fabrication. The
honest table is the one in §4, which enumerates the filters found in the *adjacent proven* chain.

### 1.3 Callers — it is installed as a callback in six places

`xrefs_to(0x1712270)` → 6 data xrefs, all of them *stores of the function pointer into a field*:

| Install site | Owner function | Instruction (verbatim) | Destination |
|---|---|---|---|
| `0x662BB5` | `sub_6626C0` (`0x6E1`) | `mov dword ptr [esi+5B0h], offset sub_1712270` | AI step-graph record, field `+0x5B0` |
| `0x663C51` | `sub_663590` (`0xBEE`) | `mov dword ptr [esi+1B4h], offset sub_1712270` | AI step-graph record, field `+0x1B4` |
| `0x1394FC0` | `sub_1394FA0` (`0x30`) | `*(_DWORD *)(*(this + 7) + 184) = sub_1712270;` | host object `+0x1C` → sub-object `+0xB8` |
| `0x15E322A` | `sub_15E31E0` (`0x66`) | (6th of 6; same shape) | not decoded |
| `0x1725490` | `sub_1725460` (`0x3B`) | (self-install) | not decoded |
| `0x18F5F12` | `sub_18F5ED0` (`0x51`) | (same shape) | not decoded |

Six independent installs of the same 5-byte trampoline is the signature of a **generic
`{fn, adapter}` delegate slot**, not of a single named subsystem. Every consumer that wants "call
virtual slot 2 of this object" reuses it.

---

## 2. Where the store that matters actually happens (`sub_6626C0`)

The excerpt that generated the "perception" attribution — the perception scope names sit *directly
above* the thunk install:

```
0x662B54  mov     ecx, dword_2AC1E88      ; AI-world singleton
0x662B5A  mov     edx, [ecx]              ; vtable
0x662B5C  mov     edx, [edx+8Ch]          ; virtual slot 0x8C (index 35)
0x662B62  lea     eax, [ebp+var_14]
0x662B65  push    eax                    ; out: 16 bytes
0x662B66  call    edx
0x662B68  movq    xmm0, qword ptr [eax]
0x662B6C  movq    qword ptr [esi+3F4h], xmm0     ; out[0..7]  -> step record +0x3F4
0x662B74  movq    xmm0, qword ptr [eax+8]
0x662B79  push    offset aAiUpdatepercep   ; "Ai::UpdatePerceptionManager"
0x662B7E  lea     ecx, [esi+334h]
0x662B84  movq    qword ptr [esi+3FCh], xmm0     ; out[8..15] -> step record +0x3FC
0x662B8C  call    sub_A0E6D0               ; (scope/timer op, name pushed above)
0x662B91  push    offset aPerceptionmana   ; "PerceptionManager"
0x662B96  lea     ecx, [esi+334h]
0x662B9C  call    sub_A10250               ; name the timer object at [esi+0x334]
0x662BA1  push    0
0x662BA3  lea     ecx, [esi+334h]
0x662BA9  call    sub_A0E6C0
0x662BAE  push    offset aAiAiglobalupda_0 ; "Ai::AIGlobalUpdateStep2"
0x662BB3  mov     ecx, ebx
0x662BB5  mov     dword ptr [esi+5B0h], offset sub_1712270      <-- the thunk
0x662BBF  call    sub_A0E6D0
```

Three consequences, all proven:

1. **The perception step's function pointer is not a static immediate.** It is *returned at
   runtime* by `[[dword_2AC1E88]+0x8C](&out16)`, and only the 16-byte result is stored (a
   `{fn, adapter}` pair — the same shape `sub_663590` writes for every other step, e.g.
   `*(_QWORD *)(a1 + 160) = sub_6632C0` / `*(_QWORD *)(a1 + 168) = sub_11A3180` at `0x663723`).
   **This is the mechanical reason the corpus could not find a perception body by string search**:
   the body is chosen by a virtual call on a global singleton, so there is no static edge to follow
   and no single body to name.
2. The strings `"Ai::UpdatePerceptionManager"` / `"PerceptionManager"` are attached to a
   **profiler scope and a timer object at `[esi+0x334]`** (`sub_A10250` names it, `sub_A0E6C0`
   starts it). They are instrumentation labels, not function identities. *(Inference, high
   confidence, not proven: the `sub_A0E6D0` / `sub_A10250` / `sub_A0E6C0` triple is the
   end/name/begin profiler sequence — it repeats verbatim for `"PathManager"`,
   `"AIEngineGlobalUpdateStep2"`, `"SpawningManagerUpdate"`, `"NavigationSteeringUpdate"`,
   `"CoordinatorUpdate"`.)*
3. `sub_6626C0` is therefore a **setup/registration function**, run once, that builds the AI step
   graph. It writes the class vtable `off_1E5C92C` at `[a1]` (a constructor-shaped prologue) and
   then fills hundreds of step-record fields. It is not a per-frame loop over entities.

### 2.1 The receiver class, for completeness

`off_1E5C92C` (`0x1E5C92C`) dwords, in order:

```
slot  0 = 0x662DB0     slot  7 = 0x662EA0
slot  1 = 0x662E00     slot  8 = 0x664180
slot  2 = 0x662DC0     slot  9 = 0x663590   <- the registration function itself
slot  3 = 0x49A080     slot 10 = 0x6632D0
slot  4 = 0x662DD0     slot 11 = 0x6632E0
slot  5 = 0x662DE0     slot 12 = 0x6632F0
slot  6 = 0x662DF0     slot 13 = 0x663300
```

`0x662DC0` (slot 2, the thunk's destination for *this* class):

```c
int __thiscall sub_662DC0(char *this) { return sub_E05060(this + 204); }
```

`0x662DB0` (slot 0) is the same shape: `add ecx, 4; jmp sub_E05060`. This is a **containment
composite**: the class's virtual methods forward to sub-objects at fixed offsets (`+4`, `+0xCC`)
of one implementation object `sub_E05060`. The thunk chain for an AI-manager receiver is therefore

```
sub_1712270 -> off_1E5C92C[2] = 0x662DC0 -> sub_E05060(this+0xCC)
```

and for any *other* class the receiver supplies a different slot 2. **The "perception body" is a
virtual method, so it has as many bodies as there are implementing classes.** Marking that as
settled is the single most useful result of this pass.

---

## 3. Following a candidate through to a target write — **UNRESOLVED**

The requested artefact — the store `[ai + X] = targetEntity` and its first reader — **cannot be
produced from `0x1712270`**, because no candidate list, no iteration and no store exist there.
Nothing in this session observed an AI target field being written. This section is deliberately
empty rather than filled with a guess.

Concrete recipe to get it (each step is a single IDA query):

1. `get_global_value("dword_2AC1E88")` → the AI-world singleton instance pointer.
2. `get_bytes(instance, 4)` → its vtable; read dword at `vtable+0x8C` → the virtual that *returns*
   the perception step descriptor. Decompile it; its `return {fn, adapter}` is the real entry.
   If that virtual is itself a forwarder, repeat once — this codebase nests them (§2.1).
3. Decompile the returned `fn`. That is the first function where a candidate list can legitimately
   be expected.
4. Only then look for `mov [reg+off], <entity handle>` inside it, and `xrefs_to_field` on the
   destination offset to name the first consumer.

Until step 4 succeeds, any `filter -> address` row for the perception body is unproven.

---

## 4. Filter table (only what is actually proven)

Two gates were proven, both in the *adjacent* chain `sub_153D710` reached from the entity, not in
`0x1712270`:

Addresses below are the ones the decompiler emits as comments (proven); where a test has no such
comment the cell says so rather than inventing an address.

| Filter | Address | Field | What it requires | Can a puppet satisfy it? |
|---|---|---|---|---|
| Handle-validity (weak-handle mask) | inside `sub_153D710`, no comment address emitted | owner `+0x14` (pointer) + `+0x18` (mask, **bit 31 = valid**) → then `+0x5C` on the pointee | the mask word must have bit 31 set *and* the masked pointer must be non-null, or the whole predicate short-circuits to `v3 = 0` (the `v3 = 0` arm is at `0x153D73E`) | **Yes if** a handle is registered (see §5 risk 1) |
| Per-kind threshold select | inside `sub_153D710`, no comment address emitted | target `+0x9C & 7 == 1` → table `+0x3AC`, else table `+0x3B0`; table reached as `[target+0x5C] + 0x8DC` | a 3-bit kind tag on the handle target | **Soft reject only** — wrong tag selects the other threshold, it does not exclude |
| Threshold compare | `0x153D768` (`return false` at `0x153D717`) | owner `+0x98` (unsigned int) `< v3` → `return false` | `+0x98 >= threshold` | **Yes if** `+0x98` is initialised (see §5 risk 2) |
| Early-out flag | `0x153D76D` (`result = true`) | `*(this + 95)` = `+0x17C` nonzero skips the whole test and returns `true` | — | **Yes, trivially** — whatever sets `+0x17C` acts as an override |
| Distance / angle / line-of-sight / faction / LOD / "is spawned" / "is alive" | — | — | — | **NOT OBSERVED anywhere in this chain.** No dot-product, no `sqrt`, no `dpps`, no `call` to a raycast in `sub_153D710` or in `0x1712270`. Stated as absent from the examined code, not as absent from the game. |

Decompiled body of `sub_153D710` (verbatim, comments added on the offsets):

```c
BOOL __thiscall sub_153D710(_DWORD *this)
{
  result = true;
  if ( !*(this + 95) )                                  // +0x17C : "skip test" flag
  {
    if ( ((*(int *)(*(this + 5) + 8) >> 31) & *(_DWORD *)*(this + 5)) != 0   // handle pair
                                                                             //  +0x14 ptr, +0x18 mask
      && ((v1 = *(_DWORD *)((masked_ptr + 0x5C)) == 0 ? (v2 = 0) : (v2 = *(_DWORD *)(v1 + 2268))),  // +0x8DC table
          v2) )
    {
      v3 = (*(_DWORD *)(masked_ptr + 0x9C) & 7) == 1     // +0x9C low 3 bits = kind tag
         ? *(_DWORD *)(v2 + 940)                         // table +0x3AC
         : *(_DWORD *)(v2 + 944);                        // table +0x3B0
    }
    else v3 = 0;
    if ( *(this + 38) < v3 ) return false;               // +0x98 vs threshold, unsigned
  }
  return result;
}
```

Note the compare is an **integer** compare (`jb`), not a float compare: whatever `+0x3AC/+0x3B0`
and `+0x98` are, they are integers (ticks, counts, indices or raw distances), which excludes most
"score"/"angle" readings.

---

## 5. Can a spawned puppet be perceived — ranked risks

The question was posed as "which of the filters above would reject the puppet". The honest answer
has two layers.

**Layer 1 — what is proven.** The perception entry point is a virtual forwarder; it inspects
nothing but the vtable pointer. There is **no player-identity test at this layer**: nothing checks
"is the local player", no `pad id`, no `entity index == local`, in either `0x1712270` or the
`sub_153D710` chain. So the earlier hope in `00-targets/ai-targeting.md` ("targets are entities,
not player indexes") is consistent with the code examined here — but it is **not** evidence that a
puppet passes, because the deciding logic lives inside the class-specific body that remains
unidentified.

**Layer 2 — ranked candidates, each with the evidence that would settle it.** All of the following
are **hypotheses**, ordered by how structurally likely they are:

| # | Risk | Why it is likely for a non-streamed puppet | Evidence that would confirm |
|---|---|---|---|
| 1 | **Handle pair `+0x14`/`+0x18` not valid** (bit 31 of `+0x18` clear, or `+0x14` null) | the validity bit is set by whatever *owns* the entity handle; a clone/duplicate created outside the spawn path is exactly the case where the owner/mask is never wired | break at `0x153D710`, read `[ecx+0x14]` and `[ecx+0x18]` for (a) a real guard, (b) the puppet. Also `xrefs_to_field` on `+0x18` to find the validity writer. |
| 2 | **`+0x98` counter left at 0 while the table threshold is > 0** → `+0x98 < v3` → `false` | `+0x98` is only meaningful if it is advanced every frame by whatever ticks the entity; a puppet with a live AI but no normal streaming path may never be ticked by that scheduler | watch `[owner+0x98]` across 60 frames on a real Human vs the puppet; a constant 0 on the puppet confirms |
| 3 | **`+0x9C & 7` kind tag wrong** | clone paths frequently copy the raw struct but not the 3-bit discriminator written by the Human factory | read `[target+0x9C] & 7` on a real guard target and on the puppet; a mismatch selects the other threshold (soft fail) |
| 4 | **Absent from the manager-side candidate container** that the real body iterates | the body is unknown; if perception walks a registry (spatial partition / Human manager list) rather than the world, an unregistered puppet is invisible no matter how valid its fields are | the §3 recipe: find the loop, identify the container at `[mgr+X]`, then check whether the puppet's insertion path is the streaming path |

**Verdict.** *As the code stands, a puppet is neither proven perceivable nor proven invisible.*
What is proven is that the previously cited link carries **zero filters** — so the corpus's reason
for believing the perception body had been located does not hold, and the question must be
re-opened against the real entry point (`[[dword_2AC1E88]+0x8C]`, §2). Risks 1 and 2 are the two
that a "valid Human with live AI but no streaming" case would hit first, and both are cheap to
settle with a single breakpoint at `0x153D710` plus a memory read of four offsets.

---

## 6. `+0x3AC` / `+0x3B0` / `+0x98` at `0x153D710` — resolved structurally

**These are not AI attributes.** They are two entries in a **shared per-kind config table**:

- Table base: the table pointer is `[[[owner+0x14] & mask] + 0x5C] + 0x8DC` (i.e.
  `*(v1 + 2268)`), reached through the *handle target*, not through the AI you are testing.
- `+0x3AC` (`940`) and `+0x3B0` (`944`) are adjacent dwords in that table. They are selected by
  `(*(target + 0x9C) & 7) == 1` — a 3-bit **kind tag on the handle target**.
- `+0x98` (`38*4`) is the *caller's own* unsigned dword, compared against the selected entry with
  an integer compare.

So the earlier "rank? tier? team? combat score?" hypothesis is answered **no** for all four, in the
sense that the pair is not a per-AI rating of the candidate at all: it is a **per-kind integer
threshold living in a shared table, double-slotted (kind==1 vs everything else)**. The most
plausible reading is a distance/LOD or awareness limit expressed in integer units; the structure
also fits a count limit.

**What it would take to name them properly (not done here):** find the initialiser of the object
reached by `[entity+0x5C]` and locate the stores to `+0x3AC`/`+0x3B0` — the *constants* written
there will identify the quantity (round numbers of metres → distance; small integers → counts), and
the enum behind the `& 7` tag at `+0x9C` will identify the kind axis. Confirming callers also
helps: `sub_153D710` is called from

```
0x15C66E0  sub_15C66C0  (0x38)   <- guarded wrapper, see below
0x15FD2A1  sub_15FD280  (0xA4)
0x1626D79  sub_1626AB0  (0x552)
```

and the wrapper is a clean three-condition guard, which is what a "may this thing be considered"
accessor looks like:

```c
BOOL __stdcall sub_15C66C0(int a1)
{
  if (a1 && (v1 = *(_DWORD *)(a1 + 232)) != 0            // entity +0xE8
        && (v2 = *(_DWORD **)(v1 + 152)) != 0)           // component +0x98
    return sub_153D710(v2);
  return false;
}
```

i.e. entity → `+0xE8` → `+0x98` → `sub_153D710`. A puppet whose `+0xE8` or the inner `+0x98` link
is null fails **here**, before any of the four risks in §5 is even reached — that is a cheap first
thing to check in game (`*(puppet+0xE8)`, then `*(that+0x98)`).

---

## 7. Confidence ledger

| Statement | Confidence | Basis |
|---|---|---|
| `0x1712270` is a 2-instruction virtual forwarder, no body | **high** | disasm + bytes + IDB size `0x5` |
| `0x172270` is not code (48 zero bytes) | **high** | `get_bytes` |
| The `[ecx+0x16C]` store does not exist | **high** | 6/6 xrefs enumerated; `"16Ch"` search in `sub_6626C0` = 0 hits |
| `sub_6626C0` is setup, not the tick | **high** | straight-line 1.7 KB of field stores + vtable write + step-record pairs |
| the perception step pointer is fetched via `[[dword_2AC1E88]+0x8C]` | **high** | `0x662B54`-`0x662B6C` |
| `off_1E5C92C` slot map and slot 2 = `0x662DC0` → `sub_E05060(this+0xCC)` | **high** | vtable bytes + decompile |
| `sub_153D710` field semantics (structure, not naming) | **high** | decompile |
| actual names/units of `+0x3AC`/`+0x3B0`/`+0x98` | **unknown** | needs writer-side constants |
| puppet filter ranking (§5) | **hypothesis** | derived from structure only, not tested in game |
| the perception body's own filters | **unknown** | body still unidentified (see §3 recipe) |

No binary bytes were modified; no symbols were renamed. IDA session `390094ed` left open.
