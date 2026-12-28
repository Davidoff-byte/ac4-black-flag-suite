# S-M05 — Semantic understanding: Movement + Parkour (dedicated cross-cutting deep-dive)

- Task: S-M05 / gate G4b input (static/read-only; outputs on D:)
- Worker: S-M05 flash-worker session. Date: 2026-12-20 (UTC).
- **Frozen question sheet + oracle:** `claims\oracles\S-M05-questions.md`, sha256 `d5d3a2e9f6f001877e808a7811c2c380cfdbe35a8632db400ce34e78b24d185f`, frozen at **2026-12-20T06:02:31Z** *before* evidence work (only prior-art reading and index name filtering preceded the freeze). Sheet has **6 numbered questions** (Q1–Q6), each with answer format + witness criterion, pass conditions, out-of-scope and time-box.
- **Claim ledger:** `claims\claims-parkour.tsv` — **56 claims**: **44 VERIFIED-BINARY** + **12 UNVERIFIED** (every UNVERIFIED carries METHOD / COVERED / NAMES and a witness line in `work\S-M05\negatives.txt`). Per-question: Q1 8, Q2 13, Q3 10, Q4 11, Q5 6, Q6 8.
- **Verifier:** `tools\verify\verify_parkour.py` (+ negative/tamper mode). Result and frozen sha recorded in §14.
- **Self-verdict: PASS (static scope)** — all 6 questions answered with verified claims or explicit UNPROVEN negatives; module verifier PASS + tamper rejected. Independent non-author verification still required.

## 1. Frozen questions (summary; full text + oracle in the sheet)

1. **Q1** — Parkour actions/states (walk/run/sprint/jump, vault, climb, ledge hang/drop, mantle, cover, swing/rope, ship traversal) and which ActionKit/ActionBlock/ActionAlias ids select them.
2. **Q2** — Player locomotion/traversal functions & classes, geometry/collision queries (walls, ledges, vault targets, ground snap), and how data reaches physics/animation.
3. **Q3** — Input → action request mapping (buffering, modifiers, context) and camera/state transitions.
4. **Q4** — Data-driven limits/tunables (movesets, anim sets, action blocks, parameters), storage and patchability.
5. **Q5** — Safe hook seams / known mod surfaces (action alias override, animation playback, Domino/Activity hooks, MoveSDK) verified vs inferred.
6. **Q6** — Failure/edge paths (falls, interrupted climbs, context loss, ship-to-land transitions).

## 2. Method, sources, commands (retrieval-first, static/read-only)

