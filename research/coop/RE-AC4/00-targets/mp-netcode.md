# mp-netcode.md — the MP corpus as design oracle

**Question:** how did *this engine, this codebase* replicate a second player? That is the protocol we
should imitate, not invent.

**Answer so far:** MP replication is a **named-message dispatch table**. One registration function
(`FUN_004BF90E`) walks a list of message names, hashes each name, allocates an opcode and stores it in
a global. Routing is encoded in the name prefix (`S2C_`, `C2S_`, `M2A_`, `M2All_`, `M2R_`, `R2A_`,
`U2A_`, `R2M_`, `C2M_`). Custom actions — including **synchro-kill** — are first-class replicated
states, which is exactly the mechanism a co-op assassination needs.

MP corpus: `215 files, 106269 functions, 15463 strings, 283506 edges` (`gamedb stats`). Note MP
addresses live in a different range (`0x4B0000`–`0x7xxxxx`) than SP.

## Key evidence (verbatim)

`FUN_004BF90E`, `part_00015.c:357` — message registration loop body:

```c
  FUN_00c2fdfc(param_1,0x80,0xa0,0xc0,1,0);
  FUN_00c2fdfc(param_1,0xe8,0xf4,0x100,1,0);
  FUN_00c2fdfc(param_1,0x128,0x138,0x148,0x7fffffff,1);
  ...
  FUN_011fc7e0("S2C_SetMoveReplicationMode");
  uVar1 = FUN_0122d3a0();
  DAT_01a1b78c = uVar1 & 0xffff;
  FUN_00c3348c(param_1,&DAT_01a1b780,"S2C_SetMoveReplicationMode");
  FUN_011fc7e0("C2S_SetSpawnState");
  uVar1 = FUN_0122d3a0();
  DAT_01a1b7a4 = uVar1 & 0xffff;
  FUN_00c3348c(param_1,&DAT_01a1b798,"C2S_SetSpawnState");
  FUN_011fc7e0("OnSendToEntity");
  ...
  FUN_011fc7e0("S2C_GettingIrrelevant");
  ...
  FUN_011fc7e0("M2All_IsSilenced");
```

So: `FUN_011FC7E0` = name→hash, `FUN_0122D3A0` = next opcode, `FUN_00C3348C` = bind(name, opcode
slot), `FUN_00C2FDFC` = register a message *range* with a send policy.

`FUN_004CE584`, `part_00016.c:9561` — CustomAction replication registration:

```c
  *(undefined4 *)(param_1 + 0xc4) = 10;
  FUN_00c2fdfc(param_1,0x10f0,0x1e40,0x2b90,1,0);
  ...
  local_10 = &LAB_004ccf34;
  local_c = FUN_0072d5d2;
  local_8 = 0;
  uVar1 = FUN_00c23afc(&local_10);
  FUN_004cac92(uVar1,4);
```

`FUN_004C0463` (`part_00015.c:1079`) owns the combat/synchro-kill opcodes:

```
S2C_NotifyDamageKill, U2A_NotifyEscape, U2A_NotifyTagModeEvent, U2A_NotifyChase,
U2A_DisplayTeamMateScore, U2A_NotifySpecialScore,
R2A_PlayerInPosForSynchroKill, M2A_StartWaitSynchroSequence,
M2A_DispatchSynchroSequenceResult, R2M_SynchroKillStatus,
M2A_StopSynchroKillWave, C2M_AskStopSynchroKillWave
```

## Candidates

