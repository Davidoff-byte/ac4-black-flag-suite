# Multi-guest design: 1 host + up to 3 guests - 2026-11-27

Scope: architecture only. No code was changed. Source is `ref/AC4Coop-sail/src` on branch `feat/integration-1121`
(`git branch --show-current` = `feat/integration-1121`). Every `file:line` below is in that tree unless it says otherwise.
Plan line: "Multi-guest: peer table, one puppet per guest, host fan-out."

Verdict tags: **SRC** = read in source today. **UNVERIFIED** = not checked against the binary or a live run.
No claim here was checked against `AC4BFSP.exe` in IDA during this pass. Every engine-side limit in section 4.3 is
UNVERIFIED.

---

## 0. Summary

* **118 singleton globals were inventoried. 74 of them must become per-peer.** The rest break down as 30 that are
  correct as they are under a star topology, and 14 that are deferred (ghost ship and pad-gate test).
  Section 1 lists every one; the counting method is in 1.0.
* There are also **18 external call sites in 9 files** that call `Phase1_PuppetEntity()` and so mean "the one other
  player" (1.4).
* **Topology: star.** The host is the only sender of world state. Guests never talk to each other. The host relays each
  guest's `PlayerState` to the other guests.
  * The relay protocol already supports this: up to 8 members, and DATA addressed by slot (`relay_proto.h:14-16,24`).
  * No guest-to-guest NAT traversal is needed.
* **One wire bump, to proto 17.** It adds `PlayerState.originSlot` in the existing tail pad, so the struct stays 576 B.
  It also adds a new roster datagram `'AC4S'`, because `LobbyPacket` is frozen (`netstate.h:177-178`).
  * The entity lane is unchanged: identical bytes go to every guest.
  * The intent lane is unchanged on the wire: its `slot` field is already sent and is always 0 today.
  * A second bump, to 18, is recommended when per-player intent semantics land (slice S9).
* **Compatibility: lockstep builds only.** Both ends must run the same build. The proto gate rejects a different
  protoVer, but it does not protect semantics between two builds that share a number.
* **`[Net] MaxPeers` (default 1, clamped 1..4).** At 1, every slice keeps the current behaviour.
  * Slices S0-S4 and S6-S8 also keep the wire byte-identical.
  * Slice S5 changes only the protoVer value; `originSlot` is always 0.

---

## 1. Singleton inventory

### 1.0 Method

* **COVERED:**
  * every file-scope `g_*` / `s_*` declaration in `net.cpp` (lines 21-222, 1215-1238, 2379-2381);
  * all of `peer_clock.cpp:97-109`;
  * a column-0 regex sweep of `phase1.cpp`: 509 file-scope `g_`/`s_` declarations, filtered by name for
    puppet/peer/remote/ghost/snap/nr/pdr/scene/...;
  * the `OnFrameInner` function statics at `phase1.cpp:16347-16636`, read by hand;
  * `guard_brain.cpp:19-30,79,156-166,416-429`.
* **SKIPPED:** the other 480+ `phase1.cpp` file-scope statics. They do not match the name filter, and most are counters
  and ini flags. A name filter is not evidence (RULES-RE 5), so there may be more peer-coupled state. Each slice's
  oracle has to catch whatever this pass missed.
* **Categories:**
  * **A** = must become per-peer.
  * **B** = single-source under the star, so correct as it is.
  * **D** = deferred; forced off or primary-peer-only when `MaxPeers > 1`.

### 1.1 `net.cpp` (UDP link, lobby, intent lane)

| # | global(s) | decl | readers / writers | cat |
|---|---|---|---|---|
| 1-2 | `g_peer`, `g_peerSlot` (the one remote endpoint + relay slot) | net.cpp:24, :82 | `PeerCopy`/`PeerSet` :1494-1506; `Send` :2807; `SendEntities` :2845; `PumpIntents` :3022; `RecvThread` :2136-2139; `HandleLobby` :1563,1592,1605,1616; `JoinThread` :1639,1656; `Init` :2655 | A |
| 3 | `g_peerReady` | :48 | `RecvThread` :2134; `HandleLobby` :1564,1591,1596,1618; `Send` :2805; `SendEntities` :2843; `PumpIntents` :3010; `Init` :2651-2653 | A |
| 4-5 | `g_remote`, `g_haveRemote` (latest player packet) | :26-27 | `RecvThread` :2253-2256; `GetRemote` :2816-2824 | A |
| 6-8 | `g_rxq`, `g_rxqHead`, `g_rxqCount` (player ring, 16) | :117-119 | `RecvThread` :2259-2261; `DrainRemote` :2828-2839 | A |
| 9 | `g_lastRecvMs` (the one liveness timer) | :33 | `RecvThread` :2294; `HandleLobby` :1580,1594; `LastRecvMs` :2941; `MillisSinceRecv` :2949; `Init` :2667 | A |
| 10 | `g_lockedNonce` (host locks ONE guest) | :53 | `HandleLobby` :1574,1593 | A |
| 11 | `g_linkVia` | :86 | `HandleLobby` :1595,1617 | A |
| 12 | `g_intent.peer` (one `IntentPeer` per lane) | `IntentLane::peer` :969; instance :1215 | `Publish` :1022-1031; `Forget` :1039-1044; `ApplyAcks` :1046-1060; `Build` :1063-1099; `Receive` :1155-1195; `Poll` :1196-1204. **Fatal with 2 senders:** `Receive` resets the peer whenever `senderInc != peer.remoteInc` (:1160-1165), so two guests thrash it on every datagram. | A |
| 13-14 | `g_secondInstance`, `g_slotMutex` (2-slot marker) | :22, :142 | `DetectSecondInstance` :144-160 (one mutex `AC4Coop_InstanceSlot_v1`: the 3rd and 4th copies also read "slot 2"); `Init` :2573-2639; `IsSecondInstance` :2802; role at phase1.cpp:12168 | A |
| 15-16 | `g_remoteEntities`, `g_haveEntities` | :28-29 | `RecvThread` :2282; `GetEntities` :2878-2899 | B (only the host sends) |
| 17 | `g_entitiesMs` | :30 | same | B |
| 18-20 | `g_killRing`, `g_killHead`, `g_killCount` | :108-110 | `RecvThread` :2269-2280; `GetKillEntities` :2905-2923 | B |
| 21-24 | `g_rxShadow`, `g_rxEpoch`, `g_rxDoneSeq`, `g_rxHaveDone` | :185, :189-191 | entity decoder (recv thread) | B |
| 25-28 | `g_txShadow`, `g_txEpoch`, `g_txSinceReset`, `g_txBuf` | :184, :186-188 | `EncodeEntityPacket` :298; `SendEntities` :2846 | B (encode once, send the same chunks to every guest; see 3.2) |
| 29-33 | `g_joinNonce`, `g_joinCheck`, `g_joinState`, `g_joinGen`, `g_joinCodeText` | :49-54 | guest side, one host | B |
| 34 | `g_strictPeer` **gate shape** (not a singleton) | :32 | compares **IP only**: :2147, :2158, :2167, :2197. Same-PC instances all share 127.0.0.1 or the LAN IP, so the source cannot be attributed by IP. Needs ip+port or relay slot (`SameAddr` :1507). | A-path |
| - | `PeerClock` pong destination (code path) | - | :2161 replies to `peer`, not to `from` | A-path |

