# Missions / puppet credit / notoriety / fast travel / economy / locks: static RE (2026-11-27)

`status: evidence + design, no code` · binary SP `AC4BFSP.exe` (imagebase 0x400000), IDA session `76541c37` (private copy
`D:\AC4-RE\ida-sp2`) · MP `AC4BFMP.exe`: the shared session `a779cbe8` was **gone** when I ran `idb_list`, so I opened a
private copy `D:\AC4-RE\ida-mp-heavy\AC4BFMP.exe.i64` (session `754dc8cd`, read-only use, no renames).
I renamed nothing in either IDB, so every address is recorded here.
Tags: **VERIFIED** means quoted from decompile or disasm today. **UNVERIFIED** means a hypothesis or lead, not fact.

Prior artifacts I re-read and build on (not re-derived): `mission-manager-map.md`, `objective-identity.md`,
`objectives-source.md`, `objective-event-payload.md`, `guard-perceive-puppet-design-2026-11-27.md` §A2/A3,
`IDB-2026-10-29/names.md` (GetHuman chain), `ship-health-selector.md`. Hash names come from `ops/tools/known.py`
(AC4Tweaker 820k, bundle present) and, where the dictionary misses, from `zlib.crc32(name)` computed and compared.

---

## Q1. Missions and objectives (I-341, I-914)

### 1.1 Already proven (from the docs above, re-checked only where quoted)
* MissionManager singleton: `dword_2AC1E8C`, getter `0x61EDC0`, init `0x632BF0`, teardown `0x628510`.
* The only writer of the bound mission is `0x6288B0` (MM `+0x12C/+0x124/+0x128`), called by activation `0x62ABE0`.
* Current objective = `sub_623C90(MM)`, which returns the first entry with `entry+0x18 != 0`, i.e. `entry+0x14`
  (instance `+0x20` array, count `+0x26`).
* Objective rebuild is bracketed by MM `+0x131` bit1 in `0x62A930`.
* **The union to transmit** (objective-identity.md §4): `{u64 mission_id = sub_9F0B50(instance); u64 objective_id =
  sub_9F0B50(objective)}`. `0x9F0B50` is lookup-only (`push 1; push 0; push ecx; mov ecx, offset unk_4DD9824; call
  sub_A200D0`). Ids being equal on host and guest is UNVERIFIED and needs a two-process probe.
* `OBJECTIVE_START/STOP` (bus `dword_4DD2FE0`, finaliser `0x9CD110`) carry a pointer and a small code, not ids. They
  are a timing signal only.

### 1.2 New today: the condition model, i.e. how an objective step becomes "done" (VERIFIED)
A mission condition latches a **byte at `+0x10`**, and the step logic reads it through a frame-cached evaluator:
```c
// 0x5D0A50  MissionConditionBase::IsSatisfied(force)   (vt 0x1E54030 family)
  v3 = sub_45C1C0();                         // frame stamp
  if ( a2 || *(this + 10) != v3 ) { (*(*this + 56))(this); *(this + 10) = v4; }   // vt+0x38 = Evaluate
  return *((_BYTE *)this + 16);              // +0x10 = satisfied
```
```asm
; 0x495D50  (AssassinationCondition vt slot 16, Reset)     mov byte ptr [ecx+10h], 0 / retn
; 0x1043420 (slot 17, Activate)  mov byte ptr [esi+10h],0 ; call sub_7B0BA0 ; push eax ; call sub_777350  (subscribe)
; 0xFFCCB0  (slot 18, Deactivate) sub_777360(sub_7B0BA0())                                              (unsubscribe)
```
For **AssassinationCondition** (vt `0x26908D8`), slot 14 (= vt+0x38, Evaluate) is `0x1426100`, a 1-byte `retn`.
Evaluate is therefore a no-op, and **`+0x10` is a pure latch set by the event handler** `0x1055E70` (`*(this+16) = 1`).
So host-side, writing `+0x10 = 1` sticks for event-driven conditions. For conditions whose Evaluate recomputes (zone,
distance), a write is overwritten the next frame. Which classes recompute is UNVERIFIED per class (U-Q1c).

### 1.3 Advance / complete path, as far as read
`condition +0x10` → step evaluator (`MissionStep` vt `0x1E59640`, slots 16–24: `0x631B30 … 0x630310`) → mission-script
node state `= 6` and `OBJECTIVE_STOP/START` (`0x1601260`, `0x164E4A0`, `0x16014F0`) → MM objective list rebuild
`0x62A930`. The step-side reader of `+0x10` (which slot calls `0x5D0A50`) is **not** quoted today: UNVERIFIED (U-Q1a).