- Read first: `PROJECT.md`, `PLAN.md`, `DECISIONS.md`, `STATUS.md`, `MODULES.md`; plan of record `ac4-extraction\AC4-CODE-RE-PLAN.md` §5.1–5.3; `reports\WP-3.md` (index/query/auto-name/limits); `reports\WP-VERIFY-G12.md` headline; `tools\decompile\BATCH-CONFIG-v2.md` context.
- Code oracle: fresh SP tree `D:\AC4-RE\decomp\sp\<ADDR>.c` (130,261 `.c`) and unified index `D:\AC4-RE\decomp\index\wp3\` (27 files). **Every code claim quotes an exact stripped SP source line** generated programmatically from the fresh tree (`work\S-M05\gen_claims.py`) and re-checked by the verifier; the function address must exist as `ok` in `ledger-sp-unified.tsv`. MP tree was not quoted; MP only appears as an index-presence contrast for ledge/climb monitor classes (SM05-Q6-08).
- Retrieval: `py -3.14 tools\query\decomp_query.py --addr/--string/--class/--binary sp --limit ...` for bounded lookups; plus bounded Python filters over `class_info_index.tsv`, `auto_names.tsv`, `strings.tsv`, `function_xrefs.tsv` (no tree bulk-load; only targeted file windows read).
- Prior-art leads (re-witnessed in the fresh tree, never cited as evidence alone): `AC4-SDK\docs\v2\re\movement-stack.md`, `bf-coop\RE-AC4\00-targets\{anim-action.md,physics-char.md,input.md}`, `AC4-RE\anims\ANIM-SURVEY.md`, `bf-coop\ops\evidence` index. Where a prior-art fact was not re-quoted, the claim is `UNVERIFIED` (e.g. SM05-Q2-13, SM05-Q3-10).
- Data evidence: decoded SP v27 animation/action tables `D:\AC4-RE\anims\out2\{blocks.tsv,actions.tsv}` and `D:\AC4-RE\anims\data\kit_aliases.tsv`; extracted mechanics listing (`ac4-extraction\extracted\mechanics\csv`, 30 CSVs) and extracted logic inventory were inspected at directory level only. Data witnesses quote exact table line prefixes.
- All 19 negative/unverified searches are logged verbatim in `work\S-M05\negatives.txt` (each line states METHOD / COVERED / NAMES); `work\S-M05\progress.md` tracks incremental state.
- No game launch, no IDA/IDB access, no edits outside allowed paths (`reports\S-parkour.md`, `claims\claims-parkour.tsv`, `claims\oracles\S-M05-questions.md`, `tools\verify\verify_parkour.py`, `work\S-M05\`).

## 3. Q1 — Parkour actions/states and how ids select them

**Verified answer (structure):** gameplay movement is animation-driven by **action aliases**. Data side: forge ActionKit records contain ActionBlocks; each Action has an `Alias` u32 (and an `action_id`) plus ActionItems referencing clips. The player kit `Human_ActionKit` (DataPC / Game Fix, entry 0x8099a) holds the parkour blocks (SM05-Q1-01, SM05-Q4-09): `HumanGround` (870), `HumanGroundBlock` (871), `HumanInAir` (918), `HumanInAir_FreeStep2` (919), `HumanInAir_LandingDaring` (920), `HumanInAir_MonkeyBars` (921), `HumanLedge` (924), `HumanClimb` (864), `HumanClimb_Jumps` (865), `HumanClimbing` (866), `ACGA_HumanHangRope` (437), `ACGA_HumanSwingRope` (456), `ACGA_HumanSwimSurface` (454), `ACGA_HumanSwimUnderwater` (455), `ACGA_HumanShip_FreerunElements` (446; EntityGroupBuilder:4 + DominoScriptDefinition:74), plus 80+ `HumanGround_*` sub-blocks (ref. SM05-Q1-01; line numbers in `blocks.tsv`). Examples of alias→clip rows (SM05-Q1-02): `HumanGround` alias `00000007` → `Ghost_mode01.man`; `HumanInAir` alias `0000001e` → `xx_h_jumpstraight_clear_footl`; `HumanLedge` alias `0106c58b` → `xx_h_hangknee_footl_tr_h_wait_footr_a`; `HumanClimb` alias `012da39f` → `xx_climb_wait_1m`; `HumanClimbing` alias `2c7f0002` → `xx_h_hangfree_idle_open_tr_relax`; `HumanInAir_MonkeyBars` alias `601a1df8` → `MonkeyBar_1hand_100cm_a`; `ACGA_HumanSwingRope` alias `21538042` → `ACGA_RopeSwing_Mast_Bow_belowStart_135`; `ACGA_HumanHangRope` alias `aae36000` → `ACGA_Boarding_RopeHang_l_hang_handl_wait`. Row counts in `kit_aliases.tsv`: HumanGround 105, HumanInAir 159, HumanLedge 157, HumanClimb 207, HumanClimb_Jumps 173, HumanClimbing 812, HumanInAir_FreeStep2 54, HumanInAir_MonkeyBars 12, HumanInAir_LandingDaring 4, ACGA_HumanSwingRope 16, ACGA_HumanHangRope 11. Decoded `actions.tsv` rows give block_id/action_id/alias/item/clip_id, e.g. HumanLedge first row (line 9919): block_id `0x106c5eb`, action_id `0x106c58b`, alias `0x0106c58b`, clip_id `0x1007a33` (SM05-Q1-03); counts: HumanGround 359, HumanLedge 282, HumanClimb 240, HumanClimbing 823, HumanInAir 929, HumanInAir_FreeStep2 636, HumanInAir_MonkeyBars 60, ACGA_HumanSwingRope 71, ACGA_HumanHangRope 38 (SM05-Q4-10).

**Code side:** `sub_65DCB0` resolves the alias through `sub_489970` (ActionKit dynamic blocks then ActionBlocks, each via `sub_78E120(alias)`; fallback `sub_48EEC0`) and plays the Action via `sub_658CA0` (SM05-Q1-04; also SM05-Q3-05, SM05-Q3-06). `sub_6625D0` is the guarded wrapper (SM05-Q3-04). The engine's state/status-name mapper `sub_14063B0` names traversal states by numeric id (SM05-Q1-05): 6 InAir (+LeapOfFaith if the component predicate at v6+140 passes), 7 Ledge, 8 Walling, 9 Beaming, 10 Swimming, 11 Boating, 19 Dead, 20 HayStack, 21 HidingDoor, 24 Elevator, 25 ShipWheel, 30 Climbing, 31 Hanging, 32 HomesteadMiniGame, 33 SwivelGun, 35 Lockpick, 36 NavalRescue, 37 Boardgame, 38 Bocce, 41 Rope, 42 Harpooning, 44 GroundPresent; line numbers 59–239 (SM05-Q1-05, SM05-Q6-04). Gait labels: movement id 0 = Standing/Stalking, 1–2 = Walking/Stalking, 3–4 = Running, 5 = Sprinting (SM05-Q1-06).

**Not verified (UNVERIFIED):** the exact runtime trigger → alias-id table (which button/state requests sprint/vault/ledge-grab; no live alias logger) (SM05-Q1-07); `BAD_HumanRope` exists as a block row but has 0 decoded alias rows in `kit_aliases.tsv` (SM05-Q1-08); **no SP strings or classes named parkour/vault/mantle** — `strings.tsv` SP has parkour=0, vault=0, mantle=0, ledge=5, climb=7, and `class_info_index` SP has Vault=0, Mantle=0, Parkour=0 (see `work\S-M05\negatives.txt` lines 1–2, referenced by SM05-Q2-11).

## 4. Q2 — Locomotion/traversal implementation, call chain and data hand-off

**HumanGround FSM call chain (all fresh SP quotes):**

```
HumanGround event fn  sub_1D80950(event)                         [SM05-Q2-01]
  |  lazily alloc 0xA80 FSM (sub_A085B0 + sub_4061F0) -> ctor sub_1D22EC0
  v
