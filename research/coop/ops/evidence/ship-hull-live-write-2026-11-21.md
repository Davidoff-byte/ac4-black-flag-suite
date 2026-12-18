# Live ship hull: who writes `GcLShip+0xD0`, and why a raw write is undone

Date: 2026-11-21. IDA Pro 9.3 (idalib, MCP), session `61531770`, database `AC4BFSP.exe.i64`
(imagebase `0x400000`, module `AC4BFSP.exe`). Static only — no build, no run, `ref/AC4Coop*` untouched.

**Binary scope (rule 4):** every statement and every negative below covers **`AC4BFSP.exe` only**.
`AC4BFMP.exe` was **not** opened in this session; a claim about "the engine" would need both.

Verified ground truth carried in (not re-derived): `GcLShip` vtable `0x026A34E8`, class id
`1961215795`, size `0xB70`; `+0xD0` (208) = current hull, `+0xB4` (180) = max hull; getters
`vtable+0x1B4 = 0x0121F1A0` (`fld dword ptr [ecx+0D0h]`) and `vtable+0x1B8 = 0x0121F170`
(`fld dword ptr [ecx+0B4h]`). Both slots re-confirmed by dumping `0x026A34E8` this session
(`+0x1B4 -> 0x0121F1A0`, `+0x1B8 -> 0x0121F170`, and `+0x14 -> 0x011E94C0`, the class-info accessor
that identifies the vtable).

## 0. Short answer

**Verdict (C).** `+0xD0` is authoritative — nothing else in the binary owns the value — **but only
while the ship's regeneration gate says so.** The restore-to-max is **regeneration** in
`sub_1211EE0` (`0x1211EE0`), which computes `max * rate * dt + current`, clamps to
`+0xD4` (`HealthRegenerationStateThreshold`, set to **-1.0** in the top band, which means
*"no cap → regenerate to max"*), and writes through **GcLShip vtable slot `0x12C` = `sub_1225A10`**.
Writing `+0xD0` raw makes `current != max`, which *arms* that path; the engine then pulls it straight
back to `+0xB4`.

- restore-to-max function: **`sub_1211EE0`** (`0x1211EE0`), regen updater, writes via slot `0x12C`.
- the callable a mod should use: **`0x1225A10`** — `void __thiscall f(GcLShip *this /*ecx*/, float newHull /*stack*/)`,
  also reachable as `(*(void (__thiscall **)(void *, float))((*(void ***)ship)[0x12C / 4]))(ship, v)`.
- why the raw write is undone: `sub_1211EE0` regenerates `max * rate * dt` per update and clamps to
  max because `sub_1220B60` (called by the setter) sets `+0xD4 = -1.0` for a healthy ship.

## 1. Writers of `GcLShip+0xD0` — the sweep

Method: byte-pattern sweep of the whole image with `find_bytes`, then every hit resolved to its
containing function with `lookup_funcs`, then attribution to `GcLShip` by (a) the function being a
member of vtable `0x026A34E8`, or (b) the class's own vtable being stored into `[esi]` in the same
function, or (c) `sub_12129A0`'s clone of a `GcLShip` source.

### 1.1 Float writers that can be a `GcLShip`

