# Guard perception of the co-op puppet — S3 static RE, 2026-11-13

Plan step S3 (perfect-sync plan). Read-only RE; no plugin code changed. Answers the measured negative in
`ref/AC4Coop-lobby/docs/STATUS.md` ("Guards do not perceive the other player's body, with or without collision")
and OPEN.md O17 / O8.

```
BINARIES : AC4BFSP.exe  scratch copy of ref/ida/AC4BFSP.exe.i64, IDA input md5 2058342866688f780c8b34526a65bc35, base 0x400000
           AC4BFMP.exe  scratch copy of ref/ida/AC4BFMP.exe.i64, IDA input md5 a82983ac8ddb00de30268e5c37e4ba51, base 0x400000
METHOD   : idat 9.3 headless on the copies (DBFL_KILL, nothing saved), Hex-Rays decompile + disasm + XrefsTo,
           raw byte/string scans of the loaded segments. Symbol NAMES from the PS3 DWARF dumps
           (logs/dwarf/*.txt) are leads only and are labelled "(PS3 name)"; every PC claim below is a VA
           read in the PC IDB in this session.
SOURCE   : ref/AC4Coop-lobby @ b7cbf69 (feat/launcher) for the puppet build path.
```

## 0. Verdict

**Guard detection in AC4BFSP is not a "who is near me" query. It is hard-wired to one entity: `World::GetPlayer()`
(`0x70E810`).** Both halves of the pipeline resolve their target by calling it, fresh:

| gate | where (AC4BFSP) | what it does | puppet |
|---|---|---|---|
| **G1** sight sensor target | `CSLineOfSight` periodic update `0x103D760`, call `0x103D7A1` | every update re-points the sensor's single *player* request at `GetPlayer(owner->world)` | never evaluated: `GetPlayer` is the local player |
| **G2** sight request routing | `CSLineOfSight` AddRequest `0x103D250` | a target with `(entity+0x9C)&7 == 1` goes into that same single slot, so G1 overwrites it on the next update | any request for a kind-1 puppet is discarded (puppet kind **UNVERIFIED**, §5) |
| **G3** detection reaction target | `CRLDetect` start, vtable slot 8 `0x131EF30`, call `0x131EFD5` | stores `GetPlayer(guard->world)` as the detection target (`CRLDetect+0x74`) | never the target |
| **G4** detection sub-logic | `CRLDetect` statechart handlers reach the player through helpers `0x6F6010`, `0x65A660`, `0x1B06D30` (**corrected in §7**: the ten direct calls first listed here are only in the same address band and none is a `CRLDetect` member) | distance-to-player, player speed/profile modifier, per-player flag | n/a |

`World::GetPlayer()` returning the local player and not the puppet is **verified live**: every puppet spawn logs
`[Phase1] AddEntity issued; GetPlayer now = X (orig=X new=puppet)` with `now == orig`
(`ops/evidence/RUN-2026-10-29-identity/phase1_log_24456.txt`, `RUN-2026-10-29-killworks/phase1_log_12372.txt`,
`RUN-2026-10-29-validate/phase1_log_26160.txt`; the log line is in `phase1.cpp` TrySpawnPuppet).

So the puppet fails at G1/G3 **by identity**, before any geometry. Collision layer, faction and the puppet's
components play no part in this path, which is why `PuppetPhysics=1` (X2b) changed nothing. **O17's collision
hypothesis is explained, not just refuted:** the sight raycast goes from the guard's eyes to `GetPlayer()`'s eyes
and never considers the puppet at all.

## 1. The perception pipeline (AC4BFSP), as read

### 1.1 Sensor: `CSLineOfSight`

Class id `1534791178` (`0x5B7B0E0A`), vtable `0x0268D130`, size `0x130` (class-info-map). Interface
`ICSLineOfSight` at `this+0x12C` (thunk `0x103EBC0` does `this - 0x12C`; it sits at interface vtable slot
`0x0268BFD0`).

| field | meaning | evidence |
|---|---|---|
| `+0x20` | owner handle | `0x103EC30`: `v2 = *(this+32); v3 = sub_702660(v2)` |
| `+0x78` | owner entity (the guard) | `0103EC40 mov [esi+78h], eax` |
| `+0xF8` | the single **player** request (0x14 bytes) | created in `0x103D5A0` / `0x103D250` |
| `+0xFC` / `+0x102` | array / u16 count of the other requests | `0x103D250` else-branch, loops in `0x103D760` |
| `+0x105` (byte 261) | "player request enabled" | set in `0x103EC30`; reflection setter `0x1372BC0` (`*(sub_1370EC0(a1)+261) = *a2`, data ref from the property table built in `0x1373210`) |
| `+0x106` (byte 262) | flag read by the target gate `0x101CAA0`; reflection setter `0x1372EE0` | |

`0x1370EC0` is the component getter: walks the entity's component array (`+0x68`, u16 count `+0x6E` on the owner
object at `this+0x0C`) for class id `1534791178` and caches it at `+0x30`.

**Per-frame owner refresh `0x103EC30`** (decompile, abridged):

```c
v3 = sub_702660(*(this+32));  *(this+120) = v3;                 // owner entity
...
if ( !*(_BYTE*)(this+261) ) {
  result = *(_DWORD*)(*(this+120) + 156);                       // owner +0x9C
  if ( (result & 7) == 2 ) { result = (result>>3)&0x3F;
    if ( result == 1 || result == 13 ) *(_BYTE*)(this+261) = 1; } }
if ( *(_BYTE*)(this+261) ) result = sub_103D5A0(this, this, 0, 1);   // ensure the player request exists
```

An owner with kind 2 and role 1 or 13 (role names from `sub_1406C70`: 1 "Guard", 13 "Templar achievement") gets
the player request automatically; other owners only if data sets `+0x105` through `0x1372BC0`.

**Player request creation `0x103D5A0`** (callers: `0x103EC30` and its thunk `0x103EC20`):

```
0103D60A  mov     [edi+0F8h], esi          ; this->playerReq = new 0x14-byte request
0103D60D  mov     edx, 200h
0103D612  or      [esi+10h], dx             ; req.flags |= 0x200  ("player request")
0103D616  mov     eax, [edi+78h]            ; owner
0103D619  mov     ecx, [eax+5Ch]            ; owner->m_AssociatedWorld
0103D61D  call    sub_70E810                ; World::GetPlayer
0103D626  mov     ebx, [eax+0C8h]           ; player's handle -> req+0 (target)
```

then `req+4` = owner handle (`*(owner+200)`), `sub_10251F0(req, a2, a3)`, and with `a4` set `sub_1039070(req, 1)`.

**Periodic update `0x103D760`** (installed as the periodic functor at `+0x7C` by `0x103F900`:
`*(_QWORD*)(a1+124) = sub_103D760`):

```c
if ( sub_133FAA0(*(this+30)) )                      // owner gone/disabled
  return (*(...)(*this + 56))(this);
sub_10364D0(this);
if ( *(this+62) ) {                                  // player request exists
  v3 = sub_70E810(*(*(this+30) + 92));               // GetPlayer(owner->world)   [call at 0x103D7A1]
  v4 = v3 ? *(v3+200) : &dword_4DD5F8C;              // its handle
  _InterlockedExchange(*(this+62), v4);              // req+0 = THE PLAYER, every update
  sub_1039070(*(this+62), 0);                        // evaluate it
  ...
}
for ( each req in +0xFC array ) sub_1039070(req, 0);
```