statechart step       sub_1D65BB0(fsm, event)                    [SM05-Q2-02]
  |  for each active state id: transition = sub_1D634D0(state, event)
  |    target < 0x284 : exit sub_1D60EC0 / enter sub_1D65960 + dispatcher sub_1D63440
  |    target >= 0x284: sub_1D621D0 + sub_52DFF0(owner, target-644)  [context change]
  v
state dispatcher      sub_1D634D0(state, ...)                    [SM05-Q2-03]
  |  case 556 : sub_1D40D80  -> if data+152 > 0: callback sub_1D3D440, code 569347 [SM05-Q2-07]
  |  case 120 : sub_1DF4960  (locomotion update)                 [SM05-Q2-03]
  v
locomotion update     sub_1DF4960(state)                         [SM05-Q2-06]
  |  scope = sub_1D54FD0(state) -> lazily alloc 0x1E00 scope (sub_1D49ED0 / sub_1D47180) [SM05-Q2-08]
  |  sub_1CECFC0(scope): gait +1060, run +1068, speed +1084, +1088=sub_1CECDA0   [SM05-Q2-05]
  |  signed turn angle -> state+72; gait -> state+112
  v
animation input block *(state+360): +96 speed, +100 turn, +104, +32/+48/+64/+80 matrix rows,
  +108 gait, +112 derived gait                                    [SM05-Q2-06]