Totals for `net.cpp`: **14 A** (1-14) and **20 B** (15-33 minus one; `g_rxShadow..g_txBuf` counted as 8). There are
also 2 code paths that must change (34 and the pong destination).

### 1.2 `peer_clock.cpp`

| global(s) | decl | role | cat |
|---|---|---|---|
| `g_est`, `g_out[16]`, `g_seq`, `g_nextPing`, `g_lastHost`, `g_txPing`, `g_rxPing`, `g_rxPong`, `g_bad`, `g_lostOld` (10) | peer_clock.cpp:104-108 | One NTP estimator ("peer - local"). The guest's only master is the host, so one estimator per guest is correct. The host does not use its estimator: `HostUs` returns local at :142. | B |

* The only change needed is the pong destination (`net.cpp:2161`).
* The host should also stop pinging: `Send` calls `BuildPing` for every role (`net.cpp:2812-2813`).

### 1.3 `phase1.cpp` + `guard_brain.cpp`: puppet / peer state

| # | global(s) | decl | readers / writers (functions) | cat |
|---|---|---|---|---|
| 1 | `g_puppet` | phase1.cpp:78 | `TrySpawnPuppet` :827; `DespawnPuppet` :3686-3688; lifecycle :16545-16617; `ApplyRemoteState` :3232 (34 refs to the puppet group); `PuppetActionBlock` :2984 (23); `NativeReplicaNavTick` :2300 (27); `NativeReplicaDrive` :2086 (8); `PushSnapshot`/`ComputeInterpolated` :14886/:14915 (28); `LogPuppetMode` :1900; `isPlayerUpdate` :14700; `OnFrameInner` :15952 (42). There are 224 references to the puppet-group symbols across 27 functions (sweep today). | A |
| 2 | `g_blockReg` | :79 | set :804; cleared :3690, :16559; read by the pad hook `MyGetUnusedPadID` :16991 | A |
| 3-4 | `g_spawnTries`, `g_spawnCd` | :80-81 | lifecycle :16565, :16574, :16583, :16593-16600 | A |
| 5-6 | `g_puppetWorldId`, `g_puppetVtbl` | :82-83 | lifecycle :16546-16610 | A |
| 7-8 | `g_lastRemoteCtx`, `g_lastActionAlias` | :87, :89 | `ApplyRemoteState` :3044, :3604; reset at :3691-3692, :16561-16562, :16606-16607 | A |
| 9-14 | `g_blendFixAlias`, `g_blendFixLen`, `g_blendFixStartFromEnd`, `g_blendFixTargetStart`, `g_blendFixFlags`, `g_blendFixWait` | :92-97 | `PuppetActionBlock` (:3035) | A |
| 15-17 | `g_casActivated`, `g_bhvState`, `g_switchCd` | :100, :121-122 | reset at :3693-3695, :16563-16564, :16608-16609 | A |
| 18-20 | `g_peerPos`, `g_peerPosValid`, `g_peerPosTick` | :166-168 | written in `ApplyRemoteState` :3234-3239. Readers: `IsRelevantToPeer` :172-178 (host scope); `Phase1_HostPos` :1939-1941 (SpawnShare, traversal_probe); `ShipClassBindFor` steal :5564-5575; diag :6624-6629; `CaptureGuards` reference position :7001. **Meaning differs by role:** on the host it is the guest's position, on a guest it is the host's. | A |
| 21-22 | `s_pfcActive`, `s_pfcIssued` | :1404-1405 | PuppetFightCarry (:2918) | A |
| 23 | `s_pupCollisionEnt` | :1864 | :3543, :16611 | A |
| 24-33 | `g_nrLatestDest`, `g_nrLatestSprint`, `g_nrLatestMvt`, `g_nrLatestCtx`, `g_nrClimbValid`, `g_nrClimbIn`, `s_nrHolds`, `s_nrHoldN`, `s_nrHoldSeq`, `s_nrTgt` | :1934-1936, :1943, :1996, :2043 | written from the newest packet :16382-16400. Read by NativeReplica :2086-2300 and by `Phase1_PeerContextId` :1937 | A |
| 34-37 | `s_pupHumanKey`, `s_pupEnt`, `s_pupM`, `s_pupHaveM` | :9030-9033 | `PuppetOwnNote` :9035; `Phase1_PuppetEntity` :9042; `PuppetOwnClear` :9152; `OwnDrain` (:11018, any thread, keyed by `Human*`) | A |
| 38-43 | `g_snaps`, `g_snapCount`, `g_snapHead`, `g_lastSnapSeq`, `g_haveSnapSeq`, `s_lastLerpT` | :14720-14725 | `PushSnapshot` :14886; `ComputeInterpolated` :14915; resets at :16566, :16575, :16584 | A |
| 44-52 | `OnFrameInner` statics: `lastFreshMs`, `lastRawSeq`, `despawnGrace`, `s_lastRaw`, `s_haveLastRaw`, `s_peerWasPresent`, `lastPeerKey`, `lastPkValid`, `s_passengerWasOn` | :16348-16350, :16379, :16443, :16493-16494, :16636 | presence, scene and lifecycle gating :16401-16536 | A |
| 53-55 | PDR: `s_total`, `s_count` (function statics) and `PdrHit` (no victim field) | :10371, :10341 | `Phase1_PuppetHitPosted(att,...)` :10349 takes **no victim**; `PlayerDamageHostPump` :10369-10388 publishes ONE running total on `kPdrWire` | A |
| 56-57 | `TargetClass {TG_HOST_PLAYER, TG_GUEST_PLAYER}`, `kPuppetWire` | guard_brain.cpp:30, :79 | `ClassOf` :159-160; `ResolveTarget` :420-421; :1376-1377 (2-player encoding) | A |
| 58-60 | single-avatar wire ids: `kFiAvatarWire` (IC_FIGHT), PCHAN `0x5043480000000000\|key`, `kPdrWire` | phase1.cpp:10131/10641, :2725, :10331 | One sender identity per channel. Two guests would collide in the host's persisted-key table and in the receive order state. | A |
| D1-D13 | ghost ship: `g_ghostShip`, `g_ghostObjId`, `g_ghostSyncPos`, `g_ghostSyncQuat`, `g_ghostSyncHP`, `g_ghostAppliedHP`, `g_ghostPeerMaxHP`, `g_ghostPeerClass`, `g_ghostHasSync`, `g_ghostSyncMs`, `g_ghostSyncWorldId`, `g_ghostPeerNoShip`, `g_ghostAuto` | :1223-1230, :1582-1593 | `ApplyRemoteState` :3242-3313; frame :16690-16825 | D |
| D14 | `g_padGatePuppet` | :522 | local pad-gate test only (:822) | D |

