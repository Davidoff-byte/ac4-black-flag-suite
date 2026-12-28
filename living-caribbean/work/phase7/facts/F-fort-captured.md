# F. Has the player captured this fort?

Binary: AC4BFSP.exe, sha256 bc11ad79..5150, imagebase 0x400000. All addresses are VAs in that file.
Method: static only (IDA idb, the decompiled tree, game data from D:\AC4-MAP\game). No live check was made.
Tags: **VS** = VERIFIED-STATIC. **UNKNOWN** = not proven.

## 0. Correction (live, 2026-12-22, run L1-S1)

The group array and the mission arrays hold **pointers** to the 20-byte cells (stride 4), not the cells. Read that way all 11 ids are found; with krys's save only Dry Tortuga is in state 6.

## 1. Answer

- Use Route A: read the mission State. State 6 (Completed) on the mission in the table means captured. VS
- The game uses this same test itself, in sub_F90C60. VS
- It does not depend on the fort being streamed in. VS
- It covers captures made before the mod ran, because loading a save sets State to 6 again. VS
- Do not use IsLiberated (Route B). It is a map-screen flag that can lag. VS

## 2. Mission to test, per fort

Source: UiDistrictWorldInfo_CaribbeanSea (0xAEAEABA87), property DistrictLiberationMission of each of its 11 UIDistrictInfo. VS

| Fort | Mission | u64 id |
|---|---|---|
| CastiloJagua | NGL_F_CastiloJagua_Land | 0x7B76D297F |
| Charlotte | NGL_F_Charlotte_Land | 0x7B76D2980 |
| Chinchorro | NGL_F_Chinchorro_Land | 0x7B76D2981 |
| Conttoyor | NGL_F_Conttoyor_Land | 0x7B76D2982 |
| Cruz | NGL_F_Cruz_Land | 0x7B76D2983 |
| DryTortuga | NGL_F_DryTortuga_Land | 0x78A271D38 |
| Elenthera | NGL_F_Elenthera_Land | 0x7B76D2984 |
| Gibara | NGL_F_Gibara_Land | 0x7B76D2985 |
| Navassa | NGL_F_Navassa_Land | 0x7B76D2986 |
| Seranillia | NGL_F_Seranillia_Land | 0x78A271D39 |
| PotGuarico | SQ05M10_The_Forts | 0x669E09E42 |

Unlock conditions, decoded for all 11 forts from the MissionRoot entry in DataPC.forge. VS

| Mission | Unlocks when |
|---|---|
| X_Friendly (10 forts) | X_Land is state 6 |
| X_Land (10 forts) | X_Naval is state 6 |
| X_Naval: Conttoyor, DryTortuga, Elenthera, Gibara | SQ02M60_Spanish_Wreck is 6 (Elenthera also: SQ07_M40 is not 5) |
| X_Naval: CastiloJagua, Charlotte, Chinchorro, Cruz, Navassa, Seranillia | SQ03M50_Kill_Ducasse is 6 |
| PotGuarico_Friendly 0x896956A31 | SQ05M10_The_Forts is state 6 |
| PotGuarico_Inactive 0x8C3AF77FC | SQ03_M05 is 6, and SQ05M10_The_Forts is neither 5 nor 6 |

So the Friendly condition and the district table agree for every fort.

## 3. Route A: pointer path

### 3.1 Layouts (all VS)

| Thing | Where |
|---|---|
| MissionManager* | static 0x02AC1E8C. Getter 0x61EDC0 = `A1 8C 1E AC 02 C3`. Set in 0x632BF0, zeroed in 0x628510 |
| MissionManager | vtable 0x01E59B68, class info 0x0277F648, size 0x134 |
| MM+0x0C | cell of the MissionRoot |
| MissionRoot | vtable 0x01E5DCC4, class info 0x0278AE78 |
| MissionRoot+0x18 / +0x1E | array of group cells / u16 count |
| MissionGroup | vtable 0x01E54C94, class info 0x027739C8 |
| MissionGroup+0x34 / +0x3A | array of mission cells / u16 count |
| Mission | vtable 0x01E67C90, class info 0x027A0FD0, size 0x160 |
| Mission+0x20 (u64) | HighestSync bits 1-9, **State bits 10-13** |

