# AC4 SP input-merge verdict — is an engine-native second player reachable?

Session: IDA `390094ed` (`AC4BFSP.exe.i64`, Win32 PE, image base `0x400000`).
All addresses = **VA** (absolute). RVA = VA − `0x400000`.
Every claim below is from the binary in this session; nothing was patched.

**Short answer: NO.** In the single-player build the pad→entity map is a
write-only bookkeeping array. All pads are merged into **one** winning pad and then
**one** identity-less button/axis buffer, which is immediately turned into
anonymous edge events. There is no consumer anywhere in the SP build that asks
"which pad drives which entity", and no gameplay system even asks how many pads exist.
A second gamepad can move the *player*; it cannot be routed to a second entity.

---

## 0. Decision table

| # | Question | Finding | Confidence |
|---|----------|---------|-----------|
| 1 | What is `0x00A07F20`? | Pad/input manager's per-sample **merged-input update** (`__thiscall`, `this` = pad manager, size `0x322`). Loops pad slots, feeds each pad its newest raw sample, picks one winner, commits winner index + winner's input block into itself. | **High** |
| 1a | Who calls it / how often? | **No code callers.** Exactly one xref: `0x25A5838`, a **vtable slot** (index 30, +0x78) in the table at `0x25A57C0`. Runs per input sample (proven by its own prev-frame snapshot + edge-detect consumer), dispatcher itself not located. | High (vtable) / Medium ("once per frame" — inferred from edge detection, not from a located tick caller) |
| 1b | Selection logic | Index range `[+0x770 .. word[+0x76E]-1]`; pad "wins" if `sub_A05AF0(pad)` says active; loop runs **downward** and last write wins ⇒ **lowest-index active pad wins**. | **High** |
| 1c | Commit instruction | `0x00A080B5  mov [esi+764h], edi` (winner index) followed by qword copies `0xA0814B/0xA08153` and `0xA0815B/0xA08163` into `this+0x1D0/+0x1D8`. Target is **`+0x764` and `+0x1D0`, not `+0x1D9`**. | **High** |
| 2 | What is `PadManager`? Where is the pointer obtained? | Heap object, `deviceManager[+0xC]->[+4]` (`0xA0D3B0`: `mov eax,[ecx+0Ch]; mov ecx,[eax+4]`). Distinct from the `[world+0x7F8]->[+4]` **entity** array used by `RegisterPlayer`. | **High** |
| 2a | What is at `+0x1D9`? Single buffer or per-pad array? | **Not a field.** `+0x1D0` is a 16-byte button block (`sub_A05AF0`: `cmp byte[pad+idx+0x1D0],0` for idx 0..0xF), so `+0x1D9` = button #9. The manager's copy is **one global buffer** overwritten from the winning pad every sample. | **High** |
| 3 | Who reads it? | First consumer is `sub_A31EE0` (`0xA31F42`), called at the end of the merge. It edge-detects the 16 buttons against last frame (`+0x1C0`) and stamps two 64-bit times into an event table (`+0x280`, `+0x1E0`). **The event carries no pad id and no entity id.** | **High** |
| 4 | `+0x764/+0x768/+0x76E`, stride `0x230`? | **Confirmed**, plus a new field `+0x770` (lowest eligible pad index / gate). Entry layout: `+0` pad object ptr, `+4` device type (3/4 = gamepad), `+0x228` sample-ring ptr, `+0x22E` uint16 sample count, sample stride `0x5B74`. | **High** |
| 4a | Pad vtable slot `+0x38`? | Confirmed as an indirect virtual call with one arg (raw sample ptr): `mov edx,[ecx]; push eax; mov eax,[edx+38h]; call eax`. Slot *target* is per-object; the pad class vtable was **not** resolved — **unresolved**. | Call site High / target **unknown** |
| 5 | `0x734500` | 9-byte leaf: `mov [ecx+eax*4], edx` ⇒ `entityArray[pad] = entity`. **One** caller: `sub_18317F0` @ `0x183199A` (local-player creation; creates/finds entity named `"local"`). | **High** |
| 6 | Any consumer mapping pad→entity? | **None.** Entity map is written once and read only by `GetUnusedPadID`'s free-slot test (`0x744D2A`). `GetPadCount` has 5 callers, all inside the input module. | **High** |
| 7 | `0x744CF0` / `0x79B8D0` real? | Both are real functions (prologues quoted). `0x744CF0` = `GetUnusedPadID`. RVAs `0x344CF0`/`0x39B8D0` are *different* addresses — a hook there patches nothing relevant. | **High** |