### 1.4 Guest trigger volumes
* `MissionZoneCondition` exists (vt `0x1E529E0`, class id 501807086). I read its slots for `GetPlayer` (`0x70E810`) or
  `sub_54D4D0` callees: none in the overriding slots (0,2,3,5,7,12,16,17,24,25,28,30,40,42,43,45). Its Evaluate
  override was not identified. So **which entity a zone condition tests is UNVERIFIED** (U-Q1b).
* What follows from the code: the guest is a full SP game. Its own MissionManager evaluates its own conditions against
  its own player, so a guest-side trigger advances the **guest's local** mission. That is divergence, not routing.
* **Design (follower):** the guest never acts on its own mission progression. It sends
  `TRIGGER{cond_id = sub_9F0B50(cond)}` to the host only for condition objects it can name, and the host decides.
  Host-side satisfy:
  * event-latch conditions (AssassinationCondition and kin): write `+0x10 = 1` on the matching live condition, main thread;
  * recomputing conditions (zone): this needs a puppet-aware Evaluate detour. It is not designed until U-Q1b is read.

### 1.5 MP (AC4BFMP, session 754dc8cd)
* Strings present: `MissionManager` `0x1417B5C`, `OBJECTIVE_START` `0x1407C00`, `OBJECTIVE_STOP` `0x1407C48`,
  `AccomplishmentEvent` `0x14234F0`. MP objectives are **game-mode extra objectives** in `GameInfo`
  (`[GameInfo::SetcurrentExtraObjective]` `0x13AC050`, `COOP_EXTRAOBJECTIVE_*` `0x13AC600…`, `GBrick_Score::
  ProcessExtraObjective` `0x13DA670`).
* **Negative: no MP RPC names a Mission or Objective — NEGATIVE (method-solid within scope).**
  METHOD: `find_regex "^(S2C|C2S|M2R|R2M|S2A|A2S)_"` over the MP strings cache (80,077 strings) returned 78 RPC names;
  I read all 78. Positive control: the same family returns `S2C_NotifySetTimeOfDay`, `M2R_UpdateScore`, `S2C_GivePickup`.
  COVERED: AC4BFMP, prefixed RPC names. NAMES: the 78 (examples above; `C2S_ExtraTargetKilled`, `C2S_NotifyDamageKill`).
  SKIPPED: unprefixed messages, property replication of `GameInfo` fields (how EOB state reaches clients), and MP code.
* Leads for other items: `S2C_NotifySetTimeOfDay` (I-344), `S2C_GivePickup` (loot).

### 1.6 Implementation plan Q1 (flags default 0)
| flag | side | thread | wire | action |
|---|---|---|---|---|
| `coop.mission.mirror` | host→guest | host: per-frame hook, read only when MM `+0x131 & 2 == 0` | `MISSION{u64 mid,u64 oid,u8 mmflags(+0x130)}` on change, 1 Hz keepalive | guest: HUD/log only (no write, no save) |
| `coop.mission.route_trigger` | guest→host | guest main | `TRIGGER{u64 cond_id,u8 kind}` | host: latch `+0x10=1` only for event-latch classes |

Oracle (written before code):
* PASS `[MIS] host mid=%016llx oid=%016llx` and on the guest `[MIS] guest-mirror mid=… oid=… match=1` within 2 s of
  every host `OBJECTIVE_START`.
* Negative control: with the flag 0 the guest logs no `[MIS] guest-mirror` line, and a forced `oid` corruption on the
  wire gives `match=0`.
* Id-equality probe (U-4 from objective-identity): both processes log `sub_9F0B50` of the same mission at the same
  story point. PASS = equal 64-bit values.

---

## Q2. Puppet actions the engine does not credit

### 2.1 `0x1002087`, post `0x6F` (VERIFIED: what it is)
```asm
1002070 call sub_1B38BF0          ; query(&found,-1,0x22,…) on [esi+20h]
1002087 call sub_70E810           ; GetPlayer(found+0x5C)
100208f cmp ecx, eax / jnz        ; found == player
1002093 push edi / push ecx / call sub_17114C0 / test al,al / jz   ; hostile
10020a1 push ebx(0) / push 6Fh / call sub_1135B40
```
* `sub_1135B40(type,arg)` allocates a 20-byte event (`sub_1135640`, pool `dword_2AC1FBC` under
  `EnterCriticalSection(unk_2AC1FCC)`). Its ctor `0x1432B10` sets vt `0x26C36B4`, `+8 = type`, `+0xC = arg`, and the
  event is queued to the global `Channel` (`sub_712390`, `dword_2AC2708`, vt `0x1E5CBD0` = class `Channel` in
  class-info-map).