| # | site | function | instruction | class | what it is |
|---|---|---|---|---|---|
| W1 | `0x122438A` | `sub_1224300` | `movss dword ptr [esi+0D0h], xmm0` | **GcLShip ctor** (writes vtable `off_26A34E8`) | **init**: decompiled as `*((_DWORD *)this + 52) = 0` — starts at 0; `+0xB4` init `1148846080` = 1000.0f |
| W2 | `0x12040CE` | `sub_12040B0` | `movss dword ptr [esi+0D0h], xmm1` | **GcLShip**, vtable slot **`+0x20`** | **reset**: `xmm1` loaded from `flt_25EE3E4` at `0x12040B6`; that dword is `0x42480000` = **50.0f**. Resets hull to 50, *not* to max |
| W3 | `0x1225C3F` | `sub_1225A10` | `movss dword ptr [esi+0D0h], xmm0` | **GcLShip**, vtable slot **`+0x12C`** (thunk `0x12279B0`) | **the health setter** — damage / heal / floor / death event / HUD publish (§2) |
| W4 | `0x1212BEB` | `sub_12129A0` | `fstp dword ptr [edi+0D0h]` (source read `fld dword ptr [esi+0D0h]` at `0x1212BE4`) | clone/copy (`sub_A38120(off_28ED2E8, …)`, copies ~60 fields incl. `+B4`, `+D0`, `+D4`, `+D8`) | **copy from a source object.** This is the `DuplicateShip` path — the ghost holds a *copied* hull and has no health system driving it, which is why the raw write held there |
| W5 | `0x12125D6` | ctor at `~0x121241A` (stores vtable `0x026A2EC0` at `0x1212441`) | `movss dword ptr [esi+0D0h], xmm2` | **NOT GcLShip** (vtable `0x026A2EC0` ≠ `0x026A34E8`) | initialiser inside a multi-field stat block: `[esi+9Ch]=0x1F4 (500)`, `[esi+ACh]=1`, `[esi+B0h]=0xA`, `[esi+C8h]=edi`, then `movss` to `+D0, +DC, +E0, +EC, +F4, +F8, +FC`. Class **name/id UNPROVEN** (its descriptor was not resolved). Lead only |
| W6 | `0x1201752`, `0x1201833`, `0x120184E`, `0x12018B8` | `sub_1201700` | `movaps xmmword ptr [esi+0D0h], xmm0` | **NOT GcLShip** | 16-byte store at `+0xD0`; would write `+D0..+DF` and clobber `HealthState (+0xD8)`. Owner **UNPROVEN** |
| W7 | `0x1201B16` | `sub_1201A00` | `movaps xmmword ptr [esi+0D0h], xmm1` | **NOT GcLShip** | same; the same object is proven to be a 16-byte vector by `sub_1201B30` (`lea edx,[eax+0D0h]; movaps…; subps` at `0x1201BA2`) |
| W8 | `0x1201D7C` | `sub_1201CB0` | `movaps xmmword ptr [esi+0D0h], xmm1` | **NOT GcLShip** | same, owner **UNPROVEN** |
| W9 | `0x120F25B` | `sub_120F140` | `movaps xmmword ptr [esi+0D0h], xmm0` | **NOT GcLShip** | same, owner **UNPROVEN** |

**No writer anywhere in the image copies `+0xB4` into `+0xD0`.** The pattern that would implement
"restore to max" — `movss xmm0,[r+0B4h]` followed by `movss [r+0D0h],xmm0` — has no instance
(it would appear in the `F3 0F 11 ?? D0 00 00 00` list; the only `+0xB4`-sourced store to `+0xD0`
is W4's field-by-field clone, which takes the *source object's* current value, not its max).

### 1.2 Read-only sites (for completeness — none of these writes)

`0x121F1A0` (`fld [ecx+0D0h]`, slot `+0x1B4`), `0x1220B86` (`sub_1220B60`), `0x1225A1E`,
`0x1225A8B`, `0x1225BB7`, `0x1225CD8`, `0x1225D1D` (inside the setter), `0x1211FFA`
(`movss xmm1,[esi+0D0h]`) and `0x1212096` (`addss xmm0,[esi+0D0h]`, both regen), `0x12119BA`
(`comiss`).

### 1.3 Families covered / skipped

