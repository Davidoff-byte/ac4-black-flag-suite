# X1 — Pad enumeration, pad ids, and driving a second body

Date: 2026-11-08 · Tier: @medium (static RE only) · Sources: `ref/AC4Coop/src/phase1.cpp`
(+ `phase1.h`, `dllmain.cpp`), decompiled tree `C:\Users\Administrator\ac4-decomp\<VA>.c`.
No IDA session was opened; every decompile below is from that tree, every mod quote from the
source at the stated line numbers. Anything not quoted from one of those two places is listed
under **UNPROVEN**.

Verdict up front: **second pad possible — via the pad-id assignment hook already in the mod
plus a synthetic `XInputGetState` for that id only.** It is *conditional* on the engine actually
ticking a pad object for that id (see UNPROVEN #1–#2). The fallback (direct write of the puppet's
ground/controller state, already implemented as `DrivePuppetFromPad`) is proven to compile and is
the route the code comments call "Route B".

---

## 1. What the mod's virtual pad does today

### 1.1 The hook target: `XInputGetState`, patched through the EXE's IAT

`phase1.cpp:345-365`:

```cpp
static void PatchXInputIAT(void* target, void* replacement) {
    HMODULE mod = GetModuleHandleA(nullptr);
    ...
    for (; imp->Name; ++imp) {
        IMAGE_THUNK_DATA* thunk = (IMAGE_THUNK_DATA*)((char*)mod + imp->FirstThunk);
        for (; thunk->u1.Function; ++thunk) {
            if ((void*)thunk->u1.Function != target) continue;
            ...
                thunk->u1.Function = (ULONG_PTR)replacement;
```

`phase1.cpp:367-391`:

```cpp
void Phase1::InstallVirtualPadHook() {
    if (s_vpadInstalled) return;
    { if (GetPrivateProfileIntA("Coop", "VPadEnable", 0, Paths::Ini()) == 0) return; }
    HMODULE xi = GetModuleHandleA("xinput1_3.dll");
    if (!xi) xi = GetModuleHandleA("xinput1_4.dll");
    if (!xi) xi = GetModuleHandleA("xinput9_1_0.dll");
    if (!xi) return;                               // not loaded yet; caller retries
    void* p = (void*)GetProcAddress(xi, "XInputGetState");
    if (!p) return;
    s_realXInputGetState = (XInputGetStateFn)p;
    ...
    PatchXInputIAT(p, (void*)VPadGetState);
    InterlockedExchange(&s_vpadEnabled, 1);
    InterlockedExchange(&s_vpadInstalled, 1);
    L("[VPad] installed; reporting a connected pad at index 1\n");
}
```

So: it rewrites the **import thunk** of `XInputGetState` in the main module's IAT. It is not a
inline hook on the function body, and it does not touch `xinput1_3.dll` itself (the other IAT
slot in the process is unaffected). `dllmain.cpp:297,320` call it once before pad enumeration and
again in a retry loop while `VPadEnable=1`.

### 1.2 What it writes: a fixed synthetic XINPUT_STATE for index 1

`phase1.cpp:327-343`:

```cpp
static DWORD WINAPI VPadGetState(DWORD idx, void* st) {
    if (idx == 1 && s_vpadEnabled) {
        if (st) {
            memset(st, 0, 20);                                   // dwPacketNumber + XINPUT_GAMEPAD
            unsigned char* b = (unsigned char*)st;
            *(DWORD*)(b) = GetTickCount();                        // packet number
            if (s_vpadTest) {
                *(short*)(b + 8)  = 30000;                        // sThumbLY = forward
                *(short*)(b + 12) = 0;                            // sThumbRY
            }
        }
        if (s_vpadServeLog < 6) { ++s_vpadServeLog; L("[VPad] served synthetic pad 1 (test=%d)\n", s_vpadTest); }
        return 0;                                  // ERROR_SUCCESS
    }
    if (s_vpadAskLog < 12) { ++s_vpadAskLog; L("[VPad] engine polled pad %u\n", (unsigned)idx); }
    return s_realXInputGetState ? s_realXInputGetState(idx, st) : 1167;   // ERROR_DEVICE_NOT_CONNECTED
}
```

Facts, not interpretation:
- **Hard-coded index 1.** Any other index is forwarded untouched to the real function.
- It always reports **connected** (`return 0`) for index 1 while enabled, and zeroes the state
  every poll, so the packet number changes and the pad looks live-but-neutral.
