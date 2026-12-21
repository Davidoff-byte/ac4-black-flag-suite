# NATIVE-P1-HUD — static IDA proof pass for native HUD dispatch

**STATUS:** DONE (static pass complete within time-box; HUD show/emitter links remain UNPROVEN — see §6)

**TASK:** NATIVE-P1-HUD — static-only IDA pass for the native HUD dispatch seam. No game launch/install/screen input; no source/build/frozen-doc edits; no IDB mutation/save; no `define_func`; no code/data definition changes. Only file written: this file.

**Session / proof tools returned non-empty:**
- `idb_open(input_path="D:\\AC4-RE\\ida\\AC4BFSP.exe.i64", mode="prefer_headless", run_auto_analysis=false, build_caches=true, init_hexrays=true)` → session **`6d0929da`** (adopted existing read-only worker). Warmup health: `module=AC4BFSP.exe`, `imagebase=0x400000`, `hexrays_ready=true`, `strings_cache_ready=true`, **`strings_cache_size=110332`**. Every `ida.*` call below passed `database=6d0929da`.
- Tools used (read-only only): `xrefs_to`, `lookup_funcs`, `get_bytes`, `get_string`, `decompile`, `disasm`, `find_bytes`. **No** `define_func`/`define_code`/`make_data`/`rename`/`patch`/`idb_save`/`idb_close`. IDB not saved; session left to idle TTL.
- Non-empty proofs in-session: `xrefs_to` on `0x00804B40` returned 73 xrefs (11 code); `get_bytes` on `0x012AF6A0` returned bytes; `find_bytes("70 18 2B 01")` returned n=1 (0x02909D80) while patterns `68 1D 00 00 00`/`68 1D 00 00 00 E8` returned n=0 in the same call; `get_string(0x026A727C)`="HudMessageComponent"; `decompile(0x12AD960)` returned 64 lines.
- **Referenced docs absent in this checkout:** `work\phase5\re\NATIVE-ARCH-PLAN.md`, `work\phase4\hud-re\HUD-RE-PHASE0.md`, `P5C-READINESS-ANALYSIS.md`, `P5C-UI-ANCHOR-ANALYSIS.md`, `PROJECT.md`, `PLAN.md` were not found (only `work\phase5\re\ida-recon.md` exists; `projects\assassins-creed\bf-coop\PLAN.md` exists but is the old coop plan). Task-card VAs, live P5c-v1-1 state=6 observation and M13-044 were taken as given inputs, not re-derived from those docs.

Verdict tags: **CONFIRMED static** = read directly from IDB bytes/decompile; **LEAD ONLY** = plausible from static shape, behaviour not proven; **UNPROVEN** = no proof found (with METHOD/COVERED/NAMES below).

---

## 1. Callers of show/hide/tick/ctor and state-transition writers

### 1.1 The slot-29 object is the `HudMessageComponent` widget (CONFIRMED static)

- Class descriptor **`0x02909D50`** (raw bytes read, 0x60-byte record): `+0x0C` name ptr `0x026A727C` = `"HudMessageComponent"` (`get_string`), `+0x14` id **`0xA4B32F01`**, `+0x18` size `0x90`, `+0x30` factory ptr **`0x012B1870`** (LE bytes `70 18 2B 01` at `0x02909D80`; unique in binary via `find_bytes`). `+0x3C`=`0x014E52F0`, `+0x40`=`0x00A27040`.
- Descriptor pointer occurs once: at **`0x02906E10`** (`off_2906E10`: `[0x02909D50, 0x02909DB0, ...]`; second descriptor = `MissionBriefingComponent`, name `0x026A7260`, id `0x49EA381E`, size `0x6C`).
- Vtable **`0x026A95E8`** (first 50 dwords read; slot 50+ is UTF-16 string data, so usable slots 0..49). Key slots:

| slot | VA | role (from decompile) |
|---|---|---|
| 0 | `0x012AD720` | (xref only vtbl 0x026A95E8) |
| 3 | `0x01288700` | returns instance from `off_2906E10` via `sub_A38120` + `sub_14F1690` |
| 5 | `0x01280970` | `return off_2906E10;` (descriptor getter) |
| 18 | **`0x012AD870`** | queue timer / state check (task "queue timer") |
| 21 | **`0x00804B40`** | state→**6** + Flash schedule (task "state 6") |
| 23 | **`0x007EFAD0`** | state→**3** |
| 25 | `0x014E6720` | (called after unload path) |
| 26 | **`0x00804CC0`** | state→**7**, `sub_7FDD50(1)`, Flash `"unload"` |
| 28 | `0x012809E0` | called by timer when state==3 finishes; `sub_7FA550(this)` |
| 29 | **`0x012AD750`** | **update/tick**: drains queue, `sub_59E9C0(L"setText", text)`, `sub_7FA4A0` |
| 30 | `0x01280980` | calls `sub_14F16D0` (registration), resolves `[esi+0x28]` Flash ctx, tail-calls slot 25 (`*this+100`) |
| 44 | **`0x01522250`** | **show**: state 6/1 → 2, `sub_FB3820(this, L"show", …)` |
| 45 | **`0x01522290`** | **hide**: state 2/3 → 4, `sub_FB3820(this, off_1E739B8, …)` |
| 46 | `0x01288730` | `return *(u16*)(this+0x6A) != 0` (queue non-empty) |
| 48 | `0x01527340` | larger handler (`sub_1526EE0(dword_4DE4D34+1048)` …), not decompiled in full |

- Secondary/listener vtable **`0x026A9108`** (first 24 dwords read): stored into `[obj+0x58]` by ctor. Entries: slot0 `0x01280D90` (returns const 521931275), 1 `0x017DBEC0`, 2 `0x01280DD0` (dtor), 3 `0x01280DA0` (const -1660315924), 5 `0x01280E00` (dtor), 6 `0x01280DB0` (returns `&unk_1FF86A7`), 8 `0x01280E30` (dtor), 9 `0x004D14B0`, 10 `0x016B6380`, 11 `0x00622E10`, 12 `0x01280DC0` (const 1814758111), 14 `0x01323E90`.

### 1.2 Prologue/bytes checks (no IDA definition, per task)

- **`0x012AF6A0`** (ctor; IDA `lookup_funcs` = "Not a function"): prior 4 bytes `CC CC CC CC`; entry bytes at `0x012AF6A0`: `53 56 8B F1 E8 E7 66 25 00 33 DB C7 06 E8 95 6A 02 …` = `push ebx; push esi; mov esi,ecx; call sub_1505D90; xor ebx,ebx; mov dword [esi],0x026A95E8`. Code shape confirmed frame-less `__thiscall` ctor: `[esi]=0x026A95E8` at `0x012AF6AB`, `[esi+0x58]=0x026A9108` at `0x012AF6B8`, `[esi+0x60]=0x012AD960` at `0x012AF6EE`, `[esi+0x34]=0x1D` (slot 29) just after (`C7 46 34 1D 00 00 00`), then `mov eax,esi; pop esi; pop ebx; ret` (ends ≈`0x012AF6FF`). **CONFIRMED static shape**; NOT defined in IDB.
- **`0x012B1870`** (registration/factory thunk; "Not a function"): bytes `55 8B EC 8B 4D 08 5D E9 24 DE FF FF` = `push ebp; mov ebp,esp; mov ecx,[ebp+8]; pop ebp; jmp 0x12AF6A0` (target check: 0x12B187C-0x21DC=0x12AF6A0). **CONFIRMED static**.
- IDA functions: `sub_12AD750` size 0x11c (prologue `55 8B EC 51 56 8B F1 …` at 0x12AD740+0x10), `sub_12AD960` size 0x147 (`55 8B EC 83 EC 0C 0F 57 C0 53 56 57 8B 7D 08 …`), `sub_12AD870` size 0xe3 (`55 8B EC 8B 45 08 56 50 8B F1 …`).

### 1.3 Callers of the listed addresses (METHOD: `xrefs_to` limit 1000, code vs data split)