---

## 1. `0x00A07F20` — the SP input merge

Signature (Hex-Rays): `int __thiscall sub_A07F20(unsigned __int16 *this)` — `this` is
declared `unsigned short*`, so C-level index `n` = byte offset `2n`. Size `0x322`.

### 1.1 Callers — it is a virtual, not a called function

`xrefs_to 0xA07F20` = **one hit, type `data`, `0x25A5838`**. No code xref, no callers.

Reading the table at `0x25A57C0` (bytes):

```
0x25A57C0: 0x00A0C620 0x00A0C630 ... (27 entries, 0x10 apart, thunks)
0x25A582C: 0x00A0C7C0
0x25A5830: 0x00A07DF0
0x25A5834: 0x00A06FB0
0x25A5838: 0x00A07F20   <-- slot 30 (+0x78) = the merge
0x25A583C: 0x00A06F90
0x25A5840: 0x00A06F70
0x25A5844: 0x0169EB60
```

All the non-thunk neighbours (`0xA07DF0`, `0xA06FB0`, `0xA06F90`, `0xA06F70`) are
functions of the same `0xA06xxx–0xA07xxx` input module, so this table is the
input/pad manager's vtable. *(Caveat: the 27 uniform 16-byte thunks before
`0xA07DF0` mean I cannot prove `0x25A57C0` is the true vtable base — read
"+0x78" as "relative to 0x25A57C0".)*

**How often does it run?** There is no static call site, so frequency must be inferred
from the code's own contract — and the contract is unambiguous:

* it snapshots last frame (`+0x1C0 ← +0x1D0`, `+0x1C8 ← +0x1D8`) and its callee
  `sub_A31EE0` does *pressed-this-frame / not-pressed-last-frame* edge detection;
* it indexes the per-pad raw sample ring by the device manager's monotonically
  increasing sample counter: `sub_19C59D0` is literally `return this->[13];`
  (`0x19C59D0`, size 4) on `dword_4DD5EDC`.

So: **once per input sample (i.e. per frame of the input pump)**, via vtable slot
`+0x78`. I did **not** locate the frame-loop dispatcher that invokes that slot
(budget); the per-sample cadence is inferred, not traced to a tick caller.

### 1.2 The exact loop

```c
sub_A07E80();                                     // 0xA07F2B  pre-update
// --- refresh ONE pad first: active index, or 0 if active < [+0x770]
v23 = ([this+0x764] < [this+0x770]) ? [this+0x764] : 0;
entry = [this+0x768] + 0x230*v23;
pad   = entry->pad;
pad->vtable[0x38/4](pad, sample_ptr(entry));      // 0xA07F94
// --- default candidate
if (obj760->vt[0x50]() || obj760->vt[0x54]() || obj760->vt[0x70]() || obj760->vt[0x12C](0))
     selected = v23;            else selected = [this+0x764];
// --- loop over ALL slots, descending
for (i = word[this+0x76E] - 1; i >= [this+0x770]; --i) {
    entry = [this+0x768] + 0x230*i;
    if (!entry->pad) continue;
    entry->pad->vtable[0x38/4](entry->pad, entry->sampleBuf + 0x5B74*tick);
    if (sub_A05AF0(entry->pad))       // 0xA0805E / 0xA08068
        selected = i;                 // 0xA0806C  (last write wins => lowest index)
}
sub_A06E20(this);                                 // 0xA0808C
```

### 1.3 What makes one pad "win"

`sub_A05AF0` (0xA05AF0, the per-pad activity predicate) fully decompiled:

```c
if (!byte_27F41F0) return 0;                       // global "input active" gate
for (i = 0; i < 0x10; ++i)
    if (pad->byte[i + 0x1D0]) return 1;            // any of 16 buttons held
for (k = 0; k < 2; ++k)                            // 8 floats at +0x340
    if (max(|pad->vec4[k]|) > epsilon) return 1;   // any stick beyond deadzone
return 0;
```

So the winner is: *lowest index among pads whose button block (+0x1D0, 16 bytes) or
analog block (+0x340, 2×vec4) is non-neutral*, where eligible indices are
`[+0x770] .. word[+0x76E]-1`. On a winner change it also publishes
`dword_27F63C0 = (entry->type == 3 || entry->type == 4)` — a global "current device
is a gamepad" flag (`dword_4DD991C` is an optional callback for the same value).

