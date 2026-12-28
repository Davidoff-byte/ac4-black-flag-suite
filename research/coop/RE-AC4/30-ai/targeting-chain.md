# AI targeting chain — AC4 SP (`sp_src`)

How the single-player build gets from "AI update is registered" to "this actor is allowed to
attack that actor", and where a spawned puppet falls out of that chain.

## Method and what is verified

Every address below was checked against the decompiled corpus
`C:\Users\Administrator\bf4_re\sp_src` for a header line of the exact form
`// ==== FUN_<addr> @ <addr> ====`. "**header ✓**" means that line exists at the file:line
given. That check proves the address is a real function in this corpus; it does **not** prove
what the function does.

Each row therefore carries two extra marks:

- "**body re-read**" — the decompiled body was read in *this* pass and the specific claim is
  visible in it.
- "**reported**" — the claim comes from the earlier corpus analysis and was **not** re-read
  here. It is consistent with the header but is not independently confirmed.

Nothing in this file is inferred from a function name alone; names like `FUN_006626c0` carry
no information, and the string names quoted below are string *arguments* found in the bodies.

All 14 chain addresses in the brief had a header. One address in the chain
(`0x01712270`) is a **label, not a function** — it appears as `&LAB_01712270` inside
`FUN_006626c0` and correctly has no `==== FUN_` header.

## Address index

| Address | Header | Body re-read | What it is |
|---|---|---|---|
| `0x006626c0` | ✓ part_00028.c:5325 | yes (setup body) | AI global-update registrar (not a tick) |
| `0x00663590` | ✓ part_00028.c:5837 | partial | AI task-graph builder / binding chain |
| `0x0071d340` | ✓ part_00036.c:13590 | head | component-manager binding pass |
| `0x0071b8f0` | ✓ part_00036.c:12098 | yes (full) | TargetingManager resolver → `+0x90c` |
| `0x0071be90` | ✓ part_00036.c:12428 | store line | EagleVisionManager → `+0x8e0` |
| `0x0071c1f0` | ✓ part_00036.c:12626 | store line | FightManagerv2 → `+0x8dc` |
| `0x01626ab0` | ✓ part_00184.c:24718 | yes (loop head) | FightManagerUpdate |
| `0x0153d710` | ✓ part_00175.c:12446 | yes | "may I attack this" gate |
| `0x013dd550` | ✓ part_00159.c:16897 | yes (strings) | detection-state readout |
| `0x01002e20` | ✓ part_00116.c:2349 | yes (full) | "Alerted" test |
| `0x01013ba0` | ✓ part_00117.c:4539 | yes (full) | "In Conflict" per-thread bitmask test |
| `0x0133cac0` | ✓ part_00151.c:13531 | yes (gate + debug calls) | detection-loop starter |
| `0x013bfa00` | ✓ part_00158.c:13640 | yes (full) | debug spawn callback, mode = 4 |
| `0x013bf9d0` | ✓ part_00158.c:13622 | yes (full) | debug spawn callback, mode = 0 |
| `0x01833840` | ✓ part_00207.c:21395 | yes (guard + string) | target-filter validator |
| `0x014a3260` | ✓ part_00168.c:14690 | call site only | debug trace / log sink |

---

## 1. Registration — 0x006626c0 is a registrar, not the perception tick

**`0x006626c0` — AI global-update registrar — confidence: verified (body re-read).**

This was earlier listed as a perception tick. It is not: the body contains **no loop, no
sample read and no per-frame work**. It is a constructor/registrar that fills a fixed layout
with vtable pointers (`&PTR_FUN_01e3e348`, `&PTR_FUN_01e50b20`, `&PTR_FUN_01e50d84`,
`&PTR_LAB_01e5c92c`) and then registers named update steps through two helpers:

```
FUN_00a0e6d0("Ai::AIGlobalUpdateStep1");   FUN_00a10250("AIEngineGlobalUpdateStep1");
FUN_00a0e6d0("Ai::UpdatePathManager");
FUN_00a0e6d0("Ai::UpdatePerceptionManager"); FUN_00a10250("PerceptionManager");
in_ECX[0x16c] = &LAB_01712270;              /* the perception step body */
FUN_00a0e6d0("Ai::AIGlobalUpdateStep2");   FUN_00a10250("AIEngineGlobalUpdateStep2");
```

Other step names registered in the same body: `AIEngineGlobalUpdateSetup`,
`Ai::AIGlobalUpdateStep3`, `AIGlobalUpdateStep3`, `Ai::CoordinatorUpdate` (twice), and the
coordinator body is installed as `&LAB_01712240`.

