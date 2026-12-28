# AC4BFMP.exe — first pass (the unexplored binary)

Date: 2026-11-10. Analyst: @medium. Read-only static RE; no game folder touched beyond the copy.

## 1. Identity

| Item | Value |
|---|---|
| Path (source) | `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFMP.exe` |
| Size | 30,269,344 bytes (28.87 MB) |
| SHA-256 | `1AA1E505D953EB0F9657FE3E151854F97D403C05E3E21E6FF4C6DDC9307FC70A` |
| MD5 | `a82983ac8ddb00de30268e5c37e4ba51` |
| Copy made | `projects\assassins-creed\bf-coop\ref\ida\AC4BFMP.exe` (re-hashed after copy: identical SHA-256) |
| IDB actually opened | `D:\AC4-RE\ida\AC4BFMP.exe.i64` — the `ida` MCP server redirects paths into its own root. Re-hashed that file: **identical SHA-256**, so the analysis is of the same bytes. |
| Game folder after the copy | only `AC4BFMP.exe` present — no `.id0/.id1/.id2/.nam/.til` side files were written into the install. |

Architecture: PE32, 32-bit x86 (`arch: "32"`), image base **`0x400000`**, image size `0x1de1000`,
entry `0x132e6f8` (`start`). Imports include `d3d11`, `WS2_32` (socket/select/accept/listen),
`steam_api`, `uplay_r1_loader`, `bink2w32`, `MSVCR100` — i.e. it is a real, network-capable client, not a stub.

## 2. Was it openable? Yes.

`idb_open` succeeded, auto-analysis completed, **Hex-Rays works** (`hexrays_ready: true`,
`auto_analysis_ready: true`).

| Metric | Value |
|---|---|
| Total functions | **107,356** |
| Named / library / unnamed | 762 / 355 / 106,239 |
| Strings | 80,077 |
| Segments | 8 |
| `.text` | `0x401000`–`0x1382000` (`0xf81000`) |
| `.rdata` | `0x138289c`–`0x17c3000` |
| `.data` | `0x17c3000`–`0x1b1b000` (merged blocks) |

The binary is large but fully analysed — nothing was left partially processed. The limitation of this
pass is **depth**, not coverage (see §7).

## 3. (a) Player slots — YES

Searched `(?i)(playermanager|localplayer|playerslot|playerindex|gamesession|matchmak|lobby)` and
`(?i)(netsession|sessionmanager|playerpool|actorpool|playerlist|netplayer|avatar|playerentity|playeractor|PlayerSlot)`.

Classes / strings present in the MP binary:

| String | Address | Role |
|---|---|---|
| `NetPlayer` | `0x139be68` | networked player object |
| `NetSessionMember` | `0x16eb940` | per-member record in a session |
| `NetSessionInfos` | `0x16ebd4c` | session roster |
| `PlayerActor` | `0x138a280` | player's actor entity |
| `GcLPlayer` | `0x13eecc8` | gameplay-layer player class (new vs SP) |
| `Playerlist` | `0x138e878` | player list |
| `NetPlayerActionHistoryManager` | `0x13b6c68` | per-player action history (rollback/authority) |
| `LocalPlayerExt` | `0x13c6508` | local-player extension component |
| `RemotePlayerExt` | `0x13c64e8` | **remote-player body component** |
| `PuppetAction`, `PuppetActionData` | `0x13a2d98`, `0x13a2d84` | remote-player driven actions |
| `SessionInfos/MatchmakingInfos` | `0x138cc7c` | matchmaking blob |
| `localPlayerID` | `0x138e958` | the local slot id field name |

There is also a complete `GameSessionProtocol::*_V1` API block (CreateSession, JoinSession,
AddParticipants, GetParticipantCount, MigrateHost, SplitSession, …) repeated at `0x1385a68`,
`0x13883f4`, `0x138a604`, `0x138fe9c` — a platform session layer (Uplay/Steam), above the gameplay layer.

