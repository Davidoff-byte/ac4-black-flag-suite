# Player movement intention: stick -> camera -> world -> HumanGround (static RE)

Date: 2026-11-15. Binary: `AC4BFSP.exe` md5 2058342866688f780c8b34526a65bc35, image base 0x400000, x86.
Database: `D:\ac4ida\a1\AC4BFSP.exe.i64`, opened DBFL_KILL (nothing saved). Jobs and raw output:
`D:\ac4ida\a1\jobs\i01..i37.{json,py,txt}`. PS3 DWARF/symtab (`scimitar_final.elf`) used for **names only**; every
PC offset below was confirmed on the PC binary unless it is tagged UNVERIFIED.

Verdict: the camera-relative step is one small function, `sub_419B00`. Its world-space result is copied into
`AssassinTaskScope`. The ground actions then pass it to **`IHumanGround::SetDirection` / `SetSpeedRatio`**, which
are slots 0 and 1 of the interface vtable at **0x026E7DC0**. Those two setters write `HumanGroundData::m_DestHeading`
(+0x20) and `m_DestSpeedRatio` (+0x98). Every Human's `HumanGround` context uses this same vtable, and slots 0 and 1
take a world-space vector and a float. That makes them the seam for "drive any Human with a world direction".

---

## 1. Function table

| VA | Role (PS3 name = lead) | In / out | Verified by |
|---|---|---|---|
| `0x00A28A50` | XInput pad tick | `XInputGetState(*(this+0x760))`; Pad+0x340 = sThumbLX*3.0518509e-5, Pad+0x344 = sThumbLY*3.0518509e-5 (not negated), Pad+0x350/0x354 = right stick | decompile (i32) |
| `0x00A37D00` | `Pad::ReadStick(out, stick, a, b)` | thiscall ecx=Pad*; out = *(float4*)(Pad + 0x340 + 0x10*stick) | decompile (i07) |
| `0x00520150` | `PadInput::Update(entity)` | thiscall ecx=PadInput*, arg=entity, `retn 4` (0x5204E4). Loops over sticks 0 and 1: shifts the history, stores the flat stick at PadInput+0xB0, calls ComputeRelativeInput, stores the length at +0x5B0, the quarter at +0x748 | decompile + disasm (i06, i36) |
| `0x0051D600` | `PadInput::ComputeRelativeInput(stick)` | thiscall edi=ecx=PadInput*, arg=stick, `retn 4`. Three calls to `sub_634F50` (call sites 0x51D6AD, 0x51D76B, 0x51D95A) write RawRelative (+0x1F0), Relative (+0x330) and DampedRelative (+0x470) [0][stick] | disasm (i07) |
| `0x00634F50` | camera-relative wrapper | `push ebp; ... call sub_419B00; add esp,0Ch; retn 0Ch`. ecx is ignored; args (Vector4* inout, stick, flag) | disasm + bytes (i08, i27) |
| `0x00419B00` | **stick -> world rotation** | cdecl (vec*, stick (unused), flag). In place: vec = Rz(φ)·vec about +Z (0x1E3F0B0 = (0,0,1,0)), φ from the flattened camera forward vs +Y (0x1E3F0A0 = (0,1,0,0)). Returns at once if `byte_2ABE518 != 0` or vec == 0 | disasm + decompile + bytes (i09, i27) |
| `0x01AD6770` | `AssassinTaskScope::PreUpdate` (contains UpdateStickInput) | thiscall esi=ecx=scope. Calls `sub_520150(scope+0x120, *(*(scope+0xC)+8))`, then copies Relative->scope+0x25F0, Damped->scope+0x2610, length->scope+0x25DC, angles->+0x25E0/+0x2600 | decompile + disasm (i02, i05) |
| `0x01AF9460` | AssassinTask event dispatch | case 2: `mov ecx,[ecx+0Ch]; call sub_1AD6770` at **0x01AF948E**; only xref to 0x1AD6770 | xrefs + bytes (i02, i34) |
| `0x01AF7C80`, `0x01ADA060`, `0x01ADA280` | ground action handlers (registered by `sub_1AF8390`) | `ihg = (*(*(scope+8))+0x48)(scope+8 obj, 17)`; `ihg->vt[1](clamp((len-0.01)*1.010101,0,1))`; `ihg->vt[0](scope+0x2610)` | decompile (i25) |
| `0x01CB91B0` | **`IHumanGround::SetDirection`** (vt 0x026E7DC0 slot 0) | `mov ecx,[ecx-4]` (HumanGroundData*) then `jmp sub_56BDD0`, which does `movaps [ecx+20h], *arg; retn 4` | disasm + bytes (i20) |
| `0x01D51690` | **`IHumanGround::SetSpeedRatio`** (slot 1) | thiscall ecx=IHumanGround*, float arg, `retn 4`. Lazily creates the FSM at ecx+0x90, sets scope=*(fsm+0xC), `*(scope+0x5F8)=0`, `*(*(scope+8)+0x98)=arg` | disasm (i20) |
| `0x01CB91C0` | `IHumanGround::GetDirection` (slot 138) | returns *(float4*)([ecx-4]+0x20) | decompile (i19) |
| `0x016D8690` | `HumanGround` ctor | +0 vt 0x026E8AE8, +0x10 vt 0x026E7DC0 (IHumanGround), +0x48.. other interfaces, +0x8/+0xC = 0, +0xA0 = 0 (FSM) | decompile (i17); the only xref to 0x26E7DC0 is 0x16D8767 (i27) |
| `0x0056BDD0` | generic "store float4 at this+0x20" | **shared by 19 xrefs**. Do not hook it | xrefs (i20) |
| `0x00417650` | camera-transform publisher | if the camera handle at *(*(0x2ABE588)+0x4C) resolves: 0x2ABE530 = obj+0x10, **0x2ABE540 = obj+0x20 (quaternion)**, 0x2743E44 = obj+0x34 | decompile (i35) |
| `0x0040FE30` / `0x00413A70` | set / clear `dword_2ABE514` (viewport/camera view object, from `sub_8C0900(0,0)`) | | decompile (i29) |