* The event class is **`AccomplishmentEvent`**. GetClassInfo `0x1423400` returns `off_2962CB8`, whose name record
  `0x296BD28` holds `0x4836F507` at `+0x10`, and `crc32("AccomplishmentEvent") = 0x4836F507` (computed). Its type
  enum is a `{u32 value, u32 crc}` table at `0x2961xxx`. The entry at `0x2961560` is `{0x6F, 0xC9A39FA4}`, and
  `0xC9A39FA4` = **`AAE_PlayerKilledNPCInSmokeBomb`** (known.py). Control: `{0x1E6, 0x9BFD311C}` =
  `AAE_PlayerFastTravel`. Neighbours: `0x68` = `AAE_KillStreak_Exit` (the special case at `0x1135B49 cmp ebx,68h`
  delays it by 100), `0x1B` = `AAE_PerformedLoot`.
* So query `0x22` returns the **smoke-bomb source**. This is consistent with the name, but the semantics of
  `sub_1B38BF0` are not read: UNVERIFIED.
* **Consumers:** `cmp [reg+8],6Fh` (7 reg forms) gives 0 hits. `cmp reg,6Fh` gives only CRT printf/scanf (`__output_l`,
  `__winput_l`, …) plus `sub_E05CC0` (MAC address code) and `sub_ACA260`. So nothing compares against the immediate:
  consumers are data-driven (an accomplishment monitor matches the enum value from data). Candidates by class:
  `AccomplishmentManager` (vt `0x1E53640`), `AccomplishmentQuantityMonitor`, and `MissionAccomplishmentEventCondition`
  (vt `0x2683868`, the mission condition on accomplishment events). The binding is UNVERIFIED (U-Q2a).
  **Negative "no code tests 0x6F as an immediate": NEGATIVE.** METHOD: find_bytes literal families listed. COVERED:
  SP image. NAMES: 6+9+1 hits listed. SKIPPED: compares via table or jump-table index, and `sub_ACA260` body.
* **Verdict:** 0x6F is an achievement/stat counter, not notoriety, XP or story progress (the name says so; the consumer
  is unproven). **Recommendation: do not post it on the host for puppet kills.** It would credit the host's
  accomplishment for the guest's action. The guest's own engine posts it for the guest's own smoke kills. Flag
  `coop.credit.aae6f` default 0, exposed only if a 100%-sync optional objective turns out to be bound through
  MissionAccomplishmentEventCondition (U-Q2a).

### 2.2 `0x1055EA0`, AssassinationCondition (VERIFIED)
* The listener is bound in `0x106BFD0`: `+48 = off_2695174, +52 = this, +56 = sub_1055E70`. Slot 0 of `0x2695174` is
  `0x123AA70`, `return -309237353` = `0xED916997` = `crc32("AssassinationInfoEvent")` (computed; class-map vt
  `0x26F6B78`, size `0x18`).
* **Event layout (VERIFIED from the emitter `0x1605240`):** allocate `sub_10291A0()` (24 bytes, same pool and CS
  `unk_2AC1FCC`), then
  `ecx=ev; call sub_1541930` writes **`+0x08` = assassin handle** (`add ecx,8; xchg eax,[ecx]`) and
  `call sub_7F3670` writes **`+0x0C` = victim handle** (`add ecx,0Ch`). Then `mov dword ptr [edi+10h], 3Eh` sets
  **`+0x10` = kind**, and the event is posted with `push sub_7B0BA0(); mov ecx,edi; call sub_64D890`. `sub_64D890`
  takes `EnterCriticalSection(dword_2AC1FA0)`. The other emitters are `0x103CFA0, 0x12A2DD0, 0x1459411(no func),
  0x1570EE0, 0x1605380, 0x17381B0, 0x1ABD8F0`.
* The handler accepts `(assassin+0x9C & 0x1F8)==0x78 && this+44==12` or `assassin == GetPlayer && sub_1A64310(kind)
  == this+44`, plus the target compare `vt+92(this) == victim`, and then sets `+0x10 = 1` (latch, §1.2).