**AddRequest `0x103D250`** (via `0x103EBC0`, interface slot `0x0268BFD0`):

```
0103D27C  mov     eax, [ecx+9Ch]
0103D282  and     al, 7
0103D284  cmp     al, 1
0103D286  jnz     loc_103D343              ; kind != 1 -> append to the +0xFC array
0103D28C  cmp     dword ptr [ebx+0F8h], 0   ; kind == 1 -> use / create the single player slot
...
0103D2CB  mov     edx, 200h
0103D2D0  or      [eax+10h], dx
0103D2DE  call    sub_464930                ; req+0 = the requested target
0103D312  call    sub_60EA40                ; req+4 = owner handle
```

A kind-1 target *can* be written into the slot, but `0x103D760` overwrites `req+0` with `GetPlayer()` on its next
run. There is one player slot per sensor and it cannot hold a second kind-1 body.

**Evaluation `0x1039070(this, req, async)`** — the actual "can I see it":

1. target = resolve(`req+0`); `sub_101CAA0(this, target)` must pass (§1.2);
2. eye positions `sub_1895290(&v26, target, owner)` / `sub_188F030(&v25, owner)`; squared distance tested by
   `sub_100D2B0`;
3. vertical limit: `sub_18779F0(owner)` `+0x0C` (target above) / `+0x10` (below) vs `|dz|`;
4. cone: `v32 = sub_188EDE0(owner, &v24, sub_188F190(&v23, owner))` (in-FOV bit);
5. occlusion raycast eye→eye: async through the world's physics query object `sub_100F570(owner->world)`
   (operands quoted literally: `0xC04003`, `3076`; mask meaning NOT decoded), or synchronous
   `sub_630600(owner->world, &v25, &v26, 0, 1)` with `v31 = (result == 0)` as decompiled;
6. writes `req+0x10`: bit0 in-cone, bit1 visible, bit2 blocked, `|0x20`; for a `0x200` (player) request whose
   visible bit changed, `sub_FA4470(req+4, visible, 0)` posts an event carrying the observer handle;
7. on a completed visible sync result, `sub_10320C0(this, req)`:

```c
if ( (*(target+156) & 7) == 1 ) {                    // kind 1
  sub_102DD90(8, target, req[16]&1);                 // stimulus 8
  if ( sub_133AE10(target, 0x7F7FFFFF) ) sub_102DD90(95, target, ...);
} else if ( sub_17114C0(*(this+30), target) ) {      // enemy NPC
  sub_102DD90(118, target, ...);  (+119)
}
```

Faction (`0x17114C0`) is consulted only for **non-kind-1** targets here.

### 1.2 Target gate `0x101CAA0(this, target)` (rejects before geometry)

Rejects when: `sub_6F5FD0(target)` non-null with byte `+0x28` set; `this+0xF4` mode (0 / 1) disagrees with a
property read through `sub_5220D0(target)+0x24` → vtable `+0x48(29)` → `+0x10`/`+0x14`; `sub_133FAA0(target)`
true; and, **for kind-1 targets only**, reads of `target->m_AssociatedWorld + 0x8E0` (`sub_1013CF0`, `sub_1013C60`)
and `+0x908` (`sub_FFD420`, `sub_17B0110(owner)`, `sub_162ADA0(10)`). These kind-1 checks read **world-level**
state (`target+0x5C` is the world), not anything on the target body.

### 1.3 Reaction: `CRLDetect`

Class id `3814507484`, vtable `0x026B1D60`, size `0x190`; ctor `0x13326A0` (+ init `0x1332450`), dtor `0x13149B0`.
PS3 names (lead only): `InDetect_DetectionProcessRoot_PlayerPerceivedMonitor_PlayerPerceived`,
`..._PlayerOnRooftopModifier_PlayerOnRooftop`, `..._VanishingMonitor_PlayerVanished`,
`..._InvestigateProcess_InvestigatingPlayer`, `DefaultPlayerPerceptionRule::InPerceive_PlayerLOSMonitor_PlayerInLOS`:
every state is about *the player*.

**Start = vtable slot 8 (`dword(0x26B1D60+0x20) = 0x0131EF30`)**:

```c
v23 = *(this+32);                                    // owner/context
v3  = *(v23+136) ? *(*(v23+136)+200) : &null;        // guard entity handle
_InterlockedExchange(this+100, v3);                  // +0x64 = the guard itself
*(this+112) = *(sub_13BAFB0(v23) + 36);
v5 = sub_70E810(*(resolve(this+100) + 0x5C));        // GetPlayer(guard->world)   [call at 0x131EFD5]
_InterlockedExchange(this+116, v5 ? *(v5+200) : &null);   // +0x74 = THE PLAYER
...
*(_BYTE*)(this+396) = 1;
sub_796370(this+320); sub_777350(sub_7B0BA0());      // listener on the Channel singleton
```

```
0131EFC5  mov     ecx, [esi+64h]     ; guard handle
0131EFD2  mov     ecx, [edx+5Ch]     ; guard->m_AssociatedWorld
0131EFD5  call    sub_70E810         ; World::GetPlayer
```

Its states `0x1344150` / `0x1344230` (via thunks `0x1345E60` / `0x1345EB0`, stored at `0x26AFEF8` / `0x26AFF7C`)
recompute the detection-speed product `sub_1314AE0(this)` into `+0x188` every tick and play
`"Detection Loop Start Rooftop"` / `"Detection Loop Start"` (`0x133CAC0`, strings `0x26B2BA4` / `0x26B2B8C`) via
`sub_14A3260(entity(+0x6C or +0x68), entity(+0x64), ...)`. No candidate list exists in any of these; the target is
the field written at start.

### 1.4 Corrections to prior notes

- `entity+0x5C` is `m_AssociatedWorld` (Entity.h layout `m_DataOwner, m_AssociatedWorld, m_Components@+0x60`;
  and `0x103D619` passes it as `this` to `World::GetPlayer`). So "`*(A+0x5C)+0x8E0` observer presence"
  (`perception-predicate.md` §2.3b) and "`(entity+0x5C)+0x888` position pair" (`perception-candidate-loop.md` §3)
  are **World+0x8E0** and **World+0x888**, not body fields. World+0x888's type was not resolved.
- `AI_Detection_GetStateName 0x13DD550` is called once, from the debug HUD `0x15DEF90`, with `v21 = *(a3+92)`:
  it prints a **world-level** alert state ("DETECTION Unaware/Investigating/Alerted/In Conflict") next to `WANTED`
  and `COMBAT`. It is not a per-guard state.
- `0x174AF70` / `0x17255D0` belong to `CLCourtesanFlirt` (already noted in `perception-manager-step.md`). They are
  **not** guard detection; the "spatial query of handles" model does not describe guards.
- The `Channel` subscription (`sub_777350(…, sub_7B0BA0())`) is also made by `CRLDetect` start, after the target is
  already fixed to `GetPlayer()`. The channel delivers events to a reaction whose target is decided; it does not
  supply detection candidates.