| address | code xrefs | data xrefs | verdict/notes |
|---|---|---|---|
| `0x01522250` (show) | **0** | 58 (vtable slots, e.g. 0x026A9698, first 0x02683B70) | virtual-only; direct callers none |
| `0x01522290` (hide) | **0** | 58 | virtual-only |
| `0x00804BA0` | **0** | 93 | analogous show in another class family (state 6/1→2, `sub_801560`) |
| `0x00804BF0` | **0** | 93 | analogous hide (state 2/3→4) |
| `0x00804B40` (state 6) | **11** (`0x6B451A, 0xFD135A, 0x131CB2A, 0x140E3BB, 0x1525AAA, 0x15CA72A, 0x16791DA, 0x171B62A, 0x1720B6A, 0x18101BA, 0x1B0146A`) | 62 (incl. `0x026A963C` slot 21) | sets `[a1+8]=6`; if `[a1+0x28]` calls `sub_7F7380(v6,1)` with `sub_8014F0`/`sub_11A3180` |
| `0x012AD750` (slot 29 update) | **0** | 1 (`0x026A965C`, slot 29) | virtual-only; **no direct caller** |
| `0x012AD960` (handler) | **0** | 1 (`0x012AF6EE`, ctor stores it at `[obj+0x60]`) | invoked only through field `+0x60`; caller not identified |
| `0x012AF6A0` (ctor) | 1 (`0x012B1877`, jmp inside thunk 0x12B1870) | 0 | via thunk; not defined |
| `0x012AD870` (timer) | **0** | 1 (`0x026A9630`, slot 18) | virtual-only |
| `0x007EFAD0` (state→3) | **11** (`0x59626A, 0x117793A, 0x134D484, 0x137012A, 0x14B5B9A, 0x15CA89A, 0x162BC6A, 0x1759DEA, 0x1777C0A, 0x18BE03A, 0x1903A0B`) | 120 (incl. 0x026A9644 slot 23) | direct callers are generic widget code |
| `0x00804C40` (state→5) | 5 (`0x1115FF7, 0x1134B57, 0x14E6734, 0x17CDC42, 0x1847737`) | 72 | not in 0x026A95E8 vtable |
| `0x00804CC0` (state→7) | 1 (`0x1C52380`) | 149 (incl. 0x026A9650 slot 26) | `sub_7FDD50(1)`, Flash `"unload"` |
| `0x012B1870` (factory) | **0** | **0** (xrefs_to) | raw `find_bytes` finds its pointer only at `0x02909D80` (descriptor +0x30) |

### 1.4 State machine at `[obj+0x08]` (CONFIRMED static, from decompiles)

- Initial value: base ctor chain `0x012AF6A0 → sub_1505D90 → sub_7FC660` sets `*(this+1)=0`, `*(this+2)=0` (offsets +0x4, +0x8) → state 0.
- Writers of `+0x08`: `0x1522250`→2 (from 6/1); `0x1522290`→4 (from 2/3); `0x804BA0`→2; `0x804BF0`→4; `0x804B40`→6; `0x7EFAD0`→3; `0x804C40`→5; `0x804CC0`→7. Constants 1,6 checked in `0x12AD870` and `0x1522250`/`0x804BA0`; 3 in `0x12AD870`/`0x1522290`; 2 in `0x12AD960`/`0x1522290`; 6/1 in `0x12AD870`.
- `0x12AD960` handler reads event-like arg `a2`: string at `+0x8` (or `+0x10` index), dword at `+0xC`, element at `+0x10`, byte at `+0x18`; if state==2 and count≤1 → `sub_12A9920(Source,0)`; else if state==2/3 and `[queue+4]>=0` → `sub_12A9920`; else sets `[queue+4]=0`, `[queue+8]=1`, and if `([this+0x68] & 0x4000)==0` pops via `sub_991630`; clears `+0x6A`; then `(*(*this+112))(this)` = **slot 28** (`0x12809E0`). Calls `sub_12ABD70(qbase, idx)` which shifts the 12-byte-entry queue at `[this+0x64]` (`sub_129DCB0` memmove, `sub_5FBE10` dtor) — queue struct: ptr at `+0x64`, u16 count at `+0x6A`.
- `0x12AD750` (slot 29): drains queue while `[q+8]!=0`, `sub_129DCB0` move, frees; updates interpolation vector `+0x70/+0x80/+0x88/+0x8C`; `sub_59E9C0(L"setText", text)` (ref to `0x0268CB58` at `0x12AD853`); returns `sub_7FA4A0(this)`.
- `0x12AD870` (slot 18): `sub_14E6740(a2)`; state==3 → if queue and (`[q+8]!=0` or `|f|<=5e-4` or `sub_408E00(this+0x70)`) then reset vector/free, `sub_12ABD70(0)`, call slot 28; state 6/1 and queue non-empty with first dword 0 → `sub_12ABD70(0)`.
- **Queue locking:** none of `0x12AD750`, `0x12AD960`, `0x12AD870` calls an enter/leave critical section (`sub_D587F0`/`sub_AC6580` absent from all three decompiles); direct field access to `+0x64`. Consistent with M13-044 "queue no lock" (static observation only).
- **`+0x28` Flash ctx:** `0x1280980` does `mov ecx,[esi+0x28]; call sub_7EFA90; +0x888`; `0x804B40` tests `[a1+40]` (=+0x28) and schedules via `sub_7F7380`; `0x804C40`/`0x804CC0` read `[this+10]` dwords (=+0x28) for `+187` byte / `+28` pointer. **`+0x1C` name field was not inspected this pass.**

### 1.5 Raw call-target scans (METHOD / COVERED / NAMES)