- The optional stick is `sThumbLY = 30000` (`VPadTest=1`) — full forward on the left stick only.
- **There is no channel to inject a live vector.** `s_vpadTest` is read once from the ini at
  install time (`phase1.cpp:384`) and the state is a constant. Nothing in the code path writes
  `s_vpadTest` after install; `ToggleVirtualPad` explicitly leaves the pad neutral:
  `L("[Drive] puppet drive test -> %d  (virtual pad stays neutral: s_vpadTest=%d)\n" ...)`
  (`phase1.cpp:408`).

### 1.3 `ToggleVirtualPad` is not a pad toggle

`phase1.cpp:406-431` — the function flips `s_driveTest` and compares positions:

```cpp
void Phase1::ToggleVirtualPad() {
    s_driveTest ^= 1;
    L("[Drive] puppet drive test -> %d  (virtual pad stays neutral: s_vpadTest=%d)\n", s_driveTest, s_vpadTest);
    ...
    s_contEnt = g_padGatePuppet;
    s_contSamples = 10;                 // 10 samples x 60 frames = ~10 s
    s_posProbeFrames = 120;
```

and the actual driving is done by `DrivePuppetFromPad` (`phase1.cpp:436-452`) writing the
puppet's **ground data**, not a pad:

```cpp
    b->m_GroundData.m_DestHeading = fwd;
    b->m_GroundData.m_IsSet = true;
    b->m_GroundData.m_DestSpeedRatio = 1.0f;
```

### 1.4 The F3 "input probe" no longer dumps input state

`RequestInputProbe` exists (`phase1.cpp:5299`) but its consumer was repurposed — `phase1.cpp:8442`:

```cpp
    if (g_inputReq) { g_inputReq = 0; ShipEntityDiff(); }  // F3: ship entity field diff (hull HP hunt)
```

**There is no input-manager dump to recover.** The retired F3 hotkey now runs a ship entity
field diff; the pad layout was not preserved anywhere in the source. `phase1.h:22` still
documents it as `// hotkey handler (F3, any thread): queue an input-state probe next frame`,
which is stale. Any pad layout had to be re-derived from the binary — that is section 2.

---

## 2. The engine's pad model (decompiled)

### 2.1 `sub_744CF0` @ 0x744CF0 — `PlayerPadManager::GetUnusedPadID`

`C:\Users\Administrator\ac4-decomp\744CF0.c` (full body):

```c
// 0x744CF0  sub_744CF0  size=192
char __thiscall sub_744CF0(_DWORD *this, _BYTE *a2)
{
  ...
  sub_A062A0(0);
  sub_A0A790(&v11);                 // build the candidate id list (see 2.2)
  v3 = v11;
  v4 = &v11[HIWORD(v12)];           // end pointer of the small byte vector
  v5 = v11;
  if ( v11 == v4 )                  // empty candidate list
  {
LABEL_4:
    ...
    return 0;                       // FAILURE: *a2 NOT written
  }
  else
  {
    while ( *(this + (unsigned __int8)*v5) )   // slot occupied?
    {
      if ( ++v5 == v4 )
        goto LABEL_4;
    }
    *a2 = *v5;                      // first free slot id
    ...
    return 1;
  }
}
```

Model, all of it derived from the code above:
- `this` is an array of **slot pointers with 4-byte stride**: `*(this + id)` is the pad object for
  id `id`; `nullptr` = free. (`_DWORD *this`, indexed by an `unsigned __int8`.)
- Candidate ids are **not** `0..N` computed here — they come from `sub_A0A790`, which emits a
  byte vector; this function only walks that vector.
- **Failure returns 0 and leaves `*a2` unwritten.** The caller pre-zeroes, so "no free slot"
  silently means **id 0 = the local player's pad**. This is the exact collision the mod's
  comment at `phase1.cpp:8958` describes, and it is confirmed by the decompile.

### 2.2 `sub_A0A790` @ 0xA0A790 — the candidate id generator