* **Design (recommended):** host-side synthesis plus a puppet-aware handler.
  1. Guest: hook the post. A 5-byte detour at `0x64D890` (`55 8B EC 56 8B F1` → whole instructions `55`,`8B EC`,`56`,
     `8B F1` = 6 bytes), filtered on `*(ev) == 0x26F6B78` and `assassin == local player`, sends
     `ASSN{victim net id, u32 kind}`.
  2. Host main thread: `ev = sub_10291A0()`, assign the **puppet** handle (`puppet+0xC8`) at `+8` and the victim handle
     at `+0xC`, set `+0x10 = kind`, `sub_64D890(ev, sub_7B0BA0())`.
  3. Host: a detour on `0x1055E70` that, when `assassin == puppet`, evaluates the same two compares (`vt+92` target,
     `sub_1A64310(kind) == this+44`) and sets `+0x10 = 1`.
  * Why the puppet handle and not the host player's: NotorietyManager also listens to AssassinationInfoEvent (§3.1,
    `0x124C640`) and credits only `kind&7 == 1` assassins. Using the player handle would raise the host's
    notoriety and credit every other listener (6 callback vtables: `0x2690760, 0x2695174, 0x26A5B1C, 0x26A6394,
    0x26CF860, 0x2719E98`) as if the host acted. The puppet handle keeps the credit scoped to the patched handler.
    The puppet's `+0x9C` kind is UNVERIFIED (U-Q2b). Read it live once (`[ASSN] puppet kind=%u`).
* Oracle:
  * PASS `[ASSN] host cond=%p latched=1 victim=%08x` and the host HUD objective advances.
  * Negative control: the flag is off, or a victim that is not the condition's target, gives `latched=0`.
  * Guard: no `[NOTO]` meter change on the host for the synthetic event.

### 2.3 `0x101CCC2`, ConflictLoopManager treats the puppet as an NPC (VERIFIED mechanism, effect UNVERIFIED)
```c
// 0x101CCA0  (delegate at ConflictLoopManager+0x34, registered into +0x24 at 0x102E347; that site is in no function)
  if ( *(a2+8) != 9 ) return sub_A014A0(*(this+28), dword_4DE43FC, 0);
  v3 = entity(a2+12);
  if ( !world || v3 != GetPlayer(world) ) { sub_1014FD0(v3); return sub_A014A0(*(this+28), dword_4DE43FC, 0); }
// 0x1014FD0: sub_A00CB0(*a1, dword_4DE4490, 0) then loop the entity's message handlers (sub_9F6260 / v5[12])
```
* Message ids: `dword_4DE4490 = sub_9F17B0(0x32D6193E)` (entity message) and `dword_4DE43FC = sub_9F17B0(0x067A5C91)`
  (manager statechart). Both are set in `0x1002E40`. **Neither hash is in the dictionary** (known.py: 0 hits).
* What the code proves: for a type-9 manager event about the puppet, the engine **sends message 0x32D6193E to the
  puppet entity**, and it does the same for every other NPC. Nothing in `0x101CCA0` or `0x1014FD0` kills, despawns or
  damages directly: those bodies only dispatch messages.
  **Negative "no direct kill/despawn": NEGATIVE within scope.** METHOD: decompile both. COVERED: their bodies.
  NAMES: `0x101CCA0, 0x1014FD0, 0xA00CB0, 0x9F6260, 0xA01070`. SKIPPED: the handler set for 0x32D6193E (aliases at
  `0x4E17244/0x4E17318` from `0x17146D0`, `0x4E1BB0C/0x4E1BBE0` from `0x1807F60`, `0x4E2444C/0x4E24528` from
  `0x1945B30`, `0x4E18F24/0x4E18FF8` from `0x1786BE0`). Those handlers decide the effect (U-Q2c).
* Risk: if a handler of 0x32D6193E pulls the receiver out of conflict or changes its AI state, the puppet's AI is
  disturbed. The co-op puppet should already ignore AI-driven state (driven pose). Live check:
  `[CLM] msg 32D6193E -> puppet` count against puppet state changes.
* Recommendation: no patch. Add a counter probe (flag `coop.probe.clm`, default 0): detour `0x1014FD0` (prologue
  `55 8B EC`) and log when `a1 == puppet`. PASS for "harmless" = zero puppet pose or AI state changes within 1 s after
  each log line over 10 events.

---

## Q3. Notoriety (I-346), fast travel (I-348), economy (I-347)

