# NATIVE-P1-HUD-PHASE2 — HUD dispatch seam follow-up (static only)

**STATUS:** DONE (static pass; key links still UNPROVEN/BLOCKED — see verdicts)
**TASK:** NATIVE-P1-HUD-PHASE2 — continue `HUD-DISPATCH-SEAM.md` targeting its OPEN/UNPROVEN links. STATIC ONLY. No `define_func`, no IDB save, no game launch/install/screen input, no source/build/frozen-doc edits. Only file written: this file.
**Doc location note:** verified this checkout: `D:\Default Project\projects\ac4-living-caribbean\work\phase4\hud-re\` (HUD-RE-PHASE0.md, P5C-READINESS-ANALYSIS.md, P5C-UI-ANCHOR-ANALYSIS.md, …) and `work\phase5\re\NATIVE-ARCH-PLAN.md` exist. `NATIVE-ARCH-PLAN.md` §1/§2 P1 and `P5C-UI-ANCHOR-ANALYSIS.md` §0/§1/§2 were read directly (see §0 below).
**Prior pass:** `HUD-DISPATCH-SEAM.md` (written at `C:\Users\Administrator\Documents\Default Project\work\phase5\re\`; not present under the project-root `work\phase5\re\` — paths diverge, flagged).

## Tools / non-empty proof
- IDA session `6d0929da` (phase-1 session) expired mid-task ("Session not found: 6d0929da"); reopened `idb_open(D:\AC4-RE\ida\AC4BFSP.exe.i64, prefer_headless, run_auto_analysis=false, build_caches=true, init_hexrays=true)` → session **`c92a776e`**; health `module=AC4BFSP.exe`, `imagebase=0x400000`, `hexrays_ready=true`, `strings_cache_size=110332`. All calls below passed `database=c92a776e`.
- Read-only tools only: `idb_open`, `xrefs_to`, `lookup_funcs`, `get_bytes`, `get_string`, `decompile`, `disasm`, `find_bytes`, `entity_query`. No `define_func`/`define_code`/`make_data`/`patch`/`rename`/`idb_save`/`idb_close`. No save.
- Non-empty checks in-session: `find_bytes("A0 AB 70 02")` n=2; `find_bytes("01 2F B3 A4")` n=1 (descriptor id); `find_bytes("68 1D 00 00 00")` n=0 in phase 1; `xrefs_to(0xFB3820)` n=24; `decompile(0x4060A0)` returned the PeekMessageA pump; `entity_query(kind="strings", regex="(?i)thread")` returned 28 strings; `entity_query(kind="imports", regex="…")` returned PeekMessageA 0x1e3a44c, DispatchMessageA 0x1e3a448, CreateThread 0x1e3a3cc, etc. Session `6d0929da` (phase-1 evidence, same IDB) returned e.g. `xrefs_to(0x87DCE0)`=1 (0x406f22).

## 0. Inputs re-read (not re-derived)
- `NATIVE-ARCH-PLAN.md`: §1 row "Native in-game HUD: Static components CONFIRMED; production invocation UNPROVEN/BLOCKED — no safe UI-thread anchor, show caller, or SP-display proof; P5c live FAIL hidden state 6"; §5 risk 1 (unsynchronized `+0x64` queue, `0x45C130` multi-TID); §3.6/§3.9 (host anchor proof required before mutation; no `sub_59E9C0`/slot-29 show/hide/setText from feature timer/render/worker).
- `P5C-UI-ANCHOR-ANALYSIS.md` §1–§2: state machine and "No statically proven safe main/UI/HUD/Flash per-frame hook anchor was found", `sub_470B00` step table incl. `StepDispatchEvents sub_45C130`, live ~19 TIDs. Phase 2 below independently re-checked key VAs in session `c92a776e`.

Verdict tags: **CONFIRMED static** / **LEAD ONLY** / **UNPROVEN** (negatives carry METHOD/COVERED/NAMES).

---

## 1. Slot-30 registration, factory consumer, where slot 29 is instantiated

### 1.1 Generic class-factory mechanism (CONFIRMED static; `c92a776e`)
- `sub_A38120(a1=class descriptor, a2=instance-or-NULL)` — **the generic descriptor-driven factory**:
  - `result = a2; if (!a2) { v3=*(desc+0x18); v4=sub_A085B0(v3, *(BYTE*)(desc+0x58)&0x7F, dword_4DD5EE0); v5=sub_4061F0(v3,1,v4); (*(void (__cdecl**)(int))(desc+0x30))(v5); return v5; } return result;`
  - i.e. allocates `desc+0x18` bytes, then **calls `desc+0x30`** (the class factory/ctor) with the block; if a passed instance is non-null, returns it unchanged.
  - Checks on HudMessageComponent descriptor `0x02909D50`: `+0x18 = 0x90` (size), `+0x30 = 0x012B1870` (factory thunk → `0x012AF6A0` ctor), `+0x58` = descriptor flags (bytes zero in `0x02909D50+0x58`? not re-read aligned here; not needed).
- `sub_1280970` (vtable slot 5): `mov eax, off_2906E10; retn` → returns `[0x2906E10] = 0x02909D50` (HudMessageComponent descriptor). **CONFIRMED static** (disasm `0x1280970: mov eax, off_2906E10 / retn`).
- `sub_1288700` (vtable slot 3): disasm `mov ecx, off_2906E10` (loads descriptor `0x02909D50`) → `push eax; push ecx; call sub_A38120` → returns instance in ESI → `sub_14F1690(ecx=edi, esi, [ebp+arg_4])` → returns ESI. So **calling vtable slot 3 on a HudMessage-owning manager allocates via `sub_A38120(0x02909D50)` → factory `0x012B1870` → ctor `0x012AF6A0`**, then registers it (`sub_14F1690` sets `+0x34 = [this+13]`; for HudMessage ctor `+0x34=0x1D=29`). **CONFIRMED static for the code path.**
- `off_2906E10` is a 2-pointer class-descriptor list at `0x02906E10`: dwords `[0x02909D50, 0x02909DB0]` (HudMessageComponent, MissionBriefingComponent). `xrefs_to(0x2909D50)` = 1 (`0x2906E10`); raw scan `10 6E 90 02` = 3 hits: `0x1280971` (slot 5 getter), `0x128870C` (slot 3), `0x1A6CCD6` (registration bootstrap).
- `sub_1A66EA0` (class-registry bootstrap): bytes at `0x1A6CCB0..0x1A6CD20` loaded from IDB show sequential `mov eax,[0x2906E10]` (`A1 10 6E 90 02` at 0x1A6CCD6), `mov ecx,[0x2897EBC]` (HudMessageEvent desc), `mov edx,[0x2897F50]` (HudMessageEventSeed desc), `mov eax,[0x28968DC]` (HudNotificationBarFireComponent desc), `mov ecx,[0x296BA84]` (CriticalMessageShowMessageUIEvent desc), `mov edx,[0x2A483F4]` (HudMessagesWidgetFireComponent desc) — i.e. it collects all these class descriptors into a stack array (later registered in bulk). Caller `0xF72C40` (code, `fn=null`). **CONFIRMED static** for descriptor collection; the bulk-registration callee/end of `sub_1A66EA0` was **not** decompiled (disasm tool returned only 10 lines for this function) → **UNPROVEN** which registry the descriptors enter.

### 1.2 Who instantiates slot 29 (the missing trigger)
- `sub_1280980` (vtable slot 30): `sub_14F16D0()` (registration into `dword_4DE3788[29]` via `sub_1343390`; phase 1 confirmed), then resolves `[esi+0x28]` → `sub_7EFA90(v2)` (returns a UI/Flash context; `+0x888` = 2184 offset copied into `+0x70..+0x7C`), tail-calls `(*this+100)` = slot 25 (`0x014E6720`). `xrefs_to(0x1280980)` = **1 data** (`0x026A9660`, vtable slot 30) — **0 code xrefs**; no direct caller.
- `xrefs_to(0x1288700)` = **1 data** (`0x026A95F4`, vtable slot 3) — **0 code xrefs**; no direct caller.
- `xrefs_to(0x12AF6A0)` = 1 code (`0x12B1877`, the jmp in thunk `0x12B1870`); `xrefs_to(0x12B1870)` = 0; raw scan for its LE bytes (`70 18 2B 01`) = 1 hit `0x02909D80` = descriptor `0x02909D50 + 0x30`. So `0x12B1870` is reachable **only** through `sub_A38120(desc)`.
- `sub_A38120` callers: ≥30 (truncated at 30; `0x40A742 sub_40A730`, `0x40A802 sub_40A7F0`, … every stub is a per-class builder like `v4 = sub_A38120(off_27433D0, a2); …`). No stub with `off_2906E10` found; the only `sub_A38120` caller using the HudMessageComponent descriptor is `sub_1288700` (slot 3) — itself only reachable via vtable slot 3.
- **Verdict:** full chain descriptor `0x02909D50` → `sub_A38120` → `0x012B1870` → ctor `0x012AF6A0` → slot 30 → `sub_14F16D0` → `sub_1343390(reg, inst, 29)` → `[dword_4DE3788+29*4]=inst` is **CONFIRMED static**; the **trigger** (who calls virtual slot 3 / slot 30 on the owning manager/instance, and when in the game lifecycle — loading screen/menu/HUD-init?) is **UNPROVEN / BLOCKED**: no direct xrefs exist; would require locating the manager that owns the `0x026A95E8` object and the virtual-dispatch site for slots 3/30 (generic dispatch through `mov eax,[vtbl+idx]; call eax` not yet identified). Required game state: a loaded HUD/UI module in which slot 29 is present (live P5c-v1-1 proved it exists in SP Havana, state 6).

---

## 2. Caller of handler field `[obj+0x60] = 0x012AD960`

- METHOD: `xrefs_to(0x12AD960)` = 1 data (`0x12AF6EE`, ctor store `[esi+0x60]`), 0 code. Bounded raw scans:
  - `call dword ptr [reg+0x60]` short forms `FF {50,51,52,53,56,57} 60` → **2 matches**: `0x13E927D` (in `sub_13E9270`, dtor: `*this=&off_26BEBDC; sub_9EE680(this)`) and `0x13E937D` (in `sub_13E9370`, dtor: `*this=&off_26BEC60; sub_9EE680(this)`). Neither is HudMessage-related. **CONFIRMED non-match.**
  - `call dword ptr [reg+0x60]` long forms `FF {90,91,92,93,96,97} 60 00 00 00` → **0 matches** (COVERED: all 12 x86 `FF /2` modrm forms for disp8/disp32 at +0x60; not covered: `call [reg+reg*scale+0x60]`, two-instruction `mov r,[obj+0x60]; call r`).
  - `call dword ptr [reg+0x5C]` / `+0x58` / `+0x54` long forms → **0 matches**.
  - `mov reg,[reg+0x60]` forms `8B 40/41/42/43/46/47 60` → 200/155/157/60/200/200 hits (limit 200 reached), not enumerated — **NOT COVERED**.
- Listener vtable `0x026A9108` entries decompiled (phase 1 + 2): entry 1/4/7/13 = `0x017DBEC0` (`return (*(this+8))(*(this+4))`) and `0x016B6380` (`return (*(this+8))(*(this+4)+*(this+12))`) — generic indirection thunks for structs `{+4 arg, +8 fn, +12 offset}`, not `obj+0x60`; entries 0/2/3/5/6/8/9/10/11/12/14 = constants/dtors/`0x01280DB0` (`return &unk_1FF86A7`)/`0x00622E10` dtor/`0x01323E90` dtor. `0x01298EE0` / `0x01298F70` (entries 22/23) are serializer/deserializer helpers using `off_2906F04` (a different class descriptor, not HudMessageComponent). None reads `[obj+0x60]`.
- **Verdict:** caller of the handler `0x12AD960` **UNPROVEN**. Nothing in the binary references field `+0x60` except the ctor store; invoking it via a generic dispatcher/reflection structure remains possible but is not located.

---

## 3. Emitter builders, owner classes, enqueue link

### 3.1 Descriptor / builder facts (CONFIRMED static bytes)
| class (name string) | descriptor | id | size | factory (+0x30) | builder (vtable-referenced) | builder ref |
|---|---|---|---|---|---|---|
| `HudMessageEvent` (`0x02686138`) | `0x0289DD68` | `0x1F1C0A0B` | 0x1C | `0x00FE4B00` | `0x00FF0B00` (copy ctor: `sub_A38120(off_2897EBC, a2)`, copies `+8` wchar_t* via `sub_406A40`, `+0xC` float, `+0x10` via `sub_A275A0`, `+0x18` byte) | `0x02689E80` |
| `HudMessageEventSeed` (`0x02686124`) | `0x0289DDC8` | `0x555C1E47` | 0x14 | `0x00FD5060` | `0x00FD50B0` (`sub_A38120(off_2897F50,a1)` + `sub_743070`) | `0x02688D84` |
| `HudNotificationBarFireComponent` (`0x02686AA0`) | `0x0289B6A8` | `0xA92E17F2` | 0x8C | `0x00FFA920` | `0x00FD12F0` (`sub_A38120(off_28968DC,a2)` + `sub_14F1690`) | `0x026898DC` |
| `CriticalMessageShowMessageUIEvent` (`0x026C1408`) | `0x0296F068` | `0x34A52917` | 0x1C | `0x01432010` | `0x01432090` (`sub_A38120(off_296BA84,a2)` + `sub_1431F80`; copies +8 float, +0xC dword, +0x10 via `sub_A275A0`, +0x18 byte) | `0x026C3590` |
| `HudMessagesWidgetFireComponent` (`0x02709198`) | `0x02A4B088` | `0x730B6223` | 0x5C | `0x01985290` | `0x019852F0` (`sub_A38120(off_2A483F4,a1)` + `sub_14F1690`) | `0x0270ABAC` |

- `HudMessageEvent`/`CriticalMessageShowMessageUIEvent` field layouts in their builders match what the slot-29 handler `0x12AD960` reads from `a2` (+8 string, +C dword/float, +10, +18/24 byte) — **shape match CONFIRMED static**; actual invocation **UNPROVEN**.
- Owner table locations: `0x02689E80` sits inside a contiguous code-pointer run `0x02689D84..0x02689E80` (slot 63 of run base `0x2689D84`, preceded by non-pointer float data `0x3F2147AE/0x430C0000`, so base is derived only by contiguity — **LEAD**); `0x02688D84` in a 193-entry run from `0x2688A84` (probably merges adjacent tables — base unreliable); `0x026898DC` run `0x2689868..0x26898DC` (30 ptrs, base `0x2689868`, before `0x17591A0,0x0` — **LEAD**); `0x026C3590` run `0x26C355C..` (14 ptrs, slot 13, preceded by UTF-16 fragment `0x730079` and 0 — **LEAD**); `0x0270ABAC` run `0x270ABA0..0x270ABAC` (4 ptrs: `0x19852C0,0x9F0AB0,0xF73820,0x19852F0`; slot 3; xrefs to base `0x270ABA0` bytes `A0 AB 70 02` at `0x19852A0`, `0x19852C8` → inside `sub_19852C0`/related ctor — **CONFIRMED static** for that 4-slot vtable). For the other four, no RTTI COL pointer found within 0x200 bytes before the site (scan for dwords in `0x2500000..0x2AE0000` returned 0 candidates) → vtable base/RTTI class name **UNPROVEN**.
- `xrefs_to` on each builder = **1 data** (the listed ref) and **0 code**: no direct caller. FACTORIES `0xFE4B00 / 0xFD5060 / 0x1432010 / 0xFFA920 / 0x1985290`: `decompile` failed ("Decompilation failed at …") — likely undefined/thunk entries; not defined per task rules. Their pointer values were read from descriptor +0x30.
- **Enqueue link:** none of the five builders' decompiled bodies calls `sub_649FE0`, `sub_4545A0`, `sub_796470`, or `sub_796370`; they only allocate/copy fields. `sub_796370` (listener registration helper) decompiled: locks `&unk_2AC36B0` (`sub_826410`), calls `(**a1)(a1)` (virtual), stores into a container via `sub_792BB0`, unlocks — no reference to `0x026A9108` / `obj+0x58` located; `sub_796370` caller scan not completed in time-box → **listener-registration link UNPROVEN**.
- **Verdict:** real `HudMessageEvent`/notice emitter **NOT PROVEN**. Builders exist and construct correctly-shaped event objects, but all are reachable only through virtual/pointer-table dispatch; the owner classes and call sites of `0xFF0B00`/`0xFD50B0`/`0xFD12F0`/`0x1432090`/`0x19852F0` are **UNPROVEN**. No code path from queue (`dword_2ABEAC4`, `sub_4545A0`) to the slot-29 handler was found.

---

## 4. Show dispatch via dynamic slot arithmetic / scripts / state-setter callers

- `sub_FB3820` (helper that calls `sub_801560(this, method, this)`): `xrefs_to(0xFB3820)` = **24 code callers**, all UI-widget lifecycle methods: `sub_FB8D10`, `sub_FBAA60`, `sub_1277B20`, `sub_1277D80` (×2), `sub_1278C50`, `sub_1278E20`, `sub_12790E0`, `sub_127CE00`, `sub_1388250`, `sub_1420570`, `sub_14DB9E0`, **`sub_1522250` (show slot 44)**, **`sub_1522290` (hide slot 45)**, `sub_1522450`, `sub_1522760`, `sub_1525AA0`, `sub_15BE770` (×2), `sub_18708F0` (×2), `sub_18713E0`, `sub_199E4B0`, `sub_19F3D10`. No central HUD manager/show-all loop among them (all are per-widget show/hide/state helpers; only `0x1522250`/`0x1522290` are the slot-44/45 functions themselves).
- `sub_801560` script bridge: `xrefs_to` ≥40 (truncated; includes `sub_59E9C0`, `sub_5AB3D0`, `sub_5AB7E0`, `sub_72D710`, `sub_801690`, `sub_8016C0`, `sub_804BA0`, `sub_804BF0`, and many `sub_FBxxxx`/`sub_FCxxxx` wrappers). `sub_59E9C0` (`setText` bridge): ≥40 callers (truncated) incl. slot-29 update at `0x12AD85A`, plus many UI widgets. Both are generic Flash/script bridges, not a show dispatcher.
- State-setter `0x00804B40` (slot 21 → state 6) 11 direct callers from phase 1: `sub_6B4510`, `sub_FD1350`, `sub_131CB20`, `sub_140E3B0`, `sub_1525AA0`, `sub_15CA720`, `sub_16791D0`, `sub_171B620`, `sub_1720B60`, `sub_18101B0`, `sub_1B01460`. Note `sub_1525AA0` also appears in the `sub_FB3820` caller list (it calls the script bridge with some other method, not necessarily `show`); call-site classification of the 11 to "does any lead to slot 44 `0x01522250`" was **not completed** — **UNPROVEN**.
- `call [reg+0xB0]`/`[reg+0xB4]` scans in phase 1: 0 `B4` matches, 1 `B0` match at `0x29DE1E3` (not in a function). `call [reg+0x60]`-style scans done in §2. **No direct virtual-call site for show/hide found**; dynamic slot arithmetic (`mov eax,[vtbl+k*4]; call eax`) and script/action dispatch were **NOT COVERED**.
- **Verdict (show path):** no static proof that SP calls show slot 44 `0x01522250` on the slot-29 instance; **UNPROVEN/BLOCKED**. Static facts still consistent with live state 6 = set by generic slot-21 `0x804B40` callers and never shown.

---

## 5. Anchor hunt

### 5.1 `_WinMain@16` / `sub_47B900` / `sub_470B00` re-check (CONFIRMED static, session phase 1 + `c92a776e`)
- `sub_87DCE0` (called from `_WinMain@16` at `0x406F22`) is **not** a game loop: decompile shows `GFSDK_GSA_InitializeSDK(...)`, `GFSDK_GSA_RegisterOption(L"VSYNC"/"AA"/"ENVIRONMENT"/"TEXTURES"/"SHADOWS"/"MOTIONBLUR"/"SSAO"…)` → NVIDIA GFSDK GameStream/ShadowPlay SDK init. `xrefs_to(0x87DCE0)` = 1 (`0x406F22`).
- `sub_463020` (called at `0x406FC3`) = `Engine::Init` bootstrapping (`sub_7A29B0`, `sub_A3FBD0`, `sub_5F8040`, `sub_569DA0`, `sub_5F1700(3040,…)`, `sub_590C60`, `sub_79DDE0`, `sub_72BC00`, `sub_66E660`, `sub_52DB00`, `sub_648020`, `sub_5AC300`, `sub_4D0410`, …); `xrefs_to` = 2 (`_WinMain` `0x406FC3`, `sub_4076D0` `0x40770C`). Not a frame loop.
- `sub_406AE0` (called at `0x406FBE`) = package/data parse loop (`sub_A3EF40`/`sub_A421A0`/`sub_4061F0`…). Not a loop of gameplay.
- `sub_47B900` (0x3F bytes, prologue `8B 0D FC EB AB 02 …`) is called once at `0x40704D` after these init/teardown calls; `sub_470B00` (0xF31 bytes, prologue `55 8B EC 83 EC 20 53 56 8B F1 …`) called once at `0x47B931`; `sub_470B00` builds the engine **step descriptor table** (callbacks + profile labels). `sub_47B900`/`sub_470B00` are **not per-frame anchors**.
- Step table membership verified by raw pointer scan (`c92a776e`): `0x46FF80` pointer at `0x470F06`; `0x470020` pointer at `0x470E87`; `0x45C130` pointer at `0x47173B` — all inside `sub_470B00` (0x470B00–0x471A31). So the per-frame step callbacks are the same table that live P5c-v1-1 saw running across ~19 TIDs.
- **`0x0045C130` REJECTED** as required: step-table callback (pointer at `0x47173B`), drains `dword_2ABEAC4` queue; phase-1 decompile `alloca(6184)`, `v2=dword_2ABEAC4`; live multi-TID (~19 TIDs) from task card/P5C analysis. Not a single-owner anchor.

### 5.2 Window message pump / per-frame update paths (new in phase 2)
- `sub_46FDF0` (size 0x18F; prologue `55 8B EC F3 0F 10 05 20 E6 AB 02 83 EC 08 53 56 57 …`): per-frame-ish update body: sets `byte_4DD9784=1`, `dword_2ABE624=dword_2ABE620`, calls **`sub_45C140()`** (Win32 message pump) then `sub_A0E730`, `sub_922100`, `sub_91E240`, `sub_5A5B80`, `sub_54F3D0`, `sub_A0BEC0`, `sub_89BE60`, iterates `sub_554FA0()/sub_554FB0()` list (per-world updates), `sub_A307B0`, `sub_A3CD70`, `sub_A2D080`, `sub_565770`, `sub_8ECBC0(1)`, `sub_636340`, `sub_8064B0`, `sub_A140A0`, `sub_A3CD50`, clears `byte_4DD9784`. Callers: **`sub_46FF80` (`0x46FF89`) and `sub_470020` (`0x470150`)** — both registered in the `sub_470B00` step table (see §5.1). → same multi-TID step system as `0x45C130`; **NOT proven single-owner**.
- `sub_45C140` (size 0x64; prologue `55 8B EC 83 EC 1C 56 8B 35 4C A4 E3 01 6A 01 6A 00 6A 00 6A 00 8D 45 E4 50 FF D6 …`): `PeekMessageA(...,PM_REMOVE)` / `TranslateMessage` / `DispatchMessageA` loop; on `WM_QUIT (18)` sets `byte_2ABEBEC=1`; called only from `sub_46FDF0` (`0x46FE10`) → inherits step-callback thread ambiguity (not itself a registration point).
- `sub_4060A0` (size 0xA2; prologue `55 8B EC 83 EC 24 57 8D 45 F8 50 8B F9 E8 7E 15 00 00 …`): inner Win32 pump/render loop: `sub_407630(v4); while(!*(this+0x134)) { sub_407390(); while(PeekMessageA(&Msg,0,0,0,1)) { if (msg==18) {*(this+0x134)=1; *(this+0x138)=1;} TranslateMessage; DispatchMessageA; } } return sub_407690(v4);`. Launched by **`sub_4068F0`** (size 0xDD; prologue `55 8B EC 81 EC E8 00 00 00 56 6A FF 6A 00 6A 01 8B F1 6A 01 8D 8D 28 FF FF FF E8 61 33 61 00 …`): builds task/job through `sub_16ABF40(v4, this, {sub_4060A0, 0})`, labels it **`"::StartUp::PumpMessagesAndRender"`** via `sub_A10250(v5, "::StartUp::PumpMessagesAndRender")`, `v5[8]=sub_52DB70()`, runs `sub_A0E6C0(v5,1)` / `sub_A114F0(v5)`, then `while (v5[14]>0 || v5[18]) SwitchToThread();` — i.e. a dedicated task/thread running the window message pump + render loop. Entry pointer `sub_4068F0` is stored in static table at `0x1E3E330` (data xref; caller of that table not traced).
  - **Candidate status:** the Win32 message queue is owned by the thread running `sub_4060A0` (window creation inside `sub_4068F0`/`sub_16ABF40` path), so that thread is plausibly main-window/UI thread; **but** (a) it is a *loop* entry, not a per-frame hook at a known frame boundary, (b) no static proof it is the thread that owns HudMessage/Flash/AS2 component dispatch (no call into `0x12AD750/0x12AD960/0x59E9C0` chain from it), (c) detour at `0x4060A0+5` possible in principle (≥5 bytes: `55 8B EC 83 EC 24`), (d) thread identity/affinity vs the step-worker pool **UNPROVEN**. -> **LEAD ONLY**, not a proven HUD anchor.
- **Verdict (anchor):** **no safe UI/Flash/main-thread per-frame anchor found.** Covered: `_WinMain@16` callees (`sub_87DCE0` GFSDK init, `sub_463020` Engine::Init, `sub_406AE0` data parse, `sub_47B900`/`sub_470B00` call at `0x40704D`), step-table pointer scan of `sub_470B00`; PeekMessageA/DispatchMessageA xrefs (`sub_4060A0`, `sub_45C140`), their callers (`sub_4068F0`, `sub_46FDF0`), `sub_46FDF0` callers (`sub_46FF80`, `sub_470020`). Not covered: actual step-scheduler dispatch loop/thread creation (`sub_16ABF40`/task framework), thread entry enumeration (only thread-name strings queried: StartupSequenceThread `0x1e3e3d8`, ContentLoadingThread `0x1e40fc4`, SaveGameManagerBackgroundThread `0x1e41324`, PhysicThread `0x1e4187c`, TaskThread%d `0x25a9310`, ScriptThread `0x25b31a0`, EngineTaskThread `0x1e4e2ac` — no "UIThread"/"FlashThread" string in the first 28 `thread` string hits), D3D Present path, CreateThread xrefs (import `0x1e3a3cc`, hits `sub_BB1E90`, `sub_CFB340`, `__beginthreadex`).

---

## 6. Alternatives + pointer fields

- **`HudPresentFeedback` (`ci 0x028916B8`):** string pointer found only at `0x0288F678`, inside a contiguous array of string pointers (`0x02891598, 0x028915F8, 0x02891658, …`); **no 0x60-byte class descriptor** for it in this pass. `0x028916B8` is not readable as a name string via `get_string` (the string is at the `ci`; not re-scanned). **UNPROVEN** (descriptor/registration/SP usage not located).
- **`FireData` `0xAF43CA83` / `ci 0x027BE960`:** string pointer `0x027BE960` found only at `0x027BE050`; bytes `0x027BE044..` = `08 E0 7B 02 00 00 00 00 00 00 00 00 00 00 00 00 60 E9 7B 02 …` — non-descriptor data; id `0xAF43CA83` not located in a descriptor; SWF decode **UNPROVEN**.
- **`HudNotificationBarFireComponent`** descriptor `0x0289B6A8` (id `0xA92E17F2`, size 0x8C, factory `0xFFA920`, list ptr `off_28968DC` = 0x0289B6A8; builder `0xFD12F0`, vtable ref `0x026898DC`, getter `sub_FC8150` returns `off_28968DC`). Registered in the `sub_1A66EA0` class-list bootstrap (byte scan `0x1A6CD03`). SP usage **UNPROVEN**.
- **`CriticalMessageShowMessageUIEvent`** descriptor `0x0296F068` (id `0x34A52917`, size 0x1C, factory `0x1432010`, list ptr `off_296BA84`, builder `0x1432090` at `0x026C3590`, field copies +8/+C/+10/+18). SP usage **UNPROVEN**.
- **`HudMessagesWidgetFireComponent`** descriptor `0x02A4B088` (id `0x730B6223`, size 0x5C, factory `0x1985290`, list `off_2A483F4`, builder `0x19852F0` slot 3 of 4-entry vtable `0x270ABA0` confirmed via base-pointer bytes at `0x19852A0`/`0x19852C8`). SP usage **UNPROVEN**.
- **Fields (from phase 1, unchanged):** `+0x1C` = wchar_t* target/script name — set to 0 by `sub_7FC660` (`0x7fc683`), live nonzero (P5C analysis); `+0x28` = Flash/UI context ptr, read by slot 30 (`sub_7EFA90`, `+0x888`), `0x804B40` (`[a1+40]`), `0x804C40/0x804CC0`; `+0x64` queue (ptr +0x64, u16 count +0x6A) is read/written by `0x12AD750`, `0x12AD960`, `0x12AD870` with **no lock calls** (no `sub_D587F0`/`sub_AC6580` in decompiles) — M13-044 consistent, static.

---

## 7. Deliverable verdicts

| Item | Verdict |
|---|---|
| Factory mechanism: `sub_A38120(desc)` allocates `desc+0x18` and calls `desc+0x30`; HudMessageComponent desc `0x02909D50` → `0x012B1870` → ctor `0x012AF6A0`; slot 3 `0x1288700` is the only `sub_A38120` caller with that desc; slot 5 `0x1280970` returns the desc | **CONFIRMED static** |
| Slot-30 `0x1280980` → `sub_14F16D0` → `sub_1343390(reg,inst,29)` → `[dword_4DE3788+29*4]` | **CONFIRMED static** (phase 1) |
| Who triggers slot 3/30 / instantiates slot 29 (required game state: HUD loaded; live SP Havana has slot 29 present state 6) | **UNPROVEN/BLOCKED** — 0 code xrefs to `0x1288700`, `0x1280980`, `0x12B1870`; virtual-dispatch sites for slots 3/30 not located |
| Caller of handler `[obj+0x60]=0x12AD960` | **UNPROVEN** — `call [reg+0x60]` scans: 2 short-form hits (dtors `sub_13E9270`/`sub_13E9370`), 0 long-form hits; listener vtbl entries do not read it; `mov reg,[reg+0x60]` (1,000+ hits) not enumerated |
| Real `HudMessageEvent`/notice emitter | **UNPROVEN/BLOCKED** — builders `0xFF0B00`/`0xFD50B0`/`0xFD12F0`/`0x1432090`/`0x19852F0` exist, descriptors/ids/sizes confirmed, event-shaped fields match handler `0x12AD960`, but each builder has 0 code xrefs (1 pointer/vtable ref only); owner vtable bases 4/5 unproven (no RTTI COL within 0x200); none calls queue `sub_649FE0/0x4545A0/0x796470`; no listener registration `0x796370`→`obj+0x58` link found |
| Show dispatch (slot 44 `0x01522250`, `sub_FB3820`, `sub_801560`, `sub_59E9C0`, state-setter `0x804B40` 11 callers) | **UNPROVEN** — 0 direct call sites; 24 `sub_FB3820` callers are all per-widget lifecycle methods; dynamic-slot/script dispatch and classification of 11 `0x804B40` callers not covered |
| Safe UI/Flash/main-thread per-frame anchor | **none found / UNPROVEN** — `sub_47B900`/`sub_470B00` = step-table setup at WinMain `0x40704D`; `sub_46FDF0` callers `sub_46FF80`/`sub_470020` are in the same `sub_470B00` step table as rejected `0x45C130` (live ~19 TIDs); `sub_4060A0` message pump inside `::StartUp::PumpMessagesAndRender` (`sub_4068F0`) is a dedicated loop candidate (prologue `55 8B EC 83 EC 24 57`, `PeekMessageA/DispatchMessageA`) but its thread/affinity vs Flash/HUD is unproven; `0x45C130` rejected |
| `HudPresentFeedback` ci `0x028916B8`, `FireData` `0xAF43CA83`/`0x027BE960`, `HudNotificationBarFireComponent`, `CriticalMessageShowMessageUIEvent`, `HudMessagesWidgetFireComponent` | descriptors for the three named classes **CONFIRMED static**; SP usage **UNPROVEN**; HudPresentFeedback/FireData descriptors **UNPROVEN** |

**Remaining UNPROVEN links (exact missing proof):**
1. Virtual dispatch sites for `sub_1288700` (slot 3) and `sub_1280980` (slot 30) — who owns the manager that creates the HudMessageComponent instance and what game state (HUD loaded) calls it.
2. Reader/caller of `[HudMessageComponent+0x60]` (`0x12AD960`).
3. Real emitter: call sites/owner classes invoking builders `0xFF0B00`, `0xFD50B0`, `0xFD12F0`, `0x1432090`, `0x19852F0` (resolve vtable bases via RTTI or ctor writes; scan `call [reg+off]` for confirmed slot offsets), and any `sub_796370` registration on `obj+0x58` / enqueue via `sub_649FE0`→`sub_4545A0`.
4. Any path from the 11 `0x804B40` callers or dynamic-slot dispatch to show slot 44 `0x01522250`.
5. A statically proven single-owner UI/Flash per-frame anchor (requires tracing `sub_16ABF40`/task framework + `CreateThread` callers at `0xBB1EEC`/`0xCFB35C`, the step scheduler thread affinity, and whether `sub_4060A0`'s pump/render thread touches HUD/Flash).
6. Descriptors for `HudPresentFeedback` (`ci 0x028916B8`) and `FireData` (`0xAF43CA83`), plus SWF decode.

## CHANGES
- Created `work\phase5\re\HUD-DISPATCH-SEAM-PHASE2.md` under `D:\Default Project\projects\ac4-living-caribbean\`. No other file written. No IDB mutation/save; no `define_func`; no game launch.

## VERIFY
- Commands/tools: `idb_open` → session `c92a776e` (health ok, strings cache 110332); `find_bytes` (`A0 AB 70 02` n=2, `01 2F B3 A4` n=1, `10 6E 90 02` n=3, `FF 52 60` n=1, long `FF 90..97 60 00 00 00` n=0); `decompile` of `0x87DCE0`, `0x463020`, `0x406AE0`, `0x4060A0`, `0x45C140`, `0x46FDF0`, `0x4068F0`, `0x1288700`/`0x1280970` (disasm), `0x40A730`, `0x13E9270`, `0x13E9370`, listener entries, builders; `xrefs_to` (`0xFB3820` 24 code, `0x801560` 40+, `0x59E9C0` 40+, `0x12AD960` 1 data, `0x1280980` 1 data, `0x1288700` 1 data, `0x87DCE0` 1, `0x463020` 2, `0x46FDF0` 2, `0x45C140` 1, `0x4060A0` 1, PeekMessageA 6/DispatchMessageA 4/CreateThread 6); `entity_query` strings `(?i)thread` (28) and imports.
- Session `6d0929da` expired mid-run (reopen required); phase-1 facts are attributed to it, phase-2 facts to `c92a776e`.

## OPEN
- PM: previous report `HUD-DISPATCH-SEAM.md` lives under `C:\Users\Administrator\Documents\Default Project\work\phase5\re\`, not under the project root `work\phase5\re\`; decide canonical location (this phase-2 file was written to the project-root path as instructed).
- Next static step if desired: trace `sub_16ABF40`/task-thread framework + `CreateThread` callers, step scheduler dispatch caller, and vtable-base resolution (RTTI via ctor immediate writes at `0x19852A0`, `0xFD09E4`, `0x1431F70`, `0xFE459A`, etc.) to reach emitter call sites.