Totals for `phase1.cpp` + `guard_brain.cpp`: **60 A** and **14 D**.

* **Not counted:** guest-side mirror tables keyed by host guard (`s_guestSlot` :6372, `s_guestObj` :5980, `s_galG`
  :10274, `s_gktWatch` :7353). They are single-source (B) under the star.
* **Also not counted:** the smoothing statistics `s_interp*`/`s_applied*` (:14737-14758). They are diagnostics and
  should be per-slot only for the oracle lines.

### 1.4 External "the other player" call sites (`Phase1_PuppetEntity()`, declared phase1.cpp:9042)

| file | call lines |
|---|---|
| guard_brain.cpp | 160, 420, 1376, 1641, 1953 |
| guard_poi.cpp | 114, 208, 304, 337, 411 |
| guard_sight.cpp | 145, 295 |
| event_probe.cpp | 133 |
| fight_probe.cpp | 44 |
| player_damage_probe.cpp | 74 |
| puppet_stim.cpp | 183 |
| react_probe.cpp | 68 |
| traversal_probe.cpp | 48 |

That is 18 call sites in 9 files. Keep `Phase1_PuppetEntity()` with the meaning "primary peer's puppet". On the host
that is slot 1; on a guest it is slot 0, the host. Add `Phase1_PuppetEntitySlot(int)`, `Phase1_PuppetSlotOf(void*)`
and `Phase1_IsAnyPuppet(void*)`. Migrate only the guard and damage sites (S9/S10). The probes stay primary-only.

### 1.5 Count

* **A = 74** (net 14 + phase1/guard_brain 60).
* **B = 30** (net 20 + peer_clock 10).
* **D = 14.**
* **Total = 118 globals**, plus 2 net code paths and 18 external call sites.

---

## 2. Authority model for N peers

### 2.1 Roles and slots

* **Player slot** is a `u8`: 0 = host, 1..3 = guests. "Instance slot" (same-PC mutex, section 6.2) is a different
  thing and must never be confused with the player slot.
* The host is authoritative for the world (guards, ships, kills, sails, coord, spawns). This is unchanged:
  `g_entHost == 1` gates at phase1.cpp:9048, :10350, :12166.
* **Each guest is authoritative for its own player.** It sends its `PlayerState` to the host, as `Net::Send` does
  today (phase1.cpp:16357).
* **Host fan-out per tick:**
  * the host's own `PlayerState` goes to every ready guest, with `originSlot = 0`;
  * each guest k's newest `PlayerState` is relayed to every other guest, with `originSlot = k`;
  * the entity snapshot is encoded once and the same chunks go to every guest;
  * intents are broadcast or unicast per channel (2.4).
* **The host never trusts `originSlot` from a guest.** It derives the slot from the datagram source: the endpoint
  (ip+port), or the relay `rh.slot` (net.cpp:2118).

### 2.2 Join, learning the other guests, leave

1. **Admission** (`HandleLobby`, host branch :1551-1603). The table replaces `g_peer`/`g_lockedNonce`.
   * A HELLO whose endpoint (or nonce) is already in the table: re-WELCOME silently (same rule as :1566-1574).
   * Otherwise take the first free guest slot `< MaxPeers`.
   * The re-lock rule (:1576-1590) becomes per slot: the same machine with a new port, or the slot's own guest silent
     for more than 10 s, frees that slot.
   * Full room: no WELCOME. Keep the existing "ignored: guest slot held" line (:1586) and add `full=1`.
   * Through the relay every guest shares the server address, so the key is `(relay, rh.slot)`. This is already how
     `rxSlot != peerSlot` filters (:2139).
