# INPUT-HOOK-AUDIT — HT_PAD slot table + LB input route (NATIVE-P0, 2026-12-21)

STATIC ONLY (no game launch, no screen input, no source/build/frozen-doc edits, no IDB mutation/save).
Sources: `src\AC4LivingCaribbean\hooks.cpp`, `common.h`, `probe.cpp`, `log.cpp`; SP IDB session `6d0929da`
(`AC4BFSP.exe.i64`, imagebase `0x400000`); MP IDB session `ac5aad2b` (`AC4BFMP.exe.i64`, read-only);
`work\phase3\templates\*.ini`; installed game-dir `AC4LivingCaribbean.ini`.

## 1. Hook-slot audit (`kMaxSlots = 8`, hooks.cpp)

### 1.1 Mechanism (CONFIRMED static, source)

- `hooks.cpp:50` `const int kMaxSlots = 8; HookSlot g_slots[8];`
- Target enum (`common.h:34-40`): `HT_NONE=0`, `HT_EVENT_SEND=1` (`0x00A014A0`), `HT_DAMAGE_REACTION=2` (`0x0173E190`),
  `HT_NPC_HEALTH=3` (`0x019FB4C0`), `HT_PLAYER_HEALTH=4` (`0x0115ACC0`), `HT_PAD=5` (`0x00744CF0`),
  `HT_P5C_EVENT_PUMP=6` (`0x0045C130`). `kCand[]` (`hooks.cpp:26-36`) has 7 entries incl. `none`.
- Install entry point `Hooks_VerifyAndInstallTarget(target)` (`hooks.cpp:576-715`): validates target range
  `1..HT_P5C_EVENT_PUMP`, reads runtime bytes, requires exact expected bytes + `DecodeStolenLen` length match,
  builds trampoline, patches inline E9, then allocates **first free `g_slots[i]`** (`hooks.cpp:681-701`).
  Duplicate target installs are deduped by `Hooks_TargetInstalled` (`hooks.cpp:568-574`, 600-607) and do not
  consume a second slot.
- Install call sites are only in `probe.cpp:2734-2743` (inside `if (gateMatch && !g_cfg.allFeatureSubsystems)`):
  1. `Hooks_VerifyAndInstall(g_cfg.candidate)` if `P1_3_Candidate > CAND_NONE` (candidate maps to HT 1/2/3/4);
  2. `HT_PAD` if `P2_Enable`;
  3. `HT_NPC_HEALTH` if `Observe_Enable`;
  4. `HT_PLAYER_HEALTH` if `Observe_Enable`;
  5. `HT_EVENT_SEND` if `Observe_Enable && Observe_EventSend`;
  6. `HT_P5C_EVENT_PUMP` if `P5c_Enable`.
- Stale comment: `hooks.cpp:686` says "should never happen (max 5 targets)". There are now 6 targets including P5c
  (5 shipping + P5c); capacity 8.

### 1.2 Slot table — structural occupancy

Slots are not statically bound to targets; target→slot index is assigned in the order above at runtime.
All 8 slots enumerated (index 0..7):

| Slot | Possible occupant(s) in defined target set | Shipping (CORE-V3E feature config) | P5c-only config | Probe configs |
|---|---|---|---|---|
| 0 | first install of: candidate (HT 1/2/3/4) / HT_PAD / HT_NPC_HEALTH / HT_PLAYER_HEALTH / HT_EVENT_SEND / HT_P5C_EVENT_PUMP | `HT_NPC_HEALTH` (Observe_Enable auto-wired) | `HT_P5C_EVENT_PUMP` | e.g. `HT_PAD` (P2/P3) or candidate |
| 1 | second distinct install | `HT_PLAYER_HEALTH` | — (conflict abort before install) | `HT_NPC_HEALTH` |
| 2 | third distinct install | — (free) | — | `HT_PLAYER_HEALTH`; or `HT_EVENT_SEND` if candidate=damage_reaction etc. |
| 3 | fourth distinct install | — (free) | — | only in worst case (candidate+pad+observe+event_send) |
| 4 | fifth distinct install | — (free) | — | only in worst case (5 distinct shipping targets) |
| 5 | sixth distinct install | — (free) | — | unreachable in shipping (only 5 shipping targets) |
| 6 | seventh distinct install | — (free) | — | unreachable (P5c cannot coexist) |
| 7 | eighth distinct install | — (free) | — | unreachable |