| family | encoding | covered? | hits at disp32 `0xD0` |
|---|---|---|---|
| `movss` store | `F3 0F 11 /r` mod=10 | **yes**, whole image | **95** sites → resolved to functions (table above + §1.4) |
| `movups`/non-prefixed store | `0F 11 /r` mod=10 | **yes** | 95 hits, every one at `+1` of a `F3 0F 11` hit → **zero standalone `movups` stores at this displacement** |
| `movaps` store | `0F 29 /r` mod=10 | **yes** | **253**; the 6 in the `GcLShip` code cluster are W6–W9 (16-byte, other classes) |
| x87 `fstp m32fp` | `D9 98..9F` mod=10 | **yes** (8 patterns) | **47** sites (`D9 98`=8, `D9 99`=2, `D9 9A`=1, `D9 9E`=23, `D9 9F`=13) |
| x87 `fst m32fp` | `D9 90..97` mod=10 | **yes** (8 patterns) | **1** site (`0xDB7DB7`) |
| `lea` + displacement-free store (rule 3) | `8D /r` /8 then a store | **yes, scoped** to `0x1200000–0x1230000` (`search_text` on `0D0h]`) | **5** `lea reg,[base+0D0h]` in cluster; all resolved: `0x120195C` pushes `&[esi+0xD0]` as an argument; `0x1201BA2` is a 16-byte vector load; `0x1203C22` passes `&[esi+0xD0]` to a call; `0x121E331` / `0x121E36F` are subobject construct/destruct patterns (`lea ecx,[esi+0D0h]; call sub_…`) belonging to classes whose `+0xD0` is not a float |
| x87 arithmetic to memory | — | n/a | x86 has **no** memory-destination SSE/x87 arithmetic (`addss/subss/mulss/divss` take the memory operand as *source*). Every arithmetic result must reach the field through a `movss`/`fstp` store, i.e. the two families above |
| **skipped: SIB-indexed stores** | `F3 0F 11 84 ?? D0 00 00 00` (`[base+index*4+0xD0]`) | **no** | not matched — the wildcard patterns required the disp32 to start immediately after the ModRM byte |
| **skipped: bulk copies** | `rep movsd`, `memcpy`/`sub_A275C0`-style block moves | **no** | a whole-object copy would restore `+0xD0` without an instruction at that displacement |
| **skipped: computed-pointer writes** | store through a pointer held in a struct/global | **no** | e.g. `sub_1201900` hands `&[esi+0xD0]` out to a callee; a callee store would not be visible by displacement |
| integer/scalar writes at `+0xD0` in other classes | `mov [esi+0D0h], eax/ecx/dl/cl` | noted, not classified | `0x120A52A`, `0x12135B9`, `0x121E2A2`, `0x121E41C`, `0x12221E5`, `0x1214177/0x121417F/0x12141D6` — none is `GcLShip` (a `GcLShip+0xD0` store is a float; these are byte/dword members of neighbour classes) |

### 1.4 The other 90 `movss` sites

The remaining `F3 0F 11 ?? D0 00 00 00` hits resolve to ordinary, unrelated functions
(`sub_429A00`, `sub_438ED0`, `sub_6896A0`, `sub_853000`, `sub_1138C00`, `sub_1DABF10`, …). None of
them is in the `GcLShip` vtable, none stores `off_26A34E8`, and none is reached from the `GcLShip`
code cluster (`0x1200000–0x1230000`) — the cluster's own `+0xD0` accesses are exactly §1.1 plus the
read sites in §1.2. Full hit list was produced this session by `find_bytes`
(`F3 0F 11 ?? D0 00 00 00`, 95 matches) and resolved one-for-one with `lookup_funcs`.

## 2. The ship damage entry point — `sub_1225A10` (`0x1225A10`)

```
void __thiscall sub_1225A10(GcLShip *this /* ecx */, float a2 /* stack */)
```
Reachable only virtually: `xrefs_to 0x1225A10` = **1** reference, `0x12279BE` inside the thunk
`sub_12279B0` (`0x12279B0`), and `xrefs_to 0x12279B0` = **1** reference, the data pointer
`0x026A3614` = **`GcLShip` vtable `+0x12C`**. (Same shape as `CSrvNPCHealth::SetLife`'s
`vtable+0x40` route — prior evidence `character-health-setter.md`.)

Verbatim (Hex-Rays, `include_addresses=false`), abridged at the marked points:

```c
void __thiscall sub_1225A10(int this, float a2)
{
  v2 = a2;
  v4 = *(float *)(this + 208);                 // +0xD0 current
  if ( a2 != v4 )
  {
    if ( v4 > a2 )                             // a2 < current  ==  DAMAGE
    {
      if ( (*(_BYTE *)(this + 352) & 1) != 0 ) // +0x160 bit0: invulnerable -> IGNORE
        return;
      if ( *(_BYTE *)(this + 920) )            // +0x398
      {
        sub_169DF60();
        if ( (unsigned __int8)sub_169DC80(6) ) return;   // paused/blocked
        v2 = a2;
      }
    }
    if ( (*(_BYTE *)(this + 352) & 8) != 0 && v2 < 1.0 ) { v2 = 1.0; a2 = 1.0; }  // floor 1.0
    if ( *(float *)(this + 208) > 0.0 || v2 >= 0.0 )
    {
      v23 = 0.0;
      if ( (unsigned __int8)sub_11F7070(&v23) && a2 < v23 ) a2 = v23;   // absolute minimum clamp
      ...
      v11 = *(double (__thiscall **)(_DWORD))(*(_DWORD *)this + 440);   // slot 0x1B8 = max
      v23 = *(float *)(v9 + 88);
      v12 = v11(this);  v23 = v12 * v23;  v10 = v23;                    // max * coeff
      ...
      sub_A014A0((void *)this, v14, 0);        // v14 = dword_4DEAD5C if reaching 0, else dword_4DEADE0
LABEL_45:
      *(float *)(this + 208) = a2;             // <<< THE WRITE (+0xD0)
      sub_1220B60(this);                       // recompute HealthState + regen threshold + HUD
      v15 = *(_DWORD *)(this + 1392);
      if ( v15 && *(_BYTE *)(this + 920) )
      {
        v16 = a2 / *(float *)(this + 180);     // fraction of +0xB4
        if ( v16 <= 0.0 || (v17 = 1065353216, v16 >= 1.0) ) v16 = *(float *)&v17;   // clamp 0..1
        *(float *)(v15 + 812) = v16;           // <<< the HUD bar's source (+0x32C of that object)
      }
      v18 = sub_1082810();                     // damage-info record
      ...
      *(_DWORD *)(v18 + 12) = 6;
      *(float *)(v18 + 216) = *(float *)(this + 208) / *(float *)(this + 180);
      ...
      *(float *)(this + 1312) = *(float *)(this + 208);   // mirror at +0x520
    }
  }
}
```

So one `__thiscall` call does everything the raw field write does not: invulnerability, floor,
minimum clamp, the zero-HP event (`dword_4DEAD5C`) vs still-alive (`dword_4DEADE0`), `HealthState`,
the regen threshold, the HUD fraction, the damage-info record and the `+0x520` mirror.

Sibling out-of-band check: `sub_1228260` (`0x1228260`) — `if (getter_0x1B4(entity) <= 0.0)
sub_A014A0(entity, dword_4DEAD5C, 0); return sub_1220B60(entity);`. Not a damage entry point; it is
the "re-check and fire death" companion.

## 3. The restore-to-max path — `sub_1211EE0` (`0x1211EE0`)

This is **regeneration**, and it does not touch the field directly — it goes through the same
`vtable+0x12C` setter.

```c
void __thiscall sub_1211EE0(char *this)
{
  if ( *(this + 920) )                                   // +0x398 gate for the whole update
  {
    if ( *((_DWORD *)this + 348) )                       // +0x15C: damage/health state object exists
    {
      sub_169DF60();
      if ( (unsigned __int8)sub_169DC80(2) != 1 )
      {
        v14 = ((double (__thiscall *)(char *))*(_DWORD *)(*(_DWORD *)this + 436))(this);        // slot 0x1B4 = +0xD0
        if ( v14 / ((double (__thiscall *)(char *))*(_DWORD *)(*(_DWORD *)this + 440))(this)    // slot 0x1B8 = +0xB4
               >= *(float *)(*((_DWORD *)this + 350) + 1360)
          || (unsigned __int8)sub_408E00(this + 1160) )
          sub_12086D0(0);
        ...
        else if ( *(this + 1616) )
        {
          if ( (unsigned __int8)sub_408E00(this + 1592) )
          {
            v3 = *((float *)this + 52);                  // +0xD0 high dword? -> +0xD0 current
            if ( v3 != *((float *)this + 45) )           // != +0xB4 max   <<< ARMED BY OUR WRITE
            {
              v4 = *((float *)this + 53);                // +0xD4 HealthRegenerationStateThreshold
              if ( v4 == -1.0 || v3 < v4 )               // <<< regen gate
              {
                if ( (unsigned __int8)sub_11EA0D0(this) )// "may regenerate now"
                {
                  v12 = *(float *)(*(_DWORD *)(*((_DWORD *)this + 41) + 92) + 2208);
                  v17 = *(float *)(*((_DWORD *)this + 350) + 1380);       // per-ship regen rate
                  v5 = sub_1944940();
                  v6 = sub_194E860(v5);                                    // engine time
                  v7 = *((float *)this + 45);                              // +0xB4 max
                  v13 = (v6 + v17) * v12;
                  v8 = (float)(v7 * v13) + *((float *)this + 52);          // max*rate*dt + current
                  if ( *((float *)this + 53) != -1.0 ) v7 = *((float *)this + 53);
                  if ( v7 < v8 ) v8 = v7;                                 // clamp to +0xD4 (or max)
                  (*(void (__thiscall **)(char *, float))(*(_DWORD *)this + 300))(this, COERCE_FLOAT(LODWORD(v8)));
                  //   ^^^^ vtable byte offset 300 = 0x12C  ==  sub_1225A10
                }
              }
            }
          }
        }
        ...
      }
    }
  }
}
```