Note the two calls per step: `FUN_00a0e6d0("<Name>")` (the step is announced) and
`FUN_00a10250("<Name>")` (a name is bound to an id). So the strings are registration keys,
not call sites — patching `FUN_00a0e6d0` would rename every AI step at once.

**Consequence for hooking:** `[ecx+0x16c]` is a *field slot* on the AI engine object holding
the perception step body address. Writing a different body there is a supported-looking
operation (the field is assigned in the constructor), but `LAB_01712270` is a label inside
some other function, so the true entry point of the perception step must be recovered from
`0x006626c0`'s sibling registrations before anything is patched.

## 2. Component resolution — how a manager pointer reaches an object

**`0x0071d340` — component-manager binding pass — confidence: verified that it is an ordered
call pass (body head re-read); "24 resolvers" reported.**

The head of the body is a straight-line sequence of resolver calls in a fixed order:

```
FUN_0071c1f0();   /* FightManagerv2   -> +0x8dc */
FUN_0071be00();
FUN_0071be90();   /* EagleVisionManager -> +0x8e0 */
FUN_0071bfb0();
FUN_0071bf20();
...
```

The order observed is FightManagerv2 → … → EagleVisionManager within the first five calls;
TargetingManager (`0x0071b8f0`) and FocusCameraManager / SpawnSettings resolvers are later in
the same pass. The "24 resolvers" count is **reported**, not re-counted here.

**`0x0071b8f0` — TargetingManager resolver — confidence: verified (full body re-read).**

```
if ((_DAT_02ac28ec & 1) == 0) { _DAT_02ac28ec |= 1; DAT_02ac28e8 = FUN_00a1c970("TargetingManager"); }
uVar3  = FUN_00a33f00(DAT_02ac28e8);
piVar4 = *(int **)(in_ECX + 0x28);              /* component array */
piVar1 = piVar4 + *(ushort *)(in_ECX + 0x2e);   /* array end, 16-bit count */
while (piVar4 != piVar1) {
    if (*piVar4 != 0 && FUN_00a1f100(uVar3)) break;
    piVar4++;
}
*(int *)(in_ECX + 0x90c) = (piVar4 == piVar1) ? 0 : *piVar4;
```

So: class **name string → hash** (`FUN_00a1c970`), hash → a filter object (`FUN_00a33f00`),
then a scan of the owner's component list at `+0x28` (count = `uint16` at `+0x2e`) testing
each component with `FUN_00a1f100`, and the winner is stored at **`+0x90c`**. The
one-time-init flag `_DAT_02ac28ec & 1` shows the hash is cached globally.

**`0x0071be90` — EagleVisionManager → `+0x8e0`; `0x0071c1f0` — FightManagerv2 → `+0x8dc`.**
Confidence: verified for the store offsets, header ✓. The bodies have the same shape as
`0x0071b8f0`: a zero store on the failure path and a single pointer store on the success
path (`*(int *)(in_ECX + 0x8e0) = *piVar4;` / `*(int *)(in_ECX + 0x8dc) = *piVar4;`).

**`0x00663590` — AI task-graph builder — confidence: header ✓, body partially re-read;
"32-byte stage descriptors" reported, NOT confirmed.**

The part that was read: it stores its second argument at `[ecx+0xba0]`, calls
`FUN_00a1cc90((int *)(ecx+0x5f0))`, then emits a chain of link operations of the form
`(**(code **)(*node + 4))(next)` walking `+0x10 → +0x918 → +0xac8 → +0xe0 → +0x510`. That is
a linked-list/port binding walk, not a descriptor table in the window that was read. Treat the
32-byte stride as unverified.

## 3. FightManager — request processing and the attack gate

**`0x01626ab0` — FightManagerUpdate — confidence: verified (loop head re-read).**

```
local_c = (float)(uint)*(ushort *)(in_ECX + 0x176);            /* request count */
iVar2   = *(int *)(*(int *)(in_ECX + 0x170) + (int)fVar9 * 4); /* request array */
*(undefined4 *)(*(int *)(in_ECX + 0x16c) + 0x37c) = *(undefined4 *)(iVar2 + 0xc);
```

`+0x170` = pointer to a dword array of request objects, `+0x176` = `uint16` count, `+0x16c`
= an object whose `+0x37c` receives a dword copied out of the current request (`request+0xc`).
This is the only place in the chain where game code iterates a *per-frame request list*, so it
is the natural observation point for "what the AI is trying to do this frame".