Handle cell, 20 bytes: +0 object, +4 handle count, +8 flags and reference count (bit 31 = valid), **+0xC u64 id**.
Object = `cell[0] & ((int)cell[2] >> 31)`. The null cell is 0x04DD5F8C.
The mission id is therefore at mission cell +0x0C. It is not needed from the Mission object.

### 3.2 Expected data

| Item | Value | Tag |
|---|---|---|
| Story root | AssassinsCreed_BlackFlag 0x669E09D86, id at root cell +0x0C | VS (data) |
| Group with 10 Land missions | NGL_Forts 0x78A271D31 | VS (data) |
| Group with SQ05M10 | SQ05_Looking_for_the_Sage 0x669E09E24 | VS (data) |
| Totals in the entry | 51 groups, 490 missions | VS (data) |

DataPC.forge also holds many test roots. That is why the reader must require all 11 ids.

### 3.3 Are Missions always present?

- The arrays hold hard References, so missions live as long as the root. Distance does not stream them. VS
- The root is swapped as a whole by sub_628570 (releases the old root, clears the ready bit, loads by id). VS
- Ready bit: MM+0x130 bit 0x40. sub_623AA0 sets it when MissionRoot+0x28 equals the group count (+0x1E). It is called from the update 0x633480. VS
- The bit is cleared in 0x6283F0, 0x628510 and 0x628570. VS

### 3.4 States when the answer must be held

| Read | Meaning | Tag |
|---|---|---|
| MM+0x130 bit 0x40 clear | root not complete | VS |
| MM+0x2E != 0, or MM+0x130 bit 0x20 set | mission replay. Replay start 0x623A00 deletes the replayed mission's record | VS |
| MM+0x31 != 0 | mission tree is being re-initialised | VS |
| byte 0x02AC359C or 0x02AC359D != 0 | save is being applied | VS |

### 3.5 Function alternative

sub_A1F160: thiscall, ecx = 0x04DD9824, stack = u64 id, returns object or 0.
First bytes `55 8B EC 51 53 56 8B 75 08 8B D9 57 8B 7D 0C`. VS
It only looks up, but it enters the critical section 0x04DD601C. VS
Its stack cleanup and calling threads were not read: UNKNOWN. The pointer walk needs neither, so prefer the walk.
Do not use sub_A0BB40 as a "find". It can clear an object through sub_A0BA60. VS

## 4. State 6 and saves

- sub_72F370 sets the state. Its 7 call sites give 0, 1, 2, 3 (Available), 5 (InProgress) and 6 (Completed, from 0x72FD70). VS
- The save does not store State. It stores HighestSynchronization (MissionSaveData +0x24) and the saved steps. VS
- sub_71AC70 writes HighestSync to the record only when State is 6. Completion raises it to at least 100. VS
- Load: 0x6239B0 -> 0x780B30 -> 0x5D0780 -> 0x733040. A record with sync != 0 and no steps goes 0x732F00 -> 0x7326F0 -> 0x72FD70 -> state 6. Synchronous, no distance test. VS
- Save copies: "before" 137 records, "after" 136. All 47 completed records have sync 100-102 and 0 steps. VS
- In **both** copies DryTortuga_Naval is complete (100) and DryTortuga_Land is **not**. "before" has Land with sync 0 and 2 steps; "after" has no Land record. So neither copy is a captured save, although N18-v3.md calls it captured. VS

Reset risk: each of the 10 Land missions has an ActionResetMission aimed at itself, under its "Reset by distance" step. VS
Whether that can fire once the mission is completed: UNKNOWN. SQ05M10 has no such self-reset in the scanned pattern.
Whether the Land mission writes its record at once or at the next save: UNKNOWN.

## 5. Route B: IsLiberated

Path, VS:

| Step | Read |
|---|---|
| UIDistrictContext* | static 0x04E15B2C, vtable 0x026E1468. Set by the constructor at 0x16924BE, zeroed in 0x168B890 |
| +0x08 / +0x0E | array of cells to UIDistrictWorldInfo / u16 count (sub_1679370) |
| UIDistrictWorldInfo | vtable 0x0272D2E0. +0x08 World cell, +0x0C / +0x12 array of direct UIDistrictInfo* / u16 count |
| UIDistrictInfo | vtable 0x02684510. +0x0C liberation mission cell, +0x3C IsLiberated |