2. **Roster datagram `'AC4S'` (new magic, proto 17).** The host sends it to each guest on admission, on any change,
   and every 1 s.
   * Layout: `{magic, protoVer, epoch u32, yourSlot u8, presentMask u8, rsv u16}` = 16 B.
   * It is unreliable but repeated, so loss costs at most one second.
   * It cannot ride on WELCOME, because `LobbyPacket` is frozen by design (netstate.h:177-178, static_assert :197).
   * Guests need only slot ids and presence, never each other's endpoints (star).
3. **Leave.**
   * After `kPeerLiveMs = 2000` (phase1.cpp:1592) with no fresh packet, the per-slot `despawnGrace` (> 180 frames,
     today :16581) despawns that puppet on every machine.
   * After 10 s the host frees the slot and bumps the roster epoch.
   * The host then calls `ForgetIntents` for that origin's keys, so persisted values are not replayed to the next
     occupant.
   * The guests drop that slot's interpolation buffer.
4. **Host leaves.** Guests see no packets for that long, and every puppet despawns. This matches today's guest
   behaviour.

### 2.3 Scene / world gating per slot

* Today one `raw` packet decides `protoOk`, `sameScene`, `rawSameWorld` and `peerPresent` (:16407-16440).
* These become per-slot. Each slot compares its newest packet's `worldId`/`sceneKey` with the local ones.
  * A guest in an interior hides only its own puppet.
* The scene-change cache invalidation at :16503-16514 (drops `s_entHealthN` and other caches) must stay keyed on the
  **local** key change plus the **host's** key (slot 0 on guests). Otherwise 3 guests moving between cells would wipe
  the kill-lane accumulators 3x as often. That accumulator wipe is the D-017 failure (:16487-16491).

### 2.4 Per-peer lanes

| lane / channel | today | N-peer rule |
|---|---|---|
| Entity snapshot (`EK_SHIP`/`EK_GUARD`) | host -> peer | host -> all, identical bytes |
| Kill (`EK_KILL`) | host -> peer | host -> all |
| `IC_BRAIN`, `IC_ACTION`, `IC_SHIP`, `IC_COORD`, `IC_SPAWN` (host-published, guard/world keyed) | broadcast | broadcast (dstMask = all) |
| `IC_PDAMAGE` (PlayerDamageRelay) | one running total, `kPdrWire` (:10331, :10383) | **per victim slot.** `Phase1_PuppetHitPosted` gains the victim entity and maps it with `PuppetSlotOf`. There is one running total per victim, and it is unicast to that guest. |
| `IC_ATK_A/B/C` (AttackForward, host -> "owner") | one owner (:10523) | owner = the attacked puppet's slot; unicast |
| `IC_DAMAGE` (OwnerDamage, guest -> host running total per guard, :9232, :10635) | one sender | The host must key the running total by `(fromPeer, guard)`. Two guests hitting the same guard otherwise interleave two totals into one baseline. UNVERIFIED: the host apply state was not read past :10635. |
| `IC_FIGHT` (`kFiAvatarWire`), `IC_PCHAN` (player channels) | both ways, one avatar | Guest k -> host. The host applies them to puppet k and **re-publishes** to the other guests with `slot = k`. The host's own go to all with `slot = 0`. |
| Guard target (brain `Cmd.tgt`) | `TG_HOST_PLAYER` / `TG_GUEST_PLAYER` (guard_brain.cpp:30) | When `MaxPeers > 1`: `TG_PLAYER = 1` plus the player slot in `Cmd.tgtObj`. That field already exists in the 32-B payload and is unused for player targets (:25). On receipt: slot == mine -> local player; otherwise puppet(slot). |
| Kill attribution | none needed today | The host decides deaths (unchanged). For logs only, record the last `IC_DAMAGE` `fromPeer` per guard. UNVERIFIED: no gameplay kill-credit logic was found in this pass (not searched exhaustively). |

---

## 3. Wire changes

### 3.1 Proto plan

| step | change | size | proto |
|---|---|---|---|
| S0-S4 | none on the wire (refactors and per-peer state) | - | 16 |
| S5 | `PlayerState.originSlot u8` at offset **569**. `hostTimeMs` sits at +565..568 (netstate.h:147; static_assert 576 at :156), so 569..575 is tail pad and the size stays 576. Add `static_assert(offsetof(PlayerState, originSlot) == 569)`. Add the `'AC4S'` roster (16 B). | +0 B / +16 B per s per guest | **17** |
| S9 | Intent semantics: `IntentRec.slot` (already on the wire, :903, always 0 today) carries the origin player slot for player channels. `IntentIdentity` (:863-865) becomes `wireId ? wireId ^ ((u64)slot << 56) : ...`, which is identical when slot = 0. | +0 B | **18** (recommended: same bytes, new meaning) |

* There is no envelope header.
* Wire tools that pin layouts must move in lockstep:
  * `tools/peer9.py`, `tools/lobby_peer.py` and `tools/wire_tap.py` exist (sizes 26318 / 17867 / -).
  * `ops/tools/wire_model_test.py` is named at netstate.h:156 but **was not found under `ref/AC4Coop-sail/tools`**.
    Locate it before S5.
* The relay needs no change (`kMaxMembers = 8`, relay_proto.h:16).
* The party launcher reports `maxPlay` "(2)" (party_proto.h:48). It must send `MaxPeers`.

### 3.2 Entity-lane fan-out

* The delta encoder keeps one `g_txShadow` (net.cpp:184), advanced once per encode.
* Sending the **same** chunk bytes to every guest is correct. Each guest has its own `g_rxShadow`, and a lost
  datagram self-heals at the 64-packet epoch (:192-193). That is exactly the same as today's single peer.
* A guest that joins mid-epoch sees what a rejoining peer sees today.
* Option B, per-guest scoping with a per-guest shadow, costs 4096 x `ShadowSlot` per guest (:181-185), and the
  encoder runs N times. Rejected for v1.
