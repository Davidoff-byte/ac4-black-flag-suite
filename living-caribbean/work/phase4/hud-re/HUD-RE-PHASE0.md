# HUD-RE-PHASE0 — Static RE of native in-game HUD/UI text seam (AC4BFSP.exe)

- Task: `HUD-RE-PHASE0` (static only; no game launch, no install, no input, no source/build edits, no frozen-card/doc edits).
- Date: 2026-12-21. Time-box: ~20 min.
- Evidence labels used throughout:
  - **[BYTE]** = raw bytes read from the IDB.
  - **[DIS]** = IDA disassembly / decompile of the binary (static).
  - **[LEAD]** = hypothesis or KB/prior-art lead, not proven here.
  - **[RUNTIME-UNVERIFIED]** = cannot be established statically; live probe required.
- **No runtime claim is made in this report.** Nothing here proves that a call works live or is thread-safe.

## 0. Bottom line up front

- **Best static candidate:** `HudMessageComponent` (HUD slot **29**, descriptor `0x02909D50`, name `"HudMessageComponent"`, class id `0xA4B32F01`, size `0x90`, factory `0x012B1870`). It owns a native **message queue** (`+0x64`) of 12-byte entries `{wide text, float duration, byte flag}`, has a native event handler `sub_12AD960` that accepts a 0x1C-byte `HudMessageEvent`-shaped object (raw wide text **or** localization id + duration + flags), and its update `sub_12AD750` calls the Flash-facing named method `"setText"` through `sub_59E9C0`. **[DIS]/[BYTE]**
- **What is still missing for that candidate:** (1) a confirmed static caller of vtable slot 29 (+0x74 = `sub_12AD750`) was **not** found; (2) the exact registration/invocation of the `+0x5C/+0x60` callback pair (`this`, `sub_12AD960`) was **not** traced; (3) runtime presence of the instance at `*(dword_4DE3788 + 29*4)` and Flash-wrapper readiness are **[RUNTIME-UNVERIFIED]**. **Phase 1 update:** the callback pair invocation mechanism is now statically confirmed (embedded listener at `+0x58`, `sub_17DBEC0` trampoline, global locked event queue `dword_2ABEAC4` + pump), **but** no listener registration call (`sub_796370(comp+0x58)`), no `HudMessageEvent` emitter, and no static caller of slot 29 were found — see `## Phase 1 deep-dive` below. Candidate confidence is lowered to a direct-call feasibility probe.
- **Best new infrastructure finding:** global `dword_4DE3788` holds the HUD manager whose first 64 dwords are the HUD slot table. `sub_14F16D0` registers widgets via `sub_1343390(this=[dword_4DE3788], widget, slot)`; `sub_1311470(manager, slot)` is the bounds-checked (`slot < 64`) getter. **[DIS]/[BYTE]**
- **Name trap rejected:** `HudNotificationBarFireComponent` (slot 50) is a **destination/objective tracker bar** (`DestinationArrow` / `DestinationText`, `setInteraction`, `setExpanded`), not a generic notification/toast. **[DIS]**
- **Prior-KB leads:** all listed addresses exist and match their core static descriptions **except** the `MenuManager` slot-role claim (not checked) and all runtime-safety claims (still **[RUNTIME-UNVERIFIED]**); `FireData` SWF decode/load remains **UNPROVEN**. Details in §3.
- **Phase 1 ranking:** `HudMessageComponent` remains the only statically located raw-wide-text HUD queue with a named `"setText"` dispatch, but static wiring is incomplete/unproven (no emitter, no listener registration, no slot-29 caller located). Proposed next step is a narrowly frozen live probe that calls `sub_12AD960` + `sub_12AD750` directly on the game/UI thread; `CriticalMessageComponent` remains the fallback. No event-driven `HudMessageEvent` route should be assumed to work live.

## 1. Method and tool session