Quoted instruction addresses inside it (from the scoped listing of `0x1211EE0–0x1212150`):

```
01211FFA  movss   xmm1, dword ptr [esi+0D0h]     ; current
01212013  movss   xmm0, dword ptr [esi+0D4h]     ; regen threshold  (gate)
01212070  movss   xmm2, dword ptr [esi+0D4h]     ; clamp target
01212096  addss   xmm0, dword ptr [esi+0D0h]     ; current + step
012120B0  mov     eax, [edx+12Ch]                ; slot 0x12C -> sub_1225A10 (call follows in the block)
```

### Why it always wins at high hull

`+0xD4` is *computed*, not authored: `sub_1220B60` (`0x1220B60`, called at the end of every setter
call) does

```c
v6 = *(float *)(v2 + 1376) * *(float *)(this + 180);   // band fraction * max
if ( v6 < *(float *)(this + 208) ) { v6 = *(float *)(v2 + 1372) * *(float *)(this + 180); … }
else { *(_DWORD *)(this + 216) = 2; }                  // +0xD8 HealthState
*(float *)(this + 212) = v6;                           // +0xD4
```

i.e. `+0xD4` is the next band boundary **below** the current hull, or **`-1.0`** when the hull is in
the top band (`v6 = -1.0; *(_DWORD *)(this + 216) = 0;`). And in the regen gate `v4 == -1.0` is a
pass — so at healthy hull (`+0xD4 == -1.0`) the clamp target becomes `+0xB4` itself and the value is
pulled all the way to **max**. That reproduces the live log exactly:

- `12000.00 -> 11500.00 ok=1` — our write lands; now `current != max` → regen armed.
- next read `12000.00` — regen clamped to max in one/few updates (`max * rate * dt` ≈ hundreds per
  update on a 12 000 hull).
- `11904.72` — a **partial** regen step caught mid-climb (12 000 − 95.28), which also rules out a
  hard reset (a reset would be 50.0f, see W2, or 0.0f, see W1).

So the answer to "regeneration, health-component resync, or `HealthState` logic?" is:
**regeneration, driven by the `HealthState`/threshold fields** — `sub_1211EE0` + `+0xD4`/`+0xD8`
from `sub_1220B60`. There is **no** resync from a health component: only §1.1 writes `+0xD0`.

## 4. What the mod must call

```c
typedef void (__thiscall *ShipSetHull)(void *ship, float newHull);   // 0x1225A10, retn 4

static void ApplyHull(void *ship, float hull)
{
    if (!ship) return;
    ShipSetHull setHull = (ShipSetHull)0x1225A10;      // == (*(void ***)ship)[0x12C/4]  (thunk 0x12279B0)
    setHull(ship, hull);                              // pool + HealthState + HUD + events
    *(float *)((char *)ship + 0xD4) = hull;            // <<< AFTER the call: hold the regen gate
}
```

Order matters and both steps are required:

1. **`0x1225A10(ship, value)`** — the only legitimate writer. It sets `+0xD0`, recomputes
   `+0xD4`/`+0xD8`, publishes the bar fraction at `*(ship+0x570)+0x32C`, records the damage-info,
   mirrors `+0x520`, and fires the zero-HP/sink event. A raw `+0xD0` store does none of that, which
   is why the bar never followed even when the write "took".
2. **`+0xD4 = value` immediately after** — the setter itself calls `sub_1220B60`, which rewrites
   `+0xD4` (to `-1.0` in the top band). Writing `+0xD4` afterwards makes the regen gate
   `(v4 == -1.0 || v3 < v4)` **false** (since `v3 == value >= v4`), so `sub_1211EE0` stops pulling the
   value up. Do **not** use `-1.0` to "disable" regen: `-1.0` means *no cap → regenerate to max*.

Caveats, stated as unverified where they are:
- `+0xD4` is also the value `sub_1220B60` publishes and other code may read it as a HUD/threshold
  hint (`*(float*)(*((_DWORD*)this+350)+1360/1368/1380)` are the config side). That writing it
  ourselves has no other visible effect is **[UNPROVEN]** — the one live check in §6 covers the
  observable we care about.
- A per-sync-tick re-apply of step 1 alone also works but fights regen every tick, and regen's step
  is `max * rate * dt` (hundreds per update on a 12 000 hull), so a slow apply loop will visibly
  climb between writes. Step 2 is what makes the value *hold*.
- Never write `+0xD0` raw: the bar, `HealthState`, the regen threshold, the damage-info record and
  the death event are only updated by `0x1225A10`.

## 5. Verdict

**(C) — the field is authoritative, but only while `HealthState`/regen says so; here is the
condition to hold it.**

- **METHOD.** Whole-image byte sweep with `find_bytes` over `F3 0F 11 /r mod=10` (95), `0F 11 /r
  mod=10` (95, all `+1` of the former), `0F 29 /r mod=10` (253), `D9 98..9F` (47), `D9 90..97` (1);
  every hit resolved with `lookup_funcs`; `GcLShip` attribution by vtable membership (`0x026A34E8`
  dumped this session) or by the function storing its own vtable; `lea`+displacement-free family
  covered by a scoped `search_text` over the whole `GcLShip` cluster `0x1200000–0x1230000`
  (5 `lea …0D0h` sites, all resolved); the regen path proven by decompiling `sub_1211EE0` and its
  `[edx+12Ch]` slot load, and the setter by `xrefs_to` (1 → thunk `0x12279B0`, 1 → vtable `+0x12C`).
- **COVERED.** Every `movss`/`fstp`/`movaps`/`movups` store with disp32 `0xD0` in `AC4BFSP.exe`, the
  `lea` family inside the `GcLShip` code cluster, and all near-cluster integer writes at that
  displacement (listed §1.3).
- **SKIPPED.** SIB-indexed stores (`[base+index*4+0xD0]`), bulk copies (`rep movsd`/`memcpy`-style,
  which would restore the field without an instruction at that displacement), and stores through a
  pointer handed out by `lea` (e.g. `sub_1201900` pushes `&[esi+0xD0]` into a callee). None of the
  three can produce the observed "jump to exactly max", and all are marked as gaps rather than
  negatives.
- **NAMES.** No named function covers this path. Named-function coverage in this idb is low, so all
  conclusions come from the addresses and quoted instructions above; no conclusion rests on a name.
- **Binary scope.** `AC4BFSP.exe` only. `AC4BFMP.exe` not examined (rule 4).

## 6. The one live check

Prediction: with `ApplyHull(ship, 11500.0f)` (setter + `+0xD4`), the next `[CoordS] rx … f=1` line
must print a **before value that is not max and does not climb back** — i.e. the `ok=1` lines stop
re-reading `12000.00`:

```
PASS  guest [CoordS] rx … f=1 11500.00->11000.00 ok=1
      guest [CoordS] rx … f=1 11000.00->10500.00 ok=1        (before == previous apply, not max)
FAIL  any line whose before-value is 12000.00 (= +0xB4) again
```
Second half of the same check: the HUD hull bar and `*(float*)(*(ship+0x570) + 0x32C)` must follow
the applied value, and a real cannon hit afterwards must still subtract (the setter path still
live).