### 1.3 What is actually occupied (CONFIRMED static)

- **Installed game-dir `AC4LivingCaribbean.ini`** (matches `work\phase2\runs\O5-v4-2\config\O5.ini`; STATUS.md
  line 19 says CORE-V3E `fd28d87a...6687ea` + rendered O5-v4-2 config): `P1_3_Candidate=none`, `P6_Enable=1`,
  `Manhunt_Enable=1` (`HunterSource=conscript`), `Contracts_Enable=1`, `Empire_Enable=1`; no `P2_Enable`,
  no `Observe_EventSend`, no `P5c_Enable`. `featureAny=1` → `log.cpp:848-856` auto-sets `Observe_Enable=1`
  and `Snapshot_Enable=1`, `needClone` false → `P2_Enable` stays 0. **Installed hooks = 2 slots
  (`HT_NPC_HEALTH`, `HT_PLAYER_HEALTH`); 6 slots free.**
- **Feature templates** (`O2/O3/O4/O5.ini` at `work\phase3\templates`): all set `P1_3_Candidate=none`,
  `Manhunt_HunterSource=conscript`/`Nemesis_HunterSource=conscript`; `Observe_EventSend` never set for features
  (only P3.ini sets it explicitly = 0). Same 2-slot occupancy; +1 slot (`HT_PAD`) only if a config explicitly sets
  `P2_Enable=1` or a clone source is selected.
- **Worst-case shipping config**: `P1_3_Candidate=damage_reaction` + `P2_Enable=1` + `Observe_Enable=1` +
  `Observe_EventSend=1` → 5 distinct targets (`HT_DAMAGE_REACTION`, `HT_PAD`, `HT_NPC_HEALTH`,
  `HT_PLAYER_HEALTH`, `HT_EVENT_SEND`) = 5 slots, **3 free**. If candidate = `event_send` the dedupe yields 4 used.
- **P5c-v1 config** (`work\phase2\runs\P5c-v1-1\config\P5c.ini`, template `work\phase3\templates\v10\P5c.ini`):
  `P5c_Enable=1`, all other enable keys 0, `P1_3_Candidate=none`. Installs only `HT_P5C_EVENT_PUMP` = 1 slot,
  7 nominal free.

### 1.4 Do ≥2 free slots actually exist?

**Yes, by structure and by code path, not just arithmetic:**
- There are only 5 shipping targets defined in `kCand`/`HT_*` (1..5); each installs at most once. Therefore at most
  5 of 8 slots can ever be occupied in any shipping config → **≥3 free slots always**, even in the worst case; the
  installed config has **6 free**, and the P2/P3 probe configs have 5 free.
- Adding `HT_P5C_EVENT_PUMP` (6th target) gives 8−6 = 2 nominal free only if all six coexisted; they cannot:
  `log.cpp:859-876` derives `p5cConfigConflict` when `P5c_Enable=1` together with any of
  `AllFeatureSubsystems`, `P5_Enable`, `featureAny`, `P2_Enable`, `P4_Enable`, `P6_Enable`,
  `Observe_Enable`, `Snapshot_Enable`, `candidate>none`, `P1_1/P1_4`; `probe.cpp:2664-2667` aborts (no overlay,
  no hook, no engine call) on conflict. So in P5c mode 7 slots are nominal free but unreachable for other hooks
  unless the conflict rule is changed.