## 2. Why each earlier experiment came out negative

| run | what it changed | why it could not work |
|---|---|---|
| P6 (ghost parked 0.1 m on a guard, 50 s) | proximity | G1/G3: target is `GetPlayer()`, 65 m away and out of sight |
| X2 round 3 (rooftop, 7–8 m) | sight line | same; the rooftop sound and monitors are `CRLDetect` on the player |
| X2b (`PuppetPhysics=1`) | collision | the raycast endpoints are the guard's and the **player's** eyes; the puppet's capsule is not a target |
| `+0x660` targetable, `g_blockReg` | registration | no registry is consulted; the target is a direct call |

## 3. What the puppet needs

### 3.1 Not a component, flag, faction or collision layer

Nothing in G1–G3 reads anything on the target before choosing it. The only target-side tests (`0x101CAA0`,
`0x1039070`, `0x10320C0`) run **after** the target has been chosen as `GetPlayer()`. A puppet with every component
of the player is still never chosen.

### 3.2 Seam (UNVERIFIED — static only, not built, not run)

**Call-site redirect of exactly the three choosing calls**, keeping `World::GetPlayer` itself untouched (603 code
xrefs; hooking the function would reassign the player for the whole game):

| site | bytes | `ecx` | caller `this` | observer |
|---|---|---|---|---|
| `0x103D61D` (player request creation) | `E8 rel32 → 0x70E810` | world | `edi` = CSLineOfSight | `[edi+78h]` |
| `0x103D7A1` (per-update retarget) | `E8 rel32 → 0x70E810` | world | `esi` = CSLineOfSight | `[esi+78h]` |
| `0x131EFD5` (CRLDetect start) | `E8 rel32 → 0x70E810` | world | `esi` = CRLDetect | guard = resolve(`[esi+64h]`) |

Replacement: a register-preserving stub that calls the original `GetPlayer` and, when a puppet exists in the same
world, returns whichever of {local player, puppet} the observer should track (simplest rule to test: nearer to the
observer; production needs hysteresis, see risk 1). Result in `eax`, as the original. Host only (on the guest the
guards are not authoritative).

Known risks / open, before trusting it:
1. **Single slot:** a sensor holds one player request, so each update a guard tracks *one* of the two bodies.
   Switching the target toggles the visible bit and posts `sub_FA4470` visibility events on each switch; flapping
   between two bodies would look like repeated spot/lose. Needs hysteresis (keep the current target while visible).
2. **G4 (superseded by §7, kept for the record):** `CRLDetect`-band code still calls `GetPlayer` directly at `0x131AF13`, `0x1322E7B`, `0x1327BDE`,
   `0x132E6C0`, `0x132FFDD`, `0x1332E54`, `0x1338CF9`, `0x13393F0`, `0x1339481`, `0x133A0C4` (XrefsTo `0x70E810`
   filtered to `0x131xxxx–0x133xxxx`; **not** individually classified; `0x1322E70` uses
   `GetCurrentWorld()->GetPlayer()`). With only the three sites redirected, a guard detecting the puppet would
   evaluate rooftop/conflict/profile checks on the local player: mixed behaviour is possible.
3. **Target gate for the puppet:** whether the puppet passes `0x101CAA0` (`sub_6F5FD0(puppet)+0x28`,
   `sub_133FAA0(puppet)`) is not known; if `sub_133FAA0` treats it as dead/disabled the sensor rejects it.
4. **After a detection:** the fight/conflict escalation after `CRLDetect` was not read; it may itself target
   `GetPlayer()` (many of the 603 callers are in the AI band).
5. The host's HUD detection meter is fed by the same reactions, so it would show the guest being detected.

Oracle (no human opinion): the X2 rooftop protocol with `ops/tools/guardwatch.py`: player hidden, puppet in front of
an unalerted rooftop guard. PASS = that guard's behaviour `+0x7C` goes 4 → 12 with a `+0x7E` pulse 10 while the
player is hidden, and does not with the redirect disabled (same position, same guard).

### 3.3 Not a seam

- Hooking `0x70E810` globally: changes every other system (603 xrefs).
- Collision / physics / `+0x660` / pad enrolment: not read by G1–G3.

## 4. AC4BFMP cross-check (rule 4)

- MP's class registry has **`CSPlayerLineOfSight`** (name `0x0139FDB0`, record `.data 0x017FAAD4`: class id
  `0xE576690B`, size `0xA0`, same parent hash `0x34B94BF8` as MP `CSLineOfSight`), plus strings
  `PerPlayerLineOfSight` `0x013DCD98`, `PerGlobalPlayerLineOfSight` `0x013DCDB0`, `PerLineOfSight` `0x013DCDCC`
  (records at `0x01876034`, `0x01875FD4`, `0x01875F74`). None of these strings exist in SP (SP string scan with
  `(?i)detection loop|playerperce|CRLDetect|LineOfSight|DetectingPlayer` returned 11 strings, none of them).
- Sizes differ from SP: MP `CSLineOfSight` `0xD8` (SP `0x130`, which embeds the single player slot at `+0xF8`),
  MP `CRLDetect` `0x140` (SP `0x190`). Class ids match (`0x5B7B0E0A`, `0xE35CC3DC`).
- The SP player-request flag pattern `BA 00 02 00 00 66 09 50 10` (`mov edx,200h; or [eax+10h],dx`) occurs
  **once in SP** (`0x103D2CB`, inside `0x103D250`) and **zero times in MP** (scan of all segments).
- MP has no `"Detection Loop Start"` / `"Detection Loop Start Rooftop"` strings (it has
  `"Detection Loop Start Detection"`, data refs `0x7184FB`, `0x72BF93`).

Reading (**UNVERIFIED**): MP moved player sight into a separate per-player sensor instead of SP's single
`GetPlayer()` slot. MP's code for it was **not traced**: the class-record function pointers lead into undefined
code in the MP IDB (`0x56C4AC`, `0x6F4D29` are "not a function"; prologues present, `define_func` not run), and the
class id `0xE576690B` appears only in `.data` (`0x017F81BC`, `0x017F8230`, `0x017FAAEC`), never as a code
immediate. Nothing from MP is portable to SP directly; it shows the engine family has a multi-player sight design
that the SP build does not contain.

## 5. Negatives and open items (METHOD / COVERED / NAMES)

1. **"SP's guard sight has no second player slot"** — NEGATIVE.
   METHOD: decompile of the two creators of `CSLineOfSight+0xF8` (`0x103D5A0`, `0x103D250`) and the retarget
   (`0x103D760`); byte scan for the `0x200` request-flag pattern over all SP segments (1 hit).
   COVERED: AC4BFSP only. NAMES: `0x103D250`, `0x103D5A0`, `0x103D760`, `0x103EC30`, `0x1039070`.
   SKIPPED: a `[reg+0F8h]` / `lea reg,[reg+0F8h]` write sweep over the whole binary (rule 3 family not run).
2. **"CRLDetect takes its target from a parameter"** — NEGATIVE for the start function `0x131EF30` (target =
   `GetPlayer`). COVERED: AC4BFSP, slot 8 only. Other `CRLDetect` slots that might rewrite `+0x74` were not swept.