* Scope becomes the **union**: `IsRelevantToPeer` (:172) returns true if the point is within the radius of *any*
  present guest.

### 3.3 Size budget (4 players: host + 3 guests)

* **Rate.** `PlayerState` is sent once per player Human update (phase1.cpp:16357). The source states that packets
  arrive at about 20 Hz against 60 fps (:16374-16375). That figure is stated in source, not measured in this pass.
  Budgets are given at R = 20 and at a worst case of R = 60.
* **Datagram:** 576 B + 28 B IP/UDP = 604 B (+16 B through the relay, relay_proto.h:38).

| flow | formula | R=20 | R=60 |
|---|---|---|---|
| host up, player lane (own x3 + relay 3x2) | 9 x 604 x R | 108.7 KB/s (0.87 Mbit/s) | 326 KB/s (2.6 Mbit/s) |
| host down, player lane | 3 x 604 x R | 36.2 KB/s | 109 KB/s |
| guest up | 604 x R | 12.1 KB/s | 36.2 KB/s |
| guest down, player lane | 3 x 604 x R | 36.2 KB/s | 109 KB/s |
| host up, entity lane, worst case | 3 x 15 chunks x 1170 B x SnapshotHz 20 (`ENTITY_CHUNK_MAX_TOTAL` net.cpp:206, chunk :204) | 1.05 MB/s (8.4 Mbit/s) | - |
| host up, entity lane, typical | 3 x E | UNVERIFIED: E = today's `[Net] txBytes` per 5 s from a 2-player log (not read) | - |
| intent lane | <= 4 dgrams x 1170 per pump per peer (net.cpp:843, :377) | bursty; resend-bounded | - |

* The worst case, about 9.3 Mbit/s up, exceeds many home uplinks.
* **Mitigations, in order:**
  1. Relay guest-to-guest player states at 10 Hz when the receiving guest is more than 100 m away. The host already
     knows every position.
  2. Compact `PlayerState`. `blendFactors` (184 B) plus the `ContextBlock` reserve (128 B) are 312 of 576 B
     (netstate.h:95, :46).
  3. Option B scoping.
* Measure E before S5. Its oracle needs a number, not a guess.

### 3.4 Compatibility stance

**Lockstep builds only.** No mixed-version support is planned.

* The player lane already rejects a wrong size or protoVer (net.cpp:2146-2153, :2221).
* The lobby rejects a foreign protoVer with REJECT (:1552-1561).
* A MaxPeers=1 build and a MaxPeers=4 build of the *same* commit interoperate as 1+1.

---

## 4. Puppet manager

### 4.1 Structure

```
struct PuppetSlot {                 // one per remote player slot; index = player slot (0..3); own slot unused
  Entity* ent; void* vtbl; uint64_t worldId;                    // was g_puppet, g_puppetVtbl, g_puppetWorldId
  int spawnTries, spawnCd, despawnGrace;                        // g_spawnTries/Cd, OnFrameInner static
  int lastRemoteCtx; uint32_t lastActionAlias;                  // :87, :89
  BlendFix blendFix;                                            // :92-97
  bool casActivated; int bhvState, switchCd;                    // :100, :121-122
  Snap snaps[SNAP_MAX]; int snapCount, snapHead; uint32_t lastSnapSeq; bool haveSnapSeq; float lastLerpT;  // :14720-14725
  PlayerState lastRaw; bool haveLastRaw; uint64_t lastFreshMs; uint32_t lastRawSeq; bool wasPresent;     // :16348-16443
  uint32_t lastPeerKey; bool lastPkValid; bool passengerWasOn;                                            // :16493, :16636
  float pos[3]; bool posValid; uint64_t posTick;                // g_peerPos group :166-168
  NrState nr;  /* g_nrLatest*, g_nrClimb*, s_nrHolds, s_nrTgt :1934-2043 */
  PfcState pfc; void* collisionEnt;                             // :1404-1405, :1864
  OwnState own; /* s_pupHumanKey/Ent/M/HaveM :9030-9033 */
};
PuppetSlot g_pup[4];
```