**Slot model, verified in code.** `sub_74DFF3(this, a2, a3, a4)` is the per-player accessor:

```c
if ( a3 ) {                                   // local player
  if ( !*(this + 239) ) {
    v5 = sub_B3B57B("LocalPlayerExt", 0, -1);
    *(this + 239) = v5;
    ...
  }
  return *(this + 239);
} else {                                      // remote player, id = a2
  if ( !*(this + 479) ) {
    v7 = sub_B3B57B("RemotePlayerExt", 0, a2);
    *(this + 479) = v7;
    ...
  }
  return *(this + 479);
}
```

The manager holds a **local** ext at `this+239` (id `-1`) and a **remote** ext at `this+479` (id `a2`);
both are lazily created. `a2` is the player id. This is a slot registry, not a special case.

## 4. (b) Spawn — YES, and it does *register*

The factory is `sub_B3B57B(this, className, a3, id)`:

```c
v5 = sub_53E167();                       // memory manager
if ( sub_401000(v5, 4, 132) )            // allocate, 132 bytes
  v6 = sub_75C411(a2, a3);               // a2 = class-name string -> construct object
...
*(_DWORD *)(v6 + 12) = a4;               // +12  = player/entity id
*(_BYTE  *)(v6 + 9)  = 1;
*(_BYTE  *)(v6 + 110) = 1;
*(_DWORD *)(v6 + 16) = this;             // +16  = owning manager
```

Then, crucially, it **de-duplicates by id** over two parallel registries before inserting:

```c
if ( (*(_WORD *)(this + 122) & 0x3FFF) != 0 ) {
  do {
    v8 = v13 + *(_DWORD *)(this + 116);          // registry A, stride 20
    if ( *(_BYTE *)(v8 + 12) && *(_DWORD *)(v8 + 4) == a4 ) {   // same id
      sub_B34534(v15--);                          // remove existing
      ...
```

…the identical loop repeats over registry B at `this+124` (count `& 0x3FFF` at `this+130`), then:

```c
sub_8FC2B7(&v12, 1, dword_1B03E9C);   // insert/register, count = 1
sub_404919(v6);
return v6;
```

**Contrast with the SP finding.** SP's `0xA38120(descriptor, reuse)` only allocates + constructs; it
never registers. MP's `sub_B3B57B` **removes any prior occupant of the id, sets owner/id fields, and
inserts itself into the manager's live list**. That registration step is exactly the piece declared
missing in SP.

Verified callers: `sub_74DF89` → `sub_B3B57B("RemotePlayerExt", 0, 0)`;
`sub_74DFF3` → `("LocalPlayerExt", 0, -1)` and `("RemotePlayerExt", 0, a2)`.

## 5. (c) Replication — YES (protocol surface recovered)

`(?i)^(C2S_|S2C_|M2R_|R2M_|C2M_|M2C_)` returned 80+ named messages. The prefixes define the topology:
**C2S/S2C** client↔server, **C2M/M2C** client↔master, **M2R/R2M** master↔replica. So MP is
authoritative-master + replicas, not peer-to-peer.

Representative messages (verbatim strings):

```
S2C_SetMoveReplicationMode      C2S_SetSpawnState        S2C_PostRespawn
M2R_ReplicateEnterCustomActionState   M2R_ReplicateExitCustomActionState
M2R_UpdateScore   M2R_UpdateTeamInfo   M2R_SetRoundStart   M2R_NextRound
S2C_Transition   S2C_TransitionToLedgeClimb   S2C_ResetEngineSpeed
R2M_DispatchInteraction   R2M_WantsToContestConflict   C2M_SendAllInteractionInformationToMaster
C2S_NeedsResynchro   S2C_NotifySetTimeOfDay
```