Slot names for 0x026E7DC0 come from the PS3 secondary vtable `_ZTVN8scimitar11HumanGroundE`+0x1248 (offset-to-top
-0x10). The PC slots match that order on 7 independently decompiled slots: 0 SetDirection (+0x20), 1 SetSpeedRatio
(+0x98), 2 GetMovementType (+0x124), 3 SetMovementType (+0x125), 29 GetBreakHard (+0xF1), 32 SetSprint (+0xED),
138 GetDirection (+0x20). Each of these offsets matches PS3 `HumanGroundData` (DIE 0x71F3439).
`QueryInterface` id 17 = `itfHumanGround` (PS3 enum `ActorInterfaces`, cu 299 0x76B0A1B). On PC, the object returned
by id 17 takes SetDirection(vec) on slot 0, SetSpeedRatio(float) on slot 1, a bool on slot 3, and
`SetSprint(scope+0x21A8==3)` on slot 32 (0x1ADA060). That is consistent with IHumanGround.

## 2. Data path (offsets)

```
XInput  --sub_A28A50-->  Pad+0x340 = (LX, LY) / 32767       (float4; Pad+0x350 right stick)
        --sub_A37D00 (Pad::ReadStick)-->
AssassinTaskScope (player only; from BhvAssassin)
  +0x120  PadInput  (PS3 AiCameraAlgo@+0x110 -> ControlScheme@+0x10 -> PadInput@+0)
     PadInput+0x0B0  m_FlatStickValues[10][2]           flat stick, camera-free   (scope+0x1D0)
     PadInput+0x1F0  m_RawRelativeStickValues[10][2]    rotated, normalised        (scope+0x310)
     PadInput+0x330  m_RelativeStickValues[10][2]       rotated, angular-snapped   (scope+0x450)
     PadInput+0x470  m_DampedRelativeStickValues[10][2] rotated, response curve    (scope+0x590)
     PadInput+0x5B0  m_StickLengths[10][2]              min(|flat|,1)              (scope+0x6D0)
     PadInput+0x750  m_PadID
     element [sample][stick]: stride 0x20 per sample, 0x10 per stick, sample 0 = newest
  sub_1AD6770 copies (unless ControlScheme::AnalogStickHijackedByOther(0), sub_695320):
     scope+0x25F0 m_LastRelativeDirection        = normalize(PadInput.Relative[0][0])   (write 0x1AD6D11)
     scope+0x2610 m_LastDampedRelativeDirection  = PadInput.Damped[0][0]                 (write 0x1AD6D44)
     scope+0x25DC m_LastInputLength              = PadInput.StickLengths[0][0]           (write 0x1AD6DE4)
     scope+0x25E0 / +0x2600                      angle vs body forward (acos)
  ground handler (0x1AF7C80 etc.):
     IHumanGround(id 17)->SetSpeedRatio( clamp((len-0.01)*1.010101, 0, 1) )
     if speed >= 0.01: IHumanGround->SetDirection( &scope[0x2610] )
HumanGround (context object, any Human):
  +0x04 m_AIActor ; +0x0C m_LocalData = HumanGroundData* ; +0x10 IHumanGround vptr (0x026E7DC0) ; +0xA0 FSM (lazy)
  HumanGroundData +0x20 m_DestHeading (float4, world) ; +0x98 m_DestSpeedRatio ; +0xED m_Sprint ;
                  +0xF1 m_BreakHard ; +0x124 m_CurMvtType ; +0x125 m_DestMvtType
  from an IHumanGround* p:  data = [p-4],  entity = [[[p-0xC]+0x108]+4]   (slot 4, 0x1D7CF60)
```