3. **Puppet kind** `(puppet+0x9C)&7` — UNVERIFIED. Decides whether G2 applies. One live read closes it.
4. **Puppet vs `0x101CAA0`** — UNVERIFIED (§3.2 risk 3).
5. **`CRLDetectNPC`** (vtable `0x0270D4A8`, size `0x80`, start slot 8 `0x19AB310` sets only the observer `+0x5C`):
   NPC-vs-NPC detection with its own target slot (`+0x60`/`+0x68`, initialised by the factory `0x19BCCD0` and
   `0x19BD0B0`); the writer of the target slot was NOT found (a `[reg+60h]` write/lea sweep of
   `0x1998000–0x19C0000` returned 23 candidate functions; 3 read: `0x19AB6C0` only copies `+0x60` into a duplicate,
`0x19ABB00` only tests it, `0x19ABB50` is a dtor). This is the lead for the "proxy
   body" route: a non-kind-1 hostile body uses the `+0xFC` request array and stimulus 118 in `0x10320C0`. Who adds
   non-player requests (callers of interface slot `0x0268BFD0`) is UNPROVEN.
6. **Caller of `0x103EC30`** (per-frame refresh) not identified; reached via vtable.
7. **MP implementation** — UNPROVEN (§4).

## 6. Next

Static, no game launch: read the ten G4 call sites and the `CRLDetect` → fight escalation to size the redirect.
Live (needs the user): log `(puppet+0x9C)&7` and `sub_133FAA0(puppet)`, then build the three-site redirect behind
a default-off flag and run the oracle in §3.2.

## 7. Follow-up (same day): §6 "Next, static" done

Same method, fresh scratch copy of `ref/ida/AC4BFSP.exe.i64` (IDA input md5 `2058342866688f780c8b34526a65bc35`,
DBFL_KILL). Owner attribution used three methods, and each row says which one decided it: (a) IDA data xref from a
class vtable in `ops/evidence/class-info-map.tsv`; (b) raw dword scan of `.rdata`/`.data` for the function address
(catches tables IDA has no xref for); (c) a statechart table returned by a class's statechart getter.

### 7.1 The ten "G4" sites — **none is part of `CRLDetect`** (correction to §0 / §3.2)

All ten are `E8 rel32 → 0x70E810` (bytes read). None needs to follow a redirected target.

| site | bytes | function | owner (method) | what it decides | `ecx` (world) source | follow puppet? |
|---|---|---|---|---|---|---|
| `0x131AF13` | `e8 f8 38 3f ff` | `0x131AEF0` | **GcLGMActionCourtesan** statechart (c: raw ref at `0x2922860` inside `off_29227E8`, the table returned by courtesan vtable `0x26B1F10` slot `+0x68` = `0x130F460`) | `this+0xD4 = sub_130F500(player, a3, a2)` | `[[[esi+20h]+70h]+1E8h]` → vt`+4`() | no |
| `0x1322E7B` | `e8 90 b9 3e ff` | `0x1322E70` | free function, caller `0x1AC3EA0` (its callers `0x1943B97`, `0x1AE76FC`); class UNRESOLVED | global: `GetCurrentWorld()` (`0x54D4D0`) → player → item query, returns 1 or 3 | `eax` from `0x54D4D0` | no (no observer exists) |
| `0x1327BDE` | `e8 2d 6c 3e ff` | `0x1327B30` | courtesan statechart (c: `0x133DA60` raw ref at `0x29227F4`) | **result discarded** (decompile: `sub_70E810(v7);` unused) | as row 1 | no |
| `0x132E6C0` | `e8 4b 01 3e ff` | `0x132E490` | courtesan statechart (c: caller `0x1341C20` raw ref at `0x2922850`) | `this+0xD4 = sub_130F500(player, …)` | `call [edx+4]` result (as row 1) | no |
| `0x132FFDD` | `e8 2e e8 3d ff` | `0x132FF70` | **DiscoverySharingItemAction** (a: `0x16B5550` ← vtable `0x26E4548`+0x58) and a statechart via `0x1C709E0` | discovery sharing | `[edi+2E0h]` | no |
| `0x1332E54` | `e8 b7 b9 3d ff` | `0x1332E40` | state handler `0x133D030` (raw ref `0x26B1E98`); owner class UNRESOLVED (`*(this+0xC)+0x94` is used as an entity; does not fit `CRLDetect`, whose `+0x94` is part of a time pair written at start) | player → `sub_5220D0(player)+0xF0` handle → `sub_120E230` → `sub_692C70` | `[[ebx+0Ch]+94h]+5Ch` | no (not detection as far as read) |
| `0x1338CF9` | `e8 12 5b 3d ff` | `0x1338CE0` | **NavalAnimalComponent** (a: vtable `0x26B2D38` +0x6C/+0xA0/+0xA8 via `0x1345FD0`/`0x133DF50`/`0x133DEE0`) | naval animal | `[[edi+8]+5Ch]` | no |
| `0x13393F0` | `e8 1b 54 3d ff` | `0x13393C0` | **OnlineGameplayManager** (a: `0x1342400` ← vtable `0x26B28D0`+0x48) | returns player handle `+0xC8` | `esi` | no |
| `0x1339481` | `e8 8a 53 3d ff` | `0x1339450` | callers `0x1339984`, `0x1339A98`, `0x1339BB4`, `0x1342A76`, `0x1342CBF` (same online/sharing cluster); class UNRESOLVED | returns player handle `+0xC8` | `esi` | no |
| `0x133A0C4` | `e8 47 47 3d ff` | `0x133A080` | **Discovery / TreasureChest / RoyalConvoy / WhiteWhale SharingItem** (a: vtables `0x26B2958` / `0x26B29B0` / `0x26B2A08` / `0x26B2A60` +0x4C) | sharing item | `[ebx+8]` | no |

### 7.2 How `CRLDetect`'s own statechart reaches the player

