# SYNTHESIS - cross-module verified traces (AC4 Code-RE WP-4)

Author: WP-4 synthesis worker; date 2026-12-20. Plan of record: `D:\Default Project\projects\ac4-extraction\AC4-CODE-RE-PLAN.md` section 5.4. Ledger: `claims/claims-synthesis.tsv` (55 claims: 44 VERIFIED-BINARY, 11 UNVERIFIED). Gap register: `reports/GAP-REGISTER.md` + `work/WP-4/gap-register.tsv`. Verifier: `tools/verify/verify_synthesis.py`.

## 0. Scope, witness format and statuses

- Every `SYN-*` claim is a synthesized trace step or an explicit cross-module join, with its OWN witness re-read from the raw fresh tree (`D:\AC4-RE\decomp\sp\`, `...\mp\`) or the WP-3 index (`D:\AC4-RE\decomp\index\wp3\`). Witness segments are newline-separated and carry three fields: the source relative path, a 1-based line number, and the exact raw line text; the quote is byte-exact against the raw line (see `work/WP-4/build_syn.py` and the verifier for the field syntax).
- `related_data` holds only module claim IDs (`Mxx-NNN`, `SM05-Qx-NN`) that exist in the module ledgers and are `VERIFIED-BINARY`; those underlying module claims carry the longer evidence/context. Cross-links are written `SYN-xxx (M16-002, ...)`.
- `VERIFIED-BINARY` = call/data fact re-derived from raw fresh-tree/index witness (static). `UNVERIFIED` = explicit negative or unproven extrapolation carrying METHOD / COVERED / NAMES (see section 5). No `VERIFIED-LIVE` claims exist: no game launch was performed in WP-4.
- Kinds: `code` (trace step inside/at a module boundary), `join` (explicit cross-module edge verified raw at the call site; function_names include caller+callee `sub_<HEX>`), `data` (index descriptor row), `negative` / `inference` (UNVERIFIED only).
- **Rule for unproven joins:** where no raw call/data edge exists, the step is recorded as UNVERIFIED in the trace and marked UNPROVEN here; it is not asserted.

## T1 - Parkour step end-to-end (input/camera hand-off -> action selection/play alias -> traversal/collision query -> animation/root-motion input -> camera update -> optional UI)

**Story told by the verified chain (SP binary).** The engine bootstrap `sub_47F950` creates the input subsystem (`sub_A09170` -> `sub_A1B940`, SYN-001) and the pad manager (`sub_A0CF40`, 4 DirectInput keyboard/mouse records + 4 XInput pads; merge `sub_A07F20` picks the last claiming pad at `this+473`, SYN-002). Camera roots `CameraProxy sub_647CF0` (global `dword_2ABE4D0`) and `Camera2 sub_41C2A0` are constructed (SYN-003), and the outer frame-task graph builder `sub_470B00` registers `"UpdateCamera"` (functor `sub_63BBB0`) and `"AdjustCameraAfterPhysics"` (functor `sub_636390`) on `dword_2ABE4D0` before `Engine::EngineLoop::Step` (SYN-004).

The HumanGround statechart entry `sub_1D80950` allocates the 0xA80-byte FSM and forwards to step `sub_1D65BB0`, whose dispatcher `sub_1D634D0` routes state 120 to locomotion handler `sub_1DF4960` and state 556 to `sub_1D40D80` (SYN-006). The same statechart step enters/exits contexts through the S-M16/S-M11/S-M05 context API `sub_52DFF0`/`sub_52C330` (SYN-005, verified join J1). The movement-control seam `sub_1D51690` is the same raw function claimed as the S-M05 speed-ratio setter (SYN-007, join J2). `sub_1DF4960` calls `sub_1CECFC0` for speed/gait (SYN-008) and writes the animation input block at `*(state+360)` (SYN-009, write side only).

Action selection/play-by-alias is the S-M04/S-M05 chain `sub_6625D0` -> `sub_65DCB0` -> (`sub_501060`, `sub_489970`/`sub_78E120`, `sub_48EEC0`) -> `sub_658CA0` -> `sub_651C20` -> `sub_4C6980` (SYN-010). Traversal/collision queries live in the S-M06 physics layer: `sub_69B240` -> `sub_6133B0` (linear cast) and the `PhysicUpdate` node adapter `sub_569DD0` -> `sub_44C220` (SYN-011). The ordered sub-graph builder `sub_5863D0` interleaves S-M04 action nodes and S-M06 physics nodes in one graph (SYN-012, join J3), and that sub-graph is created from the S-M03 World stream reader callback `sub_729130` -> `sub_588CA0` -> `sub_5863D0` (SYN-013, join J4).

**UNPROVEN joins (explicit):** parkour FSM -> PlayAlias/alias choice (SYN-014), parkour FSM -> physics traversal query (SYN-015), animation consumer reading `state+360` (SYN-016), and the optional parkour -> UI/feedback hook (SYN-017) are NOT statically joined in the fresh tree; they are listed as UNVERIFIED and carried into `reports/GAP-REGISTER.md`.

### Numbered claims chain

1. **SYN-001** [VERIFIED-BINARY, code] - T1 step 1 (input init, S-M16): SP engine bootstrap sub_47F950 calls input/device subsystem entry sub_A09170 (line 68), and sub_A09170 calls DirectInput device creation sub_A1B940 (line 26); the input object chain is created inside the engine bootstrap before frame tasks are built.
   - Addresses: `SP:0x0047F950;SP:0x00A09170;SP:0x00A1B940` | Functions: `sub_47F950;sub_A09170;sub_A1B940`
   - Cross-links (underlying VERIFIED-BINARY module claims): M16-002, M16-001, M16-003

2. **SYN-002** [VERIFIED-BINARY, code] - T1 step 1b (pads, S-M16/S-M05): pad/device manager constructor sub_A0CF40 creates four DirectInput keyboard/mouse records via sub_A0CBD0 (line 21) and a 1920-byte XInput pad block via sub_4061F0 (line 27); pad merge sub_A07F20 tests each pad's claim with sub_A05AF0 (line 79) and stores the last claiming pad index at this+473 (line 107).
   - Addresses: `SP:0x00A0CF40;SP:0x00A07F20;SP:0x00A05AF0;SP:0x00A065D0` | Functions: `sub_A0CF40;sub_A07F20;sub_A05AF0;sub_A065D0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M16-004, M16-006, M16-040, SM05-Q3-01, SM05-Q3-03

3. **SYN-003** [VERIFIED-BINARY, code] - T1 step 1c (camera roots, S-M16): CameraProxy constructor sub_647CF0 stores itself into global camera context dword_2ABE4D0 (line 21) and installs vtable off_1E5B190 (line 22); Camera2 root constructor sub_41C2A0 installs vtable off_1E40298 (line 9).
   - Addresses: `SP:0x00647CF0;SP:0x0041C2A0` | Functions: `sub_647CF0;sub_41C2A0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M16-019, M16-020, M16-028

4. **SYN-004** [VERIFIED-BINARY, code] - T1 step 1d (camera frame tasks, S-M16/M01): outer frame task graph builder sub_470B00 registers functor sub_63BBB0 with short label "UpdateCamera" (lines 241/246) on camera slot context dword_2ABE4D0 (line 243), and functor sub_636390 with label "AdjustCameraAfterPhysics" (lines 249/254); EngineLoop::Step is named later in the same builder (line 272).
   - Addresses: `SP:0x00470B00;SP:0x0063BBB0;SP:0x00636390` | Functions: `sub_470B00;sub_63BBB0;sub_636390`
   - Cross-links (underlying VERIFIED-BINARY module claims): M16-026, M16-027, M01-012, M01-052

5. **SYN-005** [VERIFIED-BINARY, join] - T1 join J1 (S-M05 FSM <-> S-M16/S-M11 context API): HumanGround statechart step sub_1D65BB0 asks dispatcher sub_1D634D0 for a transition code (line 17), exits the current context through sub_52C330 (line 29) and enters the next context through sub_52DFF0 (line 45) - the same context enter/exit API claimed in M16-014/M16-015/M11-019/SM05-Q3-08.
   - Addresses: `SP:0x01D65BB0;SP:0x01D634D0;SP:0x0052DFF0;SP:0x0052C330` | Functions: `sub_1D65BB0;sub_1D634D0;sub_52DFF0;sub_52C330`
   - Cross-links (underlying VERIFIED-BINARY module claims): M16-014, M16-015, M11-019, SM05-Q2-02, SM05-Q3-08

6. **SYN-006** [VERIFIED-BINARY, code] - T1 step 2 (HumanGround FSM, S-M05): entry sub_1D80950 lazily allocates the 0xA80-byte FSM via sub_1D22EC0 (line 12) and forwards to statechart step sub_1D65BB0 (line 17); dispatcher sub_1D634D0 routes state 120 to locomotion handler sub_1DF4960 (line 311) and state 556 to sub_1D40D80 (line 1323).
   - Addresses: `SP:0x01D80950;SP:0x01D22EC0;SP:0x01D65BB0;SP:0x01D634D0;SP:0x01DF4960;SP:0x01D40D80` | Functions: `sub_1D80950;sub_1D22EC0;sub_1D65BB0;sub_1D634D0;sub_1DF4960;sub_1D40D80`
   - Cross-links (underlying VERIFIED-BINARY module claims): SM05-Q2-01, SM05-Q2-02, SM05-Q2-03, SM05-Q2-07

7. **SYN-007** [VERIFIED-BINARY, join] - T1 join J2 (S-M16 movement-control seam == S-M05 speed-ratio setter): sub_1D51690 lazily creates the shared 0xA80-byte FSM/scope object via sub_A085B0/sub_4061F0/sub_1D22EC0 (line 15), ensures the scope via sub_1D49ED0 (line 22), clears override flag scope+1528 (line 25) and writes the requested ratio to HumanGroundData+152 (line 26).
   - Addresses: `SP:0x01D51690;SP:0x01D22EC0;SP:0x01D49ED0` | Functions: `sub_1D51690;sub_1D22EC0;sub_1D49ED0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M16-016, SM05-Q2-04, SM05-Q5-03

8. **SYN-008** [VERIFIED-BINARY, code] - T1 step 2b (locomotion speed/gait, S-M05): locomotion handler sub_1DF4960 calls sub_1CECFC0(scope) to derive speed/gait outputs (line 84); sub_1CECFC0 reads gait via sub_197A390 (line 21) and derives the clip/speed helper via sub_1CECDA0 (line 68).
   - Addresses: `SP:0x01DF4960;SP:0x01CECFC0;SP:0x01CECDA0;SP:0x0197A390` | Functions: `sub_1DF4960;sub_1CECFC0;sub_1CECDA0;sub_197A390`
   - Cross-links (underlying VERIFIED-BINARY module claims): SM05-Q2-05, SM05-Q2-06

9. **SYN-009** [VERIFIED-BINARY, code] - T1 step 4 (animation input block, S-M05 write side): sub_1DF4960 writes the per-state animation input block at *(state+360): speed at +96 (line 255), turn angle at +100 (line 256), +104 (line 257), body-matrix rows at +32/+48/+64/+80 (lines 258-261), gait at +108 (line 263) and derived gait at +112 (line 264).
   - Addresses: `SP:0x01DF4960` | Functions: `sub_1DF4960`
   - Cross-links (underlying VERIFIED-BINARY module claims): SM05-Q2-06

10. **SYN-010** [VERIFIED-BINARY, code] - T1 step 3 (action play-by-alias chain, S-M04/S-M05): sub_6625D0 forwards to sub_65DCB0 (line 7); sub_65DCB0 applies the CharacterActionSet remap via sub_501060 (line 23), resolves the alias through sub_489970 (line 36) with fallback sub_48EEC0 (line 43), and plays via sub_658CA0 (line 53); sub_658CA0 selects the item via sub_651C20 (line 18); sub_651C20 instantiates/transitions via sub_4C6980 (line 67); ActionKit lookup sub_489970 walks blocks via sub_78E120 (line 61).
   - Addresses: `SP:0x006625D0;SP:0x0065DCB0;SP:0x00501060;SP:0x00489970;SP:0x0048EEC0;SP:0x0078E120;SP:0x00658CA0;SP:0x00651C20;SP:0x004C6980` | Functions: `sub_6625D0;sub_65DCB0;sub_501060;sub_489970;sub_48EEC0;sub_78E120;sub_658CA0;sub_651C20;sub_4C6980`
   - Cross-links (underlying VERIFIED-BINARY module claims): M04-003, M04-004, M04-005, M04-006, M04-007, M04-008, M04-009, M04-010, M04-011, SM05-Q3-04, SM05-Q3-05, SM05-Q3-06

11. **SYN-011** [VERIFIED-BINARY, code] - T1 step 3b (traversal/collision query layer, S-M06): TtWorldLinearCast wrapper sub_69B240 calls the TtWorkspace linear-cast query sub_6133B0 (line 68); PhysicUpdate frame node handler sub_569DD0 adapts to world update sub_44C220 via world+2208 (line 3). PhysicWorkspace query functions claimed in M06-011/M06-012 (sub_6133B0 / sub_6130B0) are therefore reached from the physics wrapper layer, not directly from parkour FSM code.
   - Addresses: `SP:0x0069B240;SP:0x006133B0;SP:0x00569DD0;SP:0x0044C220` | Functions: `sub_69B240;sub_6133B0;sub_569DD0;sub_44C220`
   - Cross-links (underlying VERIFIED-BINARY module claims): M06-011, M06-012, M06-013, M06-007, M06-003

12. **SYN-012** [VERIFIED-BINARY, join] - T1 join J3 (S-M04 action nodes <-> S-M06 physics nodes in one ordered graph): builder sub_5863D0 registers in order ActionGatherComponents (line 348), ActionUpdateBeginAnimate (line 381), Physic::UpdateAfterAnimUpdate (line 502), Physic::PreBeforeSimulation (line 564), Physic::BeforeSimulation (line 578), the PhysicUpdate node bound to sub_569DD0 (line 592) / named Physic::PhysicUpdate (line 597), ActionPostUpdate (line 677) and DispatchAnimEvents (line 705).
   - Addresses: `SP:0x005863D0;SP:0x00569DD0;SP:0x005858E0;SP:0x0064EA80;SP:0x00669420;SP:0x006695F0` | Functions: `sub_5863D0;sub_569DD0;sub_5858E0;sub_64EA80;sub_669420;sub_6695F0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M04-027, M06-006, M06-007

13. **SYN-013** [VERIFIED-BINARY, join] - T1 join J4 (S-M03 World streaming -> S-M04/S-M06/S-M09 frame sub-graphs): World slot-2 stream reader sub_72B8E0 passes callback sub_729130 to generic stream reader sub_9EE1D0 (line 20); sub_729130 calls sub_588CA0 (line 132), which calls ordered sub-graph builders sub_5863D0 (line 5, action/physics nodes) and sub_584DB0 (line 10, AI/crowd nodes).
   - Addresses: `SP:0x0072B8E0;SP:0x00729130;SP:0x00588CA0;SP:0x005863D0;SP:0x00584DB0` | Functions: `sub_72B8E0;sub_729130;sub_588CA0;sub_5863D0;sub_584DB0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M03-017, M04-027, M06-006, M09-004

14. **SYN-014** [UNPROVEN / UNVERIFIED, negative] - T1 join J5 (UNPROVEN): no static call edge was found in the fresh SP tree from HumanGround FSM functions (sub_1D80950, sub_1D65BB0, sub_1D634D0, sub_1DF4960, sub_1D51690, sub_1D40D80) to the PlayAlias chain (sub_6625D0, sub_65DCB0, sub_658CA0, sub_489970, sub_501060), and no alias id is passed by the FSM handlers; gameplay trigger -> alias selection remains UNPROVEN (cross-link SM05-Q1-07, M04-006, M04-008).
   - Functions/names: `sub_1D80950;sub_1D65BB0;sub_1D634D0;sub_1DF4960;sub_1D51690;sub_1D40D80;sub_6625D0;sub_65DCB0;sub_658CA0;sub_489970;sub_501060`
   - Cross-links (underlying VERIFIED-BINARY module claims): SM05-Q1-04, SM05-Q1-01, M04-006, M04-008, M04-009
   - METHOD=directed call-line scan of fresh SP tree files for the six FSM functions plus WP-3 function_xrefs lookup for the PlayAlias entrypoints; COVERED=fresh SP tree 01D80950.c/01D65BB0.c/01D634D0.c/01DF4960.c/01D51690.c/01D40D80.c full bodies, function_xrefs.tsv; NAMES=sub_1D80950,sub_1D65BB0,sub_1D634D0,sub_1DF4960,sub_1D51690,sub_1D40D80,sub_6625D0,sub_65DCB0,sub_658CA0,sub_489970,sub_501060

15. **SYN-015** [UNPROVEN / UNVERIFIED, negative] - T1 join J6 (UNPROVEN): no static call edge was found from HumanGround FSM functions to the physics traversal/collision query entrypoints sub_6133B0, sub_6130B0 or sub_69B240, and no named wall/ledge/vault-target/ground-snap query exists in the index; the parkour->collision-query link remains UNPROVEN (cross-link SM05-Q2-11, M06-017).
   - Functions/names: `sub_1D634D0;sub_1DF4960;sub_1D51690;sub_6133B0;sub_6130B0;sub_69B240`
   - Cross-links (underlying VERIFIED-BINARY module claims): M06-011, M06-012, M06-013, SM05-Q2-06
   - METHOD=directed call-line scan of the HumanGround FSM function files + review of WP-3 function_xrefs callers of sub_69B240 (15 callers, none in parkour FSM set) + index class/name negative; COVERED=fresh SP tree FSM files, function_xrefs.tsv, class_info_index.tsv SP; NAMES=sub_6133B0,sub_6130B0,sub_69B240,Vault,Mantle,Parkour,Sweep,ShapeCast

16. **SYN-016** [UNPROVEN / UNVERIFIED, inference] - T1 join J7 (UNPROVEN): the animation/action consumer that reads the per-state animation input block written at *(state+360) (SYN-009) is not statically traced; candidate action nodes ActionUpdateBeginAnimate (functor sub_669420) and AnimationUpdate registered in sub_5863D0 (M04-027) are not shown to read state+360, so the root-motion hand-off from locomotion to animation remains UNPROVEN.
   - Functions/names: `sub_1DF4960;sub_5863D0;sub_669420`
   - Cross-links (underlying VERIFIED-BINARY module claims): SM05-Q2-06, M04-027, SM05-Q2-03
   - METHOD=review of fresh SP tree 01DF4960.c block writes and 005863D0.c node registration plus module claim SM05-Q2-06; no read-back consumer traced; COVERED=fresh SP tree 01DF4960.c, 005863D0.c, claims-M04/M05 evidence; NAMES=state+360,ActionUpdateBeginAnimate,AnimationUpdate,sub_669420,sub_1A1DBD0

17. **SYN-017** [UNPROVEN / UNVERIFIED, negative] - T1 join J8 (UNPROVEN, optional UI/feedback hook): no static call edge was found from the parkour FSM/action functions to the S-M13 UI event machinery (dispatcher singleton sub_450EA0, enqueue sub_4545A0, pump sub_45C130) or to any HUD widget tick; any parkour -> UI feedback hook remains UNPROVEN (cross-link M13-030/M13-031/M13-032).
   - Functions/names: `sub_450EA0;sub_4545A0;sub_45C130;sub_1D634D0;sub_1DF4960`
   - Cross-links (underlying VERIFIED-BINARY module claims): M13-030, M13-031, M13-032, SM05-Q3-01
   - METHOD=directed scan of parkour FSM files for UI event entrypoint calls + review of S-M13 claims (M13-030..M13-032, M13-043..M13-044); COVERED=fresh SP tree parkour files, claims-M13.tsv, function_xrefs.tsv; NAMES=sub_450EA0,sub_4545A0,sub_45C130,sub_796370,dword_2ABEAC4,HUDModuleComponent

**Trace T1 summary:** 13 VERIFIED-BINARY trace steps/joins; UNPROVEN steps: SYN-014, SYN-015, SYN-016, SYN-017.

## T2 - Ship / naval flow (input -> ship physics/buoyancy/ocean -> sail motor -> health/damage actions -> combat events -> AI/convoy/fort/boarding -> mission/save/world ties)

**Story told by the verified chain (SP binary unless noted).** Ship physics step `sub_1CA3C30` fans out to transform helper `sub_1C51AD0`, buoyancy pass `sub_1C98EE0`, sink helper `sub_1C804B0`, `sub_1C9E330`, rudder helper `sub_1C80A80` and settings getter `sub_159F060` (SYN-018). Buoyancy samples the S-M06 ocean height query `sub_9556B0` three times (SYN-019, verified join J9 between S-M10 and S-M06). Sail motor force `sub_FE7870` -> speed factor `sub_FE7640` -> angle ratio `sub_FE7280`, plus the 5-key curve builder `sub_1726B30` (SYN-020). Naval descriptor rows bind `ShipPhysicComponent`, `SailManager`, `ShipHealthData`, `ShipCannonBankSettings` (class id `0x02D404B5`), `ShipCannonBankComponent` (SYN-021).

Ship health/damage action bodies `sub_1614CD0`/`sub_17F8D70` call ship-side helpers (SYN-022). The combat damage reaction handler `sub_173E190` checks damage event class ids, calls `Combat_SeamPredicate` (`sub_17106C0`) and dispatches via messenger `sub_18BA200` (SYN-023); the NPC health setter `sub_19FB4C0` calls event-send wrapper `sub_A014A0` (SYN-024, join J10). Ship AI/convoy/fort bodies and descriptor rows are verified (SYN-025, SYN-026).

**UNPROVEN joins (explicit):** S-M16 input -> ship tick `sub_1CA3C30` (0 callers in xrefs; SYN-027), ship damage actions -> combat reaction/event dispatch (SYN-028), and ship state -> SaveGameManager/mission/Domino (SYN-029) are NOT statically proven.

### Numbered claims chain

1. **SYN-018** [VERIFIED-BINARY, code] - T2 step 1 (ship physics step fan-out, S-M10): per-step ship physics function sub_1CA3C30 calls transform helper sub_1C51AD0 (line 10), buoyancy/viscosity pass sub_1C98EE0 (line 12), sink-branch helper sub_1C804B0 (line 15), post helpers sub_1C7FD90/sub_1C9A690 (lines 19-20), stickiness pass sub_1C9E330 (line 23), sub_1C9EC70 (line 24), rudder/steer helper sub_1C80A80 (line 33) and settings getter sub_159F060 (line 40).
   - Addresses: `SP:0x01CA3C30;SP:0x01C51AD0;SP:0x01C98EE0;SP:0x01C804B0;SP:0x01C9E330;SP:0x01C80A80;SP:0x0159F060` | Functions: `sub_1CA3C30;sub_1C51AD0;sub_1C98EE0;sub_1C804B0;sub_1C9E330;sub_1C80A80;sub_159F060`
   - Cross-links (underlying VERIFIED-BINARY module claims): M10-005, M10-008, M10-009, M10-062, M10-063

2. **SYN-019** [VERIFIED-BINARY, join] - T2 join J9 (S-M10 ship buoyancy -> S-M06 ocean height): ship buoyancy pass sub_1C98EE0 samples ocean height via sub_9556B0 three times (lines 335, 353, 370) with the ocean component pointer resolved from the ship's slot-0 driver object; sub_9556B0 is the VisualOceanComponent height query (S-M06 M06-027).
   - Addresses: `SP:0x01C98EE0;SP:0x009556B0` | Functions: `sub_1C98EE0;sub_9556B0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M10-054, M10-031, M06-027, M06-031

3. **SYN-020** [VERIFIED-BINARY, code] - T2 step 2 (sail motor chain, S-M10): SailManager pre-physics force sub_FE7870 calls speed-factor routine sub_FE7640 (line 61); sub_FE7640 calls angle-ratio routine sub_FE7280 at line 35; sub_1726B30 builds the 5-key points-of-sail curve via five sub_63F2A0 add-point calls (lines 4-8).
   - Addresses: `SP:0x00FE7870;SP:0x00FE7640;SP:0x00FE7280;SP:0x01726B30;SP:0x0063F2A0` | Functions: `sub_FE7870;sub_FE7640;sub_FE7280;sub_1726B30;sub_63F2A0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M10-010, M10-011, M10-012, M10-013

4. **SYN-021** [VERIFIED-BINARY, data] - T2 step 1b/2b (naval descriptor rows, S-M10): SP class_info_index rows bind ShipPhysicComponent (id 0x795CEEA3, ci 0x02ABB290, vt 0x0272D378, size 0x8C0), SailManager (id 0x6B8F24D7, ci 0x0289AB88, vt 0x0268A098, size 0x2D0), ShipHealthData (id 0x4B426FC9, ci 0x02909210, vt 0x026A855C, size 0x48), ShipCannonBankSettings (id 0x02D404B5, ci 0x0297BC20, vt 0x026C8468, size 0x40) and ShipCannonBankComponent (id 0x191C41CF, ci 0x02A7F810, vt 0x0271CB60, size 0x2C).
   - Addresses: `SP:0x02ABB290;SP:0x0289AB88;SP:0x02909210;SP:0x0297BC20;SP:0x02A7F810` | Functions: `ShipPhysicComponent;SailManager;ShipHealthData;ShipCannonBankSettings;ShipCannonBankComponent`
   - Cross-links (underlying VERIFIED-BINARY module claims): M10-001, M10-002, M10-003, M10-026, M10-029

5. **SYN-022** [VERIFIED-BINARY, code] - T2 step 3 (ship health/damage action bodies, S-M10): sub_1614CD0 resolves its target through sub_1038330 (line 18) and executes via sub_160EF80 (line 59); sub_17F8D70 resolves the ship via sub_FB3220 (line 74), sub_11D0E00 (line 81) and finishes with sub_64A020 (line 174) - both are action bodies over ship components, not combat-event dispatchers (see SYN-028).
   - Addresses: `SP:0x01614CD0;SP:0x017F8D70;SP:0x01038330;SP:0x0160EF80;SP:0x00FB3220;SP:0x011D0E00;SP:0x0064A020` | Functions: `sub_1614CD0;sub_17F8D70;sub_1038330;sub_160EF80;sub_FB3220;sub_11D0E00;sub_64A020`
   - Cross-links (underlying VERIFIED-BINARY module claims): M10-032, M10-033

6. **SYN-023** [VERIFIED-BINARY, code] - T2 step 4 (combat damage reaction and dispatch, S-M07/S-M11): damage reaction handler sub_173E190 matches damage event class ids via sub_A1D0D0 (line 46), calls named Combat_SeamPredicate (sub_17106C0) at line 65, sends an event via sub_A014A0 at line 140, and dispatches through messenger loop sub_18BA200 after sub_18BA3D0 (lines 278-280).
   - Addresses: `SP:0x0173E190;SP:0x017106C0;SP:0x018BA200;SP:0x018BA3D0;SP:0x00A014A0` | Functions: `sub_173E190;Combat_SeamPredicate;sub_18BA200;sub_18BA3D0;sub_A014A0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M07-011, M07-012, M07-013, M07-031, M07-032, M11-016, M11-017

7. **SYN-024** [VERIFIED-BINARY, join] - T2 join J10 (S-M07 health setter -> event send helper): NPC health setter sub_19FB4C0 calls event-send wrapper sub_A014A0(dword_4E1CC40, 0) (line 12); sub_A014A0 builds its 16-byte stack descriptor and forwards to sub_A00FD0 (line 12 of 00A014A0.c).
   - Addresses: `SP:0x019FB4C0;SP:0x00A014A0;SP:0x00A00FD0` | Functions: `sub_19FB4C0;sub_A014A0;sub_A00FD0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M07-016, M07-031, M11-016

8. **SYN-025** [VERIFIED-BINARY, code] - T2 step 5 (ship AI / convoy / fort bodies, S-M10): ShipAI slot sub_164CAD0 lazily creates referenced components via sub_1AA26E0 and register-helper sub_A02450 (lines 46-52); NavalConvoyManager slot sub_101ECF0 allocates an entry via sub_1774450 and registers it at this+32 via sub_A02450 (lines 45-52); FortTowerManager slot sub_1BA0500 runs its tower update helpers sub_1B94F10/sub_1B6FCB0 (lines 42-43).
   - Addresses: `SP:0x0164CAD0;SP:0x0101ECF0;SP:0x01BA0500;SP:0x01AA26E0;SP:0x01774450;SP:0x01B94F10` | Functions: `sub_164CAD0;sub_101ECF0;sub_1BA0500;sub_1AA26E0;sub_1774450;sub_1B94F10`
   - Cross-links (underlying VERIFIED-BINARY module claims): M10-044, M10-047, M10-055

9. **SYN-026** [VERIFIED-BINARY, data] - T2 step 5b (naval world/AI/fort/boarding descriptor rows, S-M10): SP class_info_index rows bind ShipAI (id 0x6627B0DF, ci 0x029BC170, vt 0x026DCAE8, size 0x98), NavalConvoyManager (id 0xDAA62A73, ci 0x028A6928, vt 0x0268CDD8, size 0xCC), FortTowerManager (id 0x4E1E3FFE, ci 0x02A911C0, vt 0x02722048, size 0xF0) and NavalBoardingSettings (id 0xDDDD6CB3, ci 0x0294FAA0, vt 0x026BC11C, size 0x890).
   - Addresses: `SP:0x029BC170;SP:0x028A6928;SP:0x02A911C0;SP:0x0294FAA0` | Functions: `ShipAI;NavalConvoyManager;FortTowerManager;NavalBoardingSettings`
   - Cross-links (underlying VERIFIED-BINARY module claims): M10-040, M10-043, M10-050, M10-051

10. **SYN-027** [UNPROVEN / UNVERIFIED, negative] - T2 join K1 (UNPROVEN): the S-M16 input/pad path to the ship physics step sub_1CA3C30 and SailManager motor sub_FE7870 is not statically joined; sub_1CA3C30 has 0 callers in WP-3 function_xrefs (no frame-graph node invoking it), so input -> ship tick ordering remains UNPROVEN (cross-link M10-068, M10-069, M16-046).
   - Functions/names: `sub_1CA3C30;sub_FE7870;sub_A07F20`
   - Cross-links (underlying VERIFIED-BINARY module claims): M10-005, M16-006, M16-007, M16-008
   - METHOD=WP-3 function_xrefs caller lookup for 0x01CA3C30/0x00FE7870 + review of fresh SP frame graphs (sub_470B00/sub_5863D0 name lines) and S-M16 claims; COVERED=function_xrefs.tsv, fresh SP tree 00470B00.c/005863D0.c/01CA3C30.c, claims-M10/M16; NAMES=sub_1CA3C30,sub_FE7870,sub_A07F20,ShipPhysicComponent,ShipPhysicsUpdate,UpdateShip

11. **SYN-028** [UNPROVEN / UNVERIFIED, negative] - T2 join K2 (UNPROVEN): the link from ship health/damage actions sub_1614CD0/sub_17F8D70 to the combat damage reaction handler sub_173E190 / FightDamageEvent dispatch (sub_18BA200) is not statically established; no call edge was found and only event/descriptor name overlap is verified (cross-link M07-043, M10-070).
   - Functions/names: `sub_1614CD0;sub_17F8D70;sub_173E190;sub_18BA200`
   - Cross-links (underlying VERIFIED-BINARY module claims): M07-043, M10-032, M10-033, M07-013
   - METHOD=directed call-line scan of fresh SP tree 01614CD0.c/017F8D70.c (full bodies) + WP-3 function_xrefs review; COVERED=fresh SP tree 01614CD0.c, 017F8D70.c, 0173E190.c, function_xrefs.tsv; NAMES=FightDamageEvent,DamageEvent,sub_173E190,sub_18BA200,ActionFireShipCannon,sub_1463F10

12. **SYN-029** [UNPROVEN / UNVERIFIED, negative] - T2 join K3 (UNPROVEN): no static call edge was found tying ship step/buoyancy/convoy/fort/boarding code to SaveGameManager (S-M11) or to mission Domino state; naval objects are world-owned components by descriptor only, so ship-state persistence/save ties remain UNPROVEN (cross-link M10-043, M10-051, M11-021, M03-015).
   - Functions/names: `sub_1CA3C30;sub_1C98EE0;sub_164CAD0;sub_101ECF0;sub_1BA0500`
   - Cross-links (underlying VERIFIED-BINARY module claims): M10-043, M10-051, M11-021, M03-015
   - METHOD=directed scan of fresh SP tree naval function bodies for SaveGameManager/mission/Domino entrypoint calls + review of claims-M10/M11/M03; COVERED=fresh SP tree naval bodies, claims-M11.tsv, claims-M03.tsv, class_info_index.tsv; NAMES=SaveGameManager,sub_447990,sub_43D1B0,DominoManager,MarineConvoySaveData,NavalConvoyManager

**Trace T2 summary:** 9 VERIFIED-BINARY trace steps/joins; UNPROVEN steps: SYN-027, SYN-028, SYN-029.

## T3 - Mission / Domino / save flow (bootstrap/save/Domino -> MissionRoot/MissionManager -> DominoScriptDefinition/Instance hash -> Domino PlayAlias -> event send/dispatch -> SaveGameManager -> resource/forge tie)

**Story told by the verified chain (SP binary).** Engine bootstrap `sub_47F950` calls SaveGameManager bootstrap `sub_447DB0` and constructs the embedded Domino object via `sub_47F6D0` (SYN-030, join J11). `MissionRoot` deserialiser `sub_682530` reads the group array and binds class token `0xC0576C2D` = `MissionGroup` (SYN-031; descriptor rows SYN-032). `MissionManager` slot-2 stream handler `sub_621EE0` reads its tiny serialised state (SYN-033). Domino rows bind `DominoManager`, `DominoScriptDefinition` (hash `0xE802B9DA`), `DominoScriptInstance` (SYN-034); `sub_717770` reads class token `-402474534` = `0xE802B9DA` (SYN-035).

The scripted Domino hook `sub_161C990` resolves `ActionComponent` via `sub_648BA0`/`sub_5200C0` and submits through `sub_6625D0` (SYN-036, join J12 with S-M04/S-M05). Messenger dispatch `sub_18BA200` walks the listener list (SYN-037). SaveGameManager lifecycle spans `sub_447DB0` -> `sub_447990`, background `sub_43DDF0`, writer `sub_43D1B0` (SYN-038), `assassin.sav` helper `sub_5F20E0` -> `sub_5F2000` (SYN-039) and descriptor row (SYN-040). The outer frame graph binds `"DominoStep"` functor `sub_6476E0` on DominoManager global `dword_2AC08A0` (SYN-042, join J14 with S-M01/S-M11).

**UNPROVEN joins (explicit):** mission/save/Domino -> S-M02 forge/archive I/O (SYN-041, join J13) and Domino operator VM / mission objective notification chain (SYN-043, join J15) are NOT statically proven.

### Numbered claims chain

1. **SYN-030** [VERIFIED-BINARY, join] - T3 join J11 (S-M01 engine bootstrap -> S-M11 SaveGameManager bootstrap + Domino embedded ctor): engine bootstrap sub_47F950 calls SaveGameManager bootstrap sub_447DB0 (line 33) and constructs the embedded Domino manager object through sub_47F6D0 (line 44).
   - Addresses: `SP:0x0047F950;SP:0x00447DB0;SP:0x0047F6D0` | Functions: `sub_47F950;sub_447DB0;sub_47F6D0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M11-022, M11-010, M01-005, M01-006

2. **SYN-031** [VERIFIED-BINARY, code] - T3 step 2 (MissionRoot deserialiser binds MissionGroup, S-M11): MissionRoot stream reader sub_682530 reads a u16-counted group array at this+24 via sub_623190 (line 12) and per element reads class token -1068012499 = 0xC0576C2D (MissionGroup) via sub_9FC0B0 (line 15), then a second 4-byte-element array at this+32 via sub_40E330 (line 20).
   - Addresses: `SP:0x00682530;SP:0x00623190;SP:0x009FC0B0;SP:0x0040E330` | Functions: `sub_682530;sub_623190;sub_9FC0B0;sub_40E330`
   - Cross-links (underlying VERIFIED-BINARY module claims): M11-003

3. **SYN-032** [VERIFIED-BINARY, data] - T3 step 2b (mission architecture descriptor rows, S-M11): SP class_info_index rows bind MissionManager (id 0x59365930, ci 0x0277F648, vt 0x01E59B68, size 0x134, factory 0x00633340), MissionRoot (id 0xE6545731, ci 0x0278AE78, vt 0x01E5DCC4, size 0x2C) and MissionGroup (id 0xC0576C2D, ci 0x027739C8, vt 0x01E54C94, size 0x44) - the class id matching SYN-031's token.
   - Addresses: `SP:0x0277F648;SP:0x0278AE78;SP:0x027739C8` | Functions: `MissionManager;MissionRoot;MissionGroup`
   - Cross-links (underlying VERIFIED-BINARY module claims): M11-001, M11-003

4. **SYN-033** [VERIFIED-BINARY, code] - T3 step 2c (MissionManager serialised state, S-M11): MissionManager slot-2 stream handler sub_621EE0 calls sub_1A75160 (line 5) and sub_9F0990 (line 7) over the tiny serialised state (two u32 + two bytes per M11-004).
   - Addresses: `SP:0x00621EE0;SP:0x01A75160;SP:0x009F0990` | Functions: `sub_621EE0;sub_1A75160;sub_9F0990`
   - Cross-links (underlying VERIFIED-BINARY module claims): M11-004

5. **SYN-034** [VERIFIED-BINARY, data] - T3 step 3 (Domino runtime descriptor rows, S-M11): SP class_info_index rows bind DominoManager (id 0xABAB9139, ci 0x02783968, vt 0x01E5B1B0, size 0x170, factory 0x00648610), DominoScriptDefinition (id 0xE802B9DA, ci 0x027BBA78, size 0x48, factory 0x007D03C0, no vtable) and DominoScriptInstance (id 0xDB4C01AA, ci 0x027A1FD0, vt 0x01E67A68, size 0x50, factory 0x0072E480).
   - Addresses: `SP:0x02783968;SP:0x027BBA78;SP:0x027A1FD0` | Functions: `DominoManager;DominoScriptDefinition;DominoScriptInstance`
   - Cross-links (underlying VERIFIED-BINARY module claims): M11-007, M11-012

6. **SYN-035** [VERIFIED-BINARY, code] - T3 step 3b (DominoScriptInstance deserialiser binds DominoScriptDefinition hash, S-M11): sub_717770 runs generic stream reader sub_9EE1D0 with callback sub_711320 (line 12), then per element reads class token -402474534 = 0xE802B9DA (DominoScriptDefinition) via sub_9FC0B0 (line 18) and a 4-byte-element array via sub_40E330 (line 21).
   - Addresses: `SP:0x00717770;SP:0x00711320;SP:0x009EE1D0;SP:0x009FC0B0;SP:0x0040E330` | Functions: `sub_717770;sub_711320;sub_9EE1D0;sub_9FC0B0;sub_40E330`
   - Cross-links (underlying VERIFIED-BINARY module claims): M11-012

7. **SYN-036** [VERIFIED-BINARY, join] - T3 join J12 (S-M11/S-M05 Domino script hook -> S-M04 action PlayAlias): scripted PlayAlias path sub_161C990 resolves the ActionComponent class via sub_648BA0 (line 125) and the component via sub_5200C0 (line 126), then submits the alias through sub_6625D0 with flags 1 + blend pointer (line 133) or flags 11 (line 138), always (0xFFFF, 3).
   - Addresses: `SP:0x0161C990;SP:0x00648BA0;SP:0x005200C0;SP:0x006625D0` | Functions: `sub_161C990;sub_648BA0;sub_5200C0;sub_6625D0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M11-013, M04-019, M04-020, SM05-Q3-07, SM05-Q5-01

8. **SYN-037** [VERIFIED-BINARY, code] - T3 step 4 (event dispatch loop, S-M07/S-M11): messenger dispatch sub_18BA200 walks the listener list via sub_A00CB0 on *a1 (line 12) and invokes virtual handler v5[12] (line 16), looping while the handler returns 2 (line 17); it is the callee of the damage reaction handler sub_173E190 (SYN-023) and of the combat dispatch claims (M07-030/M07-032).
   - Addresses: `SP:0x018BA200;SP:0x00A00CB0` | Functions: `sub_18BA200;sub_A00CB0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M11-017, M07-030, M07-032

9. **SYN-038** [VERIFIED-BINARY, code] - T3 step 5 (SaveGameManager lifecycle, S-M11): sub_447DB0 allocates 0x2E4 bytes (line 9), constructs via sub_447990 (line 12), registers the singleton and starts thread "SaveGameManagerBackgroundThread" (line 24); sub_43DDF0 emits trace "Engine::SaveGameManager" (line 8) and loops on sub_43D920 (line 19); writer sub_43D1B0 writes the payload via vtable slot +4 on v34[139] (line 122).
   - Addresses: `SP:0x00447DB0;SP:0x00447990;SP:0x0043DDF0;SP:0x0043D1B0` | Functions: `sub_447DB0;sub_447990;sub_43DDF0;sub_43D1B0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M11-021, M11-022, M11-024, M11-025

10. **SYN-039** [VERIFIED-BINARY, code] - T3 step 5b (assassin.sav profile helpers, S-M11): sub_5F20E0 tails into sub_5F2000(*ArgList, "assassin.sav", lpBuffer, nNumberOfBytesToWrite) (line 3), the profile save write helper.
   - Addresses: `SP:0x005F20E0;SP:0x005F2000` | Functions: `sub_5F20E0;sub_5F2000`
   - Cross-links (underlying VERIFIED-BINARY module claims): M11-026

11. **SYN-040** [VERIFIED-BINARY, data] - T3 step 5c (SaveGameManager descriptor row, S-M11): SP class_info_index row binds SaveGameManager (id 0xAF8133E7, ci 0x0274A880, vt 0x01E419AC, size 0x2E4, factory 0x0044C320) - size matches the 0x2E4 allocation in SYN-038.
   - Addresses: `SP:0x0274A880` | Functions: `SaveGameManager`
   - Cross-links (underlying VERIFIED-BINARY module claims): M11-027, M11-021, M11-022

12. **SYN-041** [UNPROVEN / UNVERIFIED, negative] - T3 join J13 (UNPROVEN): no static call edge was found from MissionRoot/MissionManager/Domino/SaveGameManager bodies to S-M02 forge/archive I/O entrypoints (sub_A405E0 container check, sub_A47100 header/decode, sub_4557B0 forge scan, sub_A27940 streaming handle); the mission/save -> forge resource-load tie is UNPROVEN beyond shared descriptor/registry conventions (cross-link M02-013, M02-014, M11-029).
   - Functions/names: `sub_682530;sub_621EE0;sub_161C990;sub_447990;sub_43D1B0;sub_A405E0;sub_A47100;sub_4557B0;sub_A27940`
   - Cross-links (underlying VERIFIED-BINARY module claims): M02-013, M02-014, M11-003, M11-025
   - METHOD=directed call-line scan of fresh SP tree for mission/Domino/save bodies + WP-3 function_xrefs caller lookup for 0xA27940 (2 callers: sub_A2BBC0/sub_A2C170, neither in mission/save set); COVERED=fresh SP tree 00682530.c/00621EE0.c/0161C990.c/00447990.c/0043D1B0.c, function_xrefs.tsv, claims-M02/M11; NAMES=sub_A405E0,sub_A47100,sub_4557B0,sub_A27940,ModPackages,DataPC_*.forge

13. **SYN-042** [VERIFIED-BINARY, join] - T3 join J14 (S-M01 frame graph -> S-M11 DominoManager tick): outer frame task graph builder sub_470B00 binds functor sub_6476E0 on global DominoManager pointer dword_2AC08A0 via sub_16ABF40 (lines 167/169) and names the task "DominoStep" (line 172); dword_2AC08A0 is the DominoManager singleton stored by sub_648130 (M11-009).
   - Addresses: `SP:0x00470B00;SP:0x006476E0;SP:0x016ABF40` | Functions: `sub_470B00;sub_6476E0;sub_16ABF40`
   - Cross-links (underlying VERIFIED-BINARY module claims): M11-008, M11-009, M11-010, M01-012, M01-052

14. **SYN-043** [UNPROVEN / UNVERIFIED, inference] - T3 join J15 (UNPROVEN): Domino operator/VM evaluation and mission objective/activity notification chain beyond PlayAlias are not traced; the mission global tick that drives MissionStepDomino (sub_521900) and the operator VM that consumes DominoScriptDefinition are not statically connected in this pass (cross-link M11 not-traced list, M04-033, M18-026).
   - Functions/names: `sub_521900;sub_717770;sub_161C990`
   - Cross-links (underlying VERIFIED-BINARY module claims): M11-005, M11-007, M11-012, M04-027
   - METHOD=review of module claim ledgers M11/M04/M18 and directed scan for callers of sub_521900/sub_717770 consumers; COVERED=claims-M11.tsv, claims-M04.tsv, claims-M18.tsv, fresh SP tree 00521900 domain not traced; NAMES=MissionStepDomino,sub_521900,DominoScriptDefinition,DominoOperator,operator VM,ObjectiveNotification

**Trace T3 summary:** 12 VERIFIED-BINARY trace steps/joins; UNPROVEN steps: SYN-041, SYN-043.

## T4 - Spawn / world lifecycle flow (resource registry -> world stream records -> HandleContainer ids -> spawn request submit -> build job/params build -> EntityBuilder -> component add-to-world -> MP replication variant)

**Story told by the verified chain.** S-M03 Entity clone `sub_52A980` allocates through the S-M02 descriptor-driven allocator `sub_A38120` (SYN-044, join J16: the verified resource-registry -> world-entity tie). World slot-2 stream reader `sub_72B8E0` reads the class arrays/tokens and its callback `sub_729130` calls `sub_588CA0` -> `sub_5863D0`/`sub_584DB0` (SYN-045, with SYN-013); descriptor rows bind `World`, `Entity`, `EntityBuilder`, `SpawningSpecification` (SYN-046). HandleContainer id registry `sub_9F0B50` -> `sub_A200D0` and reverse lookup `sub_A1F160` gate on `byte_27F4AC6` and walk the 16-byte record table via `sub_A1E8D0` (SYN-047).

Spawn submit `sub_569560` -> manager vt+132 factory `sub_F72ED0` -> `sub_5B06B0` (own vt+40) -> owner setter `sub_79C6C0` -> SpawningRequest::Spawn `sub_79B8D0` (client vt+136 enqueue) (SYN-048). Build job `sub_5C5770` and params build `sub_46D8E0` bodies verified separately (SYN-049). EntityBuilder build slot `sub_5FAC00` is the same raw function claimed by S-M12 and S-M03 (SYN-050, join J17). Entity slot-21 `sub_5131F0` emits `"OnAddToWorld"` and invokes component virtual +144 (SYN-051, join J18). MP replication variant: MP rows for `SpawnNetworkParams`/`SpawningSpecification` (SYN-052), serializer `sub_C0394F` reading Replicated/AlwaysRelevant bytes, and MP spawn-point handshake table `sub_4C2743` (SYN-053).

**UNPROVEN joins (explicit):** direct `sub_5C5770` -> `sub_46D8E0` build edge and forge-loader -> spawn-spec tie (SYN-054, join J19), and spawn/EntityBuilder -> Entity slot-21 `OnAddToWorld` link (SYN-055, join J20) are NOT statically proven.

### Numbered claims chain

1. **SYN-044** [VERIFIED-BINARY, join] - T4 join J16 (S-M03 Entity clone -> S-M02 descriptor allocator): Entity slot-3 instantiation sub_52A980 obtains/creates the clone target via descriptor manager sub_A380E0(off_275E670) (line 54), initialises it with sub_5130E0 (line 55), and allocates the registered Entity instance through the S-M02 descriptor-driven allocator sub_A38120(off_275E670, v3) (line 56).
   - Addresses: `SP:0x0052A980;SP:0x00A380E0;SP:0x00A38120;SP:0x005130E0` | Functions: `sub_52A980;sub_A380E0;sub_A38120;sub_5130E0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M03-030, M02-014

2. **SYN-045** [VERIFIED-BINARY, code] - T4 step 1 (World stream reader records, S-M03): World slot-2 stream reader sub_72B8E0 reads a u16-counted class array at this+48 via sub_623190 (line 22), tokens -950003486 (line 25), -1745030626 (line 29), -962953423 (line 35), 2080437935 (line 38) for this+16, 1951854281 (line 49), 1951854281 (line 56) and -319853093 (line 57) for this+12, and finishes with sub_722650 (line 76).
   - Addresses: `SP:0x0072B8E0;SP:0x00623190;SP:0x00722650` | Functions: `sub_72B8E0;sub_623190;sub_722650`
   - Cross-links (underlying VERIFIED-BINARY module claims): M03-017, M03-018, M03-029, M03-016

3. **SYN-046** [VERIFIED-BINARY, data] - T4 step 1b (world/entity/spawn descriptor rows, S-M03/S-M12): SP class_info_index rows bind World (id 0xFBB63E47, ci 0x027A2710, vt 0x01E67CD8, size 0xAE0, factory 0x00733D90), Entity (id 0x0984415E, ci 0x02760EF0, vt 0x01E4CE90, size 0x100, factory 0x0052B750), EntityBuilder (id 0x971A842E, ci 0x0277A4D8, vt 0x01E57790, size 0xA0, factory 0x006051D0) and SpawningSpecification (id 0xFC668456, ci 0x0275C168, vt 0x01E4A278, size 0x60, factory 0x00504550).
   - Addresses: `SP:0x027A2710;SP:0x02760EF0;SP:0x0277A4D8;SP:0x0275C168` | Functions: `World;Entity;EntityBuilder;SpawningSpecification`
   - Cross-links (underlying VERIFIED-BINARY module claims): M03-015, M03-001, M03-003, M12-001

4. **SYN-047** [VERIFIED-BINARY, code] - T4 step 2 (HandleContainer object-id registry, S-M03/S-M01): HandleContainer_GetObjectID sub_9F0B50 forwards to HandleContainer_ResolveObjectID(sub_A200D0) with allowWrite=1 (line 4); sub_A200D0 locks dword_4DD601C (line 11), checks gate byte_27F4AC6 (line 12) and walks the 16-byte-record table via sub_A1E8D0 (line 16); reverse lookup sub_A1F160 returns 0 for null args (line 8-9), locks, returns 0 when byte_27F4AC6 is clear (line 11-14), and resolves via sub_A1E8D0 (line 16).
   - Addresses: `SP:0x009F0B50;SP:0x00A200D0;SP:0x00A1F160;SP:0x00A1E8D0` | Functions: `sub_9F0B50;sub_A200D0;sub_A1F160;sub_A1E8D0;HandleContainer_GetObjectID;HandleContainer_ResolveObjectID`
   - Cross-links (underlying VERIFIED-BINARY module claims): M03-005, M03-006, M03-008, M01-033, M01-034, M01-036

5. **SYN-048** [VERIFIED-BINARY, code] - T4 step 3 (spawn request submit pipeline, S-M12): submit helper sub_569560 creates the request through spawning manager dword_2AC1E88 vtable slot +132 with (spec, ctx) (line 6), sets the owner via sub_79C6C0 (line 10) and calls SpawningRequest::Spawn sub_79B8D0 (line 11); factory sub_F72ED0 resolves client set sub_4F32B0 (line 9), strategy type sub_4F33A0 (line 13) and creates the request via sub_5B06B0 (line 17); sub_5B06B0 calls own vtable slot +40 to allocate the request (line 5), stores spec at req+16 (line 6) and calls sub_4EDF60 (line 7); Spawn sub_79B8D0 gates on own slot 0 (line 5), sets state dwords (lines 7-10), links the request via sub_48A390 (line 11) and enqueues it to client vtable slot +136 (line 13).
   - Addresses: `SP:0x00569560;SP:0x00F72ED0;SP:0x005B06B0;SP:0x0079C6C0;SP:0x0079B8D0;SP:0x004F32B0;SP:0x004F33A0;SP:0x0048A390` | Functions: `sub_569560;sub_F72ED0;sub_5B06B0;sub_79C6C0;sub_79B8D0;sub_4F32B0;sub_4F33A0;sub_48A390`
   - Cross-links (underlying VERIFIED-BINARY module claims): M12-003, M12-004, M12-005, M12-006, M12-007

6. **SYN-049** [VERIFIED-BINARY, code] - T4 step 4 (build job / params build callbacks, S-M12): build job sub_5C5770 marks req+32=2, calls client slot +4, records the built pair via sub_5BC470 (line 19), reads position params via sub_E10E50 (line 23) and calls sub_44D0F0 (line 43); params build sub_46D8E0 reads handle at params+76, toggles sub_79BC00 around holder vtable slot +68 (lines 17/20) and calls sub_469D10 (line 22).
   - Addresses: `SP:0x005C5770;SP:0x005BC470;SP:0x00E10E50;SP:0x0044D0F0;SP:0x0046D8E0;SP:0x0079BC00;SP:0x00469D10` | Functions: `sub_5C5770;sub_5BC470;sub_E10E50;sub_44D0F0;sub_46D8E0;sub_79BC00;sub_469D10`
   - Cross-links (underlying VERIFIED-BINARY module claims): M12-015, M12-016, M12-021

7. **SYN-050** [VERIFIED-BINARY, join] - T4 join J17 (S-M12 spawn build -> S-M03 EntityBuilder build slot): EntityBuilder build routine sub_5FAC00 enters duplication/new-entity scopes via sub_A2D5A0 (line 7) and sub_A2F320 (line 10), calls sub_7A22F0 (line 5), sub_79DD50 (line 6), resolves via sub_162BEE0 (line 11) / sub_8B2B10 (line 12), and returns sub_7A2380 (line 13); the same sub_5FAC00 is EntityBuilder vtable slot 17 (S-M03 M03-034) and the spawn build endpoint (S-M12 M12-017).
   - Addresses: `SP:0x005FAC00;SP:0x007A22F0;SP:0x0079DD50;SP:0x0162BEE0;SP:0x008B2B10;SP:0x007A2380` | Functions: `sub_5FAC00;sub_7A22F0;sub_79DD50;sub_162BEE0;sub_8B2B10;sub_7A2380`
   - Cross-links (underlying VERIFIED-BINARY module claims): M12-017, M03-034, M03-003

8. **SYN-051** [VERIFIED-BINARY, join] - T4 join J18 (S-M03 Entity slot 21 -> component OnAddToWorld virtual): Entity/EntityGroup slot 21 sub_5131F0 walks the component pointer array at this+96 (count u16 this+102) (lines 17-20), emits the scope label "OnAddToWorld" when dword_27BF080==2 (line 31), and invokes component virtual slot +144 on each element (line 41); the component descriptor side is ActionComponent (S-M04 M04-001).
   - Addresses: `SP:0x005131F0;SP:0x005130E0` | Functions: `sub_5131F0;sub_5130E0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M03-012, M04-001

9. **SYN-052** [VERIFIED-BINARY, data] - T4 step 5 (MP replication variant descriptor rows, S-M12/S-M17): MP class_info_index rows bind SpawnNetworkParams (id 0x407FB05F, ci 0x018E3B60, vt 0x0141ABDC, size 0x10, base 0xB8AAA369) and MP SpawningSpecification (id 0xFC668456, ci 0x018E3A40, vt 0x0141B168, size 0x5C) - MP-only NetworkParams carrying Replicated/AlwaysRelevant bytes at +0xC/+0xD (M12-047).
   - Addresses: `MP:0x018E3B60;MP:0x018E3A40` | Functions: `SpawnNetworkParams;SpawningSpecification`
   - Cross-links (underlying VERIFIED-BINARY module claims): M12-039, M12-045, M12-047, M17-048

10. **SYN-053** [VERIFIED-BINARY, code] - T4 step 5b (MP SpawnNetworkParams serializer + spawn message table, S-M12/S-M17): MP serializer sub_C0394F calls sub_C00FA6 (line 5), bounds-checks stream position +2 against size (line 6), and reads two bytes into this+12 (line 8) and this+13 (line 10); MP spawn-point handshake table sub_4C2743 registers two message ranges via sub_C2FDFC (lines 10-11) and binds handlers for "AskSpawnPointToServer", "TellServerSpawnIsDone", "AnswerSpawnPointToDuplica" and "M2All_WarmUpTaunt" via sub_11FC7E0/sub_122D3A0/sub_C3348C (lines 12-23).
   - Addresses: `MP:0x00C0394F;MP:0x00C00FA6;MP:0x004C2743;MP:0x00C2FDFC;MP:0x00C3348C;MP:0x011FC7E0;MP:0x0122D3A0` | Functions: `sub_C0394F;sub_C00FA6;sub_4C2743;sub_C2FDFC;sub_C3348C;sub_11FC7E0;sub_122D3A0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M12-045, M17-036, M17-020, M17-021, M17-022

11. **SYN-054** [UNPROVEN / UNVERIFIED, negative] - T4 join J19 (UNPROVEN): no direct static call edge exists in fresh SP xrefs between the spawn build job sub_5C5770 and the params build sub_46D8E0 (callers of 0x46D8E0 are sub_1128740, sub_1898E20, sub_1996AB0 - not sub_5C5770), and no call edge was found from S-M02 forge/container loaders to spawning spec/request entrypoints; the forge -> spawn-spec -> build ordering is therefore UNPROVEN beyond the shared job-callback conventions (cross-link M12-015, M12-016, M02-008, M02-010).
   - Functions/names: `sub_5C5770;sub_46D8E0;sub_569560;sub_A405E0;sub_A47100;sub_4557B0`
   - Cross-links (underlying VERIFIED-BINARY module claims): M12-015, M12-016, M02-008, M02-010
   - METHOD=WP-3 function_xrefs caller lookup for 0x005C5770 (no callers) and 0x0046D8E0 (callers 0x01128740/0x01898E20/0x01996AB0) + directed scan of S-M02 loader bodies + review of claims-M12/M02; COVERED=function_xrefs.tsv, fresh SP tree 005C5770.c/0046D8E0.c, claims-M12/M02; NAMES=sub_5C5770,sub_46D8E0,sub_569560,sub_A405E0,sub_A47100,sub_4557B0,SpawningSpecification

12. **SYN-055** [UNPROVEN / UNVERIFIED, negative] - T4 join J20 (UNPROVEN): the spawn build/EntityBuilder path (sub_5C5770/sub_5FAC00) is not statically shown to call Entity slot-21 sub_5131F0 (OnAddToWorld virtual +144); world-add/remove instead flow through command helpers sub_5A7F20/sub_5A8080 and drain sub_5A8B00 (M12-033/M12-034/M12-035), so the exact build -> OnAddToWorld -> action-component link remains UNPROVEN.
   - Functions/names: `sub_5C5770;sub_5FAC00;sub_5131F0;sub_5A7F20;sub_5A8080;sub_5A8B00`
   - Cross-links (underlying VERIFIED-BINARY module claims): M03-012, M12-017, M12-033, M12-034, M12-035
   - METHOD=directed call-line scan of fresh SP tree 005C5770.c/005FAC00.c/005131F0.c + WP-3 function_xrefs review of 0x005131F0 callers; COVERED=fresh SP tree files, function_xrefs.tsv, claims-M03/M12; NAMES=sub_5131F0,OnAddToWorld,+144,sub_5A7F20,sub_5A8080,sub_5A8B00,EntityBuilder

**Trace T4 summary:** 10 VERIFIED-BINARY trace steps/joins; UNPROVEN steps: SYN-054, SYN-055.

## 4. Cross-module address / call-chain tables

### 4.1 Verified cross-module joins (kind = join, VERIFIED-BINARY)

| SYN | Trace | Raw witness (file:line) | Caller -> callee / edge | Function names | Underlying module claims |
|---|---|---|---|---|---|
| SYN-005 | T1 | sp/01D65BB0.c:17, sp/01D65BB0.c:29, sp/01D65BB0.c:45 | see claim text | `sub_1D65BB0;sub_1D634D0;sub_52DFF0;sub_52C330` | M16-014, M16-015, M11-019, SM05-Q2-02, SM05-Q3-08 |
| SYN-007 | T1 | sp/01D51690.c:15, sp/01D51690.c:22, sp/01D51690.c:25, sp/01D51690.c:26 | see claim text | `sub_1D51690;sub_1D22EC0;sub_1D49ED0` | M16-016, SM05-Q2-04, SM05-Q5-03 |
| SYN-012 | T1 | sp/005863D0.c:348, sp/005863D0.c:381, sp/005863D0.c:502, sp/005863D0.c:564 ... | see claim text | `sub_5863D0;sub_569DD0;sub_5858E0;sub_64EA80;sub_669420;sub_6695F0` | M04-027, M06-006, M06-007 |
| SYN-013 | T1 | sp/0072B8E0.c:20, sp/00729130.c:132, sp/00588CA0.c:5, sp/00588CA0.c:10 | see claim text | `sub_72B8E0;sub_729130;sub_588CA0;sub_5863D0;sub_584DB0` | M03-017, M04-027, M06-006, M09-004 |
| SYN-019 | T2 | sp/01C98EE0.c:335, sp/01C98EE0.c:353, sp/01C98EE0.c:370 | see claim text | `sub_1C98EE0;sub_9556B0` | M10-054, M10-031, M06-027, M06-031 |
| SYN-024 | T2 | sp/019FB4C0.c:12, sp/00A014A0.c:12 | see claim text | `sub_19FB4C0;sub_A014A0;sub_A00FD0` | M07-016, M07-031, M11-016 |
| SYN-030 | T3 | sp/0047F950.c:33, sp/0047F950.c:44 | see claim text | `sub_47F950;sub_447DB0;sub_47F6D0` | M11-022, M11-010, M01-005, M01-006 |
| SYN-036 | T3 | sp/0161C990.c:125, sp/0161C990.c:126, sp/0161C990.c:133, sp/0161C990.c:138 | see claim text | `sub_161C990;sub_648BA0;sub_5200C0;sub_6625D0` | M11-013, M04-019, M04-020, SM05-Q3-07, SM05-Q5-01 |
| SYN-042 | T3 | sp/00470B00.c:167, sp/00470B00.c:169, sp/00470B00.c:172 | see claim text | `sub_470B00;sub_6476E0;sub_16ABF40` | M11-008, M11-009, M11-010, M01-012, M01-052 |
| SYN-044 | T4 | sp/0052A980.c:54, sp/0052A980.c:56, sp/0052A980.c:55 | see claim text | `sub_52A980;sub_A380E0;sub_A38120;sub_5130E0` | M03-030, M02-014 |
| SYN-050 | T4 | sp/005FAC00.c:5, sp/005FAC00.c:6, sp/005FAC00.c:7, sp/005FAC00.c:10 ... | see claim text | `sub_5FAC00;sub_7A22F0;sub_79DD50;sub_162BEE0;sub_8B2B10;sub_7A2380` | M12-017, M03-034, M03-003 |
| SYN-051 | T4 | sp/005131F0.c:16, sp/005131F0.c:18, sp/005131F0.c:31, sp/005131F0.c:41 | see claim text | `sub_5131F0;sub_5130E0` | M03-012, M04-001 |

### 4.2 Verified trace steps (kind = code/data, VERIFIED-BINARY)

| SYN | Trace | Kind | Addresses | Functions / classes | First raw witness | Underlying module claims |
|---|---|---|---|---|---|---|
| SYN-001 | T1 | code | `SP:0x0047F950;SP:0x00A09170;SP:0x00A1B940` | `sub_47F950;sub_A09170;sub_A1B940` | sp/0047F950.c:68 | M16-002, M16-001, M16-003 |
| SYN-002 | T1 | code | `SP:0x00A0CF40;SP:0x00A07F20;SP:0x00A05AF0;SP:0x00A065D0` | `sub_A0CF40;sub_A07F20;sub_A05AF0;sub_A065D0` | sp/00A0CF40.c:21 | M16-004, M16-006, M16-040, SM05-Q3-01, SM05-Q3-03 |
| SYN-003 | T1 | code | `SP:0x00647CF0;SP:0x0041C2A0` | `sub_647CF0;sub_41C2A0` | sp/00647CF0.c:21 | M16-019, M16-020, M16-028 |
| SYN-004 | T1 | code | `SP:0x00470B00;SP:0x0063BBB0;SP:0x00636390` | `sub_470B00;sub_63BBB0;sub_636390` | sp/00470B00.c:241 | M16-026, M16-027, M01-012, M01-052 |
| SYN-006 | T1 | code | `SP:0x01D80950;SP:0x01D22EC0;SP:0x01D65BB0;SP:0x01D634D0;SP:0x01DF4960;SP:0x01D40D80` | `sub_1D80950;sub_1D22EC0;sub_1D65BB0;sub_1D634D0;sub_1DF4960;sub_1D40D80` | sp/01D80950.c:12 | SM05-Q2-01, SM05-Q2-02, SM05-Q2-03, SM05-Q2-07 |
| SYN-008 | T1 | code | `SP:0x01DF4960;SP:0x01CECFC0;SP:0x01CECDA0;SP:0x0197A390` | `sub_1DF4960;sub_1CECFC0;sub_1CECDA0;sub_197A390` | sp/01DF4960.c:84 | SM05-Q2-05, SM05-Q2-06 |
| SYN-009 | T1 | code | `SP:0x01DF4960` | `sub_1DF4960` | sp/01DF4960.c:254 | SM05-Q2-06 |
| SYN-010 | T1 | code | `SP:0x006625D0;SP:0x0065DCB0;SP:0x00501060;SP:0x00489970;SP:0x0048EEC0;SP:0x0078E120;SP:0x00658CA0;SP:0x00651C20;SP:0x004C6980` | `sub_6625D0;sub_65DCB0;sub_501060;sub_489970;sub_48EEC0;sub_78E120;sub_658CA0;sub_651C20;sub_4C6980` | sp/006625D0.c:7 | M04-003, M04-004, M04-005, M04-006, M04-007, M04-008, M04-009, M04-010, M04-011, SM05-Q3-04, SM05-Q3-05, SM05-Q3-06 |
| SYN-011 | T1 | code | `SP:0x0069B240;SP:0x006133B0;SP:0x00569DD0;SP:0x0044C220` | `sub_69B240;sub_6133B0;sub_569DD0;sub_44C220` | sp/0069B240.c:68 | M06-011, M06-012, M06-013, M06-007, M06-003 |
| SYN-018 | T2 | code | `SP:0x01CA3C30;SP:0x01C51AD0;SP:0x01C98EE0;SP:0x01C804B0;SP:0x01C9E330;SP:0x01C80A80;SP:0x0159F060` | `sub_1CA3C30;sub_1C51AD0;sub_1C98EE0;sub_1C804B0;sub_1C9E330;sub_1C80A80;sub_159F060` | sp/01CA3C30.c:10 | M10-005, M10-008, M10-009, M10-062, M10-063 |
| SYN-020 | T2 | code | `SP:0x00FE7870;SP:0x00FE7640;SP:0x00FE7280;SP:0x01726B30;SP:0x0063F2A0` | `sub_FE7870;sub_FE7640;sub_FE7280;sub_1726B30;sub_63F2A0` | sp/00FE7870.c:61 | M10-010, M10-011, M10-012, M10-013 |
| SYN-021 | T2 | data | `SP:0x02ABB290;SP:0x0289AB88;SP:0x02909210;SP:0x0297BC20;SP:0x02A7F810` | `ShipPhysicComponent;SailManager;ShipHealthData;ShipCannonBankSettings;ShipCannonBankComponent` | index/wp3/class_info_index.tsv:8897 | M10-001, M10-002, M10-003, M10-026, M10-029 |
| SYN-022 | T2 | code | `SP:0x01614CD0;SP:0x017F8D70;SP:0x01038330;SP:0x0160EF80;SP:0x00FB3220;SP:0x011D0E00;SP:0x0064A020` | `sub_1614CD0;sub_17F8D70;sub_1038330;sub_160EF80;sub_FB3220;sub_11D0E00;sub_64A020` | sp/01614CD0.c:18 | M10-032, M10-033 |
| SYN-023 | T2 | code | `SP:0x0173E190;SP:0x017106C0;SP:0x018BA200;SP:0x018BA3D0;SP:0x00A014A0` | `sub_173E190;Combat_SeamPredicate;sub_18BA200;sub_18BA3D0;sub_A014A0` | sp/0173E190.c:46 | M07-011, M07-012, M07-013, M07-031, M07-032, M11-016, M11-017 |
| SYN-025 | T2 | code | `SP:0x0164CAD0;SP:0x0101ECF0;SP:0x01BA0500;SP:0x01AA26E0;SP:0x01774450;SP:0x01B94F10` | `sub_164CAD0;sub_101ECF0;sub_1BA0500;sub_1AA26E0;sub_1774450;sub_1B94F10` | sp/0164CAD0.c:49 | M10-044, M10-047, M10-055 |
| SYN-026 | T2 | data | `SP:0x029BC170;SP:0x028A6928;SP:0x02A911C0;SP:0x0294FAA0` | `ShipAI;NavalConvoyManager;FortTowerManager;NavalBoardingSettings` | index/wp3/class_info_index.tsv:7120 | M10-040, M10-043, M10-050, M10-051 |
| SYN-031 | T3 | code | `SP:0x00682530;SP:0x00623190;SP:0x009FC0B0;SP:0x0040E330` | `sub_682530;sub_623190;sub_9FC0B0;sub_40E330` | sp/00682530.c:12 | M11-003 |
| SYN-032 | T3 | data | `SP:0x0277F648;SP:0x0278AE78;SP:0x027739C8` | `MissionManager;MissionRoot;MissionGroup` | index/wp3/class_info_index.tsv:1707 | M11-001, M11-003 |
| SYN-033 | T3 | code | `SP:0x00621EE0;SP:0x01A75160;SP:0x009F0990` | `sub_621EE0;sub_1A75160;sub_9F0990` | sp/00621EE0.c:5 | M11-004 |
| SYN-034 | T3 | data | `SP:0x02783968;SP:0x027BBA78;SP:0x027A1FD0` | `DominoManager;DominoScriptDefinition;DominoScriptInstance` | index/wp3/class_info_index.tsv:1775 | M11-007, M11-012 |
| SYN-035 | T3 | code | `SP:0x00717770;SP:0x00711320;SP:0x009EE1D0;SP:0x009FC0B0;SP:0x0040E330` | `sub_717770;sub_711320;sub_9EE1D0;sub_9FC0B0;sub_40E330` | sp/00717770.c:12 | M11-012 |
| SYN-037 | T3 | code | `SP:0x018BA200;SP:0x00A00CB0` | `sub_18BA200;sub_A00CB0` | sp/018BA200.c:12 | M11-017, M07-030, M07-032 |
| SYN-038 | T3 | code | `SP:0x00447DB0;SP:0x00447990;SP:0x0043DDF0;SP:0x0043D1B0` | `sub_447DB0;sub_447990;sub_43DDF0;sub_43D1B0` | sp/00447DB0.c:9 | M11-021, M11-022, M11-024, M11-025 |
| SYN-039 | T3 | code | `SP:0x005F20E0;SP:0x005F2000` | `sub_5F20E0;sub_5F2000` | sp/005F20E0.c:3 | M11-026 |
| SYN-040 | T3 | data | `SP:0x0274A880` | `SaveGameManager` | index/wp3/class_info_index.tsv:913 | M11-027, M11-021, M11-022 |
| SYN-045 | T4 | code | `SP:0x0072B8E0;SP:0x00623190;SP:0x00722650` | `sub_72B8E0;sub_623190;sub_722650` | sp/0072B8E0.c:22 | M03-017, M03-018, M03-029, M03-016 |
| SYN-046 | T4 | data | `SP:0x027A2710;SP:0x02760EF0;SP:0x0277A4D8;SP:0x0275C168` | `World;Entity;EntityBuilder;SpawningSpecification` | index/wp3/class_info_index.tsv:2266 | M03-015, M03-001, M03-003, M12-001 |
| SYN-047 | T4 | code | `SP:0x009F0B50;SP:0x00A200D0;SP:0x00A1F160;SP:0x00A1E8D0` | `sub_9F0B50;sub_A200D0;sub_A1F160;sub_A1E8D0;HandleContainer_GetObjectID;HandleContainer_ResolveObjectID` | sp/009F0B50.c:4 | M03-005, M03-006, M03-008, M01-033, M01-034, M01-036 |
| SYN-048 | T4 | code | `SP:0x00569560;SP:0x00F72ED0;SP:0x005B06B0;SP:0x0079C6C0;SP:0x0079B8D0;SP:0x004F32B0;SP:0x004F33A0;SP:0x0048A390` | `sub_569560;sub_F72ED0;sub_5B06B0;sub_79C6C0;sub_79B8D0;sub_4F32B0;sub_4F33A0;sub_48A390` | sp/00569560.c:6 | M12-003, M12-004, M12-005, M12-006, M12-007 |
| SYN-049 | T4 | code | `SP:0x005C5770;SP:0x005BC470;SP:0x00E10E50;SP:0x0044D0F0;SP:0x0046D8E0;SP:0x0079BC00;SP:0x00469D10` | `sub_5C5770;sub_5BC470;sub_E10E50;sub_44D0F0;sub_46D8E0;sub_79BC00;sub_469D10` | sp/005C5770.c:19 | M12-015, M12-016, M12-021 |
| SYN-052 | T4 | data | `MP:0x018E3B60;MP:0x018E3A40` | `SpawnNetworkParams;SpawningSpecification` | index/wp3/class_info_index.tsv:11712 | M12-039, M12-045, M12-047, M17-048 |
| SYN-053 | T4 | code | `MP:0x00C0394F;MP:0x00C00FA6;MP:0x004C2743;MP:0x00C2FDFC;MP:0x00C3348C;MP:0x011FC7E0;MP:0x0122D3A0` | `sub_C0394F;sub_C00FA6;sub_4C2743;sub_C2FDFC;sub_C3348C;sub_11FC7E0;sub_122D3A0` | mp/00C0394F.c:5 | M12-045, M17-036, M17-020, M17-021, M17-022 |

### 4.3 UNPROVEN edges (UNVERIFIED synthesis claims)

| SYN | Trace | Kind | Edge / question left open | Next step |
|---|---|---|---|---|
| SYN-014 | T1 | negative | T1 join J5 (UNPROVEN): no static call edge was found in the fresh SP tree from HumanGround FSM functions (sub_1D80950, sub_1D65BB0, sub_1D634D0, sub_1... | directed xref/body trace from HumanGround handlers to action request sites; input->alias mapping via HumanActionMapBank |
| SYN-015 | T1 | negative | T1 join J6 (UNPROVEN): no static call edge was found from HumanGround FSM functions to the physics traversal/collision query entrypoints sub_6133B0, s... | locate geometry query call sites in movement code or prove absent; check Guidance/CharacterController query usage |
| SYN-016 | T1 | inference | T1 join J7 (UNPROVEN): the animation/action consumer that reads the per-state animation input block written at *(state+360) (SYN-009) is not staticall... | find reader of state+360 in animation runtime; trace AnimationUpdate/ActionUpdateBeginAnimate inputs |
| SYN-017 | T1 | negative | T1 join J8 (UNPROVEN, optional UI/feedback hook): no static call edge was found from the parkour FSM/action functions to the S-M13 UI event machinery ... | search UI event enqueue callers reachable from parkour/HUD feedback classes |
| SYN-027 | T2 | negative | T2 join K1 (UNPROVEN): the S-M16 input/pad path to the ship physics step sub_1CA3C30 and SailManager motor sub_FE7870 is not statically joined; sub_1C... | find caller of sub_1CA3C30 (function-table/indirect dispatch) or frame node invoking ship physics; runtime breakpoint |
| SYN-028 | T2 | negative | T2 join K2 (UNPROVEN): the link from ship health/damage actions sub_1614CD0/sub_17F8D70 to the combat damage reaction handler sub_173E190 / FightDamag... | trace ship damage action -> event send/FightDamageEvent -> sub_173E190; inspect action table dispatch |
| SYN-029 | T2 | negative | T2 join K3 (UNPROVEN): no static call edge was found tying ship step/buoyancy/convoy/fort/boarding code to SaveGameManager (S-M11) or to mission Domin... | scan ship components for save-serialization callbacks; map world-owned naval state to save records |
| SYN-041 | T3 | negative | T3 join J13 (UNPROVEN): no static call edge was found from MissionRoot/MissionManager/Domino/SaveGameManager bodies to S-M02 forge/archive I/O entrypo... | trace Mission/Domino asset loading to S-M02 streaming handle/forge container; check ModPackages override seam |
| SYN-043 | T3 | inference | T3 join J15 (UNPROVEN): Domino operator/VM evaluation and mission objective/activity notification chain beyond PlayAlias are not traced; the mission g... | trace mission tick scheduler -> MissionStepDomino and Domino operator VM dispatch |
| SYN-054 | T4 | negative | T4 join J19 (UNPROVEN): no direct static call edge exists in fresh SP xrefs between the spawn build job sub_5C5770 and the params build sub_46D8E0 (ca... | resolve 0x46D8E0 callers (params subclasses) and spawn job dispatch table; locate spec loading path |
| SYN-055 | T4 | negative | T4 join J20 (UNPROVEN): the spawn build/EntityBuilder path (sub_5C5770/sub_5FAC00) is not statically shown to call Entity slot-21 sub_5131F0 (OnAddToW... | follow world-add command path sub_5A7F20/sub_5A8B00 to Entity slot-21 / OnAddToWorld invocation |

## How to reproduce

All commands are read-only against the fresh trees / WP-3 index. Run from `D:\Default Project\projects\ac4-code-re` with `py -3.14`.

```powershell
# 1) Verify the synthesis package (schema, witnesses vs raw tree/index, related-claim status, SYNTHESIS citations, gap register set equality/counts, repro section)
py -3.14 tools\verify\verify_synthesis.py
py -3.14 tools\verify\verify_synthesis.py --json
py -3.14 tools\verify\verify_synthesis.py --tamper-test

# 2) Bounded query CLI (WP-3) examples used to locate the trace functions/classes/strings
py -3.14 tools\query\decomp_query.py --help
py -3.14 tools\query\decomp_query.py --addr 0x0047F950 --json
py -3.14 tools\query\decomp_query.py --addr 0x01CA3C30 --binary sp
py -3.14 tools\query\decomp_query.py --name sub_72B8E0 --json
py -3.14 tools\query\decomp_query.py --xref 0x005863D0 --binary sp --limit 20
py -3.14 tools\query\decomp_query.py --xref 0x0069B240 --binary sp --limit 20
py -3.14 tools\query\decomp_query.py --class ActionKit --binary sp --limit 5
py -3.14 tools\query\decomp_query.py --class SpawnNetworkParams --binary mp --limit 5
py -3.14 tools\query\decomp_query.py --string FightDamageEvent --limit 10
py -3.14 tools\query\decomp_query.py --substr ShipPhysics --binary sp --limit 10
py -3.14 tools\query\decomp_query.py --module action --binary sp --limit 10

# 3) Direct raw-line re-reads for a SYN witness (examples; exact lines live in claims/claims-synthesis.tsv)
py -3.14 work\WP-4\q.py lines sp/0047F950.c 66 70
py -3.14 work\WP-4\q.py lines sp/01CA3C30.c 8 14
py -3.14 work\WP-4\q.py lines sp/00717770.c 11 22
py -3.14 work\WP-4\q.py lines sp/0052A980.c 53 57

# 4) Re-derive the synthesis ledger and gap register from scratch (author scratch builders; same outputs)
py -3.14 work\WP-4\build_syn.py
py -3.14 work\WP-4\build_gap.py

# 5) Module-level verifiers (independent of synthesis; rerun for spot checks)
py -3.14 tools\verify\verify_M16.py
py -3.14 tools\verify\verify_parkour.py
py -3.14 tools\verify\verify_M10.py
py -3.14 tools\verify\verify_M11.py
py -3.14 tools\verify\verify_M12.py
```

Note: `work\WP-4\q.py` is a read-only author helper (prints fresh-tree lines / ledger / xrefs / index rows by address). The authoritative check is `tools/verify/verify_synthesis.py`, which re-reads every witness directly from the raw fresh tree and WP-3 index without trusting builder artifacts.

## Module report index (all 18 modules + parkour)

All module deliverables are indexed here (and in `reports/WP-4.md`): each module report is listed with its claims ledger; cross-links into the traces above are the underlying module claim IDs carried in every SYN claim's `related_data`.

| Module | Domain | Report | Claims ledger | Traces touched |
|---|---|---|---|---|
| S-M01 | Engine core / frame loop / bootstrap / services | `reports/S-M01.md` | `claims/claims-M01.tsv` | T1, T3, T4 |
| S-M02 | Resources / forge loading / archive I/O | `reports/S-M02.md` | `claims/claims-M02.tsv` | T4 (join J16); T3 gap J13 |
| S-M03 | Entity/world model + streaming | `reports/S-M03.md` | `claims/claims-M03.tsv` | T1 J4, T4 |
| S-M04 | Actions & animation | `reports/S-M04.md` | `claims/claims-M04.tsv` | T1, T3 |
| S-M05 | Movement + Parkour (dedicated) | `reports/S-parkour.md` | `claims/claims-parkour.tsv` | T1 (parkour) |
| S-M06 | Physics / collision / cloth / ocean grids | `reports/S-M06.md` | `claims/claims-M06.tsv` | T1, T2 |
| S-M07 | Combat / fight / damage events | `reports/S-M07.md` | `claims/claims-M07.tsv` | T2, T3 |
| S-M08 | Weapons / inventory / progression / economy | `reports/S-M08.md` | `claims/claims-M08.tsv` | - (Tier-2; not in traces) |
| S-M09 | AI / perception / guard behaviour / crowd | `reports/S-M09.md` | `claims/claims-M09.tsv` | T1 J4 (AI graph) |
| S-M10 | Naval / ships / sailing / forts / boarding | `reports/S-M10.md` | `claims/claims-M10.tsv` | T2 |
| S-M11 | Missions / Domino / save-load / mission-save state | `reports/S-M11.md` | `claims/claims-M11.tsv` | T1 J1, T3 |
| S-M12 | Spawning / entity lifecycle / placement (incl. MP spawn) | `reports/S-M12.md` | `claims/claims-M12.tsv` | T4 |
| S-M13 | UI (menus/HUD/map screen/flash) | `reports/S-M13.md` | `claims/claims-M13.tsv` | T1 gap J8 |
| S-M14 | Rendering / graphics / postfx / shaders | `reports/S-M14.md` | `claims/claims-M14.tsv` | - (Tier-2; not in traces) |
| S-M15 | Audio (Wwise PCK/banks/sound packages) | `reports/S-M15.md` | `claims/claims-M15.tsv` | - (Tier-2; not in traces) |
| S-M16 | Input / camera / player-control hand-off | `reports/S-M16.md` | `claims/claims-M16.tsv` | T1, T2 gap K1 |
| S-M17 | Networking / MP replication / sessions (AC4BFMP) | `reports/S-M17.md` | `claims/claims-M17.tsv` | T4 step 5 |
| S-M18 | Remaining SUBSYSTEMS.json residual buckets | `reports/S-M18.md` | `claims/claims-M18.tsv` | T3 gap J15 |

Verification artifacts: module verifiers under `tools/verify/verify_M*.py` and `verify_parkour.py`; independent non-author verification reports `reports/WP-VERIFY-S-*.md`; independent G3 verification `reports/WP-VERIFY-G3.md`; G1/G2 `reports/WP-VERIFY-G12.md`.

