# Marker API — minimal call surface (H1 + H2)

Status: **mechanism proven; one semantic gap.** Every argument of every function in the chain is
established from its body, the event name literal is resolved (`L"Call"` @ `0x1E53120`), and the
`this` provenance is proven from the per-frame HUD caller. What is *not* established is what
`SendEvent("Call", …)` is consumed by (script VM vs network) and the meaning of the four magic
constants `8, 100, 7, 1` — see UNPROVEN.

Consequence for H2: the call sequence below is **implementable**, but the icon it produces is a
**2-D map/compass icon** refreshed per frame, with no Z and no user-chosen name. A 3-D world
marker for a remote player is not what this path provides.

Binary: `AC4BFSP.exe` (imagebase `0x400000`), IDB `AC4BFSP.exe.i64`, IDA session `664e2c56`.
Decompiled tree `C:\Users\Administrator\ac4-decomp\<VA>.c`. Decomp-tree addresses were
re-checked against the live IDB (`disasm 0x14D8EA0` → label `sub_14D8EA0` at the same EA,
same prologue `sub esp, 174h`), so the tree and the IDB line up.

---

## 0. Correction to the leads

Three of the four "verified leads" in the dispatch are wrong as written. Quoting the bodies:

* **`sub_7FE9A0` is not a marker dispatcher.** It is the *immediate-delivery sink* of
  `sub_801560`. Proof is `sub_801560`'s else-branch:

  ```c
  // 0x801560  sub_801560  size=292
  void __thiscall sub_801560(int this, wchar_t *Source, char *a3, char (__thiscall *a4)(int this))
  {
    if ( *(_DWORD *)(this + 8) == 5 || *(_BYTE *)(*(_DWORD *)(this + 40) + 187) )
    {
      ...                                   // queue the event (sub_7F70D0)
      sub_7F70D0(v15, Source, a3, (int)a4);
      ...
    }
    else
    {
      sub_8014F0(this);
      sub_7FE9A0(*(_DWORD **)(this + 40), Source, (int)a3, (int)a4);
    }
  }
  ```

  So the calling convention of the real entry point is
  **`sub_801560(manager, eventName, nargs, args)`**, and `sub_7FE9A0(manager, name, nargs, args)`
  is what happens when the event is *not* deferred.

* **The `0x14DB680 -> 0x14DB5A0 -> 0x14D8EA0` chain is the map/compass icon path, not a 3D
  world marker.** Its own call site supplies `L"setMap"` and its icon names are
  `L"MapIcon_Player"` / `L"MapIcon_Custom"`. It re-sends a *2-float projected* coordinate,
  not a world vector.

* **`0x1223790` does not take a position and is not an add.** It is a virtual (its only xref is
  the data xref `0x26A2770`, a vtable slot) that sends a 2-string event.

What the leads get right: `0x1223790` does consume *another* object's name string
(`*((_DWORD *)this + 29)` → `+72`), and the template chain does build a positioned,
name-bearing icon.

---

## 1. `sub_7FE9A0` — the event sink (VA 0x7FE9A0)

Signature as decompiled:

```c
// 0x7FE9A0  sub_7FE9A0  size=1376
void __thiscall sub_7FE9A0(_DWORD *this, const unsigned __int16 *a2, int a3, int a4)
```

`this` = manager object, `a2` = **wide** event name, `a3` = argument count, `a4` = pointer to an
array of argument words.

Guards (all three must pass or nothing is sent — silently):

```c
  if ( *(this + 27) )
  {
    sub_ABFE50(v54, a2, a3, a4);
    if ( *(_BYTE *)(dword_2AC3FB0 + 33) )
    {
      v4 = 0;
      while ( wcscmp(a2, (&off_27BEEA8)[v4]) )
      {
        if ( (unsigned int)++v4 >= 1 )
        {
```

`off_27BEEA8` holds `0x1E73478`; the `wcscmp` loop terminates at `v4 >= 1`, i.e. **the name is
compared against exactly one string**, and if it matches, the loop falls through and *nothing is
emitted*. `get_string 0x1E73478` → **`FirePadStickChanged`** — a gamepad-input event. So the only
name this immediate path deliberately drops is unrelated to icons; marker/icon events are not
filtered here.

Argument marshalling (this is the structure a marker uses — a flat, length-prefixed argument
array, each word formatted into the wire string):