```c
// 0xA0A790  sub_A0A790  size=161
unsigned int __thiscall sub_A0A790(unsigned int *this, int a2)
{
  ...
  v4 = sub_76BF10();
  v5 = *(this + 1);          // start id
  v12 = v5;
LABEL_3:
  ...                          // grow the byte vector
  *(_BYTE *)(v8 + v9 - 1) = v5;         // append candidate id
  while ( 1 )
  {
    result = (v5 + 1) / v11;
    v5 = (v5 + 1) % v11;                // wrap modulo v11 = sub_76BF10()
    if ( v5 == v12 ) return result;
    if ( (unsigned __int8)sub_A0D3C0(v5) )   // per-id filter
      goto LABEL_3;
  }
}
```

`sub_A0D3C0` @ 0xA0D3C0 is a one-line virtual call:

```c
int __thiscall sub_A0D3C0(_DWORD *this, int a2)
{
  return (*(int (__thiscall **)(_DWORD))(**(_DWORD **)(*(this + 3) + 4) + 288))(*(_DWORD *)(*(this + 3) + 4));
}
```

Note: `sub_A0D3C0` ignores `a2` in the decompile — the filter result does not depend on the
candidate id inside this body (either a mis-decompile of the vcall signature, or a genuine
"all ids pass" filter). **UNPROVEN which** (see #4). Consequence: the candidate set is
`0 .. (sub_76BF10()-1)` starting from `*(this+1)`, filtered by a per-id virtual, and
`sub_76BF10` decompiles as:

```c
// 0x76BF10  sub_76BF10  size=6
int sub_76BF10() { return 1; }
```

A wrap modulus of 1 makes the loop degenerate (`v5` becomes 0 after the first step, and the
`v5 == v12` exit only triggers for `v12 == 0`). This is either a 6-byte thunk the decompiler
resolved to a constant, or the real value is loaded elsewhere. **Do not build the design on
this number** — it is UNPROVEN #3.

### 2.3 `sub_18317F0` @ 0x18317F0 — the caller: pad id → player behaviour → pad record

`ac4-decomp\18317F0.c` (excerpt, the pad path):

```c
  v14 = *(_DWORD **)(*(_DWORD *)(v2 + 2040) + 4);      // the pad manager object
  LOBYTE(a2) = 0;
  sub_744CF0(v14, &a2);                                // -> pad id in a2 (0 if it failed)
  v18 = (int *)dword_2AC08B0;
  v5 = sub_79BEC0(a2);                                 // id -> pad NAME/key
  v17 = sub_79E120((int)v18, v5, v6);                  // look the pad record up
  if ( !v17 )
  {
    v15 = (char *)sub_79BEC0(a2);
    ...
    sub_407A00(&v19, "local");
    v17 = sub_7A2840((int)v18, v15, v16, (char *)1, &v19);   // CREATE a pad record "local"
    ...
  }
  ...
  v12 = a2;
  *(this + 63) = (unsigned __int8)a2;                  // the behaviour stores its pad id at +63
  sub_1B06CE0(v2, this + 76, v12);
  return sub_734500(v14, *(this + 2), (unsigned __int8)a2);
```

This answers "how a pad id maps to a player":
1. the pad id is chosen by `GetUnusedPadID` at registration time,
2. **if no pad record exists for that id, the engine constructs one named `"local"`** —
   ids are therefore *not* limited to hardware that XInput reported,
3. the id is written into the registering behaviour at **+63**,
4. the id is passed to `sub_1B06CE0` and `sub_734500` (registration/ownership).

### 2.4 `sub_A28A50` @ 0xA28A50 — per-pad device tick: where the XInput index lives

```c
  v2 = *(this + 1912);                                  // was connected last frame
  ...
  v4 = XInputGetState(*((_DWORD *)this + 472), &pState) == 0;   // pad index at this+1888
  *(this + 1912) = v4;
  v5 = v2 && !v4;   *(this + 1914) = v5;                // disconnect edge
  v6 = !v2 && v4;   *(this + 1913) = v6;                // connect edge
  if ( !v4 )
    return (*(int (__thiscall **)(char *))(*(_DWORD *)this + 284))(this);
  ...
  *((float *)this + 208) = (float)pState.Gamepad.sThumbLX * 0.000030518509;
  *((float *)this + 209) = (float)sThumbLY * 0.000030518509;
  *((float *)this + 212) = (float)sThumbRX * 0.000030518509;
  *((float *)this + 213) = (float)sThumbRY * 0.000030518509;
  *(this + 476) = sThumbRX;  *(this + 474) = sThumbLY;
```

So each pad object polls `XInputGetState(k)` where **k is a field of the pad object
(`+1888`)**, and converts the raw axes to `[-1,1]` floats at `+832..+852`. Injection at the
IAT therefore has to answer the *right index*, which is the pad object's field, not necessarily
the pad id — see 2.5.

### 2.5 `sub_A065D0` @ 0xA065D0 — the device scan / "which pad is connected"

```c
  v2 = *(_DWORD *)(this + 1904);                        // scan cursor
  if ( v2 >= *(_DWORD *)(this + 1908) ) { ... }          // count exhausted -> fall back
  v3 = 560 * v2;
  while ( XInputGetState(*(_DWORD *)(v3 + *(_DWORD *)(this + 1896) + 532), &pState) )
  {
    ++v2;  v3 += 560;
    if ( v2 >= *(_DWORD *)(this + 1908) ) goto LABEL_5;
  }
  if ( v2 < *(unsigned __int16 *)(this + 1902) )
  {
    v8 = *(_DWORD *)(this + 1896);
    *(_DWORD *)(this + 1892) = v2;                       // "current pad" index
    v9 = *(_DWORD *)(560 * v2 + v8 + 4);                 // descriptor type
    if ( v9 != 3 && v9 != 4 ) { v10 = 0; goto LABEL_23; }
LABEL_22:
    v10 = 1;
```

Facts:
- Devices are a **fixed array of 560-byte descriptors** at `*(this+1896)`; count at `+1908`,
  capacity (a WORD) at `+1902`; each descriptor holds its **XInput index at +532** and a type at
  **+4** (values 3 and 4 are treated as "real pad").
- The scan **stops at the first descriptor whose `XInputGetState(index)` succeeds** — i.e. the
  engine's notion of "the connected pad" is the first hit in that array, and a synthetic success
  for a lower index would win the scan.

---

## 3. Can a second synthetic pad id be created/assigned?

**Yes — with the mechanism the mod already has, provided two conditions hold (UNPROVEN #1,#2).**

Evidence for "yes":
- Pad ids are **slots in a manager array**, and `sub_18317F0` **creates a pad record on demand**
  for an id it has never seen (`sub_7A2840(..., "local", ...)`), so an id does not have to
  correspond to a real controller.
- The mod already forces a free slot: `MyGetUnusedPadID` (`phase1.cpp:8963-8975`) scans the same
  array for a null pointer and returns it. That is the documented "own pad slot" path — it is
  live, gated only on `g_blockReg`, not on `LegacyPadIdHook` (which gates installation).
- The per-pad device tick reads its XInput index from the pad object (`+1888`), and the IAT hook
  can answer any index — the mechanism for "this slot sees our vector" already exists, it is only
  hard-coded to `1` and to a constant value.

Evidence for "conditional":
- The engine must have a **pad object** for the chosen id that gets ticked by `sub_A28A50`;
  creating the pad *record* (`sub_7A2840`) is not the same object. Nothing in the code read so far
  proves a pad object is constructed for an id that XInput never reported.
- `sub_A065D0`'s scan reads the **descriptor array built at init**; a synthetic pad is only
  visible to the scan if `XInputGetState` succeeds for the descriptor's own index — which it will
  if we answer that index.

**Safe slot range**: `0` is the local player — never assign it. `1` is the first free slot after
the player and is what the mod currently uses. XInput itself only supports user indices `0..3`
(`XUSER_MAX_COUNT`), so an id above 3 has no device tick and is not useful for input. The
manager array itself has at least 8 entries (the detour scans `i < 8`), but ids `≥4` have no
XInput index behind them.

**If not possible**: the alternative is exactly what `DrivePuppetFromPad` does — write the
puppet's **ground/controller state** directly (`m_GroundData.m_DestHeading`,
`m_IsSet`, `m_DestSpeedRatio`), or the analogous fields in the puppet's `Human`
controller-input struct. That never touches the pad manager or XInput and cannot collide with the
local player's input. It is also the only path proven to compile in this source (the virtual pad
has never been enabled in a shipped ini: every `dist/**/AC4Coop.ini` has `VPadEnable=0`).