### 3.1 Notoriety (VERIFIED core)
* **NotorietyManager singleton `dword_4DECBE0`.** Written once at `0x127B422` in ctor `0x127B0E0` (`mov
  dword_4DECBE0, esi`). vt `0x26A6B60`, GetClassInfo `0x1238E60 → off_28FB684 → 0x28FF538`, name ptr `0x26A3F10` =
  `"NotorietyManager"`.
* Fields:
  * `+0x23C` (572) = system enabled (`sub_126F910` setter);
  * `+0x23B` (571) = event-firing mode;
  * `+0x179` (377) = flag;
  * `+0x0C` = meter object, class UNVERIFIED. It holds `+0x188 = 0xBC` level / `+0xC4` meter for type 1 and `+0xD8`
    level / `+0xE0` meter for the other type.
* **Setter (VERIFIED call shape from ActionNotoriety execute `0x127F100` / undo `0x127F180`):**
  `sub_126FAC0(this=NotorietyManager, int level, int meter, bool flag, int meterType, 1, 1)`. It calls
  `sub_13CA0D0(level,type,…)` (writes `+0xBC` or `+0xD8`) and `sub_13CEB80(meter,type)` (event-posting, fires
  `NotorietyEvent` via `sub_1266870` → `sub_649FE0(ev, mgr+504)`) or `sub_138FAA0` (plain write).
  Getters: `sub_1239030(type)` = level, `sub_1238F40(type)` = meter (returns 0 when disabled).
* **Two meter types exist.** With type 1 and level 0, `sub_13CA0D0` walks the `+0x100` array and calls `sub_79B920(4)`.
  That matches DWARF `UnspawnAllNotorietyShips`, so type 1 = naval (UNVERIFIED label). The **backlog line "no on-foot
  notoriety in AC4" is contradicted**:
  * SP has `NotorietyMissionStepPosters` (vt `0x2708B98`), strings `"Increase Notoriety"/"Decrease Notoriety"`
    (`0x26BCB6C/0x26BCB80`), `NotorietyMeterDecrease`, and a second meter type;
  * the manager's death handler (below) gates on an **NPC victim on foot** (`kind&7==2`).
  * Status: **RETRACT the "no on-foot notoriety" claim → UNPROVEN-to-FALSE.** I did not read the on-foot UI.
* **Who credits notoriety (VERIFIED):** the NotorietyManager ctor binds delegates. `+0x190` is vt `0x26A6394`
  (AssassinationInfoEvent) → `0x124C640`. `+0x1A0` is vt `0x26C3D80` (event hash `0x976188FA`, not in the dictionary;
  DWARF lists `CharacterDeathEvent`: UNVERIFIED name) → `0x1276A90`. The rest are CharacterPoisonEvent `0x5ABC0BD4`
  (`0x1276C30`), CharacterLowMoraleFleeEvent `0x5ED51062` (`0x1276D00`), OddZoneEvent `0x5069AD4E` (`0x126FB60`) and
  ShipInfoEvent `0xD2633BD5` (`0x127A1F0`), with names verified by crc32.
  `0x1276A90`: `if ((killer+0x9C & 7) == 1 && (victim+0x9C & 7) == 2 …) … sub_1C00270(this+80)` (meter increase)
  unless the player AI `(*(this+576))+0x8E0` is in conflict. **The gate is the entity-kind bits, not `GetPlayer`.**
  So whether puppet kills raise host notoriety depends on the puppet's `+0x9C & 7` (U-Q2b).
* **Co-op stance (recommended):** a single host-authoritative notoriety. The host's world drives guard hostility (this
  matches guard-perceive §2.3). The guest needs no notoriety of its own for gameplay. It may mirror for UI.
  * Guest crimes: relay the guest's kills and assassinations as host synthetic events. Then decide whether they count:
    if the puppet kind is 2 they do not count, and counting them needs either kind-1 attribution (a side-effect
    risk) or a direct `sub_126FAC0` meter write.
  * Phase 1: **no sync** (flag `coop.noto.mirror=0`).
  * Phase 2: host→guest `NOTO{type,level,meter}` written on the guest via `sub_126FAC0` on the main thread, UI only.
* Oracle:
  * PASS `[NOTO] host t=%d lvl=%d meter=%d` equals `[NOTO] guest-mirror …` within 1 s.
  * Negative control: flag 0 gives the guest's own values (differ after a host crime).