```c
          for ( i = 0; i < (unsigned __int16)a3; ++i )
          {
            ...
            v23 = *(char **)(a4 + 4 * i);
            if ( v23 )
            {
              v24 = v23;
              do { v25 = *(_WORD *)v24; v24 += 2; } while ( v25 );
              v26 = ((v24 - v23) >> 1) - 1;
```

Each `a4[i]` is a `wchar_t*` (the loop walks it 2 bytes at a time). **Count is truncated to
16 bits** (`(unsigned __int16)a3`) — a hard limit of 65535 args, irrelevant here but worth knowing.

It ends by appending `unk_1E73438`, whose bytes are `")"` (`get_string 0x1E73438` → `")"`), i.e.
the buffer is a `SendEvent("name", "arg", ...)` text form.

**Nothing in `sub_7FE9A0` dispatches on a marker id.** There is no id in the signature.

---

## 2. `sub_1223790` — the marker-record virtual (VA 0x1223790)

```c
// 0x1223790  sub_1223790  size=268
void __thiscall sub_1223790(char *this, _DWORD *a2, char a3)
{
  ...
  v9 = dword_2AC40EC;
  v10 = 1;
  v11 = 0;
  sub_FA0450(&v9, -1, 0x1Eu);
  v4 = *((_DWORD *)this + 29);
  v5 = v11;
  if ( v4 )
  {
    v6 = v4 + 72;
  }
  else
  {
    ...                                  // build an empty wstring
    v6 = v5 + 12;
  }
  v12[0] = this + 72;
  v12[1] = v6;
  sub_7FE9A0(a2, (const unsigned __int16 *)&off_26A37A8, 2, (int)v12);
```

Read strictly off the body:

* `this + 72` is used as a `wchar_t*` **directly** → an inline wide string inside the record.
* `*((_DWORD *)this + 29)` (offset **+116**) is a pointer to another record; that record's own
  inline string at `+72` becomes argument 2. When the pointer is null, an empty string is sent.
* So the event is `SendEvent(<name at off_26A37A8>, <this->name>, <other->name>)` — **two strings,
  no position, no id**.
* `this + 72` sits in the same layout family as the icon path (`sub_14DB5A0` also reads floats at
  `this + 40` / `this + 44`; `sub_1223790` writes `*((_DWORD *)this + 10)` / `+ 11` = `+40` / `+44`
  from `dword_2ABEB94` / `dword_2ABEB98`). Same record shape, different subsystem.

The `a3` flag block is bookkeeping, quoted for completeness:

```c
  if ( a3 )
  {
    v7 = *(int (__thiscall **)(char *))(*(_DWORD *)this + 96);
    *(this + 68) |= 1u;
    *((_DWORD *)this + 12) = v7(this);
    ...
    *((_DWORD *)this + 16) &= 0xFF81FFFF;
    *(_WORD *)(this + 69) = 25600;
  }
```

Note `*(_DWORD *)this + 96` — a **vtable call**, consistent with `0x1223790`'s only xref being
data (`0x26A2770`).

**This link of the chain cannot be turned into "add a marker at P".** It has no position
argument and no id argument. Its role is rename/link/remove of a record. The dispatch's
statement that it "takes another entity's marker id" is only true in the weak sense that it
dereferences `+116` and reads `+72` from it.

---

## 3. The template chain — `0x14DB680 -> 0x14DB5A0 -> 0x14D8EA0`

### 3.1 `0x14DB680` — the per-frame *player* icon rebuild

```c
// 0x14DB680  sub_14DB680  size=753
int __usercall sub_14DB680@<eax>(int a1@<ecx>, wchar_t *a2@<ebp>)
{
  ...
  v3 = sub_139FBD0(&v32.m128_i8[8]);
  v4 = (wchar_t *)L"MapIcon_Player";
  if ( *(int **)v3 != &dword_4DD5F8C )
    v4 = sub_A2A930((wchar_t *)L"0x%016llx_%u", *(_DWORD *)(*(_DWORD *)v3 + 12), *(_DWORD *)(*(_DWORD *)v3 + 16), v3[4]);
  sub_59E9C0(*(const WCHAR ***)(a1 + 4), (int)L"removeIcon", v4);
```

Then, after a per-entity filter, it re-adds:

```c
        sub_14DB5A0(a1, (int)v22, v28, v29, &v31.m128_f32[1], v30, 8, 100, 7, 1);
```

Key facts, all from the shown lines:

* The icon name is *derived from a handle*, not passed in: `L"MapIcon_Player"` when the handle's
  leading pointer is `&dword_4DD5F8C`, otherwise `"0x%016llx_%u"` of `*(handle)+12`
  (low dword), `*(handle)+16` (high dword) and `handle[4]` (byte). `dword_4DD5F8C`'s value is
  `0` (`get_global_value`), i.e. the "is local player" test is **address identity**, not a value.