`scope+0x120` is PadInput: `lea ecx,[esi+120h]` precedes `call sub_520150` (0x1AD6885) and `call sub_695320`.
`m_PadID` at +0x750 is read by `sub_695320` as `*(this+468)`. The PadInput member offsets were confirmed by the field
writes in `sub_520150` and `sub_51D600`: shift loops at (stick+0x31)<<4, (stick+0x45)<<4, (stick+0x59)<<4, and stores
at (stick+0x1F)*16, (stick+0x33)*16, (stick+0x47)*16. The AssassinTaskScope offsets (0x25DC/0x25E0/0x25F0/0x2600/
0x2610/0x2180/0x2190/0x21A0/0x890/0x8A0/0x8B0/0x8F0/0x26BE) match PS3 `fsm_assassintask::AssassinTaskScope`
(DIE 0x91649DE). All 14 appear in the ctor `sub_1AD08D0` (sweep i01).

Each `HumanGroundData` offset above was read or written by an IHumanGround slot on PC. The bundle-relative form the
mod uses (`*(Human+0x160) + 0x10 + field`, so DestHeading at bundle+0x30 and DestSpeedRatio at bundle+0xA8) matches
PS3 `HumanDataBundle.m_GroundData @ +0x10`. **UNVERIFIED on PC:** that `HumanGround+0xC == *(Human+0x160)+0x10`.

## 3. Camera yaw source (from 0x419B00)

```
fwd = (0,1,0,0)                                  ; no viewport -> rotation is identity
if (vp = *(void**)0x2ABE514):
    h = *(*(int**)(0x2ABE588) + 0x4C/4)          ; handle: obj = h[0] & (h[2] >> 31)
    if obj == 0 || *(u8*)(*(int*)(vp+0x1C8) + 0xC9) != 0:
        fwd = *(float4*)(vp+0x10)                ; if | |fwd.z| - 1 | <= 5e-4, use *(float4*)(vp+0x20)
    else:
        fwd = row from quaternion *(float4*)0x2ABE540   (copied under lock 0x2ABE550 by sub_40BE50;
                                                          published by sub_417650 from obj+0x20)
F = normalize(fwd.x, fwd.y, 0)                   ; sub_413900 masks z (0x1E3F9A0) and normalises
α = sign(((F × Y)).z) · acos(F·Y);  rotate stick about +Z by -α
```