---

## 4. Minimal safe mechanism

1. **Keep the slot assignment** (`InstallGetUnusedPadHook`). It is already gated by
   `g_blockReg`, which is set only around `TrySpawnPuppet` (`phase1.cpp:557`) and cleared on
   despawn (`phase1.cpp:1670`) — so the real player's registration never sees a forced id.
   Tighten it to: **return a slot only if `id >= 1` and the slot is null; if no such slot exists,
   return the original function's result / fail the spawn — never fall through to id 0.**
   `phase1.cpp:8958` already records that the fall-through is what hijacks the player's pad.
2. **Remember the chosen id** (`g_puppetPadId`) instead of re-deriving it, and log it.
3. **Serve synthetic state only for `idx == g_puppetPadId`**, and only while the relay is armed.
   The index must be the value the engine actually polls — verify with the existing log line
   `"[VPad] engine polled pad %u\n"` (`phase1.cpp:341`, capped at 12 lines). If index 1 is never
   polled, the engine has no pad object for it and the whole route is dead (fall back to §3
   alternative).
4. **Gate** on a dedicated key with default 0 (do **not** reuse `VPadEnable`, which is documented
   test scaffolding: `HOOK-TABLE.md` #16, `HANDOFF-STATE.md:45`). e.g. `[Coop] InputRelay=0`.
   Additionally require `g_puppet && g_puppetPadId != localPadId`.
5. **Never serve state for the local player's id.** Read it from the player behaviour's **+63**
   (the field `sub_18317F0` writes: `*(this + 63) = (unsigned __int8)a2;`) and compare.
6. **Fail closed**: if the real `XInputGetState` returns `ERROR_DEVICE_NOT_CONNECTED` for the
   puppet id, report connected only when the puppet exists; otherwise forward.

What breaks if the id collides with the real pad:
- `sub_744CF0` returns 0 on "no free slot" **without writing `*a2`**, and the caller
  pre-zeroes — the puppet silently registers on pad 0.
- With a shared id, `sub_79E120` returns the *player's* pad record, so both behaviours read the
  same pad state; the puppet's actions are the player's (the failure recorded in
  `ops/COOP-FEATURES.md:36`).
- If we then also injected synthetic state on that index, we would overwrite the **real** pad's
  state for the local player — i.e. the mod would drive the player, not the puppet. That is why
  the "never serve the local id" guard is mandatory, and why the id must be captured and
  asserted, not assumed.

---

## 5. UNPROVEN (do not build on these without a live probe)

1. **Whether the engine ticks a pad object for a forced id (e.g. 1) in single-player.** No
   decompiled evidence of a constructor for the pad object keyed by a forced id; `sub_7A2840`
   creates a *record*, not proven to be the same object as the `sub_A28A50` pad.
2. **Whether the engine polls `XInputGetState(1)` at all.** `"[VPad] engine polled pad %u"`
   has no captured log in the repo (searched `ops/`, `ops/evidence/`, `*.md` — no hits). Until a
   log shows `engine polled pad 1`, the virtual-pad route is unverified. This is the single
   cheapest experiment: run with `VPadEnable=1` and read the log.
3. **`sub_76BF10` returning 1** — degenerate modulus in `sub_A0A790`; the real candidate-set size
   is unknown. If the set is really `{0}` only, `GetUnusedPadID` can *never* return 1 and the
   mod's forced-slot detour is the only reason a second id exists at all (which is consistent with
   `LegacyPadIdHook` being required by the spawn path).
4. **`sub_A0D3C0` ignoring its `a2` argument** — mis-decompile of a `__thiscall` vcall signature,
   or a genuine all-pass filter. Affects whether `{1}` is in the candidate set.
5. **The mapping id → XInput index for a synthesized pad.** `sub_A28A50` polls `this+1888`
   (pad object), while `sub_A065D0` polls `descriptor+532`; whether the pad id (the manager slot),
   the pad object's index, and the descriptor's index are the same number is not proven.
6. **`GetUnusedPadID`'s exact class/owner.** The mod names it `PlayerPadManager`; the decompile
   only shows `*(*(a2+2040)+4)` as `this`. The name comes from the mod's comment
   (`phase1.cpp:8953`), not from the binary.
7. **`sub_18317F0` = `BhvAssassin::AddToWorldInternal`** — again the mod's comment
   (`phase1.cpp:8958`, `9150`), not a symbol from the binary.
8. **Behaviour of ids ≥ 4.** XInput supports 0..3; the manager array accepts at least 0..7. No
   evidence either way on what the engine does with a pad id above the XInput range.