* It **removes** then **re-adds** the same icon name every frame. There is no registration step
  and no id passed through the event.
* `a1` is the map/HUD controller; `*(a1 + 4)` is the icon subsystem.
* The position handed on is `&v31.m128_f32[1]` where `v31 = *sub_413460(v6, &v31)` (an entity
  transform fetch) after `v31.m128_i32[1] = v31.m128_i32[0]` and a 64-bit re-alignment of lanes.
  The float pair is a **world-space X,Y** taken from that transform.

### 3.2 `0x14DB5A0` — world→map mapping, then forward (VA 0x14DB5A0, full body)

```c
// 0x14DB5A0  sub_14DB5A0  size=218
void __thiscall sub_14DB5A0(int this, int a2, int a3, int a4, float *a5, float a6, int a7, int a8, int a9, char a10)
{
  ...
  v18 = *a5;
  v19 = a5[1];
  v11 = sub_10194B0(v16, this + 28, &v18);
  sub_10314B0(v11, v17);
  v12 = *(int **)a2;
  v13 = v17[0] - *(float *)(this + 40);
  v14 = v17[1] - *(float *)(this + 44);
  v18 = v13;
  v19 = v14;
  v15 = (wchar_t *)L"MapIcon_Player";
  if ( v12 != &dword_4DD5F8C )
  {
    v15 = sub_A2A930((wchar_t *)L"0x%016llx_%u", v12[3], v12[4], *(unsigned __int8 *)(a2 + 4));
    v13 = v18;
    v14 = v19;
  }
  sub_14D8EA0(*(_DWORD **)(this + 4), (int)&off_26CBC10, (char *)v15, a3, v13, v14, a4, a7, a9, a8, a6, a10);
}
```

**Argument order is proven by this body, not by annotation:**

| # | name | type | proof in body |
|---|------|------|----------------|
| 0 | `this` | controller | `this + 28` (transform), `this + 40/44` (origin), `*(this + 4)` (icon subsystem) |
| 1 | `a2` | handle* (20-byte record) | `*(int **)a2` compared to `&dword_4DD5F8C`; `*(u8 *)(a2 + 4)`; guid via `v12[3]`,`v12[4]` |
| 2 | `a3` | `wchar_t*` | forwarded raw into `sub_14D8EA0` param 3 |
| 3 | `a4` | `wchar_t*` | forwarded raw into `sub_14D8EA0` param 6 |
| 4 | `a5` | `float*` → (X,Y) | `v18 = *a5; v19 = a5[1];` fed to the projection |
| 5 | `a6` | `float` (degrees) | forwarded as the 11th arg of `sub_14D8EA0`; caller passes `v34 = v10 * 180.0 * 0.31830987` (rad→deg) |
| 6 | `a7` | int | forwarded to `sub_14D8EA0` param 7 |
| 7 | `a8` | int | forwarded, swapped to param 9 |
| 8 | `a9` | int | forwarded, swapped to param 8 |
| 9 | `a10` | char/bool | forwarded to param 11 (last) |

Note the **7/8 swap** in the tail call: `a7`→`a7`, `a9`→`a8`, `a8`→`a9`. Getting this backwards
would silently change two flags, so any wrapper must copy the tail call exactly.

`sub_10194B0` / `sub_10314B0` consume `this + 28` and produce the two floats that get
`this + 40` / `this + 44` subtracted — i.e. the result handed to `sub_14D8EA0` is
**map-relative**, not world. That is why the correct entry point for a world position is
`sub_14DB5A0`, not `sub_14D8EA0`.

### 3.3 `0x14D8EA0` — the 12-argument event (VA 0x14D8EA0)

```c
// 0x14D8EA0  sub_14D8EA0  size=1222
void __thiscall sub_14D8EA0(_DWORD *this, int a2, char *Src, int a4, float a5, float a6,
                            int a7, int a8, int a9, int a10, float a11, char a12)
{
  ...
  v55 = this;
  if ( *(this + 7) )
  {
```

Argument marshalling, in order — each line is one entry of the outgoing 12-slot array:

```c
    sub_5A6650((int)&v22, Src);                 // v53[2]  <- Src      (icon name)
    v56[1](&v56, a4);                            // v53[3]  <- a4       (string)
    sub_1084FF0(&a5, (int)&v37);                 // v53[4]  <- a5       (float)
    sub_1084FF0(&a6, (int)&v45);                 // v53[5]  <- a6       (float)
    v60[1](&v60, a7);                            // v53[6]  <- a7
    sub_FA4140(&a8, (int)&v33);                  // v53[7]  <- a8       (int)
    sub_7FC280(&a9, (int)&v25);                  // v53[8]  <- a9
    sub_FA4140(&a10, (int)&v49);                 // v53[9]  <- a10      (int)
    sub_1084FF0(&a11, (int)&v29);                // v53[10] <- a11      (float)
    sub_5A8E30((int)&off_1E530EC, &a12, (int)&v41); // v54  <- a12      (bool)
```

and the head of the array:

```c
    v12 = (const WCHAR *)v55[7];
    if ( !v12 )
      v12 = &Default;
    v53[0] = (int)v12;      // arg 0: call-target string (v55[7] == this+28)
    v53[1] = a2;            // arg 1: verb pointer
    v53[2] = (int)v13;      // arg 2: icon name string
    ...
    sub_801560((int)v55, (wchar_t *)aCa_3, (char *)0xC, (char (__thiscall *)(int))v53);
```

`aCa_3` is **L"Call"**, at VA `0x1E53120`. Proven three ways at the call site
(`search_text "sub_801560"` → `0x14D9148`, live IDB):

```
14d913d  lea     eax, [ebp-74h]        ; v53, the 12-slot argument array
14d9140  push    eax
14d9141  push    0Ch                  ; nargs = 12
14d9143  push    offset off_1E53120   ; Source = the event name
14d9148  call    sub_801560
```

and the bytes at `0x1E53120` (read from the PE, `.rdata` file offset `0x1A51F20`):

```
43 00 61 00 6C 00 6C 00 00 00      -> L"Call"
```

So the engine's icon path is `SendEvent("Call", <target>, "addIcon"/"removeIcon", <iconName>, ...)`.
`a2` (= `&off_26CBC10`, L"ad…") is the **verb**, not a marker type.

**Full proven argument vector of the event** (this is the wire shape the mod has to honour):

```
SendEvent( L"Call",
           arg0  = v55[7]                   (wchar*, the call target, falls back to &Default)
           arg1  = verb                     (wchar*; here &off_26CBC10 = L"ad…")
           arg2  = iconName                 (wchar*)
           arg3  = a4                       (wchar*)
           arg4  = a5                       (float, X, map-relative)
           arg5  = a6                       (float, Y, map-relative)
           arg6  = a7                       (variant, from int a7)
           arg7  = a8                       (int)
           arg8  = a9                       (variant)
           arg9  = a10                      (int)
           arg10 = a11                      (float, degrees)
           arg11 = a12                      (bool) )
```

`0xC` = 12, matching the 12 slots.

### 3.4 The verb string — only `L"ad"` was actually read

`0x14DB669` in the live IDB:

```
.text:014DB669                 push    offset off_26CBC10
```

Raw bytes at `0x26CBC10` (`get_global_value`): `0x640061` → `L"ad"`, i.e. UTF-16 `a`,`d`.
The sibling call in `0x14DB680` passes `L"removeIcon"` (`push` site `sub_59E9C0(..., (int)L"removeIcon", v4)`),
and both go through the *same* event with the same 3-argument shape
(`sub_59E9C0` → `sub_801560(…, 3, {group, verb, iconName})`).

So the event is a **verb-based icon command**, not a marker-type command: `arg1` carries a verb
string, `arg2` carries the icon's *name*.

Caveat, stated deliberately: at `0x26CBC10` I read **only** the first dword, `0x640061` = `a`,`d`.
The rest of that literal was **not** read, so `L"addIcon"` is a reasonable completion from the
sibling `L"removeIcon"` but is **not proven**. Treat the verb as "a wide string beginning with
`ad`" until the remaining bytes are dumped (same PE-offset method used in 3.3).

### 3.5 Byte-level confirmation of the wide strings

`get_global_value` returning byte arrays:

```
0x26CBE38  0x73 0x0 0x65 0x0 0x74 0x0 0x4d 0x0 0x61 0x0 0x70 0x0 0x0 0x0   -> L"setMap"
0x2698480  ... 0x72 0x0 0x65 0x0 0x6d 0x0 0x6f 0x0 0x76 0x0 0x65 0x0 ...   -> L"removeIcon"
0x26CB2C0  0x4900700061004d                                             -> L"MapI..."
```