With the usual counter-clockwise-positive axis-angle convention, this is `world = sx·R + sy·F`, where `F` is the flat
camera forward and `R = (F.y, -F.x)`. The inverse for a world direction `d` is `sy = d·F`, `sx = d·R`.
**UNVERIFIED:** the sign convention of `sub_412020` / the quaternion branch (not decompiled). I derived the formula
from the dot/cross code at 0x419CF3..0x419E03. Stick-up reaching camera-forward is the self-consistent reading.
`byte_2ABE518` (0x419B1C) skips the rotation: then world = (LX, LY).
METHOD xrefs_to 0x2ABE518 / COVERED all code and data xrefs in the idb (1, read only) / NAMES n/a. Undefined code
bands are not covered, so "no writer" is UNPROVEN.

## 4. Recommended injection seams

### Seam 1 (recommended): `IHumanGround` vtable slots 0/1. Any Human, world space, game thread

- **Site:** vtable dwords at **0x026E7DC0** (slot 0) and **0x026E7DC4** (slot 1), in .rdata (VirtualProtect needed).
  Original bytes: `B0 91 CB 01` (-> 0x01CB91B0) and `90 16 D5 01` (-> 0x01D51690). There is exactly one HumanGround
  vtable for this interface: its only xref is the ctor store at 0x16D8767.
- **Convention:**
  - slot 0 `void __thiscall SetDirection(IHumanGround* ecx, const Vector4* dir)`, `retn 4`. The callee does
    `movaps xmm0,[dir]`, so **dir must be 16-byte aligned**.
  - slot 1 `void __thiscall SetSpeedRatio(IHumanGround* ecx, float r)`, `retn 4`.
- **Who:** run the hook as `__fastcall(ecx, edx, arg)` and filter by `entity = [[[ecx-0xC]+0x108]+4]`. For any other
  entity, tail-call the original.
- **What to write:**
  - in slot 0, replace `*dir` with the world direction (x,y in world XY, z=0, w=0);
  - in slot 1, replace `r` with the desired ratio in [0,1]. Because the handler only calls SetDirection when speed
    ≥ 0.01, also store the direction directly with `movaps [[ecx-4]+0x20]` inside the slot-1 hook. That is the same
    store slot 0 makes.
- **Applies to:** every Human whose controller calls these slots. The player's AssassinTask ground handlers call them
  every frame (0x1AF7C80/0x1ADA060/0x1ADA280).
  - The co-op puppet has no behaviour, so nobody calls the slots for it. For the puppet, call the slots yourself each
    frame on the game thread, with `ecx = IHumanGround*` (`QueryInterface(17)` via vt+0x48 on the AI object, or
    `HumanGround+0x10`).
  - Or keep the existing direct writes at bundle+0x30 / bundle+0xA8. Those match slot 0 exactly. They skip slot 1's
    lazy FSM creation and its `*(HumanGroundScope+0x5F8)=0`.
- **Risks:**
  - the slots are shared by NPCs (filter costs 3 loads per call);
  - other handlers or contexts (fight, swim, climb) use other interfaces, so this only drives ground locomotion;
  - Sprint/MovementType are separate slots (3, 32);
  - the meaning of HumanGroundScope+0x5F8 is UNVERIFIED (PC and PS3 layouts differ there).

### Seam 2: overwrite AssassinTaskScope intention right after PreUpdate. Player only, all AssassinTask consumers

- **Site:** the call at **0x01AF948E** in `sub_1AF9460`. Bytes 0x1AF948B: `8B 49 0C E8 DD D2 FD FF`
  (`mov ecx,[ecx+0Ch]; call 0x1AD6770`). Retarget the rel32 to a stub: call 0x1AD6770 with the same
  ecx/stack (`__thiscall`, no stack args), then write.
- **What to write (ecx = scope saved before the call):**
  - `scope+0x2610` = world direction scaled by magnitude (float4, aligned);
  - `scope+0x25F0` = normalised world direction;
  - `scope+0x25DC` = magnitude.
  - Optional: PadInput sample 0 at scope+0x450 / +0x590 / +0x6D0 for consumers that read PadInput directly.