### 1.5 P5c exclusion from shipping analysis (CONFIRMED static)

- `HT_P5C_EVENT_PUMP` is installed only inside `if (g_cfg.p5cEnable)` (`probe.cpp:2742-2743`), and only after
  `gateMatch`; `P5c_Enable` defaults 0 (`log.cpp:588`). In the installed O5-v4-2 ini `P5c_Enable` is absent.
- Under any feature config (`featureAny=1`), `P5c_Enable=1` is a config conflict and aborts before hook install
  (`log.cpp:864`, `probe.cpp:2664-2667`).
- P5c lives in a separate binary (CORE-V4-P5C 729,600 B sha `4e114198...f011`, cached separately) with a recorded
  live FAIL readiness (`STATUS.md:14-15`); installed binary is CORE-V3E `fd28d87a...6687ea`. **P5c consumes no slot
  and imposes no constraint in the shipping CORE-V3E feature analysis.** The P5c validator entry in
  `probe.cpp:2158-2175` (`p5c_hook_45C130`, 6 bytes) and `kCand[6]` remain compiled in the shared source/tree, so
  any V5 build branching from this tree must either exclude/disable it (plan §3.2) or account for target 6.

### 1.6 Hook budget / caveats for new hooks

- Max new detours on the current tree without changing the table: **3 in worst-case shipping config, 6 in the
  installed config** (limits: `kMaxSlots=8`, hardcoded; `target <= HT_P5C_EVENT_PUMP` bound in
  `Hooks_VerifyAndInstallTarget` at hooks.cpp:583 means adding a new target requires extending the enum, `kCand[]`,
  the `target > HT_P5C_EVENT_PUMP` checks (hooks.cpp:553, 583) and target switch; not just a free slot).
- The slot table tracks only this plugin's detours. It does **not** detect address collisions with prior-art mods
  (`AC4Coop.asi`, community patches, etc.); byte-exact prologue verification (`expected[8]`) is the only guard and
  fails closed on mismatch. A new hook must also survive `DecodeStolenLen` (no relative transfers/terminators in
  stolen bytes) and pass the exe-hash gate.
- `HT_PAD` is **not** a button hook: it detours `PlayerPadManager_GetUnusedPadID 0x00744CF0`, which allocates a
  free pad-slot id during player creation. In SP IDB `xrefs_to(0x744CF0)` returns **exactly 1 code xref**:
  `sub_18317F0` @ `0x1831844` (decompiled: `v12 = *(*(v2+2040)+4)`; `LOBYTE(a2)=0`; calls
  `PlayerPadManager_GetUnusedPadID(v12, &a2)`, then `sub_734500(v12, *(this+2), slot)` setter at `0x183199A`,
  and stores slot at `this+63`). `sub_18317F0` has 1 data ref at `0x26FA978` (likely a registration/vtable slot).
  `padMgr` is an 8-entry `Entity*` array (hooks.cpp:213-218). It cannot read LB state and must not be repurposed
  (plan §2 P4). In MP IDB `xrefs_to(0x744CF0)` = 0 (different binary layout; no equivalent verified).

## 2. LB input proof

### 2.1 `[LB]` string leads (CONFIRMED static as data only)

- IDA SP `find_regex "(?i)leftbumper|\\[LB\\]"` → 1 match: `" [LB] "` at `0x01E60842`. `get_string(0x1E60842)` returns
  `" "` because the data is **UTF-16LE**; `get_bytes` at `0x1E60830..` shows the table entry:
  `<br><br>7 ` + U+2013 + `" [LB] "` + two glyph codepoints. Siblings in the same table (stride ≈ 0x26 bytes):
  - `0x1E607F6` = `" [LT] "` (entry `<br><br>5 …`)
  - `0x1E6081C` = `" [RT] "` (entry `<br><br>6 …`)
  - `0x1E60868` = `" [RB] "` (entry `<br><br>8 …`)
  `xrefs_to` on each of `0x1E60842`, `0x1E607F6`, `0x1E6081C`, `0x1E60868` = **0 xrefs** (they are addressed via a
  table base, not directly). MP IDB: these addresses are unmapped; MP `find_regex` for `[LB]` = 0.
  → This is a **controller-glyph/prompt format token table** (maps LB to prompt index 7), not an input reader.