METHOD: from the three class-info getters in the `0x26B1D60` region (`0x130E210` → `0x2924290` = CRLDetect class
info; `0x130E4B0` → `0x29242F0` CLBeatUp; `0x130E4C0` → `0x2924350` CLPickpocketeer: CRLDetect's vtable is only
`0x48` long and is followed by those two classes' vtables), walked every `.data` pointer in `0x2900000–0x2A00000`
(≤600 nodes × 24 dwords; result 290 nodes, 107 function pointers), then BFS of direct callees to depth 3 looking for
`0x70E810`. COVERED: AC4BFSP. SKIPPED: indirect/virtual calls inside handlers; depth > 3. Because the walk started
from three neighbouring classes, a hit is attributed to `CRLDetect` only where its field use matches (`*(a1+0xC)`
with the guard handle at `+0x64`):

| handler | path to `GetPlayer` | evidence it is CRLDetect | decides | must follow target? |
|---|---|---|---|---|
| `0x1324D70` | `→ 0x1B06D30(guard->world)`, call at `0x1B06D51` | `v1 = *(a1+12)`, `v1[25]` = `+0x64` guard handle | `sub_1B06C90(world)` table indexed by the player's `sub_5220D0()+0xFC`, byte `+8` → posts `dword_4DEEFC8`: a **per-player** flag | yes, but `0x1B06D30` takes the **world, not an observer**, so it cannot be redirected per guard |
| `0x132ACD0` | `→ 0x65A660(guard, r)`, call at `0x65A688` | `*(a1+12)+100` guard handle, `+64` state bitset | "guard within `r` of the player" (`r` from `sub_16D9CD0()+0xDC`) → `sub_1135B40(424)` | yes |
| `0x132ACE0` | `→ 0x1325400 → 0x6F6010(guard)` | `*(a1+12)+100` guard handle; writes `+0x160`, one of the 1.0-initialised factors that `sub_1314AE0` multiplies (`this[88]`) | player speed (`sub_52B180(player)[10]` squared length `> 4.0`) → detection-speed modifier | yes |
| `0x133CCA0` | `→ 0x132B060 → 0x6F6010` | **does not match** (`*(a1+12)+0x88` used as an entity; CRLDetect start zeroes `+0x88`): probably CLBeatUp / CLPickpocketeer, UNVERIFIED | — | — |

The helpers (bodies read):

```
006F6010  push ebp / mov ebp,esp / mov eax,[ebp+8] / test eax,eax / jnz 6F601E / xor eax,eax / pop ebp / retn
006F601E  mov ecx,[eax+5Ch] / test ecx,ecx / jz 6F601A / pop ebp
006F6026  jmp sub_70E810            ; bytes e9 e5 87 01 00 ; eax = the entity passed in, ecx = its world
```

`sub_6F6010(e)` = `GetPlayer(e->m_AssociatedWorld)`: **121 code xrefs**. `0x65A660(e, r)`: `esi = e`,
`ecx = [esi+5Ch]`, `call 0x70E810` at `0x65A688` (`e8 83 41 0b 00`), then `sub_654ED0(e, pos(player), r*r)`:
**50 xrefs**. `0x1B06D30(world)`: `call 0x70E810` at `0x1B06D51` (`e8 ba 7a c0 fe`): **19 xrefs**.

So `CRLDetect`'s view of "the player" = the target stored at `0x131EFD5` **plus** these three helpers, not the ten
direct calls of §7.1.

### 7.3 `CRLDetect` → escalation

The escalation sender is `sub_133CBA0(this = CRLDetect, code, post)` (callers `0x1340DD7` in `0x1344230`,
`0x13441CF` in `0x1344150`, `0x1345E95`, `0x1345EE0`, `0x1345F29`, `0x1345F45`; codes seen: 13/14/15 in
`0x1344150`, 18 in `0x1344230`; code meanings UNRESOLVED):

```c
v4 = sub_FA3260();                       // new event
*(_WORD*)(v4+20) |= 0xE0; *(_DWORD*)(v4+16) = code;
_InterlockedExchange(v4+8,  *(this+29)); // event+8  = CRLDetect+0x74  (the TARGET)
_InterlockedExchange(v4+12, *(this+25)); // event+12 = CRLDetect+0x64  (the guard)
sub_64A020(v4, resolve(*(this+25)));     // deliver to the guard
if (post) sub_649FE0(sub_7B0BA0());      // and post on the Channel singleton
```

It does **not** call `GetPlayer`: the escalation carries `+0x74`, so it follows a redirected `0x131EFD5`. The
**receiver** of that event (the conflict/fight side) was NOT read: if it reads `event+8` it follows the redirect; if
it calls `GetPlayer` / `0x6F6010` it does not (UNPROVEN).

### 7.4 Observer at `0x131EFD5`

No resolve function is called. The handle is resolved inline just before the call, and **the guard `Entity*` is
in `edx` at the call**:

```
0131EFC5  mov     ecx, [esi+64h]     ; Handle* H (CRLDetect+0x64)
0131EFC8  mov     eax, [ecx+8]
0131EFCB  mov     edx, [ecx]
0131EFCD  sar     eax, 1Fh           ; mask = valid ? -1 : 0  (sign of H[2])
0131EFD0  and     edx, eax           ; edx = guard Entity* (0 if the handle is dead)
0131EFD2  mov     ecx, [edx+5Ch]     ; guard->m_AssociatedWorld
0131EFD5  call    sub_70E810
```

The engine-wide resolve idiom is `obj = H[0] & (H[2] >> 31)` (same in every decompile above). A field that
already holds the entity: `*( *(CRLDetect+0x20) + 0x88 )` (start: `v23 = *(this+32); v2 = *(v23+136);
handle = *(v2+200)`).

### 7.5 Stub contracts

The callee being replaced (bytes read):

```
0070E810  8b 81 f8 07 00 00   mov eax, [ecx+7F8h]
0070E816  8b 48 04            mov ecx, [eax+4]
0070E819  e9 22 7d 02 00      jmp sub_736540
00736540  a1 dc 5e dd 04      mov eax, dword_4DD5EDC
00736545  8b 50 04            mov edx, [eax+4]
00736548  8b 04 91            mov eax, [ecx+edx*4]
0073654B  c3                  retn
```

So the original is `__thiscall` with **no stack arguments** and a plain `retn` (callee pops nothing). It returns
`Entity*` in `eax`, clobbers `eax`, `ecx`, `edx` and flags, and preserves `ebx esi edi ebp esp`. Each redirect site
below uses only `eax` afterwards (`test eax,eax`, then `[eax+0C8h]`) and reloads `ecx`/`edx` before using them
(14 instructions after each site read).

**Contract for every stub:** entry `ecx = World*`, `[esp]` = return address. Preserve `ebx esi edi ebp`; `ecx`,
`edx` and flags may be clobbered. Return `Entity*` (player or puppet, may be 0) in `eax` and exit with `ret` (no
immediate), for a net stack effect of +4. Do not touch `[esp+4]` or above: at `0x103D61D` the caller has just done
`push ebx`, which sits at `[esp+4]` inside the stub. Patch = rewrite the 5-byte `E8 rel32` (or the `E9 rel32` at
`0x6F6026`) to point at the stub; the stub calls or jumps to the original `0x70E810` to get the player.

| patch site | original bytes | observer available at entry | notes |
|---|---|---|---|
| `0x103D61D` (sight request create) | `e8 ee 11 6d ff` | `eax` = owner guard `Entity*` (`mov eax,[edi+78h]` just before); also `[edi+78h]`; `edi` = CSLineOfSight | `[esp+4]` = caller's pushed `ebx` |
| `0x103D7A1` (sight retarget, every update) | `e8 6a 10 6d ff` | `[esi+78h]` = owner guard; `esi` = CSLineOfSight (`eax` is not the guard here) | runs every update: target choice must be sticky (§3.2 risk 1) |
| `0x131EFD5` (CRLDetect start) | `e8 36 f8 3e ff` | `edx` = guard `Entity*`; also `[esi+64h]` handle; `esi` = CRLDetect | the choice made here is what escalation carries (§7.3) |
| `0x6F6026` (helper tail, optional) | `e9 e5 87 01 00` (a `jmp`, not a call) | `eax` = the entity passed to `sub_6F6010` | `[esp]` is `sub_6F6010`'s caller's return address, so the stub returns straight to that caller with `ret`; 121 callers, so redirect only when `eax` is a guard with an active puppet target, otherwise `jmp 0x70E810` |
| `0x65A688` (helper, optional) | `e8 83 41 0b 00` | `esi` = the entity passed to `0x65A660` | 50 callers; same rule |
| `0x1B06D51` | `e8 ba 7a c0 fe` | **none** (`esi` = the world) | not redirectable per guard; the per-player flag in `0x1324D70` stays the local player's |

None of this is built or run. The per-guard choice (which body a guard is tracking) has to be one shared table
read by every patched site and written at `0x103D7A1` / `0x131EFD5`, so the helpers agree with the sensor and the
reaction.

### 7.6 Negatives (METHOD / COVERED / NAMES)

- "**None of the ten sites belongs to CRLDetect**": NEGATIVE. METHOD: owner attribution (a)/(b)/(c) above.
  COVERED: AC4BFSP, all ten. NAMES: the table in 7.1. Three rows (`0x1322E70`, `0x1332E40`, `0x1339450`) have an
  UNRESOLVED owner class; they are excluded from CRLDetect by field layout or by the absence of any reference from
  CRLDetect's statechart walk (7.2), not by a named owner.
- "**CRLDetect handlers reach GetPlayer only via 0x6F6010 / 0x65A660 / 0x1B06D30 (plus 0x131EFD5)**": NEGATIVE
  at depth ≤ 3, direct calls only. SKIPPED: virtual calls, depth > 3, handlers not reachable from the three
  class-info roots by the `.data` walk.

## 8. Why the redirected puppet target never starts `CRLDetect` (after the live run on d0e498c)

Live input (from the co-op plan session, build 9E2D2FF1, host, puppet = replayed recording): the retarget stub at
`0x103D7A1` ran (~220 calls / 5 s, 0 faults) and 18 guards held the puppet as their sight target (puppetPicks
~170 / 5 s), but the `0x131EFD5` stub ran **0 times** and guards did not react. Static RE below, same method, fresh
scratch copy (md5 `2058342866688f780c8b34526a65bc35`).

**Key structural fact, new:** `CRLDetect` is **created** by `CRLDetectParams` (vtable `0x02690888`, size `0x6C`)
through two virtual slots, and creation is gated *before* start:

- slot `+0x20` = **`0x1076110` "CanReact"(params, guard, stimulus)** (data ref `0x026908A8`);
- slot `+0x24` = **`0x1055CB0` "CreateReaction"(params, guard, stimulus)** (data ref `0x026908AC`): allocates
  `0x190`, `sub_13326A0` (ctor), **`CRLDetect+0x74 = stimulus+8`** (the stimulus's target handle), copies params
  `+0x4C/+0x50/+0x54/+0x58/+0x5C/+0x60/+0x64/+0x68`, then `return sub_128AFF0(guard, reaction) != 0`.

Start (slot 8, `0x131EF30`, where the `0x131EFD5` stub sits) runs only after both succeed and the reaction is
pushed. **0 calls at `0x131EFD5` therefore means the chain stopped at or before CanReact / CreateReaction**, not in
`CRLDetect` itself. The dispatcher that calls slots `+0x20`/`+0x24` (the reaction kit) was **not found**: both
slots have no code xrefs, only the vtable data refs, and a byte search for `FF 5x 20 … FF 5x 24` found 0 pairs
(this compiler emits `mov reg,[reg+20h]; call reg`, which was not searched). UNPROVEN.

### 8.1 Every check between the sight request and `CRLDetect` start, with the value the puppet `P` needs

`G` = observer guard, `los` = its `CSLineOfSight`, `req = *(los+0xF8)`, `W = *(G+0x5C)` (world),
`AS = *(W+0x8E0)` (world alert state). In the retarget path the evaluation is **async** (`sub_1039070(req, 0)` from
`0x103D7A1`).

| # | check | where | `P` must have | source |
|---|---|---|---|---|
| L1 | target resolves | `0x1039070` head | `req+0` handle valid (the stub writes `P+0xC8`) | decompile |
| L2 | `*(P+0xE8)` byte `+0x28` | `0x101CAA0` | `*(P+0xE8) == 0` **or** byte `*(*(P+0xE8)+0x28) == 0` | `v4 = sub_6F5FD0(a2)` = `*(a2+232)`; `if (*(v4+40)) return 0` |
| L3 | mode `los+0xF4` vs a property of `P` | `0x101CAA0` | if `los+0xF4 == 0`: `P`'s property must be false; `== 1`: true; `== 2`: skipped. Property = `sub_5220D0(P)+0x24` → vt`+0x48`(29) → vt`+0x10`() or vt`+0x14`() (`sub_5220D0` = `sub_521010`, not read) | decompile |
| L4 | not dead/disabled | `0x101CAA0` → `sub_133FAA0(P)` | `sub_133FAA0(P) == 0`: `ai = *(*(P+0xE8)+0x1C)` (`sub_6F5F70`) is 0, **or** `ai->vt[+0x34]()` returns false (`sub_6FCB50(ai)` is evaluated and ignored) | decompile |
| L5 | world alert state (only because `P` is kind 1) | `0x101CAA0` | `sub_1013CF0(AS) == 0`; if `los+0x106 == 0` and `sub_1013C60(AS)`: `+0x908` branch (`sub_FFD420`, `sub_17B0110(G)`, `sub_162ADA0(10)`) must not reject. **World-level: identical for player and puppet** | decompile |
| L6 | range | `0x1039070` → `sub_100D2B0` | `d² = |eye(P) − eye(G)|²` below the range read from `*(float*)(sub_18779F0(G)+0x1C)` (guard perception settings via `sub_6F5F70(G)` → `sub_63D550`); writes `req` bit `0x100` | decompile + disasm `01039101..0103911A` |
| L7 | vertical | `0x1039070` | `|dz| <` `+0x0C` (target above) / `+0x10` (below) of `sub_18779F0(G)` | decompile |
| L8 | cone | `sub_188EDE0(G, delta, fwd)` | inside FOV; writes `req` bit0 | decompile |
| L9 | occlusion | async query `sub_100F570(W)` eye→eye; completion `0x10363F0` | query result `+0x20` bit0 == 0 (no hit). Eye of `P` = `sub_1895290`: for kind 1/2, `sub_188F030(P)` + `sub_188F290(P, G, …)` | decompile |
| L10 | visible | `0x10363F0` | visible = no hit **and** bit0 (cone); `sub_1002100(req, visible)` sets `req` bit1 and, for `0x200` requests, posts **UpdateLOSUIEvent** (vtable `0x026887B8`, `sub_FA4470`: `+8` = **observer** handle, `+12` visible). Then `if (visible) sub_10320C0(req)` | decompile |
| S1 | stimulus | `0x10320C0` | kind 1 → `sub_102DD90(8, P, cone)`: event (vtable `0x026E47C4`, 24 bytes via `sub_FA3260`) `+0x10 = 8`, `+8 = P+0xC8`, `+0xC = G+0xC8`, delivered to `G` by `sub_64A020`. (Kind ≠ 1 needs `sub_17114C0(G,P)` → 118.) | decompile |
| R0 | **reaction-kit dispatch** | not found | ? | UNPROVEN |
| R1 | guard filter chain | `0x1076110` → `sub_14C3C90(G, stim)` | every filter in `G+0x30` (u16 count `+0x36`) accepts (filters are on `G`, they receive the stimulus) | decompile |
| R2 | reaction range (only if `params+0x4C != 1`) | `0x1076110` | `d = |pos(P) − pos(G)|` (`sub_413460` with `ecx = G` and `ecx = P`, disasm `0107616C..01076182`), divided by each `+0x0C` factor of the global list `dword_4DE6D48+0xC4` whose entry passes `sub_1551050`; then `sub_1726960(sub_188EC50(G), d²)`: some entry `r` of the guard's table (`+0x48`, stride 12, u16 count `+0x4E`) with `r² > d²` | decompile + disasm |
| R3 | **faction** | `0x1076110`, call `0x107623E` (`e8 7d b2 69 00`) | `sub_17114C0(G, P)` true = `sub_19017C0(sub_133A4C0(P), sub_133A4C0(G)+0x14)`: `P`'s faction handle is in `G`'s faction enemy set. `sub_133A4C0(e)`: `ai = sub_6F5F70(e)`; if `ai && sub_F916A0(ai)` → `*(ai+0xA4)`, else from `sub_11DDD60(e)` | decompile |
| R4 | world alert state exists | `0x1076110` | `AS != 0` (world-level) | disasm `0107624A..0107625D` |
| R5 | alert-state target query | `0x1076110`, call `0x1076260` (`e8 2b 6c fa ff`), **`ecx = AS`**, arg = `&stim+8` | `AS+0x20` byte != 0 (else false for any target); if tag `off_29F0604+0x42` is set in `*(*(AS+0x1C)+0x40)`: `sub_10160B0` (statechart message `dword_4DE4528` with the target) must return 0 with out-byte != 0. Only this sub-step depends on the target | disasm `01076251..01076260` + `0x101CE90` disasm + `0x10160B0` decompile |
| C1 | create | `0x1055CB0` | `sub_128AFF0(G, reaction)` != 0 (not read) | decompile |

Only L2–L4, L6–L9, R2, R3 and R5's statechart query depend on `P`. L5, R4 and R5's `AS+0x20` are world-level and
the same as for the local player.

### 8.2 Ranking against the live result (UNVERIFIED until the probe runs)

1. **R3 faction** — the only check on the path that compares the puppet's *identity* with the guard's, and the one
   the player passes only in hostile situations (the "hostile 5 % → 100 %" observations in OPEN.md O10 use this
   same predicate `0x17114C0`, but as `(player, e)`; here it is `(guard, target)`, so those numbers do not answer
   it directly). If the puppet's faction handle differs from the player's,
   or the guard's enemy set does not contain it, CanReact fails silently.
2. **L9/L10 visibility** — the stub picks the puppet by distance only; a rooftop puppet (19.1, −77.9, 12.0) and
   ground guards may simply have no line of sight, so no stimulus 8 is ever sent. The probe's `req` bits separate
   this from everything after it.
3. **L4** — if the puppet's CharacterAI is disabled (the mod drives the puppet, `m_DriveEntity = false`), the
   `vt+0x34` answer may be "disabled" and the gate rejects it before geometry.
4. **R0** — the dispatcher may refuse stimulus 8 for reasons not read (current reaction, cooldown).

### 8.3 Read-only probe spec (one run decides L / S / R)

Put it in the `0x103D7A1` stub when the target chosen **last time** for this `los` was the puppet (the stub runs
*before* this tick's evaluation, so `req` flags are the result for the previous target). At entry `esi = los`.

```
los   = esi;   G = [los+78h];   req = [los+0F8h]          (all reads)
flags = word [req+10h]
  bit0 0x001 in cone       bit1 0x002 VISIBLE (=> stimulus 8 was sent, kind-1 target)   bit2 0x004 blocked
  0x020 evaluated          0x040 async result arrived    0x100 in range (L6)   0x200 player request
los:   dword [los+0F4h] (L3 mode), byte [los+105h], byte [los+106h]
P:     dword [P+9Ch] -> kind = &7, role = >>3 &0x3F
       h = [P+0E8h]; byte [h+28h] if h (L2); ai = h ? [h+1Ch] : 0
       al = call 0x133FAA0 (cdecl, push P)                       (L4; 1 = rejected)
       al = call 0x101CAA0 (thiscall ecx=los, push P)            (whole L2..L5 gate; 1 = pass;
                                                                  one stack arg per decompile, ret imm not byte-checked)
faction (R3):
       f_P = call 0x133A4C0(P); f_pl = call 0x133A4C0(player)   (cdecl, 1 arg; log both pointers)
       al = call 0x17114C0(G, P); al2 = call 0x17114C0(G, player) (cdecl, 2 args, add esp 8)
alert state (R4/R5):
       AS = [[G+5Ch]+8E0h]; byte [AS+20h]
       idx = word [[0x29F0604]+42h]; tag = ([[AS+1Ch]+40h] + 4*(idx>>5)) bit (idx&31)
       local H = [P+0C8h];  al = call 0x101CE90 (thiscall ecx=AS, push &H; ret 4)   (R5 for P)
       repeat with H = [player+0C8h]
range (R2): t = call 0x188EC50(G) (cdecl); n = word [t+4Eh]; r[i] = float [[t+48h] + 12*i]; log max r and |pos P − pos G|
```

Read-only status of the calls: `0x133FAA0`, `0x133A4C0`, `0x17114C0`, `0x188EC50` were read and only load and call
getters. `0x101CAA0` is reads plus `sub_17B0110` / `sub_162ADA0` / `sub_FFD420` (not read). `0x101CE90` can send a
statechart **message** to `AS` (`sub_10160B0` → `sub_A00CB0(*a1, dword_4DE4528, 0)`), so it is **not** proven
side-effect-free. Log its raw inputs (`AS+0x20`, tag bit) and call it only if those pass.

Reading the result:

| probe | meaning |
|---|---|
| `flags & 2` never set, `0x101CAA0 == 0` | fails at L2–L5; the per-field reads say which |
| `0x101CAA0 == 1`, `flags & 0x100 == 0` | range (L6) |
| `flags & 1 == 0` | cone (L8): guard not facing |
| `flags & 4` set | occluded (L9) |
| `flags & 2` set (visible) but no `0x131EFD5` call | stimulus 8 was sent: failure is R0–R5/C1; then `17114C0(G,P)` vs `(G,player)` and the `AS` reads decide |

### 8.4 Seams per failing check (UNVERIFIED, VA evidence above)

| failing check | seam |
|---|---|
| R3 faction | Call-site redirect at **`0x107623E`** (`e8 7d b2 69 00`, cdecl `(G, target)`, args at `[esp+4]`=G (`push edi`), `[esp+8]`=target (`push ecx`); caller does `add esp,8`): when target == puppet, evaluate with the local player instead. This keeps the engine's own hostility rule and only lends the player's identity to the puppet for this one test. Alternative (state write, riskier): make `sub_133A4C0(P)` return the player's faction (`*(ai+0xA4)` when `sub_F916A0(ai)`). |
| R5 alert-state query | Same substitution at **`0x1076260`** (`e8 2b 6c fa ff`, thiscall `ecx = AS`, one stack arg `&handle`, `ret 4`): pass a slot holding `player+0xC8` when the stimulus target is the puppet. If `AS+0x20 == 0` it fails for the player too (nothing puppet-specific). |
| L4 disabled | Field: `ai = *(*(P+0xE8)+0x1C)`; the answer is `ai->vt[+0x34]()`. Which flag it reads was not followed; follow `vt+0x34` of the puppet's AI class before patching. |
| L2 | Field: byte `*(*(P+0xE8)+0x28)`; meaning unknown. |
| L6/L7/L8/L9 | No engine change; it is geometry. Make the stub pick a body the guard can see (e.g. prefer the target whose last `req` bit1 was set), or accept that a puppet out of sight is not detected (correct behaviour). |
| R0/C1 | Not resolved: find the reaction-kit caller of `CRLDetectParams` vt `+0x20`/`+0x24` first. |

### 8.5 Negatives (METHOD / COVERED / NAMES)

- "`CRLDetect` is created only by `CRLDetectParams` slot `+0x24`": xrefs to the ctor `0x13326A0` = 3:
  `0x1055CF5` (in `0x1055CB0`), and two thunks `0x133CAA8` / `0x133CAB7` with no callers (`0x133CAB0`: 0 xrefs).
  COVERED: AC4BFSP. The thunk at `0x133CA80` (alloc `0x190` + `jmp` ctor) has no function and no xref found.
- "The dispatcher of slots `+0x20`/`+0x24` was not found": METHOD xrefs (0 code xrefs to `0x1076110`, `0x1055CB0`,
  `0x26908A8`) + byte pattern `FF [50-57] 20` … `FF [50-57] 24` (0 hits). SKIPPED: `mov reg,[reg+20h]; call reg`
  form, indirect tables. UNPROVEN.

## 9. External lead: GDC 2015 "Networking Gameplay and AI in Assassin's Creed Unity" (not evidence)

Source: the user's local transcript `C:\Users\Administrator\Videos\GDC2015 - Networking Gameplay and AI in
Assassin's Creed Unity - transcript.txt` (618 lines, speech-to-text with recognition errors, e.g. "Assassin's
Reignity", "NetHundle"). Speaker: an AI programmer on AC Unity. **Different game, later engine generation. Nothing in
it is evidence about AC4BFSP or AC4BFMP; it contains zero addresses, class ids or AC4 names.** Line numbers below
are transcript lines.

Recognition errors (my reading from context; **not checked against the audio**). The transcript is left as is.
Readings this section depends on are marked ★.

| line | transcript | read as |
|---|---|---|
| 10 | "takes placed in" | took place in |
| 15 | "done in NC" | done in AC (the user's reading; unclear) |
| 19 | "Assassin's Reignity is an upward world game" | Assassin's Creed Unity is an open-world game |
| 38 | "aren't no Dorian" | (unintelligible) |
| 97 | "journey in progress" | join in progress |
| 126, 136, 512 | "his site" / "on its side" / "on the site" | its position and its *state* or *side* (unclear) |
| 134 ★ | "an intender on this entity" | a net handle to this entity |
| 151–152 | "eco" | Echo (named "echo" at line 167) |
| 165, 508, 512 | "NetHendel" / "NetHundle" | NetHandle |
| 242, 313 | "RTCPs" | RTPCs (animation-graph parameters) |
| 254 | "land on BIM" | land on beam |
| 258 | "a few records" | a few raycasts |
| 291 | "quality of realization" | quality of replication |
| 374 ★ | "a few other stencils" | a few other sensors |
| 389 | "the sensors of synthesis" | the synthesis of the sensors |
| 400 | "all the card, all the coordinators" | all the coordinators |
| 417–599 ★ | "quad station(s)", "quad life", "squad stations", "code station" | crowd station(s), crowd life |
| 440 | "bulk members" | (unclear; massive-crowd members) |

The two claims §9 relies on most read cleanly without a correction: "in a different executable" (line 14) and
"we don't want to use the position of the replica of the player" (line 384).

### 9.1 What it says that touches S3

| lines | claim (paraphrased) | bearing on this doc |
|---|---|---|
| 11–15 | Co-op existed in earlier AC games, but "in a different executable". | Matches §4: the multi-player sight classes (`CSPlayerLineOfSight`, `PerPlayerLineOfSight`) are in **AC4BFMP**, not SP. Raises the priority of §5 item 7 (trace MP). Does not show that AC4BFMP's guards perceive several players: UNVERIFIED. |
| 371–386 | Mission **coordinators** (tail / chase / guard post) have sensors: distance, line of sight, "has been detected". These run **locally on every peer against the local player**, never against the replica of the remote player, so that a local player who is detected "is really detected". | A design used by Ubisoft for a related problem. The claim covers **coordinator sensors**, not a guard NPC's own perception. The talk does **not** say how a Unity guard perceives a second player. |
| 395–400, 414–416 | Each peer sends only its result (for example "I am at the right distance") to the coordinator's master, which merges it and replicates it. The cost is visible reaction delay. | The pattern is: decide on the machine that owns the player, then send the result. |
| 310–313, 404 | An NPC replica is a puppet. Only the master runs NPC logic; the replica replays "intentions" (animation, navigation, weapon, look-at) sent as RPCs. | Unity runs NPC logic only on the master. This doc's model is the same: the host runs the guards. |
| 249–252 | A remote player's replica is driven by a "NetBehaviorAI" that receives the master's final decisions and feeds the human state machine. | Unity's remote player is a full character, not a stand-in. The talk is silent on whether NPCs perceive it. |
| 289 | When a fight is active it is replicated by a separate, more precise system. | Not described further. Does not help with R0/C1. |

### 9.2 Leads it produces (UNVERIFIED, for the parent session to weigh)

1. **Trace MP `CSPlayerLineOfSight` (`0xE576690B`, size `0xA0`).** The talk confirms the studio built co-op in a
   separate executable. AC4BFMP is the only binary here that may contain an engine path where NPCs perceive more than one
   player (general knowledge, not checked in the binary: AC4 multiplayer had a co-op mode against AI targets).
   First step from §4: `define_func` at `0x56C4AC` / `0x6F4D29` in a copy of the MP IDB, then decompile.
2. **"Detect locally, report the result" as an alternative to the host-side redirect.** On machine B, `GetPlayer` is
   already B's real player. A guard there passes every §8 check (faction, alert state, L4) with no patch. B would
   then send "guard X perceived me" to the host. This only works if B runs guard perception on guards that match
   the host's (the guard-identity work), and the host still needs a way to make its own guard react to the puppet.
   That brings back R0/C1 (the `CRLDetectParams` dispatcher). This is a design choice for the parent session; nothing
   here was checked against the AC4 binaries.

### 9.3 Negatives

- "The talk describes NPC perception of a remote player": NEGATIVE for this transcript. METHOD: full read of all
  618 lines. COVERED: this transcript only (not the slides, and not the separate crowd or crowd-life talks it
  mentions at lines 282 and 466). NAMES: none. It talks about perception only for coordinator sensors (371–386).