- **Applies to:** the player only (BhvAssassin's AssassinTask).
- **Risks:**
  - several consumers read PadInput directly, not the scope copies: 0x126DD40, 0x13C71B0, 0x11C1F60 and the swim/
    other-context handlers;
  - the angles at +0x25E0/+0x2600 and the "turn-around" logic (+0x25E0 > 120°) are computed inside PreUpdate from the
    old vector;
  - the order of PreUpdate vs. handler execution inside a frame is UNVERIFIED.

### Seam 3: disable the camera rotation and keep the virtual pad. Player, smallest change

- **Site A (global):** set `byte_2ABE518 = 1`. Then the stick (LX, LY) becomes world (X, Y) for every caller of
  0x419B00: PadInput ×3, `sub_132B320`, `sub_1695DB0`, and `sub_52B380` (direct call).
- **Site B (scoped):** hook **0x00634F50** (27 bytes:
  `55 8B EC 8B 45 10 8B 4D 0C 8B 55 08 50 51 52 E8 9C 4B DE FF 83 C4 0C 5D C2 0C 00`, stdcall-like 3 args, `retn 0Ch`).
  Return without rotating when the return address is 0x51D6B2, 0x51D770 or 0x51D95F (the three call sites in
  ComputeRelativeInput). Also gate on a flag you set in a hook of `PadInput::Update` 0x00520150
  (`53 8B DC 83 EC 08 83 E4 F0 ...`, aligned-frame prologue; thiscall, 1 arg, `retn 4`) when `ecx == playerScope+0x120`.
  `sub_520150` has 6 callers (0x13A2342, 0x13C8847, 0x14CFCDE, 0x17EED5A, 0x1A562B0, 0x1AD688C), so other controllers
  use PadInput too.
- **What to write:** keep the Pilot's virtual pad, with sThumbLX = d.x·32767·mag and sThumbLY = d.y·32767·mag.
- **Risks:**
  - dead zones and the response curve still shape magnitude;
  - SHORT quantisation;
  - Site A is global;
  - aiming and free-aim paths that use these functions may change behaviour.

## 5. UNVERIFIED items and the cheapest live check for each

1. **Rotation sign / formula `world = sx·R + sy·F`.** Check: read PadInput sample 0 at scope+0x1D0 (flat) and
   scope+0x310 (raw relative) together with the quaternion at 0x2ABE540, or the viewport row
   `*(*(0x2ABE514)+0x10)`. Compare against the formula.
2. **`HumanGround+0xC == *(Human+0x160)+0x10` on PC.** Check: for the player, compare `[ihg-4]` (from QueryInterface(17))
   with the mod's `bundle+0x10`.
3. **The HumanGround FSM consumes +0x20 / +0x98 each frame.** Writers are verified; the consumer was not traced (the
   sweep i37 gave leads only: 0x16D5D80, 0x18BC500, 0x18D11B0, ...). Check: freeze-write m_DestHeading on the player
   while the stick is neutral and speed ratio = 1, and see whether Edward walks that way.
4. **Order within a frame:** PreUpdate (0x1AD6770) before the ground handlers, and the handlers before the HumanGround
   FSM update. Check: in a debugger, place hit-count breakpoints on 0x1AD6770, 0x1AF7C80 and 0x01CB91B0 for one frame.
5. **The object at `*(scope+8)` is the same as `sub_7026E0(sub_6F5F70(entity))`** (the QueryInterface owner used by
   GetHuman 0x13905A0). Check: compare the pointers for the player.
6. **Meaning of HumanGroundScope+0x5F8 zeroed by SetSpeedRatio.** Check: watch the value for the player while
   walking vs. idle.
7. **Completeness of the SetDirection callers.** Found with pattern `mov r,[obj]; call r` plus a float push (i24): 7 in
   the AssassinTask range and 28 overall. Encodings that load the vptr differently are not covered, so this is not a
   proof of "only these callers".