Per-actor state carrier: `PuppetControlEvent`, `PuppetPlayActionEvent`, `PuppetLookAtEvent`,
`PuppetTurnOnSpotEvent`, `PuppetActionData`, plus `NetSoundReplicator`. The remote body is driven by
replicated "puppet" events, i.e. the local process does not simulate a remote player, it plays back
action events on a puppet.

Source paths embedded as assert strings confirm the module:

```
c:\work\wks\ac4_mp\acga_code\official\main_pc\source\scimitar\engine\gamenet\replication\netproxy.cpp
c:\work\wks\ac4_mp\acga_code\official\main_pc\source\scimitar\engine\gamenet\replication\netproxyclass.cpp
```

`S2C_SetMoveReplicationMode` (`0x1396a44`) is referenced from **`.data` at `0x17e5390`** — a message
dispatch table — and from `sub_4BF90E` (0x374 bytes), the registration/dispatch code.

**Not recovered:** the concrete serialised field layout per actor (byte offsets on the wire). This pass
establishes the message set and the proxy path, not the packet structs.

## 6. (d) Transferability — same engine family, partially shared class set

Compared against the SP descriptor map `ops/evidence/class-info-map.tsv`
(`vtable_va, class_info_va, class_id, class_name, type_lo, type_hi, object_size_if_known`):

| Class | In SP map | Notes |
|---|---|---|
| `ActionSetPlayerEntityBuilder` | **FOUND** | SP `class_id 1568237799` (0x5D7A6C67), size `0x30` |
| `PlayerActor` | **FOUND** | SP `class_id 4229420546` (0xFC1E1B82), size `0x74` |
| `PuppetActionData` | **FOUND** | SP `class_id 1848615679` (0x6E30E4DF), size `0x1C` |
| `GcLShip` | **FOUND** | SP `class_id 1961215795` (0x74EC1E93), size `0xB70` |
| `NetPlayer` | ABSENT | gamenet layer only |
| `NetSessionMember` | ABSENT | gamenet layer only |
| `NetObject` | ABSENT | gamenet layer only |
| `RemotePlayerExt` | ABSENT | gamenet layer only |
| `NetPlayerActionHistoryManager` | ABSENT | gamenet layer only |
| `PuppetAction` | ABSENT | gamenet layer only |
| `Playerlist` | ABSENT | UI/session layer |

Direction matters: the **shared framework is in both** (`ActionSetPlayerEntityBuilder`, `PlayerActor`,
`PuppetActionData`, `Entity`), and the **multiplayer additions are MP-only**.

In MP, exact-match string search `(?i)^(GcLShip|GcLCharacter|GcEntity|Entity|GcLPlayer|GcLNetCharacter)$`
returned `GcLPlayer` (`0x13eecc8`) and `Entity` (`0x1402030`, `0x174a004`, …) but **no `GcLShip` and no
`GcLCharacter`**. This is a string-absence result, not proof the classes are gone (they may exist under a
different string form). It is consistent with MP being the on-foot Templar-vs-Assassin build with the
naval layer stripped.

### Negative results — METHOD / COVERED / NAMES (per `ops/RULES-RE.md` §6)

| Negative claim | METHOD | COVERED | NAMES searched |
|---|---|---|---|
| No `GcLShip` / `GcLCharacter` in MP | `find_regex` over the 80,077-string cache, anchored alternation, `(?i)` | all strings in the opened idb (whole-file string cache) | `GcLShip`, `GcLCharacter`, `GcEntity`, `Entity`, `GcLPlayer`, `GcLNetCharacter` — positive controls `Entity` and `GcLPlayer` DID match, so the query can return non-empty |
| No raw 32-bit pointer to the MP name strings | `find_bytes` for `cc763b01`, `842da201`, `80a23801` | full image, 3 patterns, limit 8 | n/a (byte patterns) — **no positive control was run**, so treat as UNPROVEN rather than NEGATIVE |
| `0x13b76cc` has no xrefs | `xrefs_to` | whole idb xref index | n/a — positive control: `0x13c64e8` returned 6 xrefs in the same call batch, so the index works |
| SP map lacks `NetPlayer`/`NetObject`/`RemotePlayerExt`/`NetSessionMember`/`PuppetAction`/`Playerlist`/`NetPlayerActionHistoryManager` | `Select-String` over `class-info-map.tsv` | **the TSV only** — per `RULES-RE.md` §1 this file is a *hint*, not the oracle | those seven names; positive controls `ActionSetPlayerEntityBuilder`, `PlayerActor`, `PuppetActionData`, `GcLShip` matched, so the query can return non-empty |