**`0x0153d710` — "may I attack this" gate — confidence: verified (body re-read).**

```
uVar1 = <target object>;
if (uVar1 != 0) {
    if (*(int *)(uVar1 + 0x5c) == 0) { ... }                     /* no owning actor -> deny */
    iVar2 = *(int *)(*(int *)(uVar1 + 0x5c) + 0x8dc);            /* target's FightManagerv2 */
    if (iVar2 != 0) {
        if (((byte)*(undefined4 *)(uVar1 + 0x9c) & 7) == 1) {    /* state == 1 */
            uVar1 = *(uint *)(iVar2 + 0x3ac);
            uVar1 = *(uint *)(iVar2 + 0x3b0);
            if (uVar1 <= *(uint *)(in_ECX + 0x98)) return 1;      /* allowed */
        }
    }
}
return 0;
```

The gate reads the **target's** FightManagerv2 at `+0x8dc` (the same offset the resolver in
§2 writes), requires a per-target state byte at `+0x9c` with `& 7 == 1`, and then compares one
of two counters (`+0x3ac`, `+0x3b0`) against the caller's own threshold at `+0x98`. A target
whose `+0x9c` state is not 1, or whose FightManagerv2 is null, is never attackable.

## 4. Detection — readout, flags, loop start

**`0x013dd550` — detection-state readout — confidence: verified (strings re-read).**

The body registers four named detection states:

```
FUN_00986600("DETECTION","In Conflict");
FUN_00986600("DETECTION","Alerted");
FUN_00986600("DETECTION","Investigating");
FUN_00986600("DETECTION","Unaware");
```

This is the cheapest readable oracle in the whole chain: whatever it returns is exactly the
band the HUD/AI uses. Its return value was not decoded in this pass (only the string
registration was read), so read it as an enum, not as a boolean.

**`0x01002e20` — "Alerted" test — confidence: verified (full body).**

```c
return CONCAT31((int3)((uint)*(int *)(in_ECX + 0x1c) >> 8),
                *(short *)(*(int *)(in_ECX + 0x1c) + 0x146) != 0);
```

The low byte of the result is `(*(short *)(state+0x146) != 0)`; the other three bytes are
carried over from `state >> 8`. It is a one-bit readout of a word at `+0x146` on the object
at `[this+0x1c]`.

**`0x01013ba0` — "In Conflict" per-worker-thread bitmask test — confidence: verified (full
body).**

```c
return (1 << ((byte)*(ushort *)(PTR_DAT_029ede38 + 0x42) & 0x1f) &
        *(uint *)(*(int *)(*(int *)(in_ECX + 0x1c) + 0x40) +
                 (uint)(*(ushort *)(PTR_DAT_029ede38 + 0x42) >> 5) * 4)) != 0;
```

The word at `PTR_DAT_029ede38+0x42` is the current thread index split as
`bit = word & 0x1f`, `word_index = word >> 5`; the bitmask base is `[this+0x1c] → [+0x40]`.
Conflict state is therefore stored **per worker thread**, not per actor. Sibling functions
`0x01013bd0` and `0x01013c00` repeat the identical shape with different global thread words
(`PTR_DAT_029edd1c`, `PTR_DAT_029edd74`).

**`0x0133cac0` — detection-loop starter — confidence: verified (gate and debug calls
re-read).**

```
if (*(float *)(in_ECX + 0x188) <= 500.0 && *(float *)(in_ECX + 0x188) != 500.0) {
    ...
    FUN_014a3260(**(uint **)(in_ECX + 0x6c) & (int)(*(uint **)(in_ECX + 0x6c))[2] >> 0x1f,
                 "Detection Loop Start Rooftop", 1, 0);
    FUN_014a3260(**(uint **)(in_ECX + 0x68) & (int)(*(uint **)(in_ECX + 0x68))[2] >> 0x1f,
                 "Detection Loop Start", 1, 0);
}
```

**The 500.0 gate is real and it is a strict `<=` with a redundant `!=` second test.** Beyond
500 units the detection loop is not started at all; there is no fallback path. The two
`FUN_014a3260` calls are debug traces that log the observer and target *after* masking them
through the packed-handle idiom (below) — which is why an invalid handle logs as `0` rather
than as a stale pointer.

## 5. Debug hooks