### 1.4 The commit — quoted disassembly

Winner index → `+0x764`:

```
a0809a  mov     eax, [esi+764h]          ; current active index
a080a0  cmp     eax, edi
a080a2  jz      short loc_A080F7         ; unchanged -> skip
a080a4  movzx   edx, word ptr [esi+76Eh] ; pad count
a080ab  cmp     edi, edx
a080ad  jnb     short loc_A08116
a080af  mov     eax, [esi+768h]          ; slot array
a080b5  mov     [esi+764h], edi          ; <=== COMMIT: winning pad index
a080bb  imul    edi, 230h
a080c1  mov     edi, [edi+eax+4]         ; slot type
a080c5  cmp     edi, 3
a080c8  jz      short loc_A080D3
a080ca  cmp     edi, 4
a080d3  mov     al, 1                    ; "is physical gamepad"
a080f0  mov     dword_27F63C0, eax
```

Winner's *input payload* → the manager's single merged buffer:

```
a08116  movq    xmm0, qword ptr [esi+1D0h]   ; prev-frame buttons [0..7]
a0811e  movq    qword ptr [esi+1C0h], xmm0
a08126  movq    xmm0, qword ptr [esi+1D8h]
a0812e  movq    qword ptr [esi+1C8h], xmm0
a08136  mov     ecx, [esi+764h]              ; winning index
a0813c  mov     edx, [esi+768h]
a08142  imul    ecx, 230h
a08148  mov     eax, [ecx+edx]               ; winning pad object
a0814b  movq    xmm0, qword ptr [eax+1D0h]
a08153  movq    qword ptr [esi+1D0h], xmm0   ; <=== merged buttons [0..7]
a0815b  movq    xmm0, qword ptr [eax+1D8h]
a08163  movq    qword ptr [esi+1D8h], xmm0   ; <=== merged buttons [8..15]  (byte +0x1D9 lives here)
a08180  push    20h ; Size
a08182  add     edx, 340h                    ; pad +0x340 (2x vec4 sticks)
a08190  call    _memcpy                      ; -> esi+340h
a081aa  push    40h ; Size
a081ac  add     eax, 300h                    ; pad +0x300
a081b9  call    _memcpy                      ; -> esi+300h
a0821c  ...                                  ; pad +0x170, 0x50 bytes -> esi+170h
a0823b  call    sub_A31EE0                   ; hand merged block to event builder
```