All UTF-16. `find_regex` also lists `MapIcon_Player` at `0x26CB2C0` and `MapIcon_Custom` at
`0x26E1978`.

---

## 4. Who is `this`, and from where

The containing routine of `0x14DD365` (live IDB, `disasm 0x14DD300`) is the per-frame HUD/map
update:

```
14dd31b  mov     ecx, [esi+4]
14dd31e  push    eax
14dd31f  sub     esp, 1Ch
14dd322  movss   dword ptr [esp+18h], xmm2
...
14dd34b  push    offset aSetmap; "setMap"
14dd350  call    sub_14D88D0
14dd357  call    sub_14DB350        (ecx = esi)
14dd35e  call    sub_14D7C80        (ecx = esi)
14dd365  call    sub_14DB680        (ecx = esi)
14dd36e  call    sub_14DBDB0        (ecx = esi, push 1)
```

Therefore:

```
controller   = esi                  (the map/HUD object updated once per frame)
iconMgr      = *(controller + 4)    (used as `this` by sub_14D8EA0)
groupName    = *(iconMgr + 7)
```

`sub_14D8EA0`'s first guard is on `*(this + 7)`, i.e. **the group name must already be set on the
icon subsystem**; if the subsystem has not been initialised, the call is a silent no-op.

---

## 5. Minimum call sequence for "marker at world P for entity E"

```c
// prerequisites (harvested, not constructed)
controller = <the object whose per-frame update contains 0x14DD31B..0x14DD379>;
iconMgr    = *(void**)((char*)controller + 4);
// requires *(void**)((char*)iconMgr + 28) != NULL   (sub_14D8EA0's `if ( *(this + 7) )`)

// 1. handle for E: 20-byte record, layout observed from 14DB680 / 14DB5A0
//    +0  : void*  tag        (== 0x4DD5F8C means "local player" -> forced icon name MapIcon_Player)
//    +4  : u8     variant
//    +8  : padding
//    +12 : u32    guidLo     (read via  *(int**)handle + 3 )
//    +16 : u32    guidHi     (read via  *(int**)handle + 4 )
float worldXY[2] = { P.x, P.y };

// 2. (optional but canonical) drop the previous frame's icon with the same name
sub_59E9C0(iconMgr, L"removeIcon", iconName);

// 3. add
sub_14DB5A0(controller,
            &handleE,      // a2
            nameLine1,     // a3   wchar*
            nameLine2,     // a4   wchar*
            worldXY,       // a5   float[2] world X,Y
            headingDeg,    // a6   float, degrees
            8,             // a7
            100,           // a8
            7,             // a9
            1);            // a10  bool
```

The icon name is **not** an argument. It is derived inside `sub_14DB5A0`:
`L"MapIcon_Player"` when `*(void**)handle == (void*)0x4DD5F8C`, otherwise
`"0x%016llx_%u"` of `(guidHi:guidLo, variant)`. Two remote entities therefore get stable,
collision-free names automatically, and passing a made-up name is not possible through this
entry point.

`8`, `100`, `7`, `1` are the constants the local-player path uses (`sub_14DB680` line quoted in
3.1). Their meanings are not recovered — see UNPROVEN #4.

---

## 6. `PLAYER_MARKER_ADD` vs a generic marker

There is **no evidence in this binary for a `PLAYER_MARKER_ADD` event**. What exists is an icon
*name*, `L"MapIcon_Player"`, hard-coded at `0x14DB680` and `0x14DB5A0`, selected by the identity
test `== &dword_4DD5F8C`.

Difference that matters for H2:

| | local player | another player |
|---|---|---|
| icon name | forced `L"MapIcon_Player"` | generated `"0x%016llx_%u"` from handle |
| how many icons | exactly one (a singleton; remove+add each frame) | one per distinct handle |
| how selected | handle's tag word `== 0x4DD5F8C` | any other tag |