- **Slot-29 calls** (`call dword ptr [reg+0x74]`): patterns `FF {50,51,52,53,56,57} 74` + `FF {90,91,92,93,96,97} 74 00 00 00` (12 encodings) → 8 matches: `0xFB0AED` (sub_FAEC50), `0x1764A83` (no fn), `0x183A946` (sub_183A240), `0x122E5EA` (sub_122DF00), `0x14B76E8`/`0x14B76ED` (sub_14B7630), `0x18422A5` (sub_1842190), `0xBA8701` (sub_BA86E0). Decompiled 5 containing functions: none references `0x26A95E8`, `off_2906E10`, `dword_4DE3788`, `0x1D`, or `sub_1311470` → **none proven to call the HudMessage slot 29** (LEAD ONLY; other vtables also have ≥29 slots). Pattern `FF {50..57} 74` includes non-`/2` encodings (conservative superset).
- **Slot-44/45 calls** (`call dword ptr [reg+0xB0]` / `[reg+0xB4]`, 24 patterns): 0 matches for `B4`; 1 match `FF 52 B0` at `0x29DE1E3` which `lookup_funcs` reports "Not a function" (not shown to be code). **No direct virtual-call site found** in these encodings. **NOT COVERED:** dynamic slot arithmetic (`mov eax,[vtbl+idx*4]; call eax`), thunks, script/action dispatch, data-driven state writes, other-thread writes, non-`[reg+disp]` encodings → claim "SP never calls show" is **UNPROVEN**, not negative.
- `find_bytes("6A 1D")` (push 29, 2-byte) returned n=60+ (limit 60 reached, not enumerated); `push 0x1D` imm32 forms `68 1D 00 00 00`/`… E8` = 0. Not tied to slot-29 consumers.

---

## 2. Slot-29 registration / factory / class metadata

- **Descriptor/table entry:** static record `0x02909D50` (see §1.1), pointer stored at `0x02906E10`; no runtime "creation" of descriptor found (static data). Registry/class-info bootstrap: `sub_1A66EA0` references `off_2906E10` at `0x1A6CCE0`/`0x1A6CCEC` (plus the other class descriptor lists at `0x1A6CCD5`, `0x1A6CD03`, `0x1A6A0F2`, `0x1A6E0CB`); `sub_1A66EA0` is a large (4172-dword stack array) class-registration routine, caller `0xF72C40` (code, `fn=null` per lookup), **not decompiled in full (LEAD ONLY)**.
- **Getter:** `sub_1311470` (`push ebp; mov ebp,esp; mov eax,[ebp+8]; cmp eax,0x40; jge →0; mov eax,[ecx+eax*4]; pop ebp; ret 4`) = 64-slot getter on the registry object. `xrefs_to` n≥25 (truncated at 25: `0xF740B8`…); shared by many service lookups.
- **Registration writer:** `sub_1343390`: `arg1=slot` (arg2 in decompile); if `<0x40`: `*(registry+slot*4)=instance`; `sub_133FD00(registry,slot)`; `*(registry+0x34C)=0x1C`. **Only caller:** `sub_14F16D0` at `0x14F16FB`.
- **`sub_14F16D0`:** `sub_7F7760(); if ([esi+0x38]) { ecx=dword_4DE3788; push slot=[esi+0x34]; push instance=esi; call sub_133FC60 } else { same with call sub_1343390 }`; then `[esi+0x48]=esi`, `[esi+0x4C]=sub_14E6750`, checks bit `1<<[esi+0x34]` in `[dword_4DEEDDC+88]` → sets `[esi+0x54]=1/0`. **25+ call sites** (first 25: `0xF73843, 0x10691E3, 0x1158284, 0x118B627, 0x119DAE8, 0x1247184, 0x1280983, 0x1298DE3, 0x141FEB9, 0x14CC707, 0x14D6703, 0x14F1943, 0x1505F3B, 0x15C0E33, 0x162BB13, 0x169E683, 0x16AB9F5, 0x174E7B0, 0x1771447, 0x17B48B7, 0x181A1E3, 0x1847407, 0x1873E23, 0x18A67F3, 0x18E4E43`). The HudMessage one is **`0x1280983` inside `sub_1280980` (vtable slot 30)**.
- **Registry object:** `dword_4DE3788` (`mov ecx, dword_4DE3788`) — 64-entry table at `+0x00..+0xFF`, per-slot hold/release list at `+0x100..` (`sub_133FC60`/`sub_133FD00`), field `+0x34C`. `xrefs_to` n≥40 (truncated): mostly one-slot getter thunks `sub_F740B0`… and `sub_F816E0`, `sub_F884B0`, `sub_F9F880`, `sub_FA4730`… which also call `sub_1311470`. Static pointer init not traced (LEAD).
- **Ctor registration chain (CONFIRMED static):** descriptor `0x02909D50` → `+0x30` factory `0x012B1870` (thunk) → `0x012AF6A0` ctor (sets vtbl `0x026A95E8`, listener vtbl `0x026A9108`, handler `[+0x60]=0x012AD960`, `[+0x34]=29`) → slot 30 `0x1280980` → `sub_14F16D0` → `sub_1343390(dword_4DE3788, instance, 29)` → **`*(dword_4DE3788 + 29*4) = instance`**. Who invokes ctor/slot 30 is outside this chain (class factory consumers not traced) — UNPROVEN.