**Refutation of the dispatch's `PadManager+0x1D9`:** there is no `+0x1D9` store.
There are two 8-byte copies to `+0x1D0`/`+0x1D8`; `+0x1D9` is byte 9 of that
16-byte button block (the block is 16 bytes, proven by `sub_A05AF0`'s `0..0xF` loop).
Everything else in the merge is a 0x20/0x40/0x50-byte `memcpy` from the winner.

---

## 2. The destination — what object, and is it per-pad?

`this` of the merge is the **pad manager**. Its pointer is obtained from the device
manager, not from a global of its own:

```
a0d3b0  mov     eax, [ecx+0Ch]        ; ecx = device manager
a0d3b3  mov     ecx, [eax+4]          ; ecx = pad manager   <=== the load
a0d3b6  jmp     loc_A06EE0
a06ee0  mov     eax, [ecx+768h]       ; slot array
a06ee7  movzx   ebx, word ptr [ecx+76Eh]
a06eee  imul    ebx, 230h
```

(`sub_A0D3B0` is the consumer that walks every raw sample of every pad slot and
dispatches `sub_9EFD00` / `sub_A03ED0` per sample.)

This is a **different object** from the one the dispatch calls `PlayerPadManager`;
that one is reached as `[world+0x7F8]->[+4]` and is the pad→entity array (§5).

Verified manager layout (`this` = pad manager):

| offset | type | meaning | evidence |
|---|---|---|---|
| `+0x1C0/+0x1C8` | qword×2 | buttons **last** sample | `0xA0811E`, `0xA0812E` |
| `+0x1D0/+0x1D8` | 16 bytes buttons | **merged button block** (single buffer) | `sub_A05AF0`, `0xA08153` |
| `+0x300` | 0x40 bytes | merged aux block | `0xA081B9` |
| `+0x340` | 2×vec4 | merged sticks | `0xA08190` |
| `+0x170` | 0x50 bytes | merged misc block | `0xA0821C` |
| `+0x760` | ptr | focus/context object (vt `+0x50/+0x54/+0x70/+0x12C`) | `0xA07F96`… |
| `+0x764` | dword | **winning/active pad index** | `0xA080B5` |
| `+0x768` | ptr | slot array, **stride `0x230`** | `0xA07F42` |
| `+0x76E` | uint16 | **slot count** | `0xA07FF1` |
| `+0x770` | dword | **lowest eligible pad index** (gate) | `0xA07F36`, `0xA07FFC` |

**Single global buffer? Yes.** The merged state lives in the manager itself
(`+0x1C0…+0x1DF`, `+0x300`, `+0x340`, `+0x170`) and is *overwritten* from the winning
pad on every sample. There is exactly one such buffer in the process; nothing
per-pad survives the merge except the raw sample rings (`entry+0x228`).

---

## 3. The consumer — who reads `+0x1D0` afterwards

The first consumer is invoked by the merge itself, last instruction
(`0xA0823B call sub_A31EE0`). `sub_A31EE0` (size `0x286`) reads the merged button
block against the previous-frame block and writes timestamped events — no identity:

```
a31f42  cmp     byte ptr [esi+eax+1D0h], 0   ; merged button[i] pressed now?
a31f4a  jz      short loc_A31F7F
a31f4c  cmp     byte ptr [eax+esi+1C0h], 0   ; pressed in previous sample?
a31f54  jnz     short loc_A31F7F             ; -> it is a fresh press
a31f56  mov     edx, [esi+1E8h]              ; 64-bit time A
a31f5c  mov     [ecx-90h], edx               ; event[i].tA
a31f62  mov     edx, [esi+1ECh]
a31f68  mov     [ecx-8Ch], edx
a31f6e  mov     edx, [esi+278h]              ; 64-bit time B
a31f74  mov     [ecx], edx                   ; event[i].tB
a31f76  mov     edx, [esi+27Ch]
a31f7c  mov     [ecx+4], edx
```

It loops `eax = 0..0xF` (16 buttons) and then a second block over bytes
`+0x28..+0x3B` vs `+0x8..+0x1B` (hold-style buttons), producing a table of
`{tA, tB}` pairs per button at `+0x1E0` / `+0x280`.

**Nothing in an event record identifies a pad or an entity.** Merged input loses
player identity at `0xA31EE0` — that single fact is what makes a second driven
entity unreachable by "just plugging in a second pad".

---

## 4. The pad objects and slot `+0x38`

Layout claim **verified**, with one addition (`+0x770`) and a correction of meaning:

* `+0x768` is an array of **0x230-byte slot records**, not of pad structs
  (`imul 0x230` then `mov ecx,[ebx+ecx]` — entry `+0` is the pad *pointer*).
* Slot record: `+0` pad object ptr · `+4` device type (`0`/`1` in `sub_A0D3B0`,
  `3`/`4` = physical gamepad in `0xA080C1`) · `+0x228` raw sample ring ptr ·
  `+0x22E` uint16 sample count · sample stride **`0x5B74`**.
* `+0x76E` = uint16 count; `+0x770` = dword lower bound on eligible indices.

Slot `+0x38` (= vtable index 14) is an indirect call on the per-pad object, with one
pointer argument (the newest raw sample, computed as `entry->buf + 0x5B74*tick`, or
`0` when the count is 0):

```
a07f85  mov     ecx, [esi+768h]        ; slot array
a07f8b  mov     ecx, [ebx+ecx]         ; pad = array[idx]
a07f8e  mov     edx, [ecx]             ; pad->vtable
a07f90  push    eax                    ; raw sample ptr
a07f91  mov     eax, [edx+38h]         ; slot +0x38  (= index 14)
a07f94  call    eax
```

(second occurrence, inside the loop: `a08052 mov edx,[ebx]` … `a0805a call eax`).
Semantically `Pad::FeedSample(const RawSample*)` — it is the *input* direction, one
raw device sample in. The target function itself is **unresolved**: it is dispatched
through each pad instance's own vtable and I did not recover the pad class vtable
(no RTTI names in this build's data; not enough budget to scan .rdata for it).
This does not affect the verdict — the ABI shape (one arg, one sample) is what matters.

---

## 5. `0x734500` — `PlayerPadManager::RegisterPlayer`, and its only caller

```
734500  push    ebp
734501  mov     ebp, esp
734503  mov     eax, [ebp+arg_4]     ; a3 = pad id
734506  mov     edx, [ebp+arg_0]     ; a2 = entity
734509  mov     [ecx+eax*4], edx     ; this[pad] = entity      <=== CONFIRMED
73450c  pop     ebp
73450d  retn    8
```

`int __thiscall f(int* this, int entity, int pad)`. One code xref, one caller:
**`sub_18317F0` @ `0x183199A`**.

The caller is the local-player creation path:

```
1831830  mov     eax, [edi+7F8h]     ; world+0x7F8 = player-pad manager
1831836  mov     ecx, [eax+4]        ; -> entity array  (v12)
183183d  mov     [ebp+var_18], ecx
1831844  call    sub_744CF0          ; GetUnusedPadID(array, &padId) -> 0x1831844
1831869  ...    if (no entity)        ; sub_79BEC0/sub_79E120 lookup by pad
183187d  push    offset aLocal        ; "local"  (0x1E6DC18)
18318a8  call    sub_7A2840          ; create/find entity named "local"
183191e  call    sub_4A9160          ; register it in the actor/handle table
1831972  mov     [esi+63h], al        ; remember pad id on the player object
1831981  call    sub_1B06CE0(edi, esi+76h, padId)
183199a  call    sub_734500(v12, *(esi+2), padId)   ; array[padId] = entity
```

* **Entity passed:** `*(this+2)` — the player object's member at `+0x8` (the entity /
  actor handle of the local player just created under the name `"local"`).
* **Condition:** unconditional *inside* local-player creation. No loop over pads,
  no `padCount`, no check whether a second player is allowed.
* **Its own caller:** `sub_18317F0` has exactly one xref, again **data**:
  `0x26FA978`. Read of the table at `0x26FA8E0` shows `0x018317F0` as entry #38
  (neighbouring entries `0x0054E150/0x0054E1A0` ctor/dtor-ish, `0x01243A70`
  repeated as a stub) ⇒ local-player creation is **also a virtual**, invoked once
  from the player/actor construction path.

**So: the only writer of the pad→entity map is player init, for one entity.**

---

## 6. The verdict

### 6.1 Is there a consumer that looks up `padMgr[pad]` to decide which entity a pad drives?

**No.** Four independent checks:

1. `0x734500` has **1** xref (its own caller). The array has no second writer.
2. The array's only **reader** in the build is the free-slot test inside
   `GetUnusedPadID`:
   ```
   744d25  mov     dl, [esi]           ; next id from the connected-pad list
   744d27  movzx   ebx, dl
   744d2a  cmp     dword ptr [edi+ebx*4], 0   ; array[id] == 0 -> unused
   744d2e  jz      short loc_744D70           ;   -> *out = id; return 1
   ```
   That is slot allocation, not routing: it answers "is this pad free?", never
   "which entity should this pad drive?".
3. The `[world+0x7F8]` field appears only **4×** in the whole `0x73xxxx` module:
   three loads inside `sub_731A80` (which is a **destructor** — it writes
   `mov dword ptr [esi], offset off_1E67CD8` and frees every member) and one store
   at `0x733C67` (`mov [esi+7F8h], edx`, construction).
4. `GetPadCount` = `sub_A05AE0` (`return *(this + 951)`, i.e. `word[+0x76E]`) has
   **5 callers, all inside the input module**: `0xA0D150`, `0xA0D2A0`, `0xA0EB80`,
   `0xA19FB0` (×2). **No gameplay system ever asks how many pads exist**, therefore
   nothing can fan out per pad.

⇒ In the SP build the **pad→entity map is write-only** (bookkeeping for slot
allocation). This is exactly what the `[VPad] PLAYER moved2=0.81 / PUPPET moved2=0.00`
experiment measured: pad 2's input went into the player because there is only one
consumer.

### 6.2 Where single-player input is actually merged

**`0x00A07F20`** — the pad manager's merged-input update. It collapses N pad slots to
one winner index (`+0x764`) and one identity-less block (`+0x1D0`, `+0x300`,
`+0x340`, `+0x170`), then hands that block to `sub_A31EE0`, which turns it into
timestamped, owner-less button events. **That event table, not the pad map, is the
real coupling point.**

### 6.3 Cheapest new route to a second driven entity — HYPOTHESIS

**HYPOTHESIS.** The event stream produced at `0xA31EE0` is player-agnostic by
construction (no pad/entity field), so if the *consumer* of that stream can be
duplicated and fed tagged events, a second entity can be driven without touching the
pad map at all.

* **Hook:** `0x00A31F56` (inside the per-button loop of `sub_A31EE0`, where the
  timestamped event is written; `0xA31F5C`/`0xA31F68` are the stores) plus
  `0x00A080B5` to record which pad won for that sample.
* **Test:** copy each event into a shadow buffer tagged with the winning pad id and
  feed it to the input-action dispatcher for a second entity. Prediction if the
  hypothesis holds: entity 2's animation/movement responds to pad 2 while entity 1
  responds to pad 1, with **no** change to `0x734500` or `0x744CF0`. If instead both
  entities receive all events, the coupling is upstream (action mapping keyed to a
  single "local player" singleton) and the seam moves to the action layer.
* **Cheaper pre-test (do this first):** call `sub_18317F0` a second time with a
  different pad id and watch whether `sub_7A2840("local")` at `0x18318A8` returns the
  *existing* entity (it will, by name) — if so, registration deduplicates by name and
  a second registration is structurally impossible without renaming, which itself
  tells you the map can never hold two distinct entities.

Why this is the cheapest: it needs no new entity spawn, no animation graph work, and
no reverse engineering of the player controller — it only duplicates an existing
event stream and observes whether the receiving side is per-player or global.

---

## 7. Side finding — RVAs vs VAs

Image base `0x400000` (`.text` at `0x401000`, `_WinMain@16` at `0x406D10`), so
`RVA = VA − 0x400000`. The register's `0x00344CF0` / `0x0039B8D0` are **RVAs**;
the true VAs are `0x00744CF0` / `0x0079B8D0`. Both are real functions:

```
744cf0  push    ebp
744cf1  mov     ebp, esp
744cf3  sub     esp, 8
```

```
79b8d0  push    esi
79b8d1  mov     esi, ecx
79b8d3  mov     eax, [esi]
```

**`0x00744CF0` = `GetUnusedPadID(entityArray /*ecx*/, unsigned char* outId)`**
(size `0xC0`, returns 1/0). It asks the device manager for the connected pad-id list
(`sub_A0A790`, which writes the ids as bytes into a `std::string`), then walks that
list and returns the **first connected id whose `entityArray[id] == 0`**, writing it to
`*outId`; if every connected pad already has an entity it returns 0. Note
`sub_76BF10()` returns the constant `1`, so the enumeration range is a single id —
in this build the function can only ever hand back that one id, which is why a second
gamepad never even reaches `RegisterPlayer`.

*(`0x00344CF0` and `0x0039B8D0` as VAs were not examined — they are different
addresses; a hook installed at an RVA-as-VA patches whatever happens to live there,
not these two functions. That is the failure the older `GetUnusedPadID` detour hit.)*

---

## What this means for M2

The plan cannot be "register player 2 in the pad manager". Registration is a 16-byte
leaf reached from exactly one place — local-player creation — and the array it fills
has one reader that only tests for empty slots. More importantly the engine never asks
how many pads exist outside its own input module, so there is no dispatch point that
could even be persuaded to branch per pad. Padding the array with a second entry
produces a value nobody reads; `[VPad]` already proved that empirically.

What the engine does give you is a single, well-defined merge (`0xA07F20`) that
collapses all pads into one winner plus one identity-free button/axis block, and an
event builder (`sub_A31EE0`) that immediately strips the last trace of identity and
emits timestamped button edges. That means the input half is *already* multi-device
capable — both gamepads are sampled and fed into every pad object every frame — and
only the "who consumes events" half is single-player. The blocking fact is not "second
pad can't be read"; it is "an event has no owner".

So M2's cheapest viable direction is to attach a second consumer to that event stream
rather than to fight the pad map: tag events with the winning pad at `0xA31F56`
(plus `0xA080B5` for the winner id) and run a shadow consumer that drives a second
entity through the normal controller path; the pre-test at `0x18318A8` (does
`"local"` deduplicate?) tells you in one experiment whether the player layer can ever
hold two locals. Everything in this document is static reading — the tagging hook and
the dedup pre-test are the two experiments that would convert it into a plan.