```

- Input seam into the FSM: `sub_1D51690` (IHumanGround slot 1 per prior-art lead) writes the speed ratio to `data+152` (0x98) and clears override `scope+1528` (0x5F8); `sub_1CECFC0` then computes `speed = clamp(ratio*0.2 + 0.6 run / +0.8 run+sprint / +0.2 sprint, 1.0)` and gait; when override `+1528` is non-zero the data ratio is ignored and gait = speed>0 (SM05-Q2-04, SM05-Q2-05). Field names `DestSpeedRatio`/`DestHeading` are prior-art leads, not re-quoted → SM05-Q2-13 UNVERIFIED.
- Traversal/behavior **data classes** (serialized, not logic): `HumanClimbingData` 0x20 B (ci 0x029BB8D0, vt 0x026DDB48; slot-2 deserializer `sub_162C4A0` reads +8,+12,+16,+20,+28,+24; slot-3 `sub_1635500` factory/copy; slot-0 `sub_16354B0` dtor sets vt) (SM05-Q2-09); `HumanSwimData` 0xC B (ci 0x028D5920, vt 0x02699BC0; `sub_1159510` reads one dword into +8); `HumanHangingData` 0x8 B (ci 0x02A48DC8, vt 0x02709A30), `HumanHangRopeData` 0x8 B (ci 0x0297A5A0, vt 0x026C59F0) (SM05-Q2-10).
- Hooks into physics/navigation: only the nav-service entries `sub_1793650` / `sub_A011D0` / `sub_179CDF0` are located (SM05-Q5-04); the actual body-displacement/root-motion consumer and wall/ledge/vault raycast queries are **not** identified in the fresh tree. SP `class_info_index` has 0 Vault/Mantle/Parkour/Sweep/ShapeCast rows; only `RaycastOperator`/`RaycastOperatorData` match "Raycast" (SM05-Q2-11 UNVERIFIED). `HumanLedgeData` exists only as SP string 0x026DBE84 (0 class rows) → SM05-Q2-12 UNVERIFIED. **No geometry-query claim is made.**

## 5. Q3 — Input → action request mapping, context and camera/state transitions

- **Pad layer (verified):** `sub_A07F20` scans pads (560-byte stride), calls `sub_A05AF0` claim test; last claimant wins and is stored at `this+473*4` (0x764); `sub_A065D0` rescans on loss (SM05-Q3-01). `sub_A28A50` calls `XInputGetState`, capabilities on connect, normalizes thumb axes by `0.000030518509` (=1/32768), triggers >0x1E (SM05-Q3-02). `sub_A05AF0` returns 1 if a pad button/state flag or stick beyond threshold vector `xmmword_25A5160` claims the player (SM05-Q3-03). This matches prior-art single-local-pad finding, now re-witnessed in fresh tree.
- **Action request layer (verified):** `sub_6625D0` (guard vs `dword_2AC1408`) → `sub_65DCB0` → optional CharacterActionSet remap `sub_501060` (skipped when flag 0x40000) → ActionKit lookup `sub_489970` (dynamic block array base this+16/count u16 this+22, then ActionBlocks base this+44/count this+50, each via `sub_78E120(alias)`) → fallback `sub_48EEC0` → play `sub_658CA0` (SM05-Q3-04..06). `sub_65DC80` is a direct play wrapper (cited in SM05-Q3-05 notes).
- **Script/Domino layer (verified):** `sub_161C990` (ActivityPlayAnimation::Start candidate, slot 14 exact vtable match) obtains target entity via vtable+84, reads Action bytes from `*(a1+32)`, gets the target's ActionComponent via `sub_5200C0(entity, sub_648BA0())`, and calls `sub_6625D0(comp, Action.Alias, flags 11 or 1+blend, 0xFFFF, 3)` (SM05-Q3-07, SM05-Q5-01).
- **Context transition API (verified):** `sub_52DFF0` uses slot `this+48*track+8`, virtual create (+32) and enter (+48), marks slot active; `sub_52C330` exits via +56 and +36 (SM05-Q3-08). Statechart leaves context when target >= 0x284 by calling `sub_52DFF0(owner, target-644)` (SM05-Q2-02).
- **Not verified:** input buffering (no gameplay input-buffer strings; 150 `buffer` string hits are graphics/stream/allocator) (SM05-Q3-09); concrete pad-button → movement-alias mapping (bindings external in `DefaultBindings.map`; `HumanActionMapBank` ci 0x029A6760/vt 0x026D6358/0x1B8 and DLC addon located but not decoded) (SM05-Q3-09); prior-art idle alias 0x5BE5AA3E for state 115 not re-verified (SM05-Q3-10). Camera participation: only the generic mapping `sub_14063B0` state names; no camera transition function was traced — cross-link to S-M16 (camera) and S-M04 (actions/animation).

## 6. Q4 — Data-driven tunables, storage and patchability

| Record/class | Size | class_info / vtable | Evidence | Patchability |
|---|---|---|---|---|
| ActionComponent | 0x290 | 0x02786A08 / 0x01E5CD10 | SM05-Q4-01 (index row 1802) | data/instance; 46 auto-name candidate rows |
| ActionKit | 0x64 | 0x02750E58 / — | SM05-Q4-02 (row 990) | forge resource (`Human_ActionKit` in DataPC Game Fix) (SM05-Q4-09) |
| ActionBlock | 0x20 | 0x027ABB98 / 0x01E6CD84 | SM05-Q4-03 (row 2398) | forge resource; 1,120 SP blocks scanned (prior-art lead) |
| CharacterActionSet | 0x20 | 0x02769128 / 0x01E4FE08 | SM05-Q4-04 (row 1362) | remap table read by `sub_501060` (SM05-Q3-05) |
| ActionKitPatch / ActionBlockPatch | 0x1C / 0xC | 0x02751EB8 / — ; 0x02751E58 / — | SM05-Q4-05 (row 1028) | runtime effect UNVERIFIED (SM05-Q4-11) |
| FallDamageSetting / FallEvent | 0x10 / 0x1C | 0x02A79DB8 / 0x027193F0 ; 0x02776AF0 / 0x01E55238 | SM05-Q4-06 (row 8447) | deciding code not traced (SM05-Q6-05) |
| HumanSwimData | 0xC | 0x028D5920 / 0x02699BC0 | SM05-Q4-07 (row 5445), SM05-Q2-10 | serialized dword at +8 |
| ActivitySwingRope (+ rope simulations) | 0x20 | 0x02A407B8 / 0x02707DC0 | SM05-Q4-08 (row 8013) | GameplaySwingRopeSimulation 0x68, GameplayHangRopeSimulation 0xA0 in SP |

Storage: action/alias data is decoded from SP v27 forge records (`DataPC` / `Game Fix` = `Human_ActionKit`, entry 0x8099a) and tabulated per row in `out2\actions.tsv` (SM05-Q4-09, SM05-Q4-10); the HumanGround speed formula is code-side constants 0.2/0.6/0.8/0.2 with clamp 1.0 (SM05-Q2-05). Extracted mechanics CSVs (30 files, e.g. `ship_physic_settings.csv`, `naval_control_schemes.csv`, `sail_settings.csv`) were listed but not mapped to code → SM05-Q4-11 UNVERIFIED for numeric traversal tunables and live patch effect.

## 7. Q5 — Hook seams and mod surfaces (verified static vs unverified live)

| Seam | Address / function | Static evidence | Status |
|---|---|---|---|
| Activity/Domino play arbitrary alias on entity | `sub_161C990` → `sub_5200C0` + `sub_648BA0` → `sub_6625D0` | SM05-Q5-01 (flags 11 or 1+blend, 0xFFFF, 3) | VERIFIED-BINARY static; live UNVERIFIED (SM05-Q5-06) |
| Direct PlayAlias bypassing CharacterActionSet remap | `sub_6625D0` / `sub_65DCB0` (flag 0x40000) | SM05-Q5-02 (line 21 gate; callers `sub_662210` L51, `sub_6623B0` L77) | VERIFIED-BINARY static; live UNVERIFIED |
| ActionKit/ActionBlock/Alias resolution | `sub_489970`, `sub_78E120`, fallback `sub_48EEC0`, play `sub_658CA0` | SM05-Q1-04, SM05-Q3-05, SM05-Q3-06 | VERIFIED-BINARY static |
| MoveSDK ground intent | `sub_1CB91B0` stub → `sub_56BDD0`; `sub_1D51690` writes data+152 & clears +1528 | SM05-Q5-03 (SM05-Q2-04) | VERIFIED-BINARY static; live UNVERIFIED |
| Navigation service | `sub_1793650` → `sub_1785ED0`; `sub_A011D0`; `sub_179CDF0` | SM05-Q5-04 | VERIFIED-BINARY static; slot numbers from prior-art lead |
| Runtime dynamic block loading | DynamicActionBlockLoaderOperator (ci 0x0297AB00, vt 0x026C5CD0, 0x78) / Data (0x0297AB60, vt 0x026C85E8, 0x60) | SM05-Q5-05 (index row 6530) | class existence VERIFIED; runtime effect UNVERIFIED (SM05-Q4-11) |
| Data patch route | AnvilToolkit/forge repack or ActionKitPatch | SM05-Q4-09, SM05-Q5-05 | route inferred, **UNVERIFIED** |

Live/in-game claims from prior art (MoveSDK not yet run in game; Domino playback) are explicitly **not** adopted: SM05-Q5-06 UNVERIFIED.

## 8. Q6 — Failure / edge paths

- **Dead / context loss (verified):** external contexts start at target 644; `sub_1D659D0(fsm, 663)` calls `sub_52DFF0(owner, 663-644=19)` (SM05-Q6-01); context 19 is named `Dead` by `sub_14063B0` case 19 (SM05-Q1-05). Death path `sub_1D6FBA0` tests event/transition ids through `sub_15DFE50` (135→350, else 14→callback `sub_1B256F0`; 597→924; 612→941), calls `sub_59AA90`, exits current context via `sub_52C330`, then `sub_1D659D0(this, 663)` and returns 1 (SM05-Q6-02). Dead callback `sub_1B256F0` fetches context 19 via `sub_52C360(owner, 19)` and calls `sub_13949F0` / `sub_1394A10` (SM05-Q6-03).
- **Air/leap/ledge states (verified names only):** `sub_14063B0` maps 6→InAir/LeapOfFaith (component check vtable+140), 7→Ledge, 8→Walling, 9→Beaming, 10→Swimming, 31→Hanging, 30→Climbing, 19→Dead, 20→HayStack, 21→HidingDoor (SM05-Q6-04, SM05-Q1-05). This is a name/status mapper, not the transition decider.
- **Ship-to-land (partially verified):** boarding classes `CLBoardingHangRope` (ci 0x02A5C438, vt 0x02710208), `CLBoardingSwingRope` (ci 0x029F64F8, vt 0x026F3D90), `CLBoardingJumpAcross` (ci 0x02A2D600, vt 0x027032B8), ship data `HumanShipDeckData` (ci 0x029A6700, vt 0x026D4FA0) exist, and block `ACGA_HumanShip_FreerunElements` is held by EntityGroupBuilder + 74 Domino scripts (SM05-Q6-07); the transition decision function itself is UNVERIFIED (negatives Q6-C/Q6-E).
- **Not verified:** fall-damage deciding function (`FallDamageSetting`/`FallEvent` classes only) (SM05-Q6-05); interrupted-climb/context-loss policy (only generic exit API verified) (SM05-Q6-06); MP-only monitors `LedgeCheckCamera`/`LedgeCheckCameraSettings` (2 MP rows), `StandOnLedgeEventMonitor` (1), `ClimbEventMonitor` (1), `ClimbTopLedgeEventMonitor` (1) are absent from SP class_info_index (0 rows each) → SP/MP structural difference confirmed at index level, UNVERIFIED for code (SM05-Q6-08).

## 9. Consolidated function / class address table (SP, fresh tree)

| Address | Symbol (IDA/decomp name) | Role | Claims |
|---|---|---|---|
| 0x01D80950 | sub_1D80950 | HumanGround event entry, FSM alloc + step | SM05-Q2-01 |
| 0x01D22EC0 | sub_1D22EC0 | FSM ctor (0xA80) | SM05-Q2-01 |
| 0x01D65BB0 | sub_1D65BB0 | statechart step, transition dispatch | SM05-Q2-02 |
| 0x01D634D0 | sub_1D634D0 | state dispatcher (case 115/120/556; 1526 lines) | SM05-Q2-03, SM05-Q2-07, SM05-Q3-10 |
| 0x01DF4960 | sub_1DF4960 | locomotion update, anim input block write | SM05-Q2-06 |
| 0x01CECFC0 / 0x01CECDA0 / 0x0197A390 | sub_1CECFC0 / sub_1CECDA0 / sub_197A390 | speed/gait formula, gait mapper | SM05-Q2-05 |
| 0x01D51690 / 0x01CB91B0 / 0x0056BDD0 | sub_1D51690 / sub_1CB91B0 / sub_56BDD0 | ground speed/direction entries (MoveSDK) | SM05-Q2-04, SM05-Q5-03 |
| 0x01D40D80 / 0x01D3D440 | sub_1D40D80 / sub_1D3D440 | idle→move transition + callback | SM05-Q2-07 |
| 0x01D54FD0 / 0x01D49ED0 / 0x01D47180 | sub_1D54FD0 / sub_1D49ED0 / sub_1D47180 | FSM→scope accessor, 0x1E00 scope alloc/ctor | SM05-Q2-08 |
| 0x01D659D0 / 0x01D621D0 / 0x01D60EC0 / 0x01D65960 / 0x01D63440 | — | state/context enter/exit | SM05-Q2-02, SM05-Q6-01 |
| 0x01D6FBA0 / 0x01B256F0 / 0x015DFE50 / 0x0052C360 | — | death path, dead callback, id scan, context fetch | SM05-Q6-02, SM05-Q6-03 |
| 0x006625D0 / 0x0065DCB0 / 0x0065DC80 | sub_6625D0 / sub_65DCB0 / sub_65DC80 | PlayAlias wrapper/assign/direct play | SM05-Q1-04, SM05-Q3-04, SM05-Q3-05, SM05-Q5-02 |
| 0x00489970 / 0x0048EEC0 / 0x00658CA0 / 0x00501060 | sub_489970 / sub_48EEC0 / sub_658CA0 / sub_501060 | ActionKit lookup, fallback, play, CharActionSet remap | SM05-Q3-05, SM05-Q3-06 |
| 0x0161C990 / 0x00648BA0 / 0x005200C0 | sub_161C990 / sub_648BA0 / sub_5200C0 | ActivityPlayAnimation Start, ActionComponent descriptor, component getter | SM05-Q3-07, SM05-Q5-01 |
| 0x014063B0 | sub_14063B0 | status/state name mapper (context ids, gait ids) | SM05-Q1-05, SM05-Q1-06, SM05-Q6-04 |
| 0x0052DFF0 / 0x0052C330 | sub_52DFF0 / sub_52C330 | EnterContext / ExitCurrentContext | SM05-Q2-02, SM05-Q3-08, SM05-Q6-01 |
| 0x00A07F20 / 0x00A28A50 / 0x00A05AF0 / 0x00A065D0 | pad manager funcs | pad scan/claim/XInput update | SM05-Q3-01..03 |
| 0x01793650 / 0x01785ED0 / 0x00A011D0 / 0x0179CDF0 | nav service entries | NavigateToPosition/NavStart/NavLocate (prior-art slot lead) | SM05-Q5-04 |
| 0x0162C4A0 / 0x01635500 / 0x016354B0 / 0x01629510 | HumanClimbingData vtable methods | deserialize/factory/dtor/getter | SM05-Q2-09 |

Class rows (ci/vtable/size) are witnessed directly in `class_info_index.tsv` (SM05-Q4-01..08, SM05-Q2-09/10, SM05-Q5-05, SM05-Q6-07). Auto-name candidate method names (e.g. `ActivityPlayAnimation::vslot_14`) are candidates only; the report pairs them with actual behaviour quoted from the fresh tree.

## 10. Cross-module links

- **S-M04 (Actions & animation):** alias → Action lookup/play (`sub_489970`, `sub_658CA0`), ActionKit/Block/Patch classes, CharacterActionSet remap, animation input block at `*(state+360)` (SM05-Q1-04, SM05-Q2-06, SM05-Q3-05/06, SM05-Q4-01..05). Anim clip/forge inventory is from `D:\AC4-RE\anims` (out2 tables).
- **S-M06 (Physics/collision):** collider/capsule registration and root-motion consumer are **not** covered here; the only physics-adjacent verified links are the animation input block writes and nav service calls (SM05-Q2-06, SM05-Q5-04). Ledge/climb camera & monitor classes seen in MP index (SM05-Q6-08) should be followed there.
- **S-M10 (Naval/ships):** ship boarding classes + `ACGA_HumanShip_FreerunElements` + `HumanShipDeckData`/`HumanShipCustomActionData` (SM05-Q6-07); ship tuning CSVs listed (SM05-Q4-11).
- **S-M11 (Missions/Domino):** `ActivityPlayAnimation` script hook (SM05-Q5-01); Domino `AnimateActionOperatorData`/`CustomActionClip`/`CustomActionPack` classes exist but playback not traced (negatives line 14).
- **S-M16 (Input/camera/control hand-off):** pad manager chain (SM05-Q3-01..03), IHumanGround slots (SM05-Q2-04, SM05-Q5-03), context API (SM05-Q3-08); camera transition logic and input buffer remain open (SM05-Q3-09).

## 11. Gaps / unverified register (all with METHOD / COVERED / NAMES in `work\S-M05\negatives.txt`)

1. Runtime trigger → alias mapping and live alias log (SM05-Q1-07; NEG-Q1-C).
2. `BAD_HumanRope` decoded alias rows absent (SM05-Q1-08; NEG-Q1-D).
3. Geometry queries for walls/ledges/vault targets/ground snap not located by name (SM05-Q2-11; NEG-Q2-A); `HumanLedgeData` layout unknown (SM05-Q2-12; NEG-Q2-B); DestHeading/DestSpeedRatio names unverified (SM05-Q2-13; NEG-Q2-C).
4. Input buffering and pad-button→alias bindings (SM05-Q3-09; NEG-Q3-A/B); state 115 idle alias not re-verified (SM05-Q3-10; NEG-Q3-C).
5. Live patch effect and numeric traversal tunables (SM05-Q4-11; NEG-Q4-A/B).
6. All live/in-game seam behaviour, Domino playback beyond ActivityPlayAnimation (SM05-Q5-06; NEG-Q5-A/B).
7. Fall-damage deciding code (SM05-Q6-05; NEG-Q6-A), interrupted-climb policy (SM05-Q6-06; NEG-Q6-B), ship-to-land transition decider (NEG-Q6-C/E), MP-vs-SP monitor code (SM05-Q6-08; NEG-Q6-D).
8. Scope: static/read-only, no game launch, no MP tree quotes, 40–50 min time-box; data tables from `D:\AC4-RE\anims` are prior-art scan outputs (not re-derived from forges here; their rows are quoted as data witnesses, not re-verified against raw forge bytes).

## 12. Answers to the six frozen questions (one paragraph each, claim IDs)

- **Q1:** Traversal is selected by action aliases stored in `Human_ActionKit` blocks (HumanGround, HumanInAir*, HumanLedge, HumanClimb*, HumanClimbing, ACGA_HumanHangRope/SwingRope/Swim*, Ship_FreerunElements) with concrete alias→clip rows verified in `kit_aliases.tsv`/`actions.tsv` (SM05-Q1-01..03, SM05-Q4-09/10); code resolves alias→Action via `sub_489970`/`sub_65DCB0` and plays via `sub_658CA0` (SM05-Q1-04); engine state ids map to names Ledge=7, Ladder=5, InAir/LeapOfFaith=6, Walling=8, Swimming=10, Climbing=30, Hanging=31, Rope=41, Dead=19 (SM05-Q1-05, SM05-Q1-06); trigger→alias mapping remains UNVERIFIED (SM05-Q1-07) and no SP parkour/vault strings/classes exist (negatives).
- **Q2:** HumanGround is a lazy FSM (`sub_1D80950` → `sub_1D65BB0` → `sub_1D634D0`), speed ratio enters via `sub_1D51690` at data+152 clearing override +1528, `sub_1CECFC0` derives gait/run/speed (0.2·ratio + 0.6/0.8/0.2, clamp 1.0), and state handler 120 (`sub_1DF4960`) computes the turn angle and writes an animation input block at `*(state+360)` (+96 speed, +100 turn, +108 gait, matrix rows) (SM05-Q2-01..08); climbing/swim/hanging data classes and their deserializers are verified (SM05-Q2-09/10); dedicated wall/ledge/vault/ground-snap geometry queries are not identified (SM05-Q2-11..13).
- **Q3:** Pads are merged last-claimant-wins in `sub_A07F20` with normalized XInput axes in `sub_A28A50` (SM05-Q3-01..03); action requests go `sub_6625D0` → `sub_65DCB0` (CharActionSet remap `sub_501060` unless 0x40000, ActionKit lookup `sub_489970`, fallback `sub_48EEC0`, play `sub_658CA0`) (SM05-Q3-04..06); scripted requests enter by `sub_161C990` (SM05-Q3-07); context transitions use `sub_52DFF0`/`sub_52C330` with target-644 encoding (SM05-Q3-08, SM05-Q2-02); buffering and button→alias bindings are UNVERIFIED (SM05-Q3-09/10).
- **Q4:** ActionComponent (0x290), ActionKit (0x64), ActionBlock (0x20), CharacterActionSet (0x20), ActionKitPatch/ActionBlockPatch (0x1C/0xC), FallDamageSetting/FallEvent (0x10/0x1C), HumanSwimData/ClimbingData etc. are verified class layouts (SM05-Q4-01..08, SM05-Q2-09/10); action data lives in forge resources (`Human_ActionKit` in DataPC Game Fix) with decoded row tables (SM05-Q4-09/10); code-side speed constants are verified (SM05-Q2-05); live patchability and other tunables remain UNVERIFIED (SM05-Q4-11).
- **Q5:** Static seams are the Activity/Domino alias play path `sub_161C990` (flags 11 / 1+blend), direct `sub_6625D0`/`sub_65DCB0` with 0x40000 bypass, `sub_489970`/`sub_78E120` lookup, MoveSDK ground entries `sub_1CB91B0`/`sub_1D51690`, nav entries `sub_1793650`/`sub_A011D0`/`sub_179CDF0`, and DynamicActionBlockLoaderOperator classes (SM05-Q5-01..05); all live behaviour is UNVERIFIED static-only (SM05-Q5-06).
- **Q6:** Death is context 19: `sub_1D6FBA0` exits context and calls `sub_1D659D0(fsm,663)` → `sub_52DFF0(owner,19)`; callback `sub_1B256F0` fetches context 19 (SM05-Q6-01..03), state names include InAir/LeapOfFaith/Ledge/Walling/Dead/Climbing/Hanging/Rope (SM05-Q6-04); boarding classes and ship freerun block exist (SM05-Q6-07); fall-damage, interrupted-climb and ship-to-land deciders are UNVERIFIED (SM05-Q6-05/06/08), and ledge/climb monitor classes are MP-only at index level (SM05-Q6-08).

## 13. Reproducibility / commands

- Claims regenerated deterministically: `py -3.14 work\S-M05\gen_claims.py` (reads fresh tree lines/asserts expected tokens; writes `claims\claims-parkour.tsv`).
- Query CLI examples used: `py -3.14 tools\query\decomp_query.py --string climb --binary sp --limit 20`, `--class HumanClimbingData --binary sp`, `--addr 0x01D80950 --binary sp --limit 3`, `--addr 0x0161C990 --binary sp --limit 3`, `--addr 0x01D65BB0 --binary sp --limit 3`.
- Verifier: `py -3.14 tools\verify\verify_parkour.py` and `py -3.14 tools\verify\verify_parkour.py --negative-test` (see §14).

## 14. Module verifier, freeze sha, and tamper/negative test

- Verifier `tools\verify\verify_parkour.py` checks: frozen question-sheet sha256 equals `d5d3a2e9…185f`; TSV schema/header/column count; claim_id format/unique; statuses/kind enums; non-empty witness; every question Q1–Q6 has ≥1 VERIFIED-BINARY or explicit UNVERIFIED with METHOD/COVERED/NAMES (all 12 UNVERIFIED rows carry METHOD / COVERED / NAMES); **every witness re-verified**: `sp/` line exists verbatim (stripped) in the cited fresh SP tree file and its address is an `ok` row in `ledger-sp-unified.tsv` and its function name matches; `index:` line matches prefix in `class_info_index.tsv`; `data:`/`work/` line matches prefix; every address token in `addresses` exists as an SP ledger function or SP class_info/vtable; every claim ID cited in `reports\S-parkour.md` exists and every question is cited; report contains frozen sha + timestamp + counts equal to TSV; no UNVERIFIED claim lacks METHOD/COVERED/NAMES. Negative/tamper mode creates a hardlink/copy sandbox and mutates: a quoted line, an address, a status (UNVERIFIED→VERIFIED-BINARY without witness change), a claim citation in the report, a claim ID reference, schema column — each must be rejected (non-PASS) while the untampered copy passes.
- **Verifier sha256 (frozen before final run):** recorded in §15 after finalization; tamper results recorded there too (filled by final update).

## 15. Final verifier results (appended after runs)

- **Verifier `tools\verify\verify_parkour.py` sha256 `59765cd317ec5aee13ab4a6c6b2c14536131e5cac1492ca1090c8493488e1e15`** (frozen before the final run; not edited afterwards).
- `claims\claims-parkour.tsv` sha256 `b7a2782083f0e7335a9b96c6c657a1409bf16c907dbe1d149f8126fb8f824397` (56 claims: 44 VERIFIED-BINARY, 12 UNVERIFIED, 0 VERIFIED-LIVE; per question Q1 8, Q2 13, Q3 10, Q4 11, Q5 6, Q6 8).
- Frozen question sheet `claims\oracles\S-M05-questions.md` sha256 `d5d3a2e9f6f001877e808a7811c2c380cfdbe35a8632db400ce34e78b24d185f` (2026-12-20T06:02:31Z).
- `py -3.14 tools\verify\verify_parkour.py --json` → **PASS**, `failures_total=0`, `claims=56`, `verified=44`, `unverified=12`, all witnesses re-verified against fresh SP tree / WP-3 index / data tables / negatives log; every question cited in the report; frozen sha + timestamp + counts reconciled.
- `py -3.14 tools\verify\verify_parkour.py --negative-test --json` → **PASS 11/11**: baseline untampered sandbox PASS (not rejected); 10 tamper mutations each rejected with expected failure: quote char change (`sp quote mismatch`), address `0xDEADBEEF` (`address not in SP ledger/class index`), UNVERIFIED→VERIFIED-BINARY (`VERIFIED claim uses work/negative witness`), VERIFIED-BINARY→UNVERIFIED without METHOD/COVERED/NAMES, report unknown claim ref `SM05-Q1-XX` (tamper case injects an out-of-range id), report dropping Q6 citations (`Q6 not cited in report`), schema header `witness`→`witnes`, witness line number +1 (`sp quote mismatch`), duplicate claim_id, mutated frozen question sheet (`frozen question sheet sha mismatch`).
- Re-ran `py -3.14 tools\verify\verify_parkour.py --json` after appending this section → PASS (failures_total=0).