- `PadButtonReader` `0x01E5B4B4`: `get_bytes` at `0x1E5B480` shows an ASCII string block:
  `BooleanOperationInputReader` (`0x1E5B488`), `PadAxisReader` (`0x1E5B4A0`), `PadButtonReader` (`0x1E5B4B4`),
  `PadInputReader` (`0x1E5B4C4`), `InputReader2` (`0x1E5B4D4`). `xrefs_to(0x1E5B4B4)` = **0**. MP has
  `AC2PadButtonReader` `0x013C15A4`, `PadButtonReader` `0x01415440`, `InputReader2Holder`/`Proxy`, `InputReader`.
  → These are FireData/UI action-class names (the embedded Flash/AS2 UI layer), **LEAD ONLY** for UI-level button
  reading; not native gameplay input.

### 2.2 `FirePadButtonPressed` / `FirePadButtonReleased` (CONFIRMED static: UI event emitters)

Strings: `FirePadButtonPressed` `0x01E7357C`, `FirePadButtonReleased` `0x01E73550` (MP also has both). IDA renders
them as wide literals `L"FirePadButtonPressed"` / `L"FirePadButtonReleased"` in code.

`xrefs_to`:
- `0x1E7357C` (Pressed): 19 data refs — 16 in `sub_8017A0`, 1 in `sub_801E20` (`0x801EDA`), 1 in `sub_802030`
  (`0x8021D0`), 1 more in `sub_8017A0` range.
- `0x1E73550` (Released): 18 data refs — 16 in `sub_8017A0`, 1 in `sub_801E20` (`0x801F08`), 1 in `sub_802030`
  (`0x802222`).

Decompiled callers:
- `sub_8017A0(a1,a2,a3,a4)` (`0x8017A0`): polls virtual "pressed"/"released" getters on object `a3`
  (vtable offsets +140/+144, +124/+128, +132/+136, +152/+148, +160/+156, +168/+164, +176/+172, +184/+180,
  +192/+188, +200/+196, +208/+204, +216/+212 …) and calls
  `sub_800F60(a1, a2, L"FirePadButtonPressed"|L"FirePadButtonReleased", a4, buttonIndex)` with button indices
  {3,0,3,6,4,5,7,2,1,10,12,11,…}.
- `sub_800F60(a1,a2,name,a4,idx)` (`0x800F60`): formats via `sub_AC6710(a4, buf, 32, 10)` and `sub_7F1FF0(buf, idx)`,
  then for each listener in `[a1,a2)` calls `sub_7FE9A0(a3, 2, args)` — a UI/Flash event send
  (`sub_7FE9A0` logs `[SEND] : SendEvent("…`). So `FirePadButton*` are **UI-layer events delivered to Flash/UI
  listeners**, not gameplay input polling.
- `sub_801E20(a1,a2,a3,a4)` (`0x801E20`): for `i = 0..0xF`: if `sub_A38E50(i, 69, 0)` → sends
  `L"FirePadButtonPressed"` via `sub_7FE9A0` (args include `sub_AC6710(a4, …, 10)` + `off_27BEE60[i]`); else if
  `sub_A38ED0(i, 69, 0)` → `sub_800F60(..., L"FirePadButtonReleased", a4, i)`.
- `sub_802030(...)` (`0x802030`): checks `*(*a5+184)` / `*(*a5+185)` bytes, `sub_A37900(69,0)`,
  `sub_A37D00(&v21, v11, 69, 0)` (analog axis) and fires `L"FirePadButtonPressed"` / `L"FirePadButtonReleased"`
  on state transitions (`sub_8010F0`), storing timestamps at `a1+16` (120000/300000 constants).