---

## 3. HudMessageEvent / emitters / queue consumer

### 3.1 Class descriptors located by raw pointer scan (all CONFIRMED static bytes; `xrefs_to` on those strings returned n=0 — see negative note)

`xrefs_to` on `0x02686124, 0x02686138, 0x026A727C, 0x02709198, 0x02686AA0, 0x026C1408, 0x0271FA44, 0x0268A748` = **0 each**. Reason: these are only referenced from raw descriptor/registry data that IDA has not typed as data references; `find_bytes` on the LE pointer finds them (non-empty in same session: `setText` 0x0268CB58 had 7 xrefs incl. `0x12AD853` in slot-29 update). **METHOD/COVERED/NAMES:** xrefs_to over whole IDB on these 8 VAs; `find_bytes` over loaded image for each 4-byte LE pointer; the names are the string literals from `ida-recon.md` §5 (re-read via `get_string`, all matched except `0x028916B8` / `0x027BE960` which return null/"(" as ASCII). Absence of xrefs is an IDA data-typing artifact here, **not** evidence of no use.

| name (string VA) | descriptor base (name at +0x0C) | id (+0x14) | size (+0x18) | factory (+0x30) | desc ptr stored at |
|---|---|---|---|---|---|
| `HudMessageComponent` (`0x026A727C`) | `0x02909D50` | `0xA4B32F01` | 0x90 | `0x012B1870` | `0x02906E10` |
| `HudMessageEventSeed` (`0x02686124`) | `0x0289DDC8` | `0x555C1E47` | 0x14 | `0x00FD5060` | `0x02897F50` (`off_2897F50`) |
| `HudMessageEvent` (`0x02686138`) | `0x0289DD68` | `0x1F1C0A0B` | 0x1C | `0x00FE4B00` | `0x02897EBC` (`off_2897EBC`) |
| `HudMessagesWidgetFireComponent` (`0x02709198`) | `0x02A4B088` | `0x730B6223` | 0x5C | `0x01985290` | `0x02A483F4` (`off_2A483F4`) |
| `HudNotificationBarFireComponent` (`0x02686AA0`) | `0x0289B6A8` | `0xA92E17F2` | 0x8C | `0x00FFA920` | `0x028968DC` (`off_28968DC`) |
| `CriticalMessageShowMessageUIEvent` (`0x026C1408`) | `0x0296F068` | `0x34A52917` | 0x1C | `0x01432010` | `0x0296BA84` (`off_296BA84`) |
| `SetTextOperatorData` (`0x0271FA44`) | `0x02A922A0` | `0xFA2E9B6C` | 0x60 | `0x01B87000` | `0x02A922AC`? (ptr at 0x02A922AC; desc base inference +0x0C) |
| `MenuManager` (`0x0268A748`) | `0x028A8048` | `0x99712CA9` | 0xC50 | `0x01040A30` | `0x028A44DC` |

(Descriptor field layout verified on `HudMessageComponent`: +0x0C name, +0x10 class token `0x5028334A` (same on all components), +0x14 id, +0x18 size, +0x2C `0x7FFF7FFF`, +0x30 factory. Events have `+0x00` base-descriptor pointer instead of zeros, e.g. HudMessageEvent `+0x00=0x02897EC0`.)

### 3.2 Emitter candidates (LEAD ONLY; no direct caller proven)