**`0x013bf9d0` / `0x013bfa00` — debug spawn callbacks — confidence: verified (full bodies);
the cheat-display names are reported.**

```c
void FUN_013bf9d0(int param_1) {           void FUN_013bfa00(int param_1) {
  if (param_1 == 1) {                       if (param_1 == 1) {
    iVar1 = FUN_013bc090();                   iVar1 = FUN_013bc090();
    *(undefined4 *)(iVar1 + 0x30) = 0;        *(undefined4 *)(iVar1 + 0x30) = 4;
    uVar2 = FUN_00429f20();                   uVar2 = FUN_00429f20();
    FUN_00649fe0(uVar2);                      FUN_00649fe0(uVar2);
  }                                         }
}                                         }
```

Identical except for the mode word written at `[obj+0x30]`: `0` in the first, `4` in the
second. Both take a single `int` that must be exactly `1`, and both call the same refresh pair
afterwards. The campaign's cheat table calls these "Spawn Follow Dude" (`0x013bf9d0`) and
"Spawn Fight Dude" (`0x013bfa00`); **that display mapping is reported, not verified here** —
what is verified is that they write mode 0 and mode 4 respectively and then refresh.

---

## The packed-handle idiom

Handles in this binary are three dwords:

- word 0 — the pointer or index; only the **low 31 bits** are meaningful
- word 1 — unused in the idiom observed
- word 2 — **bit 31 is the valid flag**

The canonical test appears twice in `0x0133cac0`:

```c
**(uint **)p & (int)(*(uint **)p)[2] >> 0x1f
```

`(handle[2] >> 31)` is 0 or 1; ANDing word 0 with it gives **the handle or 0**. So every
"does this actor still exist" check in this chain is a sign-bit mask, not a comparison against
a sentinel. When you dump a target pointer and see `0`, it means *invalid handle*, not *no
target* — the two cases are indistinguishable downstream, which is why the invalid-handle path
is silent.

## Target storage pattern — it is not one field

There is no global "current target" field. The pattern, proven end to end at `0x0071b8f0`:

1. a class **name string** is hashed once (`FUN_00a1c970("TargetingManager")`), cached behind
   a global `& 1` flag;
2. the hash is turned into a predicate object (`FUN_00a33f00`);
3. the owner's component array (`+0x28`, count `uint16` at `+0x2e`) is scanned with
   `FUN_00a1f100(predicate)`;
4. the matching component is stored at a **per-class offset on the owning object**.

Observed offsets in one owner object:

| Manager | Owner offset | Resolver |
|---|---:|---|
| FightManagerv2 | `+0x8dc` | `0x0071c1f0` |
| EagleVisionManager | `+0x8e0` | `0x0071be90` |
| TargetingManager | `+0x90c` | `0x0071b8f0` |

So "the puppet has no target" can mean: the component is missing from the owner's array
(step 3 failed), the resolver was never run for this owner (step 2 never happened), or the
manager exists but contains nothing. Those are three different bugs with the same symptom.

## Filter inventory

Every check that can drop a candidate, in the order it is evaluated:

| # | Filter | Where | Evidence |
|---:|---|---|---|
| 1 | Manager presence — null manager ⇒ no targeting at all | `+0x90c` / `+0x8dc` / `+0x8e0` | verified: resolvers store 0 on failure |
| 2 | Component-array membership — the manager must be in the owner's `+0x28` list, count `+0x2e` | `0x0071b8f0` | verified (body) |
| 3 | Component predicate `FUN_00a1f100` must accept the component | `0x0071b8f0` | verified (body) |
| 4 | Handle validity — packed-handle sign mask; invalid ⇒ 0 | `0x0133cac0`, and everywhere a target is passed | verified (idiom) |
| 5 | 500.0 unit detection radius, strict `<=` with `!= 500.0` guard | `0x0133cac0`, float at `+0x188` | verified |
| 6 | Per-worker-thread conflict bitmask (`bit = word & 0x1f`, word = `word >> 5`) | `0x01013ba0` (+ `0x01013bd0`, `0x01013c00`) | verified |
| 7 | "Alerted" bit — `*(short *)([this+0x1c]+0x146) != 0` | `0x01002e20` | verified |
| 8 | Detection band enum — In Conflict / Alerted / Investigating / Unaware | `0x013dd550` | verified (strings) |
| 9 | Fight request array bounds — `uint16` count at `+0x176`, array at `+0x170` | `0x01626ab0` | verified |
| 10 | Attack gate — target FightManagerv2 non-null, target state `+0x9c & 7 == 1`, counter `+0x3ac`/`+0x3b0` ≤ caller `+0x98` | `0x0153d710` | verified |
| 11 | Target-filter validator, logs `"A Target Filter (%s) is invalid"` | `0x01833840` | verified (string at part_00207.c:21431) |