* **Minimal-diff technique for S6.** The per-frame loop sets a `PuppetSlot* g_cur` before calling `ApplyRemoteState`,
  `PuppetActionBlock` and the NativeReplica functions. The old globals become `g_cur->field`. This is a mechanical
  rename of about 224 references (1.3 #1), not a signature change of 27 functions.
* At `MaxPeers = 1`, only `g_pup[primary]` exists and is used. That is the S6 oracle.
* **Own-update path (any thread).** `OwnDrain`/`PuppetOwnNote` match one `s_pupHumanKey` (:9030). This becomes a
  4-entry `Human* -> slot` table under the existing `s_pupLock` (:9034). `g_cur` must **not** be used there: it is
  game-thread state, and `OwnDrain` runs from the engine's Human update (:15851).

### 4.2 Per-frame drivers that must loop over slots

1. The `OnFrameInner` net block: drain, presence, scene, lifecycle, spawn and drive (phase1.cpp:16365-16683).
   * `Net::DrainRemote(batch, 8)` (:16369) becomes `DrainRemote(slot, ...)` per present slot.
2. `PushSnapshot` / `ComputeInterpolated` (:14886, :14915): per-slot ring.
3. `Phase1::ApplyRemoteState` (:3232). It also writes `g_peerPos` and the ghost-ship latch.
   * On guests, the ghost latch is fed only from slot 0. That is deferred group D.
4. `PuppetActionBlock` (:2984), `NativeReplicaDrive` (:2086), `NativeReplicaNavTick` (:2300), `LogPuppetMode` (:1900).
5. `OwnDrain` (:11018) and `OwnOverlapNote` (:11242), via the Human -> slot table.
6. `FightIntentApply` (:10694): pick the slot by message `slot`.
7. `DespawnPuppet` (:3685) becomes `DespawnPuppet(slot)`. That includes `GuardPoi::LeaveFightBeforeDespawn(dead)` (:3701).
8. `TrySpawnPuppet` (:703) becomes `TrySpawnPuppet(slot)`.
   * **One spawn per frame, globally.** Today the build faults in about half of the sessions on the first try
     (:668-670). Three simultaneous builds multiply the risk, so spawns are staggered with a global cooldown.
   * `PuppetSkelAttach` (:834) runs per spawn.
9. The `[Health]` line (:16472) gets a per-slot `peerMs`.
10. `PlayerDamageHostPump` (:10369) and `AttackForwardHostPump`: per victim slot.

### 4.3 Engine-side limits (all UNVERIFIED)

| id | question | why it matters | how to settle (static first, RULES-RE 9) |
|---|---|---|---|
| E1 | Can the world hold 3 extra player-archetype (Edward) bodies built with the player's cached builder and selector (`PlayerProgression::GetCachedSelector/BuilderHandle`, :716-717)? Memory, streaming budget, and the per-thread duplication stack (:673-683). | 3x the build | Decompile the builder's resource ref-counting; then a live census of 3 spawns (S8 oracle) |
| E2 | `PlayerPadManager` slot count. The detour scans 8 (`[padMgr + i*4]`, :16992); the array length is not verified. | Each puppet takes one pad slot through `GetUnusedPadID` (:16980-17001) | IDA: the `PlayerPadManager` ctor / the `GetUnusedPadID` body at 0x744CF0 (RVA 0x344CF0, :17005) |
| E3 | Does a puppet that holds pad 2 or 3 cause input polling or gamer-profile enrollment? `TrySpawnPuppet` claims `AddToWorldInternal` "skips player/gamer/pad enrollment" (:802), but `GetUnusedPadID` is still called. | Phantom input, or a crash | IDA: `sub_18317F0` (named at :16985) |
| E4 | **Latent today:** `g_blockReg` stays set from spawn (:804) until despawn (:3690). Meanwhile `MyGetUnusedPadID` forces an empty pad for **every** caller (:16991), including the real player's re-add on reload or respawn while a puppet exists. | Could hand the real player pad != 0 (UNVERIFIED that the re-add calls it). With N puppets the window is permanent. | Gate the force on "spawn in progress" (set around `AddEntity` :804-805 until the deferred add completes), not on "a puppet exists". First prove the deferred-add completion point in IDA. |
| E5 | `RegisterPad1` (:814) is a no-net local test (`!Net::Enabled()`). | Not on the multi-guest path | none (leave as is) |
| E6 | Per-frame cost of 3 driven puppets (NativeReplica nav and action writes) and 3x own-update hooks | Frame time | `[Health]` frame-time line per slot (S8 oracle) |
| E7 | AC4BFMP: player slots and spawn-from-archetype for N players (RULES-RE 4) | Prior art for E1-E3 | Not checked in this pass |

---

## 5. Guards perceiving multiple puppets

From `ops/evidence/guard-perceive-puppet-design-2026-11-27.md`:

* **G1** (sight request create `0x103D61D` / retarget `0x103D7A1`) holds exactly one player-kind target per sensor
  per tick. The G2 structural slot `+0xF8` is described at §G2 lines 76-82.
* **G3** (CRLDetect start `0x131EFD5`) should return the body that `CRLDetect+0x74` already holds (§3.1 item 3,
  lines 208-211).
* **G4** (`0x6F6010`, `0x65A688`) lends the puppet iff the record says DETECT and is less than 3 s old (lines
  212-215). `0x1B06D51` stays the host player's (line 216).

How this generalises to N:

1. **Record:** `PT[guard] = { bodySlot u8 (0 = host player, k = puppet of guest k), src, sinceMs, lastVisMs[4] }`.
   * The existing 256-guard table (design §2.1, G1-retarget row) gets a slot byte instead of the PLAYER/PUPPET bit.
2. **G1, sticky over a candidate set.**
   * Candidates: the host player plus every live puppet whose slot is present and in the same scene (2.3).
   * Keep the current body while it is visible.
   * When it has been invisible for at least `T_lose` (1.5 s), probe the others round-robin, at least `T_probe`
     (0.5 s) each, and adopt the first visible one in range.
   * **Consequence of G2's one-slot rule:** with 4 bodies, a full probe cycle takes 1.5 s (3 x 0.5 s). Worst-case
     acquisition of the last body is about `T_lose + 1.5 s` = 3 s. This is a latency regression that the 1-puppet
     design does not have. UNVERIFIED whether it matters in play. A tunable is `T_probe` scaled by 1/(N-1).
3. **G3:** resolve the `+0x74` handle against {player, `g_pup[k].ent`} handles (the `+0xC8` handle convention, design
   lines 41, 89). Unchanged in kind.
4. **G4:** lend `g_pup[k].ent` iff `PT.bodySlot == k`, under the same DETECT/3 s rule. `0x1B06D51` stays the host's
   world-level flag. Notoriety and alert stay shared and host-owned (design §2.3, §3.3 row `World+0x8E0`).
5. **Replication** (design §4, message U5 not built): carry `targetSlot u8` instead of `targetIsPuppet`. On guest k,
   `targetSlot == k` means its local player; anything else means `g_pup[targetSlot]`.
   * This is the same mapping as the brain `TG_PLAYER` rule (2.4).
6. **Host only**, unchanged (design §4 lines 254-257).
7. **Consumers of `Phase1_PuppetEntity()`** in guard_sight / guard_poi / guard_brain (1.4) switch to
   `Phase1_IsAnyPuppet` / `PuppetSlotOf`.

---

## 6. Staged implementation plan

Every slice:

* is at most about 400 changed lines (excluding receipts);
* builds (`MSBuild ... /p:Platform=x86`);
* passes `py tools\spine_gate.py` and, where a patch site changes, `py tools\verify_signatures.py`;
* sits behind `[Net] MaxPeers` (default 1).

**The MaxPeers=1 regression oracle (R1)**, used by every slice:

* Run the same-PC 2-copy session before and after, with the same ini. Record the ASI sha256 and commit.
* PASS iff:
  * `SelfTestWire` / `SelfTestLobby` / `SelfTestIntent` / `peerclock` selftests print PASS;
  * `[E] ev=link-up` appears exactly once per side, with no link-down flapping;
  * `[Net] spawn succeeded` appears once;
  * `[Health] rejects=0 protoMismatch=0 sizeMismatch=0`;
  * through S4 only: `wire_tap.py` shows the same datagram lengths and magics in the same order for the first 200
    datagrams.
* A changed number is a FAIL until explained.

### 6.1 Slices

| # | title | est. lines | PASS/FAIL oracle (beyond R1) |
|---|---|---|---|
| S0 | `[Net] MaxPeers` ini (clamp 1..4), logged in the config dump (phase1.cpp:15899-15932 table) and in `[Net] up`; `Net::MaxPeers()`; no behaviour | 40 | `[Net] MaxPeers=1` is logged; values 0 and 9 log clamped to 1 and 4 |
| S1 | Instance slot 1..4: keep `AC4Coop_InstanceSlot_v1` (slot-1 marker) and add `..._s2..s4`, first free wins; `Net::InstanceSlot()`; `IsSecondInstance()` = slot > 1 (role rule phase1.cpp:12168 unchanged); `net_log` for slot > 1 goes to `net_log_slot<k>.txt`, because `net_log.txt` is `_SH_DENYWR` and only the first copy can write it (net.cpp:125, :128-129) | 80 | Launch 4 copies: the logs show `instance slot=1,2,3,4` once each. **Negative control:** today's build prints `slot=2` for copies 3 and 4 (one mutex, :150-155). |
| S2 | Peer table, N=1 inside: `struct Peer {addr, relaySlot, ready, lastRecvMs, lockedNonce, linkVia, remote, haveRemote, rxq...}`, `g_peers[4]`, all of today's API on `g_peers[0]` (1.1 #1-11) | 300 | R1 with byte-equal `wire_tap` lengths and order; `py tools\lobby_peer.py` host/join selftest unchanged |
| S3 | Multi-peer link (host): endpoint attribution by ip+port or relay slot (replaces the IP-only gates :2147-2197 when MaxPeers > 1); HELLO admits up to MaxPeers-1 guests (2.2-1); `Send` / `SendEntities` / `PumpIntents` loop over ready peers; `DrainRemote(slot,..)`, `MillisSinceRecv(slot)`; pong to `from` (:2161); the host stops pinging | 350 | Real host (MaxPeers=3) plus 2 synthetic guests (`lobby_peer.py --join` then `peer9.py` streaming from 2 ports). Host log: `guest joined slot=1`, `slot=2`; per-slot rx counters both > 0; each guest receives the entity chunks (`wire_tap`). **Control:** the same run with MaxPeers=1 logs `ignored: guest slot held` (:1586) for the 2nd HELLO. |
| S4 | Intent lane per peer: `IntentPeer peer[4]`; `Receive(fromPeer)`; `Publish(..., dstMask = all)`; `Poll` returns `fromPeer` (local field, not wire); persisted keys shared, `baseDone` per peer | 300 | `SelfTestIntent` extended to 3 lanes on the virtual clock (host A, guests B and C, 5 % loss): both B->A and C->A deliver in order, `A.st.peerResets == 2` exactly (today's single peer would thrash, :1160), and an A broadcast reaches both. The golden vector at :1267 is unchanged. |
| S5 | **Proto 17:** `originSlot` @569; `'AC4S'` roster; host relays guest PlayerStates (originSlot = k); guests demux `DrainRemote` by originSlot; `peer9.py` and the wire tools updated | 250 | Wire tools' `--selftest` pins offset 569 and size 576. Host plus 2 synthetic guests: guest A receives originSlot {0,2} only, at about R each (new `[MG] rx slot=k n=` line); roster `presentMask` = 0b0111. MaxPeers=1: no relay, and originSlot is always 0. |
| S6a | PuppetSlot struct + per-slot interpolation and lifecycle (4.2 items 1-2), `g_cur` introduced, slot = primary only | 350 | R1, plus `[Net] spawn succeeded` / `puppet despawned` / `puppet entity gone` counts and the smoothing `maxD` within the baseline run's spread (3 runs each) |
| S6b | Move groups 7-17 and 21-23 (1.3) behind `g_cur` (`ApplyRemoteState`, `PuppetActionBlock`) | 300 | R1, plus `[ActMatch]` match % within the baseline spread (ActMatchProbe=1) |
| S6c | NativeReplica state (24-33) and own-update Human -> slot table (34-37) | 300 | R1 with NativeReplica=1, plus `[NR]` stats lines unchanged in shape and rate |
| S7 | Pad hook: force only while a spawn is in progress (E4), once E2/E3 are settled in IDA (receipt in `decomp/units.json`) | 60 | `verify_signatures` PASS; `[Phase1] GetUnusedPadID -> forced empty pad k` appears only between AddEntity and the add completing. **Control:** a reload with a puppet present logs no forced pad for the player. |
| S8 | **Multi-puppet on**: loop slots in the lifecycle, a global spawn stagger, `DespawnPuppet(slot)`, per-slot scene gating (2.3), ghost ship primary-only (D) | 300 | 3 copies on one PC (host + 2 join): the host shows 2 distinct puppet entity pointers spawned and driven (per-slot apply counters > 0); each guest shows 2 puppets (host + the other guest); pads 1 and 2 forced; 10 min with no crash and no `EXCEPTION` lines. Then guest 2 quits: on both other machines its puppet despawns within 3 s + grace and the roster drops the slot. 4 copies is a stretch run (E1). |
| S9 | **Proto 18:** per-player intents: `IntentIdentity` slot mix; IC_FIGHT and IC_PCHAN forward with `slot = origin`; PDR victim slot plus a per-victim total, unicast; AttackForward owner = victim slot; OwnerDamage keyed `(fromPeer, guard)` | 350 | Host guards hit guest 1's puppet, then guest 2's. `[PDR] tx` shows victim slot 1, then 2. Guest 1's `[PDR] applied` grows only on the first phase and guest 2's only on the second. **Negative control:** guest 2's applied count stays flat during phase 1. |
| S10 | Brain `TG_PLAYER` + slot (guard_brain.cpp:30, 159-160, 420-421, 1376-1377); external call sites -> `Phase1_IsAnyPuppet` / `PuppetSlotOf` (1.4, guard files only) | 200 | Brain test command targeting each player slot resolves on each guest to the right body (`[Brain]` resolve lines: slot == own -> player pointer, else -> `g_pup[slot]` pointer) |
| S11 | Guard perception for N (section 5) and union scope (`IsRelevantToPeer` :172) | 300 | `[Perceive]` counters per slot: `pickPup[k] > 0` for each guest that stands nearest to a guard; `StartConflict(guard, PUPPETk)` seen for k = 1 and 2; snapshot `s_scopeInRadius` includes guards near each guest when they are more than 500 m apart |

Ghost ship per peer (D1-D13) is **not** in the stack. With `MaxPeers > 1` it follows the primary peer only (slot 0 on
guests, slot 1 on the host), and that gets logged.

### 6.2 Same-PC multi-instance: what must change for slots 3/4 and ports

* **Instance slot.** Today there is one mutex (net.cpp:150), so copies 3 and 4 both say "slot 2". S1 fixes this.
* **Ports.** Slot 1 binds `LocalPort` (:2579). Any slot > 1 in Mode=join or lobby binds an **ephemeral** port (:2584),
  so no port change is needed for slots 3 and 4 in lobby modes.
  * **Manual mode cannot carry more than 2.** Slot 2 binds `PeerPort` (:2579), and with `SO_REUSEADDR` (:2569) copies
    3 and 4 would also bind `PeerPort`. The last binder wins the datagrams (:2565-2568).
  * Rule: `MaxPeers > 1` requires slot 1 in `Mode=host` and the other slots in `Mode=join`, using the same-PC code
    `127.0.0.1:LocalPort` (lobby_peer.py prints it, :235).
  * Otherwise log a refusal and force MaxPeers=1.
* **Shared ini.** If the copies share one `AC4Coop.ini`, Mode cannot differ per copy.
  * Add per-instance-slot overrides `[Net.Slot<k>] Mode=..., JoinCode=...`, read after S1 decides the slot.
  * UNVERIFIED: how today's 2-copy runbook sets Mode for the second copy. `docs/ops/TWO-MACHINE-RUNBOOK.md` and the
    same-PC launcher were not read.
* **Bind address.** `BindIP=auto` already keeps all adapters for a 127.x join code (:2606-2608).
* **Logs.** `phase1_log_<pid>.txt` is per process (phase1.cpp:207); `net_log` is fixed in S1.
* **Window layout.** `tools/arrange_windows.ps1:7` handles 2 copies; extend it to a 2x2 grid for the S8 oracle.
* **Cheaper oracle.** For S3-S5, 1 real game plus 2-3 synthetic Python peers (`peer9.py`, `lobby_peer.py`) replace
  the extra game copies. Real copies are needed from S6a onwards (puppets).

---

## 7. Risks and UNVERIFIED list

### 7.1 Top risks

1. **R1: Engine capacity for 3 extra player bodies (E1-E3).**
   * The first build already faults in about half of the sessions (phase1.cpp:668-670).
   * The pad-slot behaviour for pads 2 and 3 has not been read.
   * This can stop the plan at S8, so settle E2/E3 in IDA **before** S6. That is cheap, and the refactors are not.
2. **R2: Upstream bandwidth on the host.**
   * Worst case is about 9.3 Mbit/s (3.3); at a 60 Hz player rate the player lane alone is 2.6 Mbit/s.
   * Typical E has not been measured. Measure before S5, and plan the 10 Hz far-relay mitigation.
3. **R3: The intent lane cannot take a second sender as it is.** `Receive` resets on every `senderInc` change
   (net.cpp:1160). S4 must land before any multi-guest run with `IntentLane=1`, otherwise lanes thrash silently
   (`peerResets` climbs).
4. **R4: The pad hook is latent today (E4).** It forces a pad for every caller while any puppet exists. With N
   puppets that window is permanent. It could reassign the real player's pad on reload (UNVERIFIED).
5. **R5: Shared state keyed on "the peer" in damage and AI.**
   * `IC_DAMAGE` totals, PDR totals (:10371) and the brain targets (guard_brain.cpp:30) silently mix players.
     Damage may land on the wrong player with no error line.
   * S9/S10 oracles need negative controls per player, as written in 6.1.

Also noted: scene-cache invalidation churn (2.3); G1 acquisition latency with 4 bodies (5.2); the ghost ship being
primary-only; the 224-reference mechanical rename in S6 (review fatigue); and the inventory being name-filtered (1.0).

### 7.2 UNVERIFIED

* U1: player packet rate of about 20 Hz. It is stated in source (:16374), not measured.
* U2: typical entity-lane bytes per second (E).
* U3: E1-E7 (4.3).
* U4: the OwnerDamage host apply state layout past :10635.
* U5: whether any kill-credit logic exists.
* U6: G1 latency impact (5.2).
* U7: `ops/tools/wire_model_test.py` location (named in netstate.h:156, not found under `ref/AC4Coop-sail/tools`).
* U8: how the current same-PC runbook sets Mode per copy (6.2).
* U9: the AC4BFMP checks for N-player slots (RULES-RE 4); not done in this pass.
* U10: the size of `IntentPeer` x 4. My estimate is about 110 KB each from the field list at :948-962; ask the
  compiler (`static_assert`/`sizeof` print) per LESSONS §1.
* U11: about 480 `phase1.cpp` file-scope statics outside the name filter (1.0).