So for another player you must **not** route through the `MapIcon_Player` branch: passing the
remote entity's real handle gives it its own generated name, which is what you want. Passing a
fake handle whose tag is `0x4DD5F8C` would fight the local player's icon for the same slot
(same name → the per-frame `removeIcon` of one side deletes the other side's icon).

`MapIcon_Custom` (`0x26E1978`) exists in the string table but I did not find a code path that
emits it — UNPROVEN #5.

---

## 7. Safety — what makes this unsafe to call from the mod

1. **Silent drops, not errors.** Three guards gate delivery:
   `if ( *(this + 27) )` and `if ( *(_BYTE *)(dword_2AC3FB0 + 33) )` in `sub_7FE9A0`;
   `if ( *(this + 7) )` in `sub_14D8EA0`. Any of them false → the icon simply never appears,
   with no return value and no log.
2. **One name is deliberately filtered.** The `wcscmp(a2, (&off_27BEEA8)[v4])` loop in
   `sub_7FE9A0` suppresses the event whose name equals `L"FirePadStickChanged"` (`0x1E73478`).
   That is a pad-input event, so icons are not affected — but it shows the sink can and does drop
   events by name.
3. **Queue vs immediate depends on object state.** `sub_801560` chooses the deferred branch when
   `*(this + 8) == 5 || *(_BYTE *)(*(this + 40) + 187)`. The deferred branch appends into
   `*(this + 44)` with `*(u16 *)(this + 50)` as the count and a `* 4` stride, growing with
   `sub_A09AB0` — plain, non-atomic mutations:

   ```c
   v9 = *(_DWORD *)(this + 44);
   v11 = *(unsigned __int16 *)(this + 50) + 1;
   *(_WORD *)(this + 50) = v11;
   *(_DWORD *)(v9 + 4 * v11 - 4) = v10;
   ```

   **Call it on the thread that runs the HUD/map update** (the routine containing `0x14DD365`).
   Off-thread calls race the count and the array. Thread affinity is not asserted anywhere in
   these bodies — it is inferred from the append being unlocked; treat it as a requirement until
   probed.
4. **Needs live HUD state, not an asset id.** No marker asset has to be *registered*: the name
   is generated and re-sent every frame, and the local player's icon is `removeIcon` +
   `addIcon` per frame. The cost is that the icon must be refreshed continuously; a one-shot call
   is not proven to persist.
5. **`sub_14D8EA0` takes map-relative coords, not world coords.** Calling it directly with a
   world position places the icon at the wrong location (the `- this+40 / - this+44` and the
   `sub_10194B0` transform would be skipped). Only `sub_14DB5A0` accepts world X,Y.
6. **No Z.** The whole chain is two floats (`v18 = *a5; v19 = a5[1];`). Height, if any, is
   resolved inside the map/HUD layer. A 3D world marker cannot be produced through this path as
   it stands.
7. `sub_7FE9A0` truncates the arg count to 16 bits and formats every arg into a text buffer —
   this is a text/event pipe, so per-frame use has a string-allocation cost (visible in
   `sub_14D8EA0` as twelve `operator new`/`operator delete` pairs per call).

---

## 8. UNPROVEN

1. **~~The event name literal `aCa_3`.~~ RESOLVED this pass.** It is **L"Call"** at `0x1E53120`
   (call site `0x14D9148`, bytes `43 00 61 00 6C 00 6C 00 00 00`). Two earlier disasm windows
   missed it because the call sits at `0x14D9148`, far earlier in the 1222-byte body than the
   cleanup code. What is *not* proven is the semantic role of the name: whether `SendEvent("Call", …)`
   is consumed by the script VM (i.e. `arg0` is a script entry point) or by the network layer.
   `sub_7F70D0` (the deferred branch) and the consumer of `0x1E53120` were not read.
2. **~~`0x1E73478`~~ RESOLVED.** It is **L"FirePadStickChanged"**, so the sole name filter in
   `sub_7FE9A0` is a gamepad event and does not touch icons.
3. **The 20-byte handle's true type.** Field offsets are proven (`+0` tag ptr, `+4` u8,
   `+12`/`+16` guid dwords) but the producer (`sub_139FBD0`) was not decompiled, and the
   `*(int**)handle + 12/+16` read means the guid lives in the *tagged* object, not in the handle
   itself. Do not hand-roll this struct until `sub_139FBD0` is read.
4. **The four constants `8, 100, 7, 1`** — meanings unknown (size / range / priority / visible?).
   Copy them verbatim from the local-player call rather than inventing values.
5. **`MapIcon_Custom`** (`0x26E1978`) — no emitting code path found; unknown whether it is meant
   for remote players.
6. **Persistence / one-shot behaviour** — never observed, because the only known caller rebuilds
   the icon every frame.
7. **`sub_1223790`'s semantic label** (add/remove/rename/link) — the body sends
   `(this->name, other->name)` and the caller is a vtable slot at `0x26A2770`; the vtable's
   owner was not identified.
8. **Whether `sub_59E9C0`'s `removeIcon` is required before `addIcon`.** It is what the engine
   does every frame; whether `addIcon` alone replaces an existing same-named icon is unproven.