| # | Address | Name | File:line | Why | Conf |
|---|---|---|---|---|---|
| 1 | `0x004BF90E` | FUN_004bf90e | part_00015.c:357 | The replication message table: ~40 `S2C_`/`C2S_`/`M2All_` names, each hashed → opcode → global word | 3 |
| 2 | `0x004C0463` | FUN_004c0463 | part_00015.c:1079 | Combat/synchro-kill message table: `R2A_PlayerInPosForSynchroKill`, `M2A_StartWaitSynchroSequence`, `M2A_DispatchSynchroSequenceResult` | 3 |
| 3 | `0x004CE584` | FUN_004ce584 | part_00016.c:9561 | `M2R_ReplicateEnterCustomActionState` / `M2R_ReplicateExitCustomActionState` — custom-action replication | 3 |
| 4 | `0x004BF8E8` | FUN_004bf8e8 | part_00015.c:340 | 8-line validity check against `*(DAT_01a1b5f8+4)` — "is this entity/player still known?" | 2 |
| 5 | `0x004FD528` | FUN_004fd528 | part_00020.c:5777 | `"NetPlayer"` — the remote-player object | 3 |
| 6 | `0x00699771` | FUN_00699771 | part_00043.c:18492 | `"NetPlayerActionHistoryManager"` — action history is replicated, not just transforms | 3 |
| 7 | `0x006FBDFA` | FUN_006fbdfa | part_00051.c:1706 | `"TargettedCustomAction_PostCustomAction"` — bespoke synced action hook | 3 |
| 8 | `0x0066B87A` | FUN_0066b87a | part_00040.c:15224 | `"--- Animus synchronization... ---"` — session/animus sync log | 3 |
| 9 | `0x0069B0D7` | FUN_0069b0d7 | part_00043.c:19619 | `"ENGINE_WolfpackEndSynchroKill"` | 3 |
| 10 | `0x004C75BA` | FUN_004c75ba | part_00015.c | Sole caller of the message table `0x4BF90E` — the registration entry point | 2 |
| 11 | `0x004D7FC1` | FUN_004d7fc1 | part_00016.c | Sole caller of the CustomAction table `0x4CE584` | 2 |
| 12 | `0x011FC7E0` | FUN_011fc7e0 | — | Message-name hasher (called before every opcode alloc) | 3 |
| 13 | `0x0122D3A0` | FUN_0122d3a0 | — | Opcode allocator (returns value stored `& 0xffff`) | 3 |
| 14 | `0x00C3348C` | FUN_00c3348c | — | Binds name → opcode into the message table | 3 |
| 15 | `0x00C2FDFC` | FUN_00c2fdfc | — | Registers a message *range* + send policy (`1,0`) — the reliability/routing descriptor | 3 |
| 16 | `0x00C23AFC` | FUN_00c23afc | — | Takes a `{label, fn, 0}` descriptor struct and returns a handler id (used for `LAB_004ccf34` / `LAB_007336c6`) | 2 |
| 17 | `0x004CAC92` | FUN_004cac92 | — | Registers the handler id with class id `4` | 2 |
| 18 | `0x0072D5D2` | FUN_0072d5d2 | — | Trampoline used as the `local_c` callback in CustomAction handler descriptors | 1 |
| 19 | `0x005A2913` | FUN_005a2913 | part_00029.c:3949 | `"PlayerId"` string (first of the id family) | 2 |
| 20 | `0x006154AA` | FUN_006154aa | part_00036.c:6540 | `"playerID"` | 2 |
| 21 | `0x0061D954` | FUN_0061d954 | part_00036.c:13517 | `"playerID"` (same file block as the previous) | 2 |
| 22 | `0x0061DFAA` | FUN_0061dfaa | part_00036.c:13852 | `"playerID"` | 2 |
| 23 | `0x0065BB88` | FUN_0065bb88 | part_00040.c:513 | `"PlayerId"` in the animus-sync file block | 2 |
| 24 | `0x00769A7D` | FUN_00769a7d | part_00058.c:2475 | `"playerID"` | 1 |
| 25 | `0x0085E5FE` | FUN_0085e5fe | part_00068.c:12491 | `"localPlayerID"` — the only *local*-vs-remote distinction found | 3 |
| 26 | `0x00B4A97B` | FUN_00b4a97b | part_00110.c:4627 | `"GODFATHER PLAYERID"` / `"GUEST PLAYERID"` — host/guest role labels | 3 |
| 27 | `0x004CCF34` | LAB_004ccf34 | part_00016.c | Custom-action enter/exit handler body (label, referenced by `0x4CE584`) | 2 |
| 28 | `0x007336C6` | LAB_007336c6 | part_00016.c | Second custom-action handler body | 1 |

## Queries used