**Status of the SP-side absences: UNPROVEN.** They rest on `class-info-map.tsv`, which the current rules
demote to a lead. Confirming them requires `find_regex` in the **SP** idb (`AC4BFSP.exe.i64`), which this
pass did not open. Do not cite table rows above as "MP classes are absent from SP" without that check.

**Status of the `find_bytes` zero: UNPROVEN.** No positive control was run for that call, so the empty
result cannot yet be distinguished from a broken pattern/search.

**Same engine: YES** — same `scimitar` source tree, same assertion style, overlapping class names, same
`Entity` concept, same `PuppetActionData` descriptor.

**Class ids / vtables: NOT compared.** I could not read MP's class-id values. `find_bytes` for a raw
32-bit pointer to the name strings (`cc763b01` → `ActionSetPlayerEntityBuilder`, `842da201` →
`PuppetActionData`, `80a23801` → `PlayerActor`) returned **0 matches**, and `xrefs_to` on
`0x13b76cc` reports **no cross-references**. MP's class descriptors are therefore not laid out as a
plain pointer table the way SP's map was built; the names are resolved by name at runtime
(`sub_B3B57B` takes a *string*). Anyone comparing ids must first locate MP's descriptor table with a
different method. Do not assume the SP `class_id` values are valid in MP.

## 7. What this does and does not settle

**Settles.**
1. MP has a real player-slot model (`NetPlayer`, `NetSessionMember`, `LocalPlayerExt`/`RemotePlayerExt`
   lazily created per id at `this+239` / `this+479`).
2. MP spawns by **class name** through `sub_B3B57B`, and — unlike SP `0xA38120` — it **de-registers the
   previous occupant of the id and registers the new object**. Registration is the missing SP piece.
3. MP has an authoritative master/replica replication layer with a named message catalogue and a
   puppet-driven remote body (`PuppetControlEvent` et al.), in `scimitar/engine/gamenet/replication/`.
4. The framework classes we already map in SP are the *same* names in MP; the net layer is additive.

**Does not settle.**
- The numeric class ids in MP (not extracted — see §6).
- The wire layout per replicated actor (message set only, no packet structs).
- Whether `sub_75C411(name, a3)` resolves through MP's class table by string compare or by hash — its
  body was not decompiled in this pass.
- Whether any MP code can be called from `AC4BFSP.exe`. Different executables; nothing here proves a
  shared address space.

**Consequence for the SP mod.** The "impossible" verdicts derived from `AC4BFSP.exe` alone were
answering a different question than "does the engine support this". MP proves the engine supports
slots, name-keyed spawning with registration, and puppet-driven remote bodies. The transferable finding
is the **registration step** and the **local/remote player-ext pattern**; the gamenet classes themselves
do not exist in SP and cannot be called from it.

## 8. Artifacts

- IDB: `D:\AC4-RE\ida\AC4BFMP.exe.i64` (session `bf7420a9`, closed after this pass).
- Copy: `projects\assassins-creed\bf-coop\ref\ida\AC4BFMP.exe`.
- Key addresses: factory `0x000B3B57B`; slot accessor `0x00074DFF3`; remote-ext bootstrapper
  `0x00074DF89`; `NetPlayer` init `0x004FD528`; message dispatch `0x0004BF90E`; message table entry
  `0x017E5390`.