- sub_F90C60 (thiscall UIDistrictInfo, read-only leaf, no lock) returns 1 when the mission at +0x0C exists and is in state 6. Bytes `8B 49 0C 8B 41 08 8B 09 C1 F8 1F 23 C8 74 1A`. VS
- Writer found: 0x14E2E5F in sub_14E28D0 (map UI): `district+0x3C = sub_F90C60(district)`. It runs only when that UI object's byte +0x179 is set. VS
- Otherwise the same function compares the flag with the live state, to show the "freed" reveal. The flag lags by design. VS
- "This is the only writer" is **UNPROVEN**. METHOD: byte patterns `88 ?? 3C` (261 hits) and `C6 ?? 3C 01` (54 hits). COVERED: AC4BFSP.exe idb, those two encodings only; not lea plus displacement-free stores, not register-indexed stores. NAMES: only the UI candidates were read, not every hit.

Route A is safer. The district path is a useful cross-check, because sub_F90C60 reads the same mission.

## 6. Moment of capture (met on the way)

sub_72FD70 (thiscall Mission, bytes `55 8B EC 83 EC 08 56 8B F1`) runs at completion. Outside a load it posts an event with the mission handle at +8 and state 6 at +0xC, through 0x649FE0 to dword_2AC2708. VS
It also runs during a load, once for each completed mission. Polling is simpler.

## 7. Recipe

```c
// Once a second. Guard every read (SEH). No game call, no write.
u32 Obj(u32 cell) { return cell ? R32(cell) & (u32)((i32)R32(cell+8) >> 31) : 0; }

// HOLD = keep the last answer. It never means "not captured".
Result Poll(u8 captured[11]) {
  if (R8(0x02AC359C) || R8(0x02AC359D)) return HOLD;             // save being applied
  u32 mm = R32(0x02AC1E8C);
  if (!mm || R32(mm) != 0x01E59B68) return HOLD;
  u8 f = R8(mm+0x130);
  if (!(f & 0x40) || (f & 0x20) || R8(mm+0x2E) || R8(mm+0x31)) return HOLD;
  u32 rc = R32(mm+0x0C), root = Obj(rc);
  if (!root || R32(root) != 0x01E5DCC4) return HOLD;
  if (R64(rc+0x0C) != 0x669E09D86ull) return HOLD;               // story root
  u16 ng = R16(root+0x1E); if (!ng || ng > 256) return HOLD;
  u32 found = 0; u8 tmp[11] = {0};
  for (i = 0; i < ng; i++) {
    u32 g = Obj(R32(R32(root+0x18) + 4*i));
    if (!g || R32(g) != 0x01E54C94) continue;
    u16 nm = R16(g+0x3A); if (nm > 1024) return HOLD;
    for (j = 0; j < nm; j++) {
      u32 c = R32(R32(g+0x34) + 4*j);
      int k = c ? FortIndex(R64(c+0x0C)) : -1;                   // table in section 2
      if (k < 0) continue;
      u32 m = Obj(c);
      if (!m || R32(m) != 0x01E67C90) return HOLD;
      tmp[k] = ((R64(m+0x20) >> 10) & 0xF) == 6;
      found |= 1u << k;
    }
  }
  if (found != 0x7FF) return HOLD;
  copy tmp to captured; return OK;
}
```

- Accept a change only after 3 equal OK polls. The gap between "root ready" and "save applied" was not read (UNKNOWN), and in it a captured fort would read as not captured.
- Clear the stored answers when another save is loaded.
- Run it on the game thread. The thread of the mission update (0x633480, called from 0x45BF70) was not read: UNKNOWN. From another thread a root swap can free memory during the walk.

## 8. Live proof (one read-only check, two saves)

Log State and HighestSync `(u64 >> 1) & 0x1FF` for the 11 missions, DryTortuga_Naval 0x80F6A776C and DryTortuga_Friendly 0x81D96F54C.

| Case | PASS |
|---|---|
| Save before the capture | DryTortuga_Land State != 6 |
| Save after the in-game capture | DryTortuga_Land State == 6 and sync >= 100 |
| Control, both saves | the other 10 give the same State in both |
| After-save, full game restart, standing far from Dry Tortuga | still 6 |

FAIL = any other result, or HOLD that never ends in normal play.
The two scratchpad save copies cannot serve as the "after" save (section 4).

## 9. UNKNOWN

- Every live result.
- Whether "Reset by distance" can undo a completed Land mission.
- The gap between root ready and save applied.
- Which thread runs the mission update.
- When the Land record reaches the save file.
- Other writers of IsLiberated.