### 3.2 Fast travel (VERIFIED: the call to capture)
* **The single start function is `sub_1A91BC0`** (thiscall `ecx = FastTravelEntry*`, 1 stack arg, `retn 4`, prologue
  `55 8B EC 51 53 56 57`). All three callers converge on it (`xrefs_to` = 3):
  * `0x14BAFEE` in `sub_14BAF40`, the **map UI confirm**: parses a wstring to a u64 with `sub_98FC60`, resolves the
    handle `sub_A0BDE0(byte_4DD5FA0, id)` (takes the global handle CS), finds the entry with `sub_1A98A10`, skips it if
    locked (`entry+0x1C`), then `sub_1A91BC0(entry, …)`;
  * `0x1A989EF` in `sub_1A989C0`, by **name** (`sub_1A91DC0` = wcscmp over FastTravelManager `+8` array, entry `+8` =
    wchar name);
  * `0x1AAADB8` in `sub_1AAAD80`, by **u64** (`sub_1A91E60` compares `*(entry+0x10)+0xC/+0x10`).
* Body: it writes destination refs to `dword_4E38128+0x11D8/+0x11DC` (from `entry+0xC/+0x14`). It calls
  `sub_447E70(2,14,0)`, and if the entry's world `*(entry+0xC)` != the current world (`sub_550D80`),
  `sub_447E70(256,15,0)` (world change); otherwise it calls `sub_4965E0(world, entry+0x14)` (in-world).
* `sub_1ABED30(entry, bool)` = lock/unlock (`entry+0x1C`, posts FastTravelLockChangeEvent). That is ActionFastTravel
  types 0/1 (`0x12CF540`).
* **Why I-348 missed it:** the confirm is reached from UI code (`sub_14BAF40`). It is not a slot the earlier traces
  covered, and it calls `sub_1A91BC0` directly. Which vtable or UI callback holds `sub_14BAF40` is UNVERIFIED (U-Q3a).
* Destination id on the wire: the **u64 handle id** that `sub_14BAF40` resolves (`sub_9F0B50(entry)`; content-stable by
  the same argument as objective ids, UNVERIFIED cross-peer). Fallback: the entry name wstring `*(entry+8)`.
* Plan:
  * flag `coop.ft.offer=0`. Host: a detour on `0x1A91BC0` (copy the 5 bytes `55 8B EC 51 53`) logs
    `[FT] host start id=%016llx name=%ls xworld=%d` and sends `FT{u64 id}`.
  * Guest: on accept, on the main thread, resolve `sub_A0BDE0(byte_4DD5FA0,id)` → `sub_1A98A10` → if not locked,
    `sub_1A91BC0(entry, sub_550D80())`. This mirrors `0x1A989C0`'s arg (`push esi` = its `a1`).
* Oracle: PASS when guest `[FT] guest start id=X` follows host `id=X` and the guest's world/position changes
  (`xworld` path: loading screen begins). Negative control: a locked entry gives `[FT] guest skip locked`.
* Note: the proxy-ship fast-travel crash (`fast-travel-crash-2026-11-26.md`) is a separate issue. The guest must
  despawn the proxies before calling the start.
* MP: `find_regex "FastTravel"` gives **0** hits; control `"Notoriety"` gives 16 by the same method. MP has no
  fast-travel subsystem by name (NEGATIVE for names; METHOD string regex; COVERED MP strings cache; SKIPPED code).

### 3.3 Shop / economy (VERIFIED call shape, field UNVERIFIED)
* The script API `ActionMoney` (vt `0x26938D8`), execute `0x10A8280` / undo `0x10A83E0`, operates on the owner entity's
  inventory interface (`dword_4E270C4`, built by `0x19CC060`):
  * **get** `sub_19DB9B0(type=1,&out)` (impl vt+0x10), **get max** `sub_19DB9F0(1,&out)` (vt+0x14);
  * **add** `sub_19DB360(amount,1,0,0,1)` = message `dword_4E27060` (`0x46A18B99`);
  * **remove** `sub_19DB5C0(amount,1,…)` = message `dword_4E27070` (`0xCCF03186`). Neither hash is in the dictionary.
  * case 0 = "fill to max" (`max − cur`), and `dword_4E07F84+0xB8 = 0` in cases 2/3.
  * Currency type literal `1` is used by ActionMoney. That it means reales is UNVERIFIED (U-Q3b).