```powershell
gamedb stats -r .
# files=215 functions=106269 strings=15463 symbols=106269 edges=283506 db=.\.gamedb\index.sqlite

gamedb sql -r . --json --sql "SELECT substr(s.text,1,60) t,f.name fn,f.start_line ln,p.path \
  FROM strings s JOIN functions f ON f.file_id=s.file_id AND s.line BETWEEN f.start_line AND f.end_line \
  JOIN files p ON p.id=s.file_id \
  WHERE s.text LIKE '%M2A_%' OR s.text LIKE '%R2A_%' OR s.text LIKE '%S2C_%' OR s.text LIKE '%U2A_%' LIMIT 32"

gamedb sql -r . --json --sql "SELECT substr(s.text,1,60) t,f.name fn,f.start_line ln,p.path \
  FROM strings s JOIN functions f ON f.file_id=s.file_id AND s.line BETWEEN f.start_line AND f.end_line \
  JOIN files p ON p.id=s.file_id \
  WHERE s.text LIKE '%Replicat%' OR s.text LIKE '%NetPlayer%' OR s.text LIKE '%Synchro%' \
     OR s.text LIKE '%CustomAction%' LIMIT 25"

gamedb sql -r . --json --sql "SELECT sd.name dst,sf.name src,count(*) c FROM edges e \
  JOIN symbols sd ON sd.id=e.dst_id JOIN symbols sf ON sf.id=e.src_id \
  WHERE sd.name IN ('FUN_004bf90e','FUN_004ce584') GROUP BY e.dst_id,e.src_id"
# -> FUN_004bf90e <- FUN_004c75ba ; FUN_004ce584 <- FUN_004d7fc1

gamedb sql -r . --json --sql "SELECT sd2.name dst,count(*) c FROM edges e \
  JOIN symbols sd ON sd.id=e.src_id JOIN symbols sd2 ON sd2.id=e.dst_id \
  WHERE sd.name='FUN_004bf90e' GROUP BY e.dst_id"
# -> FUN_0122d3a0, FUN_011fc7e0, FUN_00c3348c, FUN_00c2fdfc
```

## Reading of the message-name prefixes (evidence-based, all prefixes observed in SQL output)

| Prefix | Observed examples | Interpretation |
|---|---|---|
| `S2C_` | `S2C_SetMoveReplicationMode`, `S2C_GettingIrrelevant`, `S2C_GettingRelevant`, `S2C_NotifyDamageKill` | server → client; **relevance** is an explicit message pair, not implicit |
| `C2S_` | `C2S_SetSpawnState`, `C2S_NeedsResynchro`, `C2S_OnShieldHitTaken` | client → server (client asks for resync — full-state repair exists) |
| `M2A_` | `M2A_StartWaitSynchroSequence`, `M2A_DispatchSynchroSequenceResult`, `M2A_StopSynchroKillWave` | host → all: authoritative *action* broadcast |
| `M2All_` | `M2All_IsSilenced`, `M2All_SetCastingTeleportState`, `M2All_UseTeleportRespawn` | multicast state flags |
| `M2R_` | `M2R_ReplicateEnterCustomActionState`, `M2R_ReplicateExitCustomActionState` | host → relevant: **custom action enter/exit** |
| `R2A_` / `R2M_` | `R2A_PlayerInPosForSynchroKill`, `R2M_SynchroKillStatus` | response/ack paths |
| `U2A_` | `U2A_NotifyEscape`, `U2A_NotifyChase`, `U2A_SendAccoladeValuesToAll` | UI/notification to all |

**Design consequence for our protocol:** the engine already separates *movement replication mode*
(`S2C_SetMoveReplicationMode`), *relevance* (`GettingRelevant`/`GettingIrrelevant`) and *action
replication* (`M2R_Replicate*CustomActionState`). A co-op layer should mirror those three axes rather
than invent a fourth.

## Evidence gaps

- No `M2A_SynchroKill` literal exists; the actual synchro-kill *sequence* messages are
  `M2A_StartWaitSynchroSequence` + `M2A_DispatchSynchroSequenceResult` + `R2M_SynchroKillStatus`.
  "no evidence found" for a single `SynchroKillMessage`.
- Bandwidth/crypto: no `Bandwidth` or `ReplicationMode` *enum* strings — the modes are numeric
  arguments to `FUN_00C2FDFC` (e.g. trailing `1,0` / `0x7fffffff,1`), so the policy table must be
  decoded from that function, not from strings.