Verdict: **CONFIRMED static** that these are UI/Flash event names; **LEAD ONLY** as an LB route (they expose
button-indexed UI events but no gameplay LB consumer was traced).

### 2.3 Native button state / polling structure (CONFIRMED static for the state object + edge helpers)

- `sub_A38E50(this, a2, a3, a4)` `0x0A38E50` — **pressed edge**: takes a critical section at `this+924`
  (`sub_D587F0` enter / `sub_AC6580` leave), and returns
  `!prev[a2] && cur[a2]` from byte arrays at `this+448` and `this+464`; if `*(WORD*)(this+922) != 0` it ANDs with
  `sub_A35560(a3, a4)` (device/context gate).
- `sub_A38ED0(this, a2, a3, a4)` `0x0A38ED0` — **released edge**: `prev[a2] && !cur[a2]` with the same lock/gate.
- `sub_A37900(this, a2, a3)` `0x0A37900` — returns 1 when `*(WORD*)(this+922)==0`, else `sub_A35560(a2, a3)`.
- Structure: a pad/input-state object with per-button current-state bytes at `+0x1C0` (448) and previous-state
  bytes at `+0x1D0` (464), 16 buttons (`sub_801E20` loops `i < 0x10`), a device-lock word at `+0x39A` (922) and a
  critical section at `+0x39C` (924); analog query `sub_A37D00`. This is consistent with a snapshot-updated
  input device state, not a function pointer/vtable.
- `xrefs_to(0xA38E50)` has many code callers (at least 30+; e.g. `sub_57AF00`, `sub_650030`, `sub_801E20`,
  `sub_834510`, `sub_1041963`, `sub_1043E49`, `sub_1061FEC`, `sub_106D210`, `sub_10A12F0`, `sub_10ABAA0`,
  `sub_10B83B0`, `sub_113DAC0`, `sub_11583C0`, `sub_11585F0`, …). The field at `+0x39A`/`+0x39C` asserts a
  process-lifetime singleton/manager object, but its global pointer was **not resolved** in this pass.
- XInput import string `XINPUT1_3.dll` `0x027404D2` exists in SP (and MP); no `XInputGetState` import resolved via
  `imports_query` with the filter used; no symbol-level link from the state object to XInput was traced.

### 2.4 Can LB be read read-only without a new hook?