* Handler table (`0x2953C20`, pairs `{msg var, fn}`): `0x4DF389C` (= remove) → `0x1411890`, which special-cases type
  `7` (`sub_19DBD80(7,…)`, then `sub_19DB520`/`sub_19DB2C0`). The mismatch with ActionMoney's type `1` is not resolved
  (U-Q3b). The money field offset is **not** located; it lives behind the interface implementor.
* MoneyComponent (vt `0x26E5888`, 0x98) listens to InventoryUpdateEvent, PlayerSpawnEvent and StealInfoEvent (DWARF,
  PS3 build; not verified in SP).
* **Recommendation: independent economies (no sync), flag `coop.econ=0`.** Reasons: the guest's save is never written
  by us, money is per save, and shared loot needs host-authoritative grants into the *guest's* inventory, i.e. a guest
  write that persists into the guest's save. That contradicts "never write the guest's save".
  * If shared loot is wanted later, use host→guest `GRANT{type,amount}` applied on the guest via `sub_19DB360` on the
    main thread (the engine's own ActionMoney path), with the guest's opt-in.
  * Oracle for that later work: PASS when guest `sub_19DB9B0(1)` after the grant equals before + amount. Negative
    control: flag 0 leaves it unchanged.

---

## Q4. Lock checks (depth ≤ 3)

Method:
* `callgraph(max_depth=3)` from each root;
* `disasm` of every node, searched for `lock `, `xchg`, `cmpxchg`, `*Critical*`, `sub_D587F0`
  (= `EnterCriticalSection(*this)`, VERIFIED) and indirect `call reg/[mem]`;
* indirect targets resolved where possible.

### `0x13905A0` GetHuman → **UNVERIFIED** (no lock at depths 0–2; depth 3 is polymorphic)
* Nodes: `13905A0 → 6F5F70 (no calls) · 7026E0 → 6FCC10 → 7CC350 (return off_27B6054)`. No lock, CS call or `lock`
  prefix in any of them.
* Indirect calls:
  * `0x6FCC22 call edx` = `vt+0x14` (class-info getter slot; in every vtable read today slot 5 is `return off_…`);
  * **`0x13905C9 call eax` = `p5->vt[18](p5,0)`**, where p5 = `*(*(AI+0x20)+0x84)+0x24` (names.md). Its class is not
    resolved. Candidate `0x1588370` (`lea eax,[ecx+10Ch]` for id 4, else `sub_52C2A0(id)`), whose
    `sub_52C2A0` loops 5 tracks calling `ctx->vt[+0x20](id)`, which is polymorphic. Unresolved, so the verdict is
    UNVERIFIED.
* Cheapest closure: a live probe logging `*(void**)p5` once (vtable) and decompiling its slot 18.

### `0x1038330` ShipGcLObj → **LOCK-REACHABLE, UNVERIFIED which primitive** (main-thread only)
* Direct nodes at depth ≤ 3 (`FA3AA0, A062A0, 80AC30, 79B5E0, 525590, 521370, 512390, 519E40, 51A8A0, A09AB0, A08C50,
  _memcpy, 101A430, 13DC6F0`) have no lock, CS or `lock` prefix.
* Indirect calls:
  * `vt+0x14` class-info getters (`0x521397`, `0x519E6C`, `0x51A8CE`, `0x101A442`);
  * `(*(comp+0xC))->vt[3]` at `0x10383EE`, per component (23 classes). `ship-health-selector.md` says it clones (not
    re-verified today);
  * **the global allocator `**dword_2AC40F0` slot `+0x14` free** (`0x1038477`, `0x103843B`, `0xA09B31`, `0xFA3AD8`)
    and alloc slots `+4/+8` (`sub_4061F0`, depth 4). These run when the inline 2-slot result array grows
    (`sub_A09AB0`) or is heap-backed.
* `dword_2AC40F0` is bound at runtime (`0x80DFB0 mov dword_2AC40F0, esi`, ctor chain `0x815F80`, Gear memory system).
  The Gear system creates its CSs with `InitializeCriticalSectionAndSpinCount` (`0xAC70E0`).
* The one heap implementation read, vt `0x1E74ED0` slot 2 = `0x814680`, does `0x81469F call sub_D587F0`
  (EnterCriticalSection). The implementation behind `dword_2AC40F0` is not statically resolved (MASTER-LEDGER also
  calls this thread a dead end).
* Consequence: under `__try`, a fault inside the allocator CS leaves it owned, the same hazard as guard-perceive §A3.3.
  Mitigation: call it only on the main thread, outside `__try`, or validate the entity first and keep `__try` only
  around the field reads.

---

## Implementation summary (all flags default 0; no `src\` edits made)
| item | flag | thread | wire | PASS log | negative control |
|---|---|---|---|---|---|
| mission mirror | `coop.mission.mirror` | host frame hook / guest main | `MISSION{mid,oid,flags}` | `[MIS] guest-mirror … match=1` | flag 0 → no line; corrupted oid → match=0 |
| trigger route | `coop.mission.route_trigger` | guest→host main | `TRIGGER{cond_id}` | `[MIS] host latch cond=%p` | non-latch class → `skip-recompute` |
| puppet assassination | `coop.credit.assn` | host main | `ASSN{victim,kind}` | `[ASSN] latched=1` | wrong victim → `latched=0`; no `[NOTO]` delta |
| AAE 0x6F | `coop.credit.aae6f` (keep 0) | — | — | — | — |
| CLM probe | `coop.probe.clm` | game thread (detour) | none | `[CLM] puppet msg n=` with 0 pose changes | flag 0 → no lines |
| notoriety mirror | `coop.noto.mirror` | host frame / guest main | `NOTO{t,lvl,meter}` | guest-mirror equals host | flag 0 → values differ after a crime |
| fast travel offer | `coop.ft.offer` | host detour `0x1A91BC0` / guest main | `FT{u64 id}` | guest start id == host id | locked entry → `skip locked` |
| economy | `coop.econ` (0 = independent) | — | (later `GRANT`) | — | — |

Thread rule: every engine call above (`sub_10291A0`, `sub_64D890`, `sub_1135B40`, `sub_A0BDE0`, `sub_126FAC0`,
`sub_19DB360`) takes a process CS (`unk_2AC1FCC`, `dword_2AC1FA0`, `byte_4DD5FA0+0x7C`), so call them **only on the
main thread, outside `__try`**.

## UNFINISHED (next concrete step)
* Q1 zone triggers: decompile MissionZoneCondition's Evaluate. Find the vt+0x38 override in the vtable that the ctor
  writes (`xrefs_to 0x1E529E0`) and check whether it calls `0x70E810`.
* Q2 0x6F consumer: decompile the MissionAccomplishmentEventCondition handler (ctor `0xF86380`, find its listener
  bind as in `0x106BFD0`) and the AccomplishmentManager vt `0x1E53640` event slot.
* Q2 ConflictLoop effect: enumerate the handlers bound to `0x4E17244/0x4E1BB0C/0x4E2444C/0x4E18F24` (data xrefs →
  `{msg, fn}` tables, same as `0x2953C20`).
* Q3 money: decompile the implementor behind `dword_4E270C4` vt+0x10 (getter) to find the field and the currency type.
* Q4 GetHuman: live-log `*(void**)p5` once, then decompile slot 18 of that vtable.
* Q4 ShipGcLObj: live-log `**(void***)0x2AC40F0` (the allocator vtable) and disasm slots +4/+8/+0x14 for `sub_D587F0`.

## UNVERIFIED list
* U-Q1a which MissionStep slot reads a condition through `0x5D0A50`; U-Q1b MissionZoneCondition's Evaluate and the
  entity it tests; U-Q1c which condition classes latch and which recompute; host/guest u64 id equality (needs a
  two-process probe).
* U-Q2a the consumer of AccomplishmentEvent 0x6F, and whether MissionAccomplishmentEventCondition matches it;
  semantics of `sub_1B38BF0` query 0x22.
* U-Q2b the puppet entity's `+0x9C` kind bits (this decides notoriety credit in `0x1276A90` / `0x124C640`).
* U-Q2c the handlers of entity message `0x32D6193E` and the manager message `0x067A5C91` (hashes not in the dictionary);
  the meaning of ConflictLoopManager event type 9.
* Name of event hash `0x976188FA` (handler `0x1276A90`); the class of the NotorietyManager `+0x0C` meter object;
  "type 1 = naval".
* U-Q3a which UI callback or vtable holds `sub_14BAF40`; the exact type of `sub_1A91BC0`'s stack arg (world vs player).
* U-Q3b the currency type id (1 in ActionMoney vs the type-7 special case in `0x1411890`); the location of the money
  field; MoneyComponent listeners in SP.
* Q4 the class of GetHuman's `p5` (vt[18]); the runtime allocator implementation behind `dword_2AC40F0`.
* MP: `GameInfo` extra-objective replication path; MP code not read beyond strings.