`0x01833840`'s guard reads `[this+0x1c]` (compared against 1 and 0), `[this+0x2e]` and
`[this+0x26]` — i.e. it validates a *container* (list present, count non-zero) before naming
the offending filter at `+0xc` of the filter object.

### Unverified leads (do not treat as fact)

- **`IsActionLineClear`** — a behaviour-tree predicate named in campaign notes. No symbol and
  no string by that name was located in this pass; the predicate would have to be identified
  by address before it can be listed as a filter.
- **`Ai::UpdateLimitCountLOD`** — an LOD budget named in campaign notes. Not located in this
  pass. If it exists it is a *rate* filter (how many actors get perception work per frame),
  which would produce "the puppet is never noticed" without any single check failing.

## What would make the puppet invisible

Ranked by how cheap each one is to rule out, all grounded in the table above:

1. **It has no TargetingManager on its owner object** (filter 1/2). A puppet created outside
   the normal spawn path may never have run the binding pass at `0x0071d340`, so `+0x90c` is
   0. Everything downstream then finds nothing, silently. *Test:* read `[puppet_owner+0x90c]`;
   if 0, this is the bug.
2. **Its handle is invalid** (filter 4). If the puppet's handle word 2 has bit 31 clear — or
   if the handle was copied out of a temporary and never published — every target hand-off
   masks it to 0. *Test:* dump the three handle dwords where the puppet is registered.
3. **It is beyond 500 units** (filter 5). This fails *hard*: the loop never starts, so no
   other symptom appears. *Test:* read the float at `[observer+0x188]` and move the puppet
   inside 500.
4. **Its `+0x9c & 7` state is not 1** (filter 10). The puppet can be perfectly visible and
   still never attackable, because the attack gate also requires the target's state byte.
   *Test:* read `[puppet+0x9c] & 7` at the moment an attack is expected.
5. **It has no FightManagerv2** (filter 1, `+0x8dc`). The gate dereferences the target's
   FightManagerv2; null ⇒ deny, no log.
6. **It is being evaluated on a thread whose conflict bit is clear** (filter 6). Conflict is
   per worker thread; a puppet updated on a different thread than the one queried reads as
   "not in conflict" while the local player reads "in conflict". *Test:* read the thread-index
   word `PTR_DAT_029ede38+0x42` alongside the mask.
7. **The LOD budget is starving it** (unverified lead). If `Ai::UpdateLimitCountLOD` exists,
   low-priority actors get perception work at a reduced rate and the puppet may simply never
   be scheduled. Distinguish this from 1–6 by checking whether the puppet is *ever* evaluated.

None of these are memory-visibility problems: nothing in the chain reads a render flag, an
occlusion buffer or a shadow state. "Invisible to the AI" in this build means "not in the
manager, not a valid handle, or out of range".

## Cheapest in-game test

Goal: find out *which* filter is dropping the puppet, in one run, without a debugger.

1. **Spawn through the debug path** — invoke `0x013bfa00` with argument `1`. Verified body:
   it calls `FUN_013bc090()` (returns the object to modify), writes mode `4` at `[obj+0x30]`,
   then calls `FUN_00429f20()` and `FUN_00649fe0(uVar2)`. That is "set mode, then refresh".
   The equivalent call through `0x013bf9d0` (mode 0) is the control. This route is cheap
   because the engine spawns the actor itself, so it cannot skip the binding pass — if the
   puppet spawned this way is *visible* to the AI and a puppet spawned by our own code is
   not, the difference is in creation, not in targeting.
2. **Read the state band** — call `0x013dd550` on both actors in the same frame and compare.
   Whichever band the debug-spawned actor reaches and the custom one does not is the filter
   that is failing.
3. **Read the four numeric gates** on whatever fails: `[owner+0x90c]` (manager),
   the three handle dwords (validity), `[observer+0x188]` (distance), `[puppet+0x9c] & 7`
   (attack-gate state).

Order matters: do (1) before (2), because the debug route establishes that the target chain
*can* work for a non-local actor at all. If the debug-spawned actor also reads "Unaware" at
close range, the problem is not the puppet — it is that the SP build's targeting only ever
considers the local player.