| Question | Verdict | Basis |
|---|---|---|
| LB exists as a prompt/glyph token in SP | **CONFIRMED static** | UTF-16 table `0x1E60842` `" [LB] "` + 0 xrefs |
| LB is delivered as a UI/Flash "FirePadButton*" event | **CONFIRMED static (mechanism)**; LB index **UNPROVEN** | `sub_8017A0`/`sub_801E20`/`sub_802030` → `sub_800F60`/`sub_7FE9A0`; button indices in sub_8017A0 are `{0,1,2,3,4,5,6,7,10,11,12}` but no mapping to LB was established |
| Native button state is readable from a state object (current/prev byte arrays + CS) | **CONFIRMED static (structure)** | `sub_A38E50`/`sub_A38ED0`/`sub_A37900`, offsets +448/+464/+922/+924 |
| A read-only LB route exists **without a new hook** | **LEAD ONLY / UNPROVEN** | needs: (1) global pointer to the pad-state object (not resolved), (2) LB button index in the 0..15 array (not proven; table maps LB→prompt index 7 only), (3) thread-safe read strategy (state is guarded by the object's CS; the lock helpers are internal; unlocked reads may tear), (4) lifecycle/context gate (`sub_A35560`). Do not ship on this basis |
| Planned alternative: poll the game's own input state in a verified tick / or add a new hook on a proven button-read function | **UNPROVEN** | no proven per-frame game/UI-thread anchor in this pass; a new hook would need a new `kCand` target + prologue verification + slot (3–6 free, §1.6) and must not reuse `HT_PAD` (`0x744CF0` is a slot allocator, 1 caller `sub_18317F0`) |
| Vanilla LB actions in AC4 SP | **UNPROVEN** | only LB prompts found are AC3-legacy strings (`!*PRESS [LB] to SIGNAL the Assassin Recruits.` 0x00058000 next to `Assassinate Hickey…`/`Washington's bodyguards…`; `!*PRESS [LB] while FOCUSING on the target to signal your Recruits.` 0x0005A33A next to `Eliminate the guards shooting at Clipper.`). No AC4 SP LB binding/consumer located. Conflicts with vanilla LB cannot be ruled out |
| Hold-vs-tap feasibility | **UNPROVEN** | state object has current + previous bytes and edge helpers; no hold-duration timer/state was located or traced. An input adapter would have to timestamp press/release at a proven cadence |

## 3. Explicit UNPROVEN / open items

1. Global pointer to the pad-state object (`this` of `sub_A38E50/sub_A38ED0`) and its owning thread — not resolved.
2. LB button index in the 16-button current/previous arrays; mapping from XInput/gamepad button to that index; no
   LB symbol/name string found in SP strings (`LeftBumper` 0 hits; hash dict has only `k_EControllerActionOrigin_LeftBumper`
   Steam Input and vehicle fields; `ArePadBumpersSwapped`/`BumperSwap` are dictionary-only, unverified in SP).
3. Whether the pad-state object is updated on a known tick and safe to read from our code without the object's CS.
4. AC4 vanilla LB gameplay action(s) and any conflict with tap=call / hold=dismiss (the LB prompts that exist are
   AC3-era localization text).
5. Hold-vs-tap detection semantics (no hold timer seen).
6. MP equivalent of `0x744CF0` and pad-state objects (MP `xrefs_to(0x744CF0)` = 0; SP VAs unmapped in MP).
7. Slot table does not model collisions with prior-art mods; byte-prologue check is the only collision guard.
8. `kMaxSlots`/enum extension points: new target > 6 requires changing `HT_P5C_EVENT_PUMP` bounds in
   `hooks.cpp:553,583` and `common.h:34-40`; stale comment "max 5 targets" at `hooks.cpp:686`.

## 4. Methodology notes ("Not a function" / data-vs-code)

- No `decompile` in this pass returned "Not a function": all decompiled addresses (`0x18317F0`, `0x8017A0`,
  `0x801E20`, `0x802030`, `0x800F60`, `0x7FE9A0`, `0xA38E50`, `0xA38ED0`, `0xA37900`, `0x1070CA0`) had valid
  prologues/functions. No `define_func` / `define_code` / `patch` / `idb_save` was called.
- String leads were never decompiled as code: `0x1E60842` verified by `get_bytes` as UTF-16LE data; `0x1E7357C`,
  `0x1E73550`, `0x1E5B4B4` verified via `get_string`/`get_bytes`/`xrefs_to` (ASCII/wide string literals read by
  code). If a future audit hits "Not a function" on an xref target, the required evidence is `get_bytes` +
  `disasm` + prologue candidate and a writable-copy-only `define_func`, never defining data/vtables as code.
- Encoding families considered for "writer/occupant" claims here: (a) direct code writes — hooks.cpp slot table
  only written in `Hooks_VerifyAndInstallTarget`/`Hooks_Restore`; (b) methods — `Hooks_VerifyAndInstall` wrapper
  delegates to Target; (c) script/actions — none for slot table; (d) data-driven — slot occupancy driven by ini
  keys in `log.cpp`; (e) other threads — install happens once on worker thread before hooks active, `Hooks_Restore`
  in same init/cleanup path; (f) MP binary — separate IDB, no shared VA mapping. For the pad-state bytes, writers
  were **not** enumerated (only reader/edge helpers traced) → read-only route stays UNPROVEN.