- IDA MCP opened `D:\AC4-RE\ida\AC4BFSP.exe.i64` in a fresh headless session: **`database=4b832462`**. No save/modify/patch/rename/define_func was performed; all calls were read-only (`survey_binary`, `find_regex`, `find_bytes`, `xrefs_to`, `lookup_funcs`, `get_bytes`, `get_string`, `disasm`, `decompile`, `analyze_function`).
- Survey result (non-empty): module `AC4BFSP.exe`, imagebase `0x400000`, MD5 `2058342866688f780c8b34526a65bc35`, SHA-256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`; **131,950 functions** (385 named, 916 library, 130,649 unnamed), **110,332 strings**, 9 segments. **[BYTE]**
- Work performed: ~24 `find_regex` queries; 49 byte patterns via `find_bytes`; 73 callers of `sub_1311470` decompiled/filtered for slot immediates; ~90 functions inspected by `disasm`/`decompile`/`analyze_function` (many of them by raw disassembly, see note).
- **IDA auto-analysis gap (METHOD):** several class factory/thunk VAs are not marked as functions (`lookup_funcs` returns `"Not a function"`, e.g. `0x00FC1300`, `0x012B1870`, `0x01985290`, `0x00FFA920`, `0x019E20F0`, `0x01040A30`). Raw bytes at those VAs show standard prologues (`55 8B EC ...`) and the `jmp`/ctor call, so "Not a function" here means **not defined in this IDB**, not absent code. I did not run `define_func` (would modify the IDB); I read the raw bytes/disassembly instead. **[BYTE]/[DIS]**
- KB/prior-art files were read for **leads only** (`work\phase1\reads-summary.md` lines 315–355, `oracles\P5-ui-notifications-v2.md` lines 280–325, `work\phase3\NATIVE-HUD-REQUIREMENT.md`, `ac4-code-re\reports\S-M13.md` and `claims-M13.tsv`). Every address cited from them was re-checked in IDA; results are in §3.

## 2. Native notification / toast / prompt search results

### 2.1 String search summary (IDA strings cache)

| Query (find_regex) | Result | Notes |
|---|---|---|
| `toast`, `banner` | 0 matches each | NAMES: literal `toast`/`banner` strings absent from the IDB string cache; does not prove concept absence. |
| `notif` | 40+ matches (many OnlineSDK/RendezVous/DDL) | Most are backend/online notification protocols (`NotificationProtocol`, `OfflineGameNotificationsProtocol`, `NotificationEventManager`, `TimedNotification`, `NotificationEventHandler`). Not local HUD text display. |
| `prompt` | 3 matches | `HudItemDescriptionMessagePromptEventSeed` `0x2685F50`, `HudItemDescriptionMessagePromptEvent` `0x2685F7C`, `GENERAL_ALLOCATE_PROMPT`. |
| `hint` | 9 matches | `onShowHint` `0x2713FCC`, `onHideHint` `0x2713FB4` (referenced by `sub_1A1B150`, a component init that binds many Flash handlers via slot 19 +76; its callers have no simple native text API). |
| `HUD_` | 13 matches | HUD feature/group names only (`HUD_ALL`, `HUD_UPDATES`, `HUD_TUTORIALS`, `HUD_HEALTH`, `HUD_MINI_MAP`, etc. `0x26F1490`–`0x26F1610`). |
| `Hud...Message/Notif/...` | 45 matches | Key hits: `HudMessageEventSeed` `0x2686124`, `HudMessageEvent` `0x2686138`, `HudMessageComponent` `0x26A727C`, `HudNotificationBarFireComponent` `0x2686AA0`, `HudMessagesWidgetFireComponent` `0x2709198`, `CriticalMessageShowMessageUIEvent` `0x26C1408`, `HudItemDescriptionMessagePromptEvent` `0x2685F7C`. |
| `UID...Message...Event` | 74 matches | Many UI event classes (`UIPauseMenuEvent`, `UIMissionFailedEvent`, `CriticalMessageShowMessageUIEvent`, `MissionState*UIEvent`, etc.). |
| `...Message...Manager/Component/Event/Display/FireComponent` | 59 matches | Includes `CriticalMessageComponent` `0x270E274`, `NotificationsComponent` `0x2686C64`, `GlobalSystemMessage` `0x1E5203C`, `SystemMessageDisplay` `0x1E6B990`, `HUDMESSAGE` `0x1E6C9CC`, `LAYMESSAGE` `0x1E6CF00`. |
| `DebugText|SetTextOperator|...` | 25 matches | `DebugTextClip` `0x26CC820`, `ActionDebugText` `0x26E22CC`, `MissionActionDebugText` `0x26DDBB0`, `DebugTextOperator` `0x26FE120`, `SetTextOperatorData` `0x271FA44`, plus AS2 method names `setUpdateText`, `setBottomMessage`, `showIconText`, `showLoadingMessage`. |

### 2.2 Candidate classes/functions found (and verdicts)

#### A. `HudMessageComponent` + `HudMessageEvent` — **CONFIRMED static (best candidate)**

- **Class descriptor (bytes):** at `ci=0x02909D50`: `name_ptr=0x026A727C` (`"HudMessageComponent"`), `base class id=0x5028334A` (`HUDModuleComponent`), `own class id=0xA4B32F01`, `size=0x90`, `factory=0x012B1870` (descriptor words at `ci+0x0C..+0x18`, factory at `ci+0x30`). **[BYTE]**
- **Constructor (`0x012AF6A0`, raw disasm; factory `0x012B1870` is `jmp loc_12AF6A0`):** calls `sub_1505D90` (HUDModuleComponent base ctor), installs vtable `off_26A95E8`, secondary vtable `off_26A9108` at `+0x58`, writes `[esi+0x5C]=esi`, `[esi+0x60]=sub_12AD960`, `[esi+0x34]=0x1D` (**slot 29**). **[DIS]**
- **Event descriptor (`HudMessageEvent`):** `ci=0x0289DD68`, `name_ptr=0x02686138` (`"HudMessageEvent"`), `base=0x1F1C0A0B`, `own class id=0xF89B9074`, `size=0x1C`, `factory=0x00FE4B00`. Ctor bytes/disasm at `0x00FE4B00`: calls event base `sub_5F0190`, vtable `off_2689E74`, sets `+0x08=0`, `+0x0C=0.0f`, calls `sub_6C7EE0(&[+0x10])`, `+0x18=0`. `sub_6C7EE0` writes `dword [obj]=-1`, `byte [obj+4]=0`. **[BYTE]/[DIS]**
- **Event seed class:** `HudMessageEventSeed`, `ci=0x0289DDC8`, `name_ptr=0x02686124`, `own id=0x3AE012B2`, `base=0x555C1E47`, `size=0x14`, `factory=0x00FD5060` (ctor calls `sub_735500`, vtable `off_2688D78`). Seed→event dispatch mechanism not traced. **[BYTE]/[DIS]**
- **Event handler `sub_12AD960` (`__thiscall`, retn 4; `this`=HudMessageComponent, stack arg = pointer to event-like 0x1C bytes):** raw disassembly at `0x12AD960`–`0x12ADA73` shows:
  - `ecx = [event+0x10]`; if `*(int*)(event+0x10) >= 0`: `push &local_wstring; call sub_6CB050` (localized-string resolver; `sub_6CB050` calls `sub_6B1F00` via localization/thread context `sub_695470`, so **location-id path touches localization manager**). **[DIS]**
  - Else if `*(wchar_t**)(event+0x08)` non-null: copies raw wide text via `sub_406A40(&local_wstring, text_ptr)`. **[DIS]**
  - If neither (empty text): clears all queued entries (frees text, count `+0x6A=0`), resets timer state, calls virtual `[vtable+0x70]` (`sub_12809E0`), and releases `local_wstring`. **[DIS]**
  - Otherwise: `float duration = *(float*)(event+0x0C)`. If `byte [event+0x18] != 0` (interrupt/clear flag): if queue count > 1 pop last entry via `sub_12ABD70(count-1)`; if count > 0 set first entry's `float +4 = 0` and `byte +8 = 1`. Else (normal): if component state `*(this+8)` is 2 or 3 and first entry's duration < 0, marks first entry `+4=0`, `+8=1`; then appends via `lea ecx,[esi+0x64]; call sub_12A9920(&local_msg, 0)`. **[DIS]**
  - Note: the special empty-text branch at `0x12AD9A8` tests `[esi+0x68] >> 14` / bit `0x2000`; not fully decoded semantically. **[DIS]**
- **Queue container / entry:** vector at `this+0x64` (`data +0`, packed cap/flags `+4`, count `u16 +6`; count also read as word `this+0x6A`), entries **12 bytes**: `+0` wstring/wide text pointer (copied via `sub_406A40`), `+4` float duration, `+8` byte flag (`sub_12A9920`; grow helper `sub_12A1060` allocates capacity using element size 12). **[DIS]**
- **Display / lifetime method `sub_12AD750` (vtable slot 29 at +0x74; size 0x11C):**
  - While count>0 and first entry's `byte +8 != 0`: shifts queue left (`sub_129DCB0`), frees text via `sub_80AC30`/allocator callback, decrements count. **[DIS]**
  - If count>0: sets 64-bit timer at `this+0x70` with first entry's duration when `duration > 0.0` (`dword_1E3E854` is `0.0f`; helper `sub_408D70`), initializes timer from `this+0x8C` if needed, then `mov ecx,esi; push text; push offset aSetText ("setText"); call sub_59E9C0`; finally `call sub_7FA4A0(this)`. **[DIS]**
  - `sub_59E9C0(this, L"setText", wide_text)` is a generic named-method dispatcher used by 46 UI functions (checks `*(this+7)`/offset `+0x1C`, builds a 3-argument call including method name and string, calls `sub_801560`). Exact downstream VM/Flash dispatch was **not** traced. **[DIS]/[LEAD]**
- **Tick `sub_12AD870` (vtable slot 18 at +0x48; size 0xE3):** calls base tick `sub_14E6740`; only in state `this+8 == 3` (or `1/6` cleanup path) checks queue count, entry flags/duration, timer (`sub_408E00(this+0x70)`), then pops first entry (`sub_12ABD70(0)`) and calls `[vtable+0x70]` (`sub_12809E0`). It does **not** call `sub_12AD750`. **[DIS]**
- **Open static gap:** who calls vtable slot 29 (`+0x74`)? Searches for direct `call [reg+74h]` encodings (`FF 50/51/52/53/55/56/57 74`, `FF 90..97 74 00 00 00`) found only 8 hits at `0xFB0AED`, `0x1764A83`, `0x183A946`, `0x122E5EA`, `0x14B76E8`, `0x18422A5`, `0x14B76ED`, `0xBA8701`; none were resolved to a HUD framework caller in this time-box. `sub_12AD750` is referenced only from the vtable (`0x26A965C`). So the per-frame trigger is **UNPROVEN**. **[BYTE]/[DIS]**
- **Verdict:** **CONFIRMED static** as a native queued one-line HUD message system with engine-side duration/timer handling and Flash `"setText"` delegation; **seam invocation/trigger and runtime safety UNVERIFIED**.

#### B. `HudNotificationBarFireComponent` (slot 50) — **REJECTED for generic notification use**

- Descriptor: `ci=0x0289B6A8`, name `0x02686AA0` `"HudNotificationBarFireComponent"`, base `0x5028334A`, own id `0xA92E17F2`, size `0x8C`, factory `0x00FFA920`. Factory raw bytes: `55 8B EC 8B 4D 08 5D E9 B4 F5 FF FF` (`jmp loc_FF9EE0`). Ctor `loc_FF9EE0`: calls `sub_1505D90`, vtable `off_26898D0`, secondary `off_2689EE8` at `+0x58`, slot `+0x34 = 0x32` (50), callback pair `+0x5C=this`, `+0x60=sub_FF8820`. **[BYTE]/[DIS]**
- Tick `sub_FF9F90` resolves Flash handles via `sub_7FC6E0(&off_26F7B90, &this+0x84, "DestinationArrow")` and `"DestinationText"` (`0x26F...` strings `aDestinationarr`/`aDestinationtex`). `sub_FF8820` calls `sub_5AB7E0(L"setInteraction", byte)`. `sub_FF8B10` calls `sub_5AB7E0(L"setExpanded", byte)`. **[DIS]**
- **Verdict:** destination/objective indicator bar, not an arbitrary notification/toast API. **[DIS]**

#### C. `HudMessagesWidgetFireComponent` (slot 55) — **LEAD ONLY**

- Descriptor: `ci=0x02A4B088`, name `0x02709198`, base `0x5028334A`, own id `0x730B6223`, size `0x5C`, factory `0x01985290`. Ctor raw bytes at `0x01985290`: `call sub_1505D90; [esi]=off_270ABA0; [esi+0x58]=0; [esi+0x34]=0x37`. **[BYTE]/[DIS]**
- Vtable `off_270ABA0`: tick slot 18 (`+0x48`) = base `sub_14E6740` (no custom tick); own overrides are destructor `sub_19852C0`, read/deserialize `sub_1985430`, dtor `sub_19854B0`, write/serialize `sub_19854F0` (buffer read/write at `a2+20/+24` and `sub_14E6C60`/`sub_A275A0`). No text API found in its own methods. **[DIS]**
- **Verdict:** class exists and is a FireComponent (likely a Flash message widget), but purpose/control surface is **unproven**; not a simpler seam than A.

#### D. `NotificationsComponent` — **LEAD ONLY**

- Descriptor: `ci=0x0289AE88`, name `0x02686C64` `"NotificationsComponent"`, `+0x10=0x2`, `+0x14=0xB0181536`, size `0x30`, factory `0x00FFB4A0` (`jmp sub_FFA820`). Ctor `sub_FFA820`: vtable `off_268A4C4`, `[this+4]=0x41700000` (`30.0f`), timers/containers at `+0x10..+0x24`, `+0x28` byte. **[BYTE]/[DIS]**
- No text string/display call found in ctor or initial methods inspected; class may be a timed state container. Need more work before use. **[LEAD]**

#### E. `CriticalMessageComponent` (slot 24) — **CONFIRMED static; complex fallback**

- Descriptor: `ci=0x02A5E718`, name `0x0270E274` `"CriticalMessageComponent"`, base `0x5028334A`, own id `0x062D8635`, size `0x100`, factory `0x019E20F0` (`jmp sub_19DE280`). Ctor `sub_19DE280`: calls `sub_1505D90`, vtable `off_2710788`, secondary `off_27109A0` at `+0x58`, several container fields `+0x5C..+0xF4`, slot `+0x34=0x18` (24). **[BYTE]/[DIS]**
- Init `sub_19F6E30` installs callback pairs (`sub_19F3FF0`, `sub_19F4040`, `sub_19F4080`, `sub_19C5CB0`), calls `sub_796370(this+28)` (registers listener), then virtual `[vtable+100]`. **[DIS]**
- Tick `sub_19F82C0` (vtable `+0x48`) calls `sub_19F6F20` when state is 2 or 3; `sub_19F6F20` calls `sub_19F3DD0` (deferred/queued show) and `sub_19F3D10` (set text). `sub_19F3DD0` takes a `LocalizedStringId`-like pointer (`a3`), a signed priority/int, and `float` duration; compares against `+0xCC/+0xD0` / `+0x104/+0x108` thresholds; calls `sub_19F3D10` and `sub_408D70` timer. `sub_19F3D10` resolves loc id to wide string, calls `sub_FB3820(L"setMessage", wstr)`, stores text at `+0xC8`, id at `+0xF4`. **[DIS]**
- **Verdict:** native critical-message display queue with `"setMessage"` Flash dispatch; more fields/state and priority logic than HudMessageComponent, so ranked #2.

#### F. Debug/script text classes — **LEAD ONLY**

- `DebugTextClip`: descriptor `ci=0x029916F8`, name_ptr `0x026CC820`, own id `0x2DFC1877`, base `0x0D12BB59`, size `0xD0`, factory `0x014F14C0` (raw ctor at `0x014F14C0`: calls `sub_7497D0`, vtable `off_26CE940`, initializes subobject `+0x70` via `sub_16B2140`, flags byte `+0x18 = 0x80|0x100` bits, `+0xC0=1`, `+0xB4=1`). Vtable `off_26CE940` has ~50 own methods (mostly serialization/update around `0x14F1A20`–`0x14F1B40`, `0x605110`/`0x606A40` etc.). No single “show text(string)” entry point identified. **[BYTE]/[DIS]**
- `DebugTextOperator` (`ci=0x02A21760`, own id `0x4E900049`, size `0xA0`, factory `0x018A8320`), `DebugTextOperatorData` (`ci=0x02A21840`, own id `0x0BF8AD67`, size `0xF0`, factory `0x018DC560`), `ActionDebugText` (`ci=0x029D4B90`, own id `0x5A875EE4`, size `0x50`, factory `0x016C4E20`), `MissionActionDebugText` (`ci=0x029BCB50`, own id `0xCC670202`, size `0x80`, factory `0x01633060`). These appear to be script/gameplay debug-text operators, not a generic public HUD text API; not explored further. **[BYTE]/[LEAD]**

#### G. Named Flash-method dispatchers / AS2 bindings — **LEADs, not standalone public APIs**

- `setText` string `0x268CB58`: xrefs to `sub_1027B80`, `sub_12AD750` (HudMessageComponent), `sub_1938C80`, `sub_1938D80`, `sub_1938E50`.
- `setMessage` string `0x1E67C28`: xrefs to `sub_72E7D0`, `sub_FBC480`, `sub_103DB50`, `sub_19F3D10`; `sub_72E7D0` calls `sub_72D710(L"setMessage", *(this+24), wstr)`; `sub_19F3D10` calls `sub_FB3820(L"setMessage", wstr)`.
- `setSubtitleText` `0x26D18F8`: xrefs `sub_15259A0` (slot 18 tick, `sub_15D1AF0` + state 6/1 + calls `sub_59E9C0`/setSubtitleText) and `sub_1771080` (calls `sub_59E9C0(L"setSubtitleText", ...)`); subtitle managers (`SubtitlesManager`, `SubtitleComponent`, `SubtitleDLCFireComponent`, `setSubtitleText`) exist but are speech-subtitle specific. **[DIS]/[LEAD]**
- `setInteraction`/`setExpanded` via `sub_5AB7E0`: HudNotificationBar only (see B).
- These helpers require a live Flash/UI wrapper object and do not by themselves solve instance acquisition, thread marshaling, or lifetime/fade.

## 3. Verification of prior KB leads (IDA oracle)

Legend: **VERIFIED** = address/claim confirmed statically in IDA (evidence cited); **PARTIAL** = core matches but detail differs or not fully traced; **REJECTED** = claim contradicted; **NOT FOUND** = searched with stated METHOD and absent; **NOT CHECKED** = outside time-box, no verdict claimed.

| Lead (from KB) | Verdict | IDA evidence |
|---|---|---|
| UI event pump `0x45C130` | **VERIFIED (thunk only)** | IDB function `sub_45C130`, size `0xb`; bytes `8B 0D C4 EA AB 02 E9 85 99 FF FF` = `mov ecx, dword_2ABEAC4; jmp loc_455AC0`. Pump body `0x455AC0` not audited. **[BYTE]** |
| Listener `0x796370` | **VERIFIED** | `sub_796370(a1)` (size 0x54): `sub_826410(&unk_2AC36B0)` lock, virtual `(**a1)(a1)`, `sub_792BB0`, unlock `sub_826580`, store `**v2=v1`, then `sub_8263C0`/`sub_826310`. **[DIS]** |
| Multicast `0x796470` | **VERIFIED (exists/loop)** | `sub_796470(this, a2, a3)` size `0x359`; virtual call `(*(*a2+20))(a2)` then iterates with lock `sub_826410(&unk_2AC36B0)` when `a3`; full body not line-audited. **[DIS]** |
| `dword_2ABEAC4` via `0x450EA0` | **VERIFIED** | `sub_450EA0`: allocates/constructs 0x48-byte object via `sub_A085B0`/`sub_4061F0`, stores `dword_2ABEAC4=v1`; also allocates `dword_2AC1F64` (0x20 bytes) and calls `sub_44EBD0`/`sub_65C260`. **[DIS]** |
| Enqueue `0x4545A0` / `0x649FE0` | **VERIFIED** | `sub_649FE0(this,a2)` (size 0x17) is `return sub_4545A0(this,a2)`. `sub_4545A0`: lock `sub_D587F0(this+8)`, `sub_4526A0(dword_2ABEAC0)`, `sub_434DF0(a2,a3)`, grow vector via `sub_A09AB0`, append 4-byte entry, unlock `sub_AC6580`. (Decompile shows `a3` used before append; argument flow not fully traced.) **[DIS]** |
| `HUDModuleComponent` ctor `0x1505D90` | **VERIFIED** | Sets `[this]=off_26CF9C8`, `[this+0x34]=64` (`*(this+13)=64`), byte `+0x38=0`, `+0x44=off_26CF8C0`, `+0x48=0`, `+0x4C=0`, `+0x50=2`, word `+0x54=0x100`; calls `sub_7FC660`, `sub_A062A0(0)`. **[DIS]** |
| `HUDModuleComponent` init `0x14F16D0` | **VERIFIED + new finding** | Raw disasm: `call sub_7F7760`; if byte `[esi+0x38]`: `ecx=dword_4DE3788; push [esi+0x34]; push esi; call sub_133FC60`, else same with `sub_1343390`; sets `[esi+0x48]=esi`, `[esi+0x4C]=sub_14E6750`; tests 64-bit feature mask `*(QWORD*)(dword_4DEEDDC+88) & (1<<slot)` and sets byte `+0x54`. **Global manager pointer is `dword_4DE3788`.** **[BYTE]/[DIS]** |
| 64-slot table `sub_133FC60` / `sub_1343390` | **VERIFIED** | `sub_1343390(manager, widget, slot)`: if `slot<64` then `*(manager+slot)=widget`; calls `sub_133FD00(slot)`; writes `*(manager+211)=28`. `sub_133FC60(manager, widget, slot)`: if `slot<64`, if `*(manager+slot)` non-null → `sub_133FBF0(widget)`, else append to per-slot vector at `manager + 2*slot + 64`; grow `sub_A09AB0`. Bound 64 hard-coded. **[DIS]** |
| Ticks `0x17F7F00` / `0xFAA350` | **VERIFIED (as HUD widget ticks, not base HUDModuleComponent ticks)** | `sub_17F7F00` (size 0x1DD) clamps `+0x74/+0x78` to [0.1,0.9], calls base `sub_14E6740`, resolves Flash handle `sub_7FC6E0(&off_26F7B90, this+136)`, positions via `sub_7F22C0(x*1280,y*720)` etc. `sub_FAA350` (size 0xA3) calls `sub_14E6740`; in state 2/3 with byte `+0x80` and 64-bit deadline (`+0x78/+0x7C` vs `+0x70/+0x74`, fallback `+0x84`) constructs event via `sub_FA3770`, sets `byte[event+0x10]=0`, `dword[event+8]=2`, dispatches `sub_649FE0(event, sub_6E5470())`. **[DIS]** |
| MenuManager slots 2/14/23 | **NOT CHECKED** | Not examined in this time-box. METHOD: only `MenuManager` descriptor verified (ci `0x028A8048`, name `0x0268A748`, id `0x99712CA9`, base `0xEED18A51`, size `0xC50`, factory `0x01040A30`; factory raw bytes at `0x01040A30` are a prologue thunk `jmp loc_103FDA0`, IDA lookup says "Not a function"). NAMES: MenuManager slot-role semantics 2/14/23 are **UNVERIFIED**. **[BYTE]/[DIS]** |
| `FireData` id `0xAF43CA83`, ci `0x027BE960` | **VERIFIED (descriptor only)** | `ci=0x027BE960`: `name_ptr=0x01E72934` (`"FireData"`), `+0x10=0xBB96607D` (base), `+0x14=0xAF43CA83` (own id), `+0x18=0x68` (size), `+0x30=0x00801720` (factory). Factory not analyzed; **SWF/UEF decode/load path remains UNPROVEN**. **[BYTE]** |
| 0x1C-byte menu requests `0xFF7100`/`0xFA2180` | **VERIFIED** | `sub_FF7100(this)`: `sub_5F0190`, vtable `off_268A294`, `[this+8]=-557781975` (`0xDEC0EC29`), `[this+0xC]=-1`, `[this+0x10]=0`, `sub_A062A0(0)` (arg vector at +0x14). `sub_FA2180`: lock `sub_D587F0(unk_2AC1FCC)`, `sub_418A80(28,4)`, calls `sub_FF7100`, grows/appends to `dword_2AC1FBC` (count `word_2AC1FC2`), unlock `sub_AC6580`. **[DIS]** |
| `localization.lang` | **VERIFIED** | `sub_48B6A0`: calls `sub_488470("localization.lang", &Buffer, &v5, &v6, &v4)`; on fail sets defaults `dword_2750D1C=2`, `2750D24=2`, `2750D20=1`, `2750D28=1` and calls `sub_A0E420/410/430(1)`. `sub_481A00` returns `"localization_%u_dlc.lang"`. **[DIS]** |
| S-M13: UI request emitters `sub_FA5B40` / alloc `sub_FA2180` | **VERIFIED** | `sub_FA5B40`: `v0=sub_FA2180(); v0[2]=880220762 (0x34771A5A); sub_649FE0(v0, sub_6E5470())`. `sub_FAC4F0`: `v3=sub_FA2180(); v3[2]=-466318343; v3[3]=2; v3[4]=-1035743008`; builds wstring arg from `a0_23` or `a1_21` and appends into request vector at +0x14 (decompile tail truncated; consistent with claim). **[DIS]** |
| S-M13: `HUDModuleComponent` widget/slot 64-table `sub_133FC60`/`sub_1343390` | **VERIFIED** | See rows above; additionally `sub_14F16D0` passes manager `dword_4DE3788` to both. **[BYTE]/[DIS]** |
| S-M13: FireData is UI/Flash resource class; SP HUD elements not among verified fire-components | **PARTIAL / UNPROVEN** | FireData descriptor/class id verified; transform/load path not traced. SP HUD class descriptors with names such as `HudPresentFeedback`, `HudMessageComponent`, `CriticalMessageComponent`, `HudNotificationBarFireComponent`, `HudMessagesWidgetFireComponent` are present and have HUDModuleComponent base id `0x5028334A`; this proves classes/factories exist, **not** FireData/SWF resource loading. **[BYTE]/[DIS]** |
| S-M13: `HudPresentFeedback` ci `0x028916B8`, vt `0x02683AC0`, size `0x88`, factory `0x00FC1300` | **VERIFIED** | Descriptor at `ci=0x028916B8`: name `0x02681034` `"HudPresentFeedback"`, base `0x5028334A`, own id `0x7FA23E4A`, size `0x88`, factory `0x00FC1300`. Factory `0x00FC1300` not marked function in IDB; raw bytes `55 8B EC 56 8B 75 08 8B CE E8 82 4A 54 00 C7 06 C0 3A 68 02 ...` = prologue, `call sub_1505D90`, `mov [esi], off_2683AC0`, `mov [esi+0x58], off_2683E7C`. **[BYTE]/[DIS]** |
| S-M13 M13-044: runtime safety/thread-safety of UI overrides UNVERIFIED | **STILL UNVERIFIED** | Static only. Locks exist for listener/multicast (`unk_2AC36B0`), request queue (`unk_2AC1FCC`), event queue (`this+8`); **HudMessageComponent queue (+0x64) has no lock** in `sub_12AD960`/`sub_12AD750`, so main/UI-thread-only is mandatory but **[RUNTIME-UNVERIFIED]**. **[DIS]** |
| S-M13 M13-050 / GAP: FireData SWF decode linkage, message payload layouts, UI input hand-off | **UNPROVEN** | Not traced in this time-box. Only HudMessageEvent-like layout was inferred from ctor + handler reads (static). **[LEAD]** |

### New static facts discovered (not in prior lead list)

- HUD slot manager global `dword_4DE3788`; slot table at `[dword_4DE3788]+0..63` dwords; getter `sub_1311470(manager, slot)` returns `*(manager+slot)` if `slot<64` else 0 (`__thiscall`; called as `sub_1311470(dword_4DE3788, slot)` in 73 known callers). The same object also has per-slot vector data accessed by `sub_133FC60` at `manager + 2*slot + 64`. **[DIS]**
- `HudMessageComponent` slot 29; `HudNotificationBarFireComponent` slot 50; `HudMessagesWidgetFireComponent` slot 55; `CriticalMessageComponent` slot 24 (in addition to previously known slot 18 widgets). **[BYTE]/[DIS]**
- `dword_4DE3788` is `0` in the IDB static image (runtime-initialized pointer; `sub_F96620` frees it, many getters at `0xF740B0`–`0xF74310` check it non-null). **[BYTE]/[DIS]**

## 4. Ranked candidate seams

### Candidate 1 (preferred): `HudMessageComponent` native message queue (slot 29)

| Item | Static finding | Label |
|---|---|---|
| Instance/class | `HudMessageComponent`: ci `0x02909D50`, id `0xA4B32F01`, base `0x5028334A`, size `0x90`, factory `0x012B1870` → ctor `0x012AF6A0`, vtable `off_26A95E8`, slot `+0x34=0x1D` (29). Expected instance = `sub_1311470(dword_4DE3788, 29)` (i.e. `*(void**)(mgr + 0x74)`), non-null only if HUD manager exists/initialized. **[RUNTIME-UNVERIFIED]** | [BYTE]/[DIS] |
| Enqueue entry point | `sub_12AD960(HudMessageComponent* this, void* event)` (`__thiscall`, retn 4). Stack `event` is 0x1C bytes like `HudMessageEvent`: `+0x08 wchar_t* raw_text`, `+0x0C float duration_secs`, `+0x10 {int loc_id; byte flag}` (`loc_id=-1` selects raw text), `+0x18 byte interrupt_flag`. Handler only reads `+8/+0xC/+0x10/+0x18`; base bytes `+0..+7` are not read by `sub_12AD960` (but see risks). | [DIS] (fields) / [LEAD] (safe to pass zero base) |
| Text format | Raw wide string (`wchar_t*`) when `loc_id == -1`; otherwise `loc_id >= 0` resolved via `sub_6CB050` (localization manager). Handler copies text via `sub_406A40` before returning. | [DIS] |
| Queue/update | `sub_12A9920` appends 12-byte entry to vector `this+0x64` (count u16 `+0x6A`). `sub_12AD750` (vtable slot 29, `+0x74`) pops flagged entries, sets timer `+0x70` (`sub_408D70`), calls named-method dispatcher `sub_59E9C0(this, L"setText", text)`, then `sub_7FA4A0(this)`. `sub_12AD870` (slot 18) runs timer/cleanup logic. | [DIS] |
| Lifetime/fade | Engine queue/timer fields `+0x64..+0x8C`; entry duration seconds; removal when entry `byte+8` set or timer expires (exact Flash/timer event that sets `byte+8` not traced). Interrupt flag `event+0x18=1` shortens/clears current/new. | [DIS] partial |
| Calling thread | Must be **game main/UI thread** (queue has no lock; Flash/UI dispatch helpers require live UI wrapper). Static evidence: widget tick path is UI tree (`sub_15D1AF0` invokes children slot 18); runtime thread rules **[RUNTIME-UNVERIFIED]**. Do not call from our 1 Hz worker thread. | [DIS]/[RUNTIME-UNVERIFIED] |
| Minimum pre-call checks | `dword_4DE3788 != 0`; `inst = sub_1311470(mgr, 29)` non-null; `*(void**)inst` looks like `off_26A95E8` (or RTTI check); Flash wrapper field `*(void**)(inst+0x1C) != 0` (required by `sub_59E9C0` `*(this+7)` check); optional feature bit `(*(QWORD*)(dword_4DEEDDC+88) & (1<<29))` (registration in `sub_1343390` happens before gating, so +0x54 bit is informational, not a precondition for queue call). | [DIS]; value readiness [RUNTIME-UNVERIFIED] |
| Biggest unknowns/risks | (a) Does the game ever call vtable slot 29 (`sub_12AD750`)? If no, enqueue alone may not display; a direct call to `sub_12AD750` might be needed (but it touches Flash wrapper/timer and must be on UI thread). (b) Who invokes `+0x60` callback pair? If it is normally invoked via UI event delivery, calling `sub_12AD960` directly bypasses whatever base-class state that path prepares. (c) Passing a stack-crafted event: handler never calls virtual methods on event, but base event fields `+0..+7` are uninitialized; safer to construct via `HudMessageEvent` ctor `0x00FE4B00` (raw ctor expects `this` buffer 0x1C and calls `sub_5F0190`, which may require event-system context) or zero the 0x1C buffer. (d) Wrong slot/instance crash; localization branch if `+0x10` left 0; heap ownership if text pointer path misused. (e) `setText` dispatcher internals and Flash readiness unknown. | [DIS]/[LEAD] |
| Smallest live-probe experiment (for later P5c card; **not run now**) | On game main/UI thread only (e.g., hook a verified per-frame game callback from the current P5 overlay Present hook or a verified game tick, post-init/menu loaded): (1) validate `mgr=dword_4DE3788` non-null and `inst=sub_1311470(mgr,29)` non-null, `inst` vtable == `off_26A95E8`, `*(inst+0x1C)` non-null; abort safely if any fails. (2) Build 0x1C-byte zeroed event on stack: `wchar_t text[]=L"WANTED: Tier 1 heat 19"`; `event+8=&text[0]`; `event+0xC=4.0f`; `event+0x10=-1`; `event+0x18=0`. (3) Call `sub_12AD960(inst,&event)` once. (4) Watch for native HUD text for up to e.g. 2 s while calling nothing else; if absent, optionally call `sub_12AD750(inst)` once on the same UI thread (only after static verification of slot 29 trigger/FLASH prerequisites in deeper card). (5) PASS evidence: exact string visible in vanilla in-game HUD with **no overlay module drawing it** (screenshot/OCR or visual), then disappears within configured duration (e.g. ≤6 s); no exception/crash; log instance pointer/vtable/checks. (6) FAIL/rollback: crash/hang → reload save, stop; no retries inside a frozen card. **Do not claim thread safety or success from static work.** | [LEAD] |

### Candidate 2 (fallback): `CriticalMessageComponent` critical-message queue (slot 24)

| Item | Static finding | Label |
|---|---|---|
| Instance/class | ci `0x02A5E718`, name `0x0270E274`, base `0x5028334A`, own id `0x062D8635`, size `0x100`, factory `0x019E20F0` → ctor `sub_19DE280`, vtable `off_2710788`, slot `+0x34=0x18` (24). Instance via same manager getter `sub_1311470(dword_4DE3788, 24)` (**unverified live**). | [BYTE]/[DIS] |
| Entry points | `sub_19F3DD0` (queued show with `LocalizedStringId`-like `a3`, int priority, float duration; called from callbacks `sub_19F3FF0`/`sub_19F4040`/`sub_19F4080` and tick `sub_19F6F20`), `sub_19F3D10` (resolve loc id → `sub_FB3820(L"setMessage", wstr)`), tick `sub_19F82C0` (slot 18). Init `sub_19F6E30` registers listener `sub_796370(this+28)` and installs callback pairs. | [DIS] |
| Text format | Primarily localized string ID (`LocalizedStringId`-like from `sub_6C7EE0`: id `-1` default; `sub_19F3D10` passes `-1` as empty/clear). Whether raw wide text can be injected not established; likely use loc IDs. | [DIS]/[LEAD] |
| Lifetime/fade | State machine with timers +0xCC/+0xD0, +0x104/+0x108, +0xE0; duration float passed to `sub_19F3DD0`; priority checks. More complex than Candidate 1. | [DIS] |
| Risks/unknowns | `sub_19F3DD0` uses unusual `__userpurge` calling pattern (ECX + stack incl. flags-like arg in decompile); needs exact calling-convention reconstruction before any call. Event/UI listener path not traced; 0x100-byte object state; main/UI thread required. | [DIS] |
| Live probe | Same manager check for slot 24; first static task is to reconstruct `sub_19F3DD0` call signature and verify it can accept a localization id already present in loaded `localization.lang` tables (or craft one); then call on UI thread and check native HUD text. Higher risk/cost than Candidate 1. | [LEAD] |

### Candidate 3 (lowest-level / info-panel fallback): direct Flash named-method call on an existing HUD widget

| Item | Static finding | Label |
|---|---|---|
| Entry points | `sub_59E9C0(this, method_name_wstr, wstr_arg)` (used by `sub_12AD750` with `L"setText"`; 46 callers across UI), `sub_5AB7E0(method_name, byte)` (`setInteraction`/`setExpanded`), `sub_72D710(method_name, movie_ptr, wstr)` (used with `setMessage`), `sub_FB3820(method_name, wstr)`. They build a 3-argument dispatch object and call `sub_801560` (or equivalent); internals not traced. | [DIS] |
| How it would be used | Acquire `HudMessageComponent` instance (`sub_1311470(mgr,29)`), check `*(this+7)==*(inst+0x1C)!=0`, call `sub_59E9C0(inst, L"setText", L"...")` on UI thread. For a multi-line panel, this only overwrites the single text field of an existing HUD widget; it does **not** create a panel. | [LEAD] |
| Lifetime/fade | None provided by us unless we manage timers; engine queue tick may overwrite/clear when messages queued. | [LEAD] |
| Risks | Bypasses queue/timer ownership; Flash field may not be the visible message field; UAF/crash if widget/Flash state not initialized; UI thread requirement. Only worth testing if Candidate 1's `sub_12AD960`+slot29 path is blocked. | [LEAD] |

## 5. Recommendation

- **Freeze the deep-dive card around Candidate 1 (`HudMessageComponent`).** Exact static targets for the next card:
  1. `0x02909D50` (`HudMessageComponent` descriptor), `0x012AF6A0` (ctor) / `0x012B1870` (factory thunk), `0x12AD960` (event handler), `0x12A9920` (queue append), `0x12AD750` (queue/timer/`setText` update), `0x12AD870` (tick), `0x026A95E8` (vtable), `0x026A9108` (secondary vtable).
  2. `0x0289DD68` (`HudMessageEvent` descriptor), `0x00FE4B00` (event ctor), `0x0289DDC8` / `0x00FD5060` (`HudMessageEventSeed`), plus find the real emitter of `HudMessageEvent` / how `sub_12AD960` is reached through `+0x5C/+0x60`.
  3. `dword_4DE3788` (HUD manager pointer, BSS/global), `sub_1311470` (slot getter), `0x14F16D0` / `0x1343390` (registration), `dword_4DEEDDC+88` (feature mask), `0x12AD750` vtable slot 29 invocation question.
  4. Static must-answer questions before any live call: (a) what calls vtable slot 29 (`+0x74`)? (b) who reads the `+0x5C/+0x60` pair and when? (c) does `sub_12AD960` require base-event initialization (`sub_5F0190`) or is zeroing `+0..+7` safe? We observed `sub_12AD960` reads only `+8..+0x18`, but this is static inference. (d) confirm `*(inst+0x1C)` is the Flash wrapper object and how `sub_59E9C0` dispatches `setText` (UI thread only).
- **Frozen `P5c-native-hud` live-probe shape (separate card; not run here):** test build must not load/draw the ImGui overlay for the test notice; run on main/UI thread using a verified per-frame hook; pre-check manager/slot/pointer/vtable/Flash wrapper and abort cleanly on mismatch; show text `"WANTED: Tier 1 heat 19"` with duration ~4 s via `sub_12AD960(inst, &event)` (then optional `sub_12AD750(inst)` only if static work justifies or enqueue-only shows nothing); capture in-game HUD screenshot/visual showing text with no overlay code, then disappearance; log no crash; record FAIL honestly on crash/hang/no-show. **All runtime behavior remains UNVERIFIED until that card runs.**
- **Fallback if no simple native text seam works:** first `CriticalMessageComponent` (`0x02A5E718`, `0x019E20F0`, `0x19DE280`, `0x19F3D10`, `0x19F3DD0`, `0x19F82C0`, `sub_796370` listener) using loc IDs. If that also fails, the engine's general UI request/event queue is statically real (`sub_FA2180` allocates 0x1C-byte request via `sub_FF7100`; `sub_FA5B40`/`sub_FAC4F0` show emitter pattern; `sub_649FE0(req, sub_6E5470())` appends into the UI request queue via `sub_4545A0`; event listener/multicast `sub_796370`/`sub_796470` and pump thunk `0x45C130` exist), but creating a **custom multi-line info panel** still needs a real host menu/Flash class and a proven `FireData` SWF/UEF resource load path (`FireData` ci `0x027BE960`, id `0xAF43CA83`, factory `0x00801720`; **decode/load path UNPROVEN**). No simple "show arbitrary multi-line info panel" native function was found in this pass.

## 6. Honest limitations / explicitly UNVERIFIED

- Static only: **no game launch, no live call, no screenshot, no crash test**. Any statement like “this displays text” means the static code path calls `setText`/`setMessage` or queues entries; it is **not** evidence the text appears live or survives real HUD state.
- IDA analysis gaps: many factory/ctor thunks are not defined functions in this IDB; conclusions about them use raw bytes/prologues and manual disassembly (`0xFC1300`, `0x12B1870`, `0x1985290`, `0xFFA920`, `0x19E20F0`, `0x1040A30`, `0x14F14C0`, `0x18A8320`, `0x18DC560`, `0x16C4E20`, `0x1633060`).
- Not checked: `MenuManager` slots 2/14/23; full body of `sub_796470`, `sub_455AC0` pump, `sub_649FE0`/`sub_4545A0` argument semantics beyond cited decompile; FireData resource decode/load; full `sub_59E9C0`/`sub_801560` dispatcher chain; localization key tables; `HudItemDescriptionMessagePromptEvent`, `HudTitleComponent`, subtitle managers, `DebugTextClip`/`*DebugText` operators beyond existence/descriptor/ctor checks.
- Negative search statements are method-limited: `toast`/`banner` 0 matches = `find_regex` over the IDB string cache with those patterns (110,332 strings), not proof of absence in code or in `.forge` localization assets.
- **Nothing in this report should be treated as a proven live seam until a separately frozen P5c card produces native-HUD evidence with the overlay absent.**

---

## Phase 1 deep-dive (invocation path & contract)

- Task `HUD-RE-PHASE1` (static only; no game launch/install/input; no source/build edits; writes only in `work\phase4\hud-re\`). Reused read-only IDA session **`database=4b832462`** on `D:\AC4-RE\ida\AC4BFSP.exe.i64`; no save/modify/patch/define_func.
- Phase 1 workload: ~35 additional functions decompiled/disassembled; xref scans of `sub_796370` (**529** call sites, all byte-scanned for `+0x58` listener-pointer setup), `sub_796470` (6 callers), `sub_12AD750`, `sub_12AD960`, `0x00FE4B00` / `0x012B1870`, and `sub_1311470` caller slot-immediate filtering (73 callers). One broad `search_text` regex over the whole text segment timed out; it is not relied on — all citations below come from targeted xref/byte/decompile results.
- Evidence labels: **[BYTE]** raw bytes, **[DIS]** disassembly/decompile, **[LEAD]** hypothesis/unproven, **[RUNTIME-UNVERIFIED]** needs live probe.

### P1.0 Outcome summary (answers to Phase 0 open questions)

1. **Emitter / slot 29 trigger:** **NOT FOUND / UNPROVEN.** No direct code xref to `HudMessageEvent` raw factory/ctor `0x00FE4B00`; class id `0xF89B9074` occurs only in data/metadata (168 byte matches, 0 in code); no static caller of `sub_12AD750` beyond its vtable data ref; no `sub_1311470` caller uses slot 29. No existing in-game precedent using `HudMessageComponent` was found.
2. **Callback pair invocation mechanism:** **CONFIRMED static** for how `sub_12AD960` is *meant* to be called (embedded listener at component `+0x58` -> `sub_17DBEC0` trampoline -> `sub_12AD960`; key `0x1F1C0A0B`; global locked event queue `dword_2ABEAC4` + pump `0x45C130`/`0x455AC0`). **But registration of this embedded listener (`sub_796370(comp+0x58)`) is absent from all located code (0 calls in class range; none of 529 registration call sites targets a HudMessageComponent object).** Enqueuing a `HudMessageEvent` therefore cannot be assumed to reach `sub_12AD960`.
3. **Raw-text path:** **CONFIRMED static.** With `event+0x10 == -1` and `event+0x08 = wchar_t*`, `sub_12AD960` copies the raw UTF-16LE string and bypasses localization (`sub_6CB050` is only called when `*(int*)(event+0x10) >= 0`). Custom notice text is therefore not blocked by localization-id-only design.
4. **Fallback layers:** `CriticalMessageComponent` is not simpler (its show handlers are also not registered by located init code; only a no-op listener at `+0x70` is registered); `MenuManager` slots 2/14/23 remain **NOT CHECKED**; `0xFF7100`/`0xFA2180` requests are **events posted through the same `sub_649FE0` queue**, not a text display API.
5. **Safe invocation:** global event enqueue `sub_649FE0` is lock-protected, but component handler/update/Flash calls are unlocked and must run on the game/UI thread. Because listener registration and slot-29 update are unproven, the smallest live probe is a **direct UI-thread call** to `sub_12AD960(inst,&stack_event)` followed by self-driven `sub_12AD750(inst)` on the component instance obtained from HUD manager slot 29, with strict readiness checks and no overlay drawing.

### P1.1 Event/listener pipeline — what is confirmed static

#### A. `HudMessageEvent` and descriptor chain
- Descriptor `ci=0x0289DD68`, `name_ptr=0x02686138` `"HudMessageEvent"`, base id `0x1F1C0A0B`, own id `0xF89B9074`, size `0x1C`, factory `0x00FE4B00` (**confirmed** [BYTE]).
- Object vtable `off_2689E74`; event virtual slot `+0x14` (decimal 20) = `sub_FC8CD0`, bytes `return off_2897EBC` (`off_2897EBC` = event type descriptor data). Data at `0x2897EBC` holds the `HudMessageEvent` descriptor pointer `0x0289DD68` and chain data used by `sub_796470`; the listener-side key `0x1F1C0A0B` equals the event's **base id** (`0x0289DD7C`). **[BYTE]/[DIS]**
- Event virtual `+0x20` = `sub_FEADF0`: the only located code that allocates a `HudMessageEvent` (see P1.2), by `sub_A085B0(0x1C,4,dword_4DD5EE0)` + `sub_4061F0(0x1C,4,...)`, running the same init sequence as raw `0x00FE4B00`, then copying fields via `sub_FE5A10(this=src_event)`. Its vtable slot is the clone/copy virtual; it has no direct code callers. **[DIS]**
- `sub_FE4B40` (event vtable[0], deleting dtor) frees `*(event+8)` (the wide string) via allocator callback `dword_2AC40F0` and calls base dtor `sub_5F01B0`. **[DIS]**

#### B. Listener interface embedded in `HudMessageComponent+0x58`
- Ctor `0x012AF6A0` sets `[esi+0x58] = off_26A9108` (embedded listener vtable), `[esi+0x5C] = esi`, `[esi+0x60] = sub_12AD960`. **[BYTE]/[DIS]**
- `off_26A9108[0] = 0x1280D90`: bytes `mov eax,1F1C0A0Bh; retn` -> listener key **`0x1F1C0A0B`** (matches `HudMessageEvent` base id). **[BYTE]**
- `off_26A9108[1] = sub_17DBEC0`: raw bytes `55 8B EC 8B C1 8B 48 04 8B 50 08 5D FF E2` = `mov eax,ecx; mov ecx,[eax+4]; mov edx,[eax+8]; pop ebp; jmp edx`. With `ECX = component+0x58`, this loads **ECX = [component+0x5C] = component** and **EDX = [component+0x60] = sub_12AD960**, then tail-jumps; stack arg (event pointer) is preserved. **This is the exact invocation ABI of `sub_12AD960(component, event)`.** **[BYTE]/[DIS]**
- `sub_796470(listenerMap, event, lockflag)` obtains the event type id via event virtual `+0x14` (`sub_FC8CD0`), binary-searches the map's sorted listener list, and for each listener calls `(*(listener_vtable+4))(listener, event)` = `sub_17DBEC0` -> `sub_12AD960`. It also collects listeners from secondary descriptor chains. Lock is `unk_2AC36B0` when `lockflag != 0`. **[DIS]**
- Listener registration `sub_796370`: **actual ABI** is `ECX = listener-map/owner`, stack arg = pointer to embedded listener (`mov edi,ecx`; `mov esi,[ebp+arg_0]`; `retn 4`). It locks `unk_2AC36B0` (`sub_826410`), gets key via `(**listener)(listener)` (listener vtable[0]), map lookup/insert via `sub_792BB0(mapThis=edi, &key)`, stores listener pointer `**v2 = listener`, unlocks. **[BYTE]/[DIS]**

#### C. Global event queue and pump
- `sub_649FE0(event, ctx)` raw disasm: `mov eax,[ebp+arg_0]; push eax; push ecx; mov ecx,dword_2ABEAC4; call sub_4545A0; ... retn 4`. **ECX = global queue object `dword_2ABEAC4`; stack args = event pointer and context `ctx`.** **[BYTE]/[DIS]**
- `sub_4545A0(queue, event, ctx)` locks `queue+8` (`sub_D587F0`), allocates an entry via `sub_4526A0(dword_2ABEAC0)`, fills `entry+4 = event`, `entry+8 = shared context` from `sub_A0BDE0(byte_4DD5FA0, 0, ctx)` (`sub_434DF0`), appends entry to the queue vector, unlocks (`sub_AC6580`). **[DIS]**
- Existing post precedent: `sub_FAA350` (HudPresentFeedback tick) builds its event with `sub_FA3770`, writes fields, calls `sub_6E5470()`, `push eax; mov ecx,esi; call sub_649FE0`; `sub_FA5B40` posts a UI request via `sub_FA2180()` -> `v0[2]=0x34771A5A` -> `sub_6E5470()` -> `sub_649FE0(v0, ctx)`. `sub_6E5470()` lazily allocates a 0x20-byte global object at `dword_2AC2694` (`sub_A085B0`/`sub_4061F0` + `sub_6687F0`) and returns it. **[DIS]**
- Pump thunk `0x45C130`: bytes `8B 0D C4 EA AB 02 E9 85 99 FF FF` = `mov ecx,dword_2ABEAC4; jmp loc_455AC0`. The body at `loc_455AC0` (IDA associates it with symbol `sub_45C130` due to the thunk) processes queue entries: at `0x455d40` tests entry flag; normal path at `0x455d5f`–`0x455d71` derives the listener map and calls `sub_796470(map, event, 0)`; alternate path calls `sub_454710(event, ctx)` (which dispatches internally via `sub_796470`). After dispatch, `0x455d76`–`0x455dad` calls `event->vtable[0](event, 0)` (deleting dtor) then frees the event via allocator callback `dword_2AC40F0`. **The queue takes ownership of the event and deletes it after dispatch; never post a stack event.** **[BYTE]/[DIS]**

#### D. Critical negative: `HudMessageComponent` static wiring is not present in located code
- **No `HudMessageEvent` emitter found.** `xrefs_to(0x00FE4B00)` = 0; class id `0xF89B9074` byte pattern appears **168** times, all in data/metadata (0 in code `< 0x1E00000`); listener key bytes `0B 0A 1C 1F` appear in code only at getter `0x1280D91`. METHOD: xrefs + byte search; COVERED: event metadata, vtable, raw ctor, class-id/key immediates; NAMES: native `HudMessageEvent` emitter / script-or-reflection-driven emitter not located.
- **Listener registration for `component+0x58` not found.** `search_text "sub_796370"` over `0x1280000–0x12B0000` = **0 hits**; all 529 `sub_796370` call sites were byte-scanned for `+0x58` listener-object setup (20 candidates inspected: unrelated ctors/components such as `sub_16AB9F0`, `sub_19F3A20`, `sub_12B4520`, `sub_102E210`, etc.; none is `HudMessageComponent`). The class's located methods (ctor `0x12AF6A0`, tick `0x12AD870`, init helpers `0x1280980`/`0x12809E0`, update `0x12AD750`, dtor `0x12AD720`) contain no `sub_796370` call. **[DIS]/[BYTE]**
  - Consequence: a posted `HudMessageEvent` should be destroyed by the pump without invoking `sub_12AD960` unless some unlocated/generic/reflection registration exists. Status: **UNPROVEN / likely unregistered**; do not base a card on the event-queue route without resolving this.
- **Slot 29 update trigger not found.** `xrefs_to(0x12AD750)` = 1 data ref (`0x26A965C`, inside vtable `off_26A95E8`); no direct callers. Direct `call [reg+74h]` byte patterns (`FF 50/51/52/53/55/56/57 74`, `FF 90..97 74 00 00 00`) gave 8 hits in `sub_FAEC50`, `sub_183A240`, `sub_122DF00`, `sub_14B7630` (2), `sub_1842190`, `sub_BA86E0`, plus one unresolved `0x1764A83`; none is tied to HUD/HudMessageComponent by available evidence. All 73 callers of `sub_1311470` use other slots (0,4,10,12,13,15,18,19,21,22,38,42,46,48,...; **no 29, no 24**). **[BYTE]/[DIS]**
  - Consequence: even if a message is queued, whether/when `sub_12AD750` runs is **UNPROVEN**. A live probe must drive `sub_12AD750(inst)` itself (proposal only) or treat the class as unusable if that direct call is not safe/effective.
- **No in-game precedent using `HudMessageComponent` was found.** Existing post precedents (`sub_FAA350`, `sub_FA5B40`) prove the queue API pattern but build different event/request types. Phase 1 therefore keeps `HudMessageComponent` as candidate #1 only because its raw-text queue + `setText` code is fully located and smallest; confidence is lowered relative to Phase 0.

### P1.2 Exact `HudMessageEvent` 0x1C layout and call contract

#### Struct layout (size 0x1C)

| Offset | Type | Default / init | Read by `sub_12AD960`? | Meaning / evidence |
|---|---|---|---|---|
| `+0x00` | `void**` vtable ptr | `off_2689E74`; base ctor `sub_5F0190` sets base vtable first, then derived overwrites | No | Needed for queued events (`sub_650DF0`/base clone/dtor; pump dtor call). For a direct stack event this field is not read by `sub_12AD960`. |
| `+0x04` | pointer/refcounted context | set by base event ctor `sub_5F0190`→`sub_650DF0`; clone `sub_FE5A10` increments refcount `[+4]+4` | No | Base event context/shared state. Required if constructing a real queued event through base ctor; do not fabricate for queue. |
| `+0x08` | `wchar_t*` | ctor sets 0; dtor frees it; clone copies via `sub_406A40` | Yes (raw-text branch) | NUL-terminated UTF-16LE raw text pointer. If `+0x10 < 0` and non-null/non-empty, copied via `sub_406A40(&local_wstring, text_ptr)`; if null/empty (and locId<0), handler enters clear-all branch. |
| `+0x0C` | `float` | ctor `0.0f` | Yes | Duration in seconds. Handler writes it into local message entry at `+4`; `sub_12AD750` sets 64-bit timer `this+0x70` via `sub_408D70` when duration `> 0.0f` (`dword_1E3E854` = `0.0f`). |
| `+0x10` | `int32` | `sub_6C7EE0` writes `-1` | Yes | Localization id / wrapper first dword. `>= 0` -> `sub_6CB050(&event+0x10, &local_wstring)` resolves localized string (touches localization via `sub_6B1F00`/`sub_695470`). Set **`-1`** to force raw-text path. |
| `+0x14` | `dword` (first byte initialized 0 by `sub_6C7EE0` at `+4`; clone copies full dword) | `0` | No | Companion byte(s) of the localized-string wrapper at `+0x10`; semantics not traced (likely localized/resolved flag or padding). Zero it. |
| `+0x18` | `byte` | `0` | Yes | Interrupt/clear flag: `0` = normal append; `1` = if queue count >1 pop last entry (`sub_12ABD70(count-1)`), and if count >0 mark/deplete current first entry (`float+4=0`, `byte+8=1`). |
| `+0x19..+0x1B` | padding | 0 | No | zero. |

- `sub_12AD960` only accesses `+0x08`, `+0x0C`, `+0x10`, `+0x18` (verified against raw disasm `0x12AD960`–`0x12ADA73`); it never dereferences `+0x00`/`+0x04`. Direct stack event with those fields zeroed and `+0x10=-1` is therefore the minimal probe input (static inference marked **[LEAD]** for safety until live run).
- No null/invalid checks: `event == NULL` or `this == NULL` crashes immediately (`mov edi,[ebp+8]; lea ecx,[edi+10h]; cmp [ecx],ebx`); invalid pointers to text/localization objects can crash in `sub_406A40`/`sub_6CB050`. Empty raw text (null/empty string with locId<0) triggers the **clear-all** branch, not an error: handler frees queue entries, resets timer state, calls virtual `[vtable+0x70]` (`sub_12809E0`), then returns. Effective return type is void; decompiler's `int` is incidental EAX from freed-string allocator callback; callers ignore it.

#### Construction contract
- Raw event factory/ctor at `0x00FE4B00` (not marked function in IDB; raw bytes): `55 8B EC 56 8B 75 08 8B CE E8 82 B6 60 FF ...` — it expects **`this` pointer as stack argument (`[ebp+8]`)** (factory ABI), does `ECX = this; call sub_5F0190` (base event init), installs `off_2689E74`, sets `+8=0`, `+0xC=0`, `sub_6C7EE0(+0x10)` (`-1`, byte 0), `+0x18=0`, then `pop esi; pop ebp; retn` with no EAX assignment. EAX is therefore leftover from `sub_6C7EE0` (`EAX = event+0x10`), **not** the event base; caller must keep the pointer passed in. **[BYTE]/[DIS]**
- Engine heap allocation pattern (from clone `sub_FEADF0`): `p = sub_A085B0(0x1C, 4, dword_4DD5EE0)` (allocator block), `mem = sub_4061F0(0x1C, 4, p)` (construct/alloc 28 bytes), then initialize via ctor/factory or field writes. `dword_4DD5EE0` is the engine allocator context global; `dword_2AC40F4`/`dword_2AC40F0` are free callback/context used by pump/dtor. **[DIS]**
- For the **event-queue route**, event must be heap-allocated this way, fields filled before posting (`+8` raw text copied with engine string helper or `sub_406A40`; `+0xC` float; `+0x10=-1`; `+0x14=0`; `+0x18=0`), then `sub_649FE0(event, sub_6E5470())`. Queue/pump destroys and frees event after dispatch. For the **direct handler route**, a zeroed stack 0x1C struct is sufficient per handler reads; never pass that stack pointer to `sub_649FE0`.
- Text encoding: UTF-16LE `wchar_t*`, NUL-terminated. `sub_406A40` copies using the engine wide-string helper; `sub_5A6650` in `sub_59E9C0` uses `wcslen` on the text. No explicit max length found in the class/update path; Flash text field capacity/line length is unknown (**[RUNTIME-UNVERIFIED]**).

#### Update / display contract (`sub_12AD750` and tick `sub_12AD870`)
- Queue container at `this+0x64` (vector data `+0`, packed cap/flags `+4`, count u16 `+6`; count also read as word `this+0x6A`); entries are 12 bytes `{wchar_t* text, float duration, byte flag}`. Handler appends via `sub_12A9920` (copies text via `sub_406A40`); grow helper `sub_12A1060` uses element size 12. **[DIS]**
- `sub_12AD750` (vtable slot 29, `+0x74`, size 0x11C): pops entries from front while their `byte+8` flag is set (shifts queue, frees text via `sub_80AC30`/allocator callback, decrements count). If count>0, sets 64-bit deadline `this+0x70` from first entry duration (`sub_408D70`, only if `duration > 0.0f`), may initialize timer from `this+0x8C`, then calls `mov ecx,esi; push text; push L"setText"; call sub_59E9C0`; finally `sub_7FA4A0(this)`. **[DIS]**
- Tick `sub_12AD870` (vtable slot 18, `+0x48`): calls base tick `sub_14E6740`; when state `this+8 == 3` and queue count>0, pops front when `byte+8 != 0` or `fabs(dur) <= 0.0005f` or timer check `sub_408E00(this+0x70)` succeeds; resets/arms timer state and calls virtual `[vtable+0x70]` (`sub_12809E0`). In states 1/6 with pending item and `!*entry`, cleans via `sub_12ABD70(0)`. **[DIS]**
- `setText` dispatch `sub_59E9C0(this, L"setText", text_ptr)` (size 0x92, raw bytes start `55 8B EC 83 EC 2C 56 8B F1 83 7E 1C 00 74 7C ...`): **first check `[this+0x1C] != 0`; if zero it silently no-ops**. Otherwise builds 3 args (`[this+0x1C]`, method-name string `"setText"`, wide string converted via `sub_5A6650`->`sub_59E800(Src,wcslen(Src))`) and calls `sub_801560(this, L"Ca", 3, args)` (script/AS2 call bridge; `L"Ca"` string at `0x1E53120`). Exact Flash-side conversion/field binding of `"setText"` is not traced (**[LEAD]**); `+0x1C` is initialized to 0 by base ctor `sub_7FC660` and must be bound to a live wrapper/subobject before display can occur. **[BYTE]/[DIS]**
- `sub_7FA4A0(this)` releases/synchronizes Flash/UI state (checks `[+0x28]+187`, then calls virtual `+176` or constructs helper via `sub_166EEB0`); needs initialized UI object; not safe to call from a worker thread. **[DIS]**

### P1.3 Invocation plan for our ASI (proposal only; no code change)

**Threading**
- **Event-queue path (`sub_649FE0`)** uses lock at global queue `dword_2ABEAC4+8`; queue dispatch + listener callbacks run on the game/UI thread via pump thunk `0x45C130`→`loc_455AC0`. This makes cross-thread *posting* statically plausible (emitters call `sub_649FE0` from their own contexts), but actual caller-thread rules are **[RUNTIME-UNVERIFIED]**. It is currently **not usable end-to-end** for `HudMessageComponent` because listener registration is unproven.
- **Direct path (`sub_12AD960(inst,&ev)` + `sub_12AD750(inst)`)** touches the component's unlocked queue and Flash/script bridge: **must be marshalled to the game main/UI thread** (e.g., run from a verified per-frame game/Present hook or game task queue; never from our 1 Hz worker or 50 ms loop). Runtime thread safety is **[RUNTIME-UNVERIFIED]**.
- `sub_6E5470()` lazily allocates global `dword_2AC2694` (0x20 bytes); if used, call on UI thread to avoid first-init race.

**Acquiring the component**
- `mgr = dword_4DE3788` (global pointer; static IDB value 0, runtime-initialized); `inst = sub_1311470(mgr, 29)` (`__thiscall` ECX=mgr, stack arg=29; returns 0 if 29>=64 else `*(void**)(mgr+29*4)`), equivalent to `*(void**)((char*)mgr+0x74)`. **[BYTE]/[DIS]**
- Slot registration occurs inside `sub_14F16D0` (called from component init) via `sub_1343390(mgr, inst, slot)`, so slot 29 is non-null only if the engine instantiated `HudMessageComponent` during HUD setup. The global manager is freed by `sub_F96620`; many getters check it non-null. Registration timing relative to world/menu load and instance lifetime across level changes are **[RUNTIME-UNVERIFIED]**.
- No located code reads slot 29 via `sub_1311470`; obtaining it this way is a **[LEAD]** based on the uniform registry ABI.

**Pre-call readiness checks (all must pass before direct call)**
1. `dword_4DE3788 != 0`; `inst != 0`; `mgr` memory readable.
2. `*(void**)inst == off_26A95E8` (vtable sanity; bytes at `0x26A95E8`).
3. Optional: `*(void**)(inst+0x58) == off_26A9108` (embedded listener vtable; confirms expected layout).
4. `*(void**)(inst+0x1C) != 0` — **mandatory before `sub_12AD750`/setText**; if null, `sub_59E9C0` silently does nothing.
5. Log component state `*(DWORD*)(inst+8)` (expect 2 or 3 for normal display; if other, abort/log).
6. Log queue count `*(u16*)(inst+0x6A)` (must be 0 before test; must return to 0 after cleanup).
7. Ensure `event+0x10 = -1` so localization resolver `sub_6CB050` is bypassed; no localization readiness check needed for raw text.
8. Feature bit `*(QWORD*)(dword_4DEEDDC+88) & (1<<29)` (sets `inst+0x54` in `sub_14F16D0`): informational; registration in `sub_1343390` precedes the gate; not checked by `sub_12AD750` decompiled body.

**Minimal call sequence (probe proposal; UI thread only)**
1. Readiness checks + stable instance across 2 consecutive UI frames.
2. Build zeroed 0x1C `ev` on stack; `ev+0x08 = (wchar_t*)L"WANTED: Tier 1 heat 19"` (wide literal in module); `ev+0x0C = 4.0f`; `ev+0x10 = -1`; `ev+0x14 = 0`; `ev+0x18 = 0`.
3. Call `sub_12AD960(inst, &ev)` (`__thiscall`: ECX=inst, push &ev, call; retn 4). Handler copies text into queue; source string buffer remains caller-owned.
4. Call `sub_12AD750(inst)` (`__thiscall`: ECX=inst, no args) immediately, then once per UI frame while `*(u16*)(inst+0x6A) > 0` (bounded, e.g., max 600 frames / 8 s), logging queue count; this self-drives display/timer/cleanup because engine caller of slot 29 is unproven.
5. If `sub_12AD750` itself is found to be unsafe/ineffective live, stop and record FAIL; do not escalate to posting events unless a follow-up static card resolves listener registration.

**If later resolving the event-queue route:** check whether the listener map actually contains key `0x1F1C0A0B` (requires locating the listener-map owner used by pump dispatch and the correct `ECX` owner for `sub_796370`); only then allocate event via `sub_A085B0`/`sub_4061F0` + raw ctor `0x00FE4B00`, fill fields, and post `sub_649FE0(event, sub_6E5470())`. Do not call `sub_796370(comp+0x58)` speculatively now — its `ECX` owner/context and duplicate-registration behavior are untraced (**[LEAD]**).

### P1.4 Fallback layers (brief)

- **`CriticalMessageComponent` (slot 24):** more complex and also has a wiring gap. Init `sub_19F6E30` stores callback pairs at `+0x5C/+0x60=this/sub_19F3FF0`, `+0x68/+0x6C=this/sub_19F4040`, `+0x74/+0x78=this/nullsub_25`, `+0x80/+0x84=this/sub_19C5CB0`, `+0x8C/+0x90=this/sub_19F4080`; its single `sub_796370` call passes **`lea ebx,[esi+0x70]`** (listener at `+0x70`, key getter `0x19C60D0` returns `1706502678 = 0x65B72A16`; callback `nullsub_25` no-op). The four non-null callbacks' listener registration calls were not found in init. `sub_19F3FF0` consumes event fields `float +8`, `wchar_t* +0xC`, ints at `+0x10/+0x14` and calls `sub_19F3DD0`; display `sub_19F3D10` calls `sub_FB3820(L"setMessage", wstr)`. Raw-ish text pointer exists in the show-event callback, but contract/registration is equally unproven; **not simpler** — keep as secondary fallback only. **[BYTE]/[DIS]/[UNPROVEN]**
- **`MenuManager` slots 2/14/23:** **NOT CHECKED** (unchanged from Phase 0; no verdict).
- **`0xFF7100`/`0xFA2180` 0x1C requests:** verified these are event/request objects (vtable `off_268A294`, request id at `+8`, args vector at `+0x14`) posted through the **same `sub_649FE0(event, sub_6E5470())` global event queue**. Not a text display API; no handler that renders arbitrary raw notice text from these was located. No simpler raw-text path. **[DIS]**
- **`HudMessagesWidgetFireComponent` slot 55 / `DebugTextClip` / subtitles:** unchanged (`LEAD ONLY`), not re-examined.

### P1.5 Proposed smallest live probe for a future frozen `P5c-native-hud` card

#### Byte-verify table (expected bytes read from IDB; verify in target build before enabling)

| VA | Role | First bytes in IDB (16) | Check intent |
|---|---|---|---|
| `0x1311470` | HUD slot getter (`slot<64`) | `55 8B EC 8B 45 08 83 F8 40 7D 07 ...` | Verify getter, not a stub; uses `cmp eax,0x40` bound. |
| `0x12B1870` | `HudMessageComponent` factory thunk | `55 8B EC 8B 4D 08 5D E9 24 DE FF FF` | Thunk jumps to ctor `0x12AF6A0`. |
| `0x12AF6A0` | ctor | `53 56 8B F1 E8 E7 66 25 00 33 DB C7 06 E8 95 6A ...` | Contains `C7 06 E8 95 6A 02` = vtable `off_26A95E8`; stores `+0x34=0x1D`, `+0x5C=self`, `+0x60=sub_12AD960`. |
| `0x12AD960` | message handler/queue append | `55 8B EC 83 EC 0C 0F 57 C0 53 56 57 8B 7D 08 33` | Direct call target for probe. |
| `0x12AD750` | queue/timer/`setText` update (slot 29) | `55 8B EC 51 56 8B F1 66 83 7E 6A 00 57 76 6B 53` | Direct call target for self-driven update. |
| `0x59E9C0` | `setText`/named script-method bridge | `55 8B EC 83 EC 2C 56 8B F1 83 7E 1C 00 74 7C 8B` | Verify `[ecx+0x1C]` guard; no-op if wrapper null. |
| `0x649FE0` | global event post (`ECX=dword_2ABEAC4`) | `55 8B EC 8B 45 08 50 51 8B 0D C4 EA AB 02 E8 AD` | Event route only; not used in direct probe. |
| `0x4545A0` | locked queue append | `55 8B EC 51 53 56 8B F1 8D 5E 08 ...` | Event route only. |
| `0x00FE4B00` | `HudMessageEvent` raw factory/ctor | `55 8B EC 56 8B 75 08 8B CE E8 82 B6 60 FF ...` | Event route only; `this` is stack arg. |
| `0x45C130` | event pump thunk | `8B 0D C4 EA AB 02 E9 85 99 FF FF` | `mov ecx,dword_2ABEAC4; jmp loc_455AC0`. |
| `0x796370` | listener register (`ECX=mapOwner`, stack=listener) | `55 8B EC 56 57 8B F9 B9 B0 36 AC 02 E8 8F 00 ...` | Not called in direct probe; registration unresolved. |
| `0x17DBEC0` | listener trampoline | `55 8B EC 8B C1 8B 48 04 8B 50 08 5D FF E2` | `ECX=[listener+4]`, `EDX=[listener+8]`, `jmp edx`. |
| `0x14F16D0` | HUD widget slot registration | `56 8B F1 E8 88 60 30 FF 80 7E 38 00 74 12 8B 46` | Registers widget into `dword_4DE3788` slot table. |
| `0x6E5470` | lazy global context getter | `A1 94 26 AC 02 85 C0 75 4E A1 E0 5E DD 04 50 6A` | Event-route arg; not direct probe. |

- Also verify runtime globals/fields (values **[RUNTIME-UNVERIFIED]**): `dword_4DE3788 != 0`, `inst = sub_1311470(mgr,29) != 0`, `*(DWORD*)inst == 0x26A95E8`, `*(DWORD*)(inst+0x1C) != 0`, optional `*(DWORD*)(inst+0x58) == 0x26A9108`, state `*(DWORD*)(inst+8)` in {2,3}, queue count `*(u16*)(inst+0x6A) == 0` at start.
- Static value notes: `dword_4DE3788` = 0 and `dword_4DEEDDC` = 0 in the IDB static image (runtime-initialized pointers; do not treat 0 static bytes as readiness). **[BYTE]**

#### One safe call sequence (future live probe; NOT run here)
- **Build/hook:** use a separate probe build that does **not** initialize/draw the ImGui overlay for the test notice; hook a verified game main/UI-thread per-frame point (e.g., the already-proven Present-hook path or a verified game tick; the probe card must name it). All checks and calls below execute on that UI thread; nothing is called from the ASI worker thread during the test.
- **Sequence:**
  1. Readiness log on UI thread: `mgr`, `inst`, vtable ptr, `+0x1C`, state, queue count, and byte-verify outcomes. If `mgr==0` or `inst==0` or vtable mismatch or `+0x1C==0` or state not 2/3 -> record FAIL/BLOCKED with these values; call nothing; do not retry in-card.
  2. Wait until `inst`/fields are stable across >=2 UI frames; ensure no other test notices are queued (`queue_count == 0`).
  3. Zero a 0x1C stack buffer `ev`; set `ev+8 = wide literal "WANTED: Tier 1 heat 19"` (UTF-16LE, NUL-terminated), `ev+0xC = 4.0f`, `ev+0x10 = -1`, `ev+0x14 = 0`, `ev+0x18 = 0`.
  4. Call `sub_12AD960(inst, &ev)`; log pre/post `queue_count` (expected 1).
  5. Call `sub_12AD750(inst)` once; log count/text-state; then each subsequent UI frame call `sub_12AD750(inst)` while `queue_count > 0` (bounded <= 8 s / <= 600 frames), logging count. Stop driving as soon as count reaches 0 and cleanup observed; do not call after test end.
  6. Capture in-game screenshot(s) during the first ~1-2 s and after cleanup; optionally a control screenshot before the call. Keep game input integrity check if harness provides it.
- **PASS evidence:** exact test string is visibly rendered inside the game's own HUD on at least one captured in-game frame with **no ImGui overlay module/draw path active**; `queue_count` returns to 0; text is gone after duration; game stays responsive and does not crash/hang; logs show all readiness checks passed and calls occurred on the UI thread.
- **FAIL / stop:** readiness check fails; no native text appears after handler+update calls; text only appears with overlay drawing; crash/hang; game unresponsive; queue count never returns to 0. Record measured values/logs; stop at first failing cycle; do not retune/retry; restore save only if crash corrupted it; no arbitrary fallback calls inside the same card.
- **Key crash risks:** wrong instance/vtable (check first); null Flash wrapper `+0x1C` (guard before `sub_12AD750`); calling from non-UI thread; using loc-id path by leaving `+0x10 >= 0`; posting a stack event through `sub_649FE0` (never in direct probe); double-advancing timer/queue if engine itself starts calling slot 29 (observe queue count; stop on anomaly); unknown Flash object state.
- **Unknowns only the live run can answer:** does slot 29 hold an instance in SP HUD at all? Is `+0x1C` bound and does script method `"setText"` actually render on the expected clip? Does direct `sub_12AD750` call work or destabilize Flash/timer state? Is `sub_12AD960` happy with base `+0`/`+4` zero? Duration/fade/cleanup timing, text position/style/line-length limits, and whether the class is dead/unwired in SP.

### P1.6 Updated open-question ledger

| Phase 0 open item | Phase 1 status | Evidence / remaining gap |
|---|---|---|
| (1) Caller of vtable slot 29 `+0x74` (`sub_12AD750`) | **NOT FOUND / UNPROVEN** | xrefs only vtable; no direct `call [reg+74h]` tied to HUD; no slot-29 caller among `sub_1311470` callers. Live probe will self-drive `sub_12AD750`. |
| (2a) Invocation mechanism for `+0x5C/+0x60` pair | **CONFIRMED static mechanism** | Embedded listener `comp+0x58`: vtable[0] returns key `0x1F1C0A0B`; vtable[1]=`sub_17DBEC0` loads `ECX=[+4]=comp`, `EDX=[+8]=sub_12AD960`, jumps; `sub_796470` dispatches to listeners. |
| (2b) Real `HudMessageEvent` emitter from game code | **NOT FOUND / UNPROVEN** | zero xrefs to `0x00FE4B00`; class id only in data/metadata; only clone virtual `sub_FEADF0` constructs event; no precedent using this event type. |
| (2c) Registration of HudMessageComponent's listener (`sub_796370(comp+0x58)`) | **NOT FOUND (0 of 529 registration sites; 0 calls in class range)** | class methods contain no `sub_796370`; likely unregistered/unused in static SP analysis or registered by an unlocated generic mechanism. |
| (3) Runtime readiness of `dword_4DE3788` slot 29, Flash wrapper `+0x1C` | **[RUNTIME-UNVERIFIED]** | static checks specified in P1.3/P1.5; manager/global static value 0. |
| (4) `MenuManager` slots 2/14/23 | **NOT CHECKED** | unchanged. |
| (5) `FireData` SWF/UEF decode path | **UNPROVEN** | unchanged. |
| Raw-text path availability | **CONFIRMED static** | `ev+0x10 = -1` selects raw `wchar_t*` at `ev+0x08`; copied via `sub_406A40`; localization-only path bypassed. |
| Event queue ownership/threading | **CONFIRMED static structure** | `sub_649FE0` -> locked queue at `dword_2ABEAC4` -> pump `0x45C130`/`loc_455AC0` -> `sub_796470`; pump calls event dtor and frees event; cross-thread posting plausible but runtime thread rules unverified. |