- **`HudMessageEvent` builder `0x00FF0B00`** (in `off_2897EBC`-registered class): allocates via `sub_A38120(off_2897EBC, a2)`, copies fields `+0x08` wchar_t* (`sub_406A40`), `+0x0C` float, `+0x10` via `sub_A275A0`, `+0x18` byte. Field layout **matches** what slot-29 handler `0x12AD960` reads from `a2` (`+8` string, `+12` dword/float, `+16`, `+24` byte) → **CONFIRMED static shape match** (LEAD on actual invocation). `xrefs_to(0xFF0B00)` = 1 data ref only: `0x02689E80` (inside a vtable) → it is a virtual method of a manager/interface class; no direct call sites.
- **`HudMessageEventSeed` builder `0x00FD50B0`**: `sub_A38120(off_2897F50, a1)` + `sub_743070(v2,a2)`; `xrefs_to` = 1 data ref at `0x02688D84` (vtable).
- **`HudNotificationBarFireComponent` builder `0x00FD12F0`**: `sub_A38120(off_28968DC, a2)` + `sub_14F1690`; `xrefs_to` = 1 data at `0x026898DC` (vtable). Getter of descriptor list `sub_FC8150` returns `off_28968DC`.
- **`CriticalMessageShowMessageUIEvent` builder `0x01432090`**: `sub_A38120(off_296BA84, a2)` + `sub_1431F80`; copies `+8` float, `+0xC` dword, `+0x10` via `sub_A275A0`, `+0x18` byte; `xrefs_to` = 1 data at `0x026C3590` (vtable).
- **`HudMessagesWidgetFireComponent` builder `0x019852F0`**: `sub_A38120(off_2A483F4,a1)` + `sub_14F1690`; `xrefs_to` = 1 data at `0x0270ABAC` (vtable).
- **Missing link:** the owning manager vtables (bases containing entries `0x02689E80`, `0x02688D84`, `0x026898DC`, `0x026C3590`, `0x0270ABAC`) and their dispatchers/call sites were not resolved → **emitter = UNPROVEN** (builder functions exist and are reachable only virtually; nobody shown calling/wiring them to slot-29's `+0x60` handler).
- **Handler binding:** `[HudMessageComponent+0x60] = 0x12AD960` (ctor `0x12AF6EE`). No code reads/calls `[obj+0x60]` found in the three decompiled methods; the caller of `0x12AD960` is not identified in IDA (0 code xrefs; only the ctor data write). **UNPROVEN link: event → handler.**

### 3.3 Event queue (`dword_2ABEAC4`) — separate from HUD proof

- `sub_450EA0` allocates `dword_2ABEAC4` via `sub_4061F0(72,4,...)` and inits two critical sections (`sub_AC70E0(v1+8)`, `sub_AC70E0(v1+36)`), also `__IMPORTANT dword_2AC1F64 = off_1E5CBD0`; only code caller `sub_47F950` (0x47FA64).
- `dword_2ABEAC4` xrefs: 19 total (see list): `sub_450EA0` (init), `sub_45C130`, `sub_649F80/FA0/FC0/FE0`, `sub_64A000/020/050`, `sub_64D860/890/8C0`, `sub_664570/680/950/A00/D70`, `sub_66B3D0`.
- `sub_649FE0(this,a2)` = `sub_4545A0`; `sub_4545A0` enters CS at `this+8` (`sub_D587F0`), `sub_4526A0(dword_2ABEAC0)`, `sub_434DF0(a2,a3)`, appends to a 4-byte-element vector (`+0/+4/+6`, grow `sub_A09AB0`), leaves CS (`sub_AC6580`). `xrefs_to(0x649FE0)` n≥25 (limit 25; callers `0x41E921…`, `0x44AF28`, `0x50561F`, `0x57A3FA`, `0x5A6120`…). `sub_64A000` = `sub_44B090(dword_2ABEAC4, this, a2, a3)`.
- `sub_796470` / `sub_796370`: operate under lock `&unk_2AC36B0` (`sub_826410`/`sub_826580`/`sub_8263C0`/`sub_826310`); `sub_796370` stores a caller pointer into a container via `sub_792BB0`. No connection to HudMessage components/events found in this pass (LEAD ONLY).
- **Not proven** that `dword_2ABEAC4` carries `HudMessageEvent` objects to slot-29 handler; queue path remains a separate, unlinked lead.

### 3.4 `sub_45C130` / anchor rejection

- **`0x0045C130`**: rejected as required. Static facts: code at `0x45C130` begins `8B 0D C4 EA AB 02 E9 85 99 FF FF` (mov ecx,dword_2ABEAC4; jmp …); decompile shows `alloca(6184)`, `v2 = dword_2ABEAC4` (=queue) and vtable dispatch across many objects; xrefs list shows it shares `dword_2ABEAC4` with 18 other queue helpers. Task-card live fact: multi-TID step pool, ~19 TIDs live. → **NOT a safe single-owner anchor.**

---

## 4. Safe UI/Flash/main-thread per-frame anchor

- **`_WinMain@16` = `0x406D10`** (size 0x3A8). `xrefs_to(0x47B900)` = **1: `0x40704D`**. `xrefs_to(0x470B00)` = **1: `0x47B931`**.
- Chain read: `_WinMain@16` calls `sub_87DCE0` at `0x406F22` (engine run, 4 args — the actual game run call); after it returns, `_WinMain` runs teardown at `0x406F27..0x4070B3` ending `call __exit`. **`call sub_47B900` at `0x40704D` is in the post-run teardown block** (after `call sub_8713D0`, `sub_406AE0`, `sub_463020`, `sub_405630`, `sub_405100`), not in a loop. `sub_47B900` itself calls `sub_470B00` once at `0x47B931` (guarded by `[esi+0x43]==0`), then `sub_A114F0(&esi+0x48)`.
- Prologues: **`sub_47B900`** (0x3F bytes): `8B 0D FC EB AB 02 8B 01 8B 50 08 56 FF D2 8B 35 00 EC AB 02 8D 4E 3C C6 06 01 C6 46 3A 00 E8 8D BC 39 00 FF 05 88 96 DD 04 …` (no `push ebp`; entry `mov ecx,[2ABEBFC]`, `mov eax,[ecx]`, `call [eax+8]`; `__thiscall`-less/cdecl style, args unused). **`sub_470B00`** (0xF31 bytes): `55 8B EC 83 EC 20 53 56 8B F1 8B 56 48 57 8D 86 88 03 00 00 50 8B 42 04 8D 4E 48 FF D0 …` (`push ebp; mov ebp,esp; sub esp,0x20; push ebx; push esi; mov esi,ecx; …`).
- Because `sub_47B900`/`sub_470B00` sit on the WinMain **teardown** path (not per-frame), **no safe UI/Flash/main-thread per-frame anchor found** in this pass. `sub_87DCE0` (call at `0x406F22`) is the unexamined main-run entry (LEAD ONLY, not traced).
- **Single-owner UI/Flash thread:** not proven statically. Thread-creation sites (`CreateThread`/`_beginthreadex` imports) and thread-name strings were not enumerated in the time-box → **no statically proven single-owner UI/Flash thread; "no safe anchor found"**.
- `_WinMain` entry bytes at `0x406D10` not captured beyond disasm; `sub_470B00` callees not enumerated.

---

## 5. Does SP ever show slot 29? Alternatives

- **Show proof:** not found. Slot 44 `0x01522250` has 0 code xrefs and no `call [reg+0xB0]` sites were found; its only path is virtual dispatch, and the only state-6 setter with direct callers is `0x804B40` (slot 21; 11 generic callers) which sets state 6 without calling show. A state-6 hidden live instance is therefore consistent with generic UI code having set slot 21's state to 6 (e.g., at hide/unload) and SP never dispatching slot 44. This is **corroborating, not proof** of "SP never shows slot 29" → **UNPROVEN** (families not covered: dynamic slot arithmetic, script/action dispatch, data-driven state writes, other threads).
- **`HudNotificationBarFireComponent`** (desc `0x0289B6A8`, id `0xA92E17F2`, size 0x8C, factory `0xFFA920`, descriptor list `off_28968DC`, builder `0xFD12F0` (vtable-only ref at `0x026898DC`)): viable alternative component, but its instance lifecycle/visibility is not proven (no direct callers of builder; virtual dispatch only). **LEAD ONLY.**
- **`CriticalMessageShowMessageUIEvent`** (desc `0x0296F068`, id `0x34A52917`, size 0x1C, factory `0x1432010`, list `off_296BA84`, builder `0x1432090` (vtable ref at `0x026C3590`)): event object with fields at +8/+12/+16/+24; no direct caller found → **LEAD ONLY**.
- **`HudPresentFeedback`** (`ci 0x028916B8` per task): string ptr found only at `0x0288F678`, inside an array of pointers to strings (`0x0288F66C` region → 0x02891598, 0x028915F8, 0x02891658, …); **no 0x60-byte class descriptor** located for it in this pass. **UNPROVEN** (needs descriptor scan / class-info lookup).
- **`FireData` SWF decode** (descriptor id `0xAF43CA83`, `ci 0x027BE960`): `ci 0x027BE960` string ptr found only at `0x027BE050`; bytes at `0x027BE044..0x027BE0A4` are `08 E0 7B 02 00 00 00 00 00 00 00 00 00 00 00 00 60 E9 7B 02 …` — not a 0x60-byte class descriptor; descriptor `0xAF43CA83` not located. **SWF decode UNPROVEN.**
- **Object fields noted:** `+0x64` queue (ptr +0x64, u16 count +0x6A) read/written by `0x12AD750`/`0x12AD960`/`0x12AD870` **without any lock call** (M13-044 consistent, static); `+0x28` is the Flash/UI context pointer used by slot 30 and state methods (see §1.4); `+0x1C` name pointer not inspected.

---

## 6. Verdict summary

| Item | Verdict |
|---|---|
| HudMessageComponent descriptor `0x02909D50` / id `0xA4B32F01` / vtable `0x026A95E8` / listener vtbl `0x026A9108` | **CONFIRMED static** |
| slot map: 29 update `0x12AD750`, 44 show `0x1522250`, 45 hide `0x1522290`, 18 timer `0x12AD870`, 21→state6 `0x804B40`, 26→state7 `0x804CC0`, 23→state3 `0x7EFAD0`, 30 register `0x1280980`, 28 `0x12809E0` | **CONFIRMED static** |
| ctor `0x12AF6A0` code shape; thunk `0x12B1870`; descriptor +0x30 pointer at `0x02909D80` | **CONFIRMED static** (neither defined in IDB) |
| registration chain ctor→slot30→`sub_14F16D0`→`sub_1343390(dword_4DE3788, instance, 29)` → `[registry+29*4]` | **CONFIRMED static** |
| getter `sub_1311470` 64-slot; `sub_14F16D0` 25+ call sites; `sub_1343390` only caller `sub_14F16D0` | **CONFIRMED static** |
| state field `+8` writers enumerated (vtable methods + direct callers above) | **CONFIRMED static** for listed methods; script/data-driven/other-thread families **NOT COVERED** |
| Direct `call [reg+0xB0/B4]` for show/hide | none found in scanned encodings; **sp "never shows slot 29" = UNPROVEN** |
| HudMessageEvent/HudNotificationBar/CriticalMessage builders | found as virtual-only functions (vtable refs), descriptor ids/sizes read; **emitter = UNPROVEN** |
| event → `0x12AD960` handler (`[obj+0x60]`) | **UNPROVEN** (no reader/caller of +0x60 found; no code xref to handler) |
| safe UI/Flash/main-thread per-frame anchor | **none found** (`sub_47B900`/`sub_470B00` are WinMain teardown path, not per-frame; `0x45C130` rejected; single-owner UI/Flash thread unproven) |
| `HudPresentFeedback` ci `0x028916B8`, `FireData` id `0xAF43CA83`/ci `0x027BE960` | **UNPROVEN** (no descriptors located; `0x027BE960` pointer in non-descriptor data) |

**Remaining UNPROVEN links (exact missing proof):**
1. Who invokes constructor/factory `0x012B1870` / vtable slot 30 on the `HudMessageComponent` descriptor (class-factory consumer call chain from `off_2906E10`).
2. Who calls `[HudMessageComponent+0x60]` (`0x12AD960`) and from which event/queue/thread.
3. Which real emitter (if any) constructs and sends `HudMessageEvent`/`HudNotificationBarFireComponent`/`CriticalMessageShowMessageUIEvent` — requires resolving owner vtables containing `0x02689E80`, `0x02688D84`, `0x026898DC`, `0x026C3590`, `0x0270ABAC` and their call sites.
4. Whether any code path dispatches slot 44 `0x1522250` on the slot-29 instance (dynamic slot arithmetic / script/action/data-driven/other-thread writes not swept).
5. A statically proven safe single-owner UI/Flash/main-thread per-frame anchor (trace `sub_87DCE0` at `0x406F22` and enumerate thread entry points; `sub_47B900`/`sub_470B00` are teardown; `0x45C130` rejected).
6. `HudPresentFeedback` and `FireData` class descriptors (ids `0xAF43CA83` etc.) and SWF decode path.

## CHANGES
- Created `work\phase5\re\HUD-DISPATCH-SEAM.md` (this file). No other file written. No IDB mutation/save; no `define_func`; no binary edits; no game launch.

## VERIFY
- All VAs/bytes above were read directly from IDB session `6d0929da` via the named tools; re-check with `get_bytes(0x02909D50)`, `get_bytes(0x026A95E8)`, `decompile(0x12AD960)`, `xrefs_to(0x1522250)`, `find_bytes("70 18 2B 01")`.
- Non-empty returns observed: `xrefs_to(0x804B40)` n=73; `find_bytes` descriptor pointer n=1 vs `68 1D 00 00 00` n=0; `decompile` text for all listed functions.
- No IDB save was performed; session left to idle TTL.

## OPEN
- PM should supply/confirm `work\phase5\re\NATIVE-ARCH-PLAN.md` and phase4 HUD reports (missing in this checkout).
- No safe UI/Flash anchor found within the 20-minute static time-box; follow-up needs `sub_87DCE0`/thread enumeration and resolver work on the owner vtables in §6.
