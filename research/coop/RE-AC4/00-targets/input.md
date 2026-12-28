# input.md — engine-native second player: input path

**Question:** is there any path from a second XInput device into a movement command, or does the SP
exe squash all pads into one local player's input?

**Answer so far: it squashes.** The SP pad manager polls every pad but selects exactly one
(`local_c`) as the active device and hands only that pad to the player. There is no evidence of a
second local player input context anywhere in the corpus. See "Verdict" at the bottom.

## Key evidence (verbatim)

`FUN_00a07f20` — PadManager update, `part_00065.c:18045`. One selected pad wins:

```c
  local_c = local_10;
  ...
  uVar5 = *(ushort *)((int)in_ECX + 0x76e) - 1;
  if ((uint)in_ECX[0x1dc] <= uVar5) {
    local_10 = uVar5 * 0x230;
    do {
      piVar9 = (int *)(local_10 + in_ECX[0x1da]);
      ...
        (**(code **)(*piVar2 + 0x38))(iVar6);      // per-pad virtual call
        cVar3 = FUN_00a05af0();                    // "is this pad claiming the player?"
        if (cVar3 != '\0') {
          local_c = uVar5;                         // last claimant wins
        }
```

`FUN_00a065d0` — hot-plug / active-pad scan, `part_00065.c:16803`:

```c
      iVar2 = XInputGetState(*(undefined4 *)(iVar3 + 0x214 + *(int *)(in_ECX + 0x768)),local_18);
      if (iVar2 == 0) {
        if (*(ushort *)(in_ECX + 0x76e) <= uVar4) {
          return;
        }
        *(uint *)(in_ECX + 0x764) = uVar4;          // "active pad index" = found index
```

`FUN_00a28a50` — per-device XInput pad object update, `part_00067.c:1624`:

```c
  iVar3 = XInputGetState(in_ECX[0x1d8],local_1c);
  ...
      XInputGetCapabilities(in_ECX[0x1d8],1,piVar1);
    in_ECX[0xd0] = (int)((float)(int)local_14 * 3.051851e-05);   // 1/32768 stick normalise
```

### Pad manager object layout (from the two functions above)

| Offset | Meaning |
|---|---|
| `+0x764` | active pad index (uint) |
| `+0x768` | pad array base pointer |
| `+0x76e` | pad count (ushort) |
| `+0x774` | scan limit / connected count (uint) |
| `+0x778` | "prefer last pad" flag |
| `+0x1d8` | this device's XInput user index (per-device object) |
| `+0x1d9` | **current player's pad index** (single value — this is the merge) |
| `+0x1da` | per-player pad array base |
| stride | `0x230` per pad slot; vtable slot `+0x38` is the "bind/update with player" call |

`FUN_00734500` (`part_00037.c:14382`) is a bare array-slot setter, consistent with
`RegisterPlayer(playerIndex, ptr)`:

```c
void FUN_00734500(undefined4 param_1,int param_2)
{
  int in_ECX;
  *(undefined4 *)(in_ECX + param_2 * 4) = param_1;
```

Its only in-corpus caller is `FUN_018317f0`.

## Candidates

| # | Address | Name | File:line | Why | Conf |
|---|---|---|---|---|---|
| 1 | `0x00A07F20` | FUN_00a07f20 | part_00065.c:18045 | The SP input merge: loops all pads, calls vtable `+0x38`, keeps one `local_c`, then calls `FUN_00a065d0` | 3 |
| 2 | `0x00A065D0` | FUN_00a065d0 | part_00065.c:16803 | Calls `XInputGetState` in a pad loop; writes active pad `+0x764`, count `+0x774`, stride `0x230` | 3 |
| 3 | `0x00A28A50` | FUN_00a28a50 | part_00067.c:1624 | Per-device XInput pad update; `XInputGetState` + `XInputGetCapabilities`; stick/trigger normalisation, button bitfield decode | 3 |
| 4 | `0x00A05AF0` | FUN_00a05af0 | part_00065.c | "Does this pad claim the player?" test inside the merge loop | 2 |
| 5 | `0x00A07E80` | FUN_00a07e80 | part_00065.c | First call of `FUN_00a07f20` — pre-update (state snapshot) before the pad loop | 2 |
| 6 | `0x00A06E20` | FUN_00a06e20 | part_00065.c | Called immediately after the pad merge loop — post-merge / device notify | 2 |
| 7 | `0x019C59D0` | FUN_019c59d0 | part_00xxx | Called twice in the merge loop to map pad slot → user/controller; returns index compared to `+0x22e` | 2 |
| 8 | `0x00734500` | FUN_00734500 | part_00037.c:14382 | Player-array slot setter (`*(ecx + idx*4) = arg`), matches `RegisterPlayer` | 2 |
| 9 | `0x018317F0` | FUN_018317f0 | part_00207.c | Only caller of `0x734500` — the registration site | 2 |
| 10 | `0x00ABF21A` | XInputGetState (import thunk) | part_00071.c | The "third call site" is the IAT thunk itself, not a caller. `// ==== XInputGetState @ 00abf21a ====` → self-referential indirect jump | 3 |
| 11 | `0x00ABF190` | FUN_00abf190 | part_00071.c | XInput slot/`dwUserIndex` validation wrapper immediately before the thunks (param checks against `-1/2/4/0x18`) | 2 |
| 12 | `0x00A1B6C0` | FUN_00a1b6c0 | part_00066.c:12208 | Input-device update called by both `0xA1B940` and `0xA1B790` | 2 |
| 13 | `0x00A1B940` | FUN_00a1b940 | part_00066.c:12363 | Input-device update; caller `0xA09170` | 2 |
| 14 | `0x00A1B790` | FUN_00a1b790 | part_00066.c | Second caller of `0xA1B6C0` — paired keyboard/pad path | 1 |
| 15 | `0x00A09170` | FUN_00a09170 | part_00066.c | Drives `0xA1B940`; near the input update region | 1 |
| 16 | `0x00A38120` | FUN_00a38120 | part_00067.c:14768 | Hash-map lookup, 6035 call sites, used by the ManagedObject/input getters — the engine's global registry accessor | 1 |
| 17 | `0x00A094D0` | FUN_00a094d0 | part_00065.c:19137 | 7994 callers, 3 callees — near-certain allocator/accessor used across the input module | 1 |
| 18 | `0x00A062A0` | FUN_00a062a0 | part_00065.c:16576 | 4571 callers, 0 callees — leaf accessor immediately above the pad scan; likely "get pad state" | 1 |
| 19 | `0x00A014A0` | FUN_00a014a0 | part_00065.c:12204 | 3886 callers in the input module | 1 |
| 20 | `0x00A09AB0` | FUN_00a09ab0 | part_00065.c:19552 | 3880 callers, 2 callees | 1 |
| 21 | `0x00A085B0` | FUN_00a085b0 | part_00065.c:18322 | 3679 callers; also called from the Physic thread init `0x42DD00` | 1 |
| 22 | `0x00A0C160` | FUN_00a0c160 | part_00065.c:21814 | 2046 callers, 8 callees — dispatch-shaped | 1 |
| 23 | `0x00A2B630` | FUN_00a2b630 | part_00067.c:3994 | 1464 callers; called by `0x9F0B10` right after the registry lookup | 1 |
| 24 | `0x00A2B760` | FUN_00a2b760 | part_00067.c:4070 | 1146 callers, 2 callees | 1 |
| 25 | `0x00A27530` | FUN_00a27530 | part_00067.c:173 | 1009 callers, 0 callees | 1 |
| 26 | `0x00A1C980` | FUN_00a1c980 | part_00066.c:13162 | 1003 callers, 0 callees | 1 |
| 27 | `0x00A200D0` | FUN_00a200d0 | part_00067.c | Target of the known `GetObjectID` `0x9F0B50`; two-arg form `(obj,0,1)` | 1 |
| 28 | `0x00A0C3D0` | FUN_00a0c3d0 | part_00066.c:3 | First function of the 0xA0Cxxxx block (module start) | 0 |

## Queries used

All run from `C:\Users\Administrator\bf4_re\sp_src`:

```powershell
gamedb sql -r . --json --sql "SELECT id,name FROM functions WHERE name LIKE '%Pad%' AND name NOT LIKE 'FUN_%' LIMIT 60"
# -> [] (no named input/pad functions exist in this corpus)

gamedb sql -r . --json --sql "SELECT s.id,s.line,substr(s.text,1,120) t,p.path FROM strings s JOIN files p ON p.id=s.file_id WHERE s.text LIKE '%Pad%' LIMIT 60"
# -> PadUp/PadRight/PadDown/PadLeft, FirePadButtonPressed/Released/StickChanged/Reconnected/Disconnected,
#    UseAnalogStickAsDPad, GET_PAD_TYPE  (event-name vocabulary only; no "PlayerPad"/"PadManager"/"Gamepad"/"XInput" strings)

gamedb sql -r . --json --sql "SELECT s.id,s.line,substr(s.text,1,140) t,p.path FROM strings s JOIN files p ON p.id=s.file_id WHERE s.text LIKE '%XInput%' OR s.text LIKE '%Gamepad%' LIMIT 40"
# -> []

gamedb sql -r . --json --sql "SELECT e.src_id,e.hits,e.line,sf.name src,p.path,f.start_line FROM edges e JOIN symbols sf ON sf.id=e.src_id JOIN functions f ON f.sym_id=sf.id JOIN files p ON p.id=f.file_id JOIN symbols sd ON sd.id=e.dst_id WHERE sd.name LIKE '%00a065d0%'"
# -> FUN_00a07f20 part_00065.c:18045 ; FUN_00a1b6c0 part_00066.c:12208 ; FUN_00a1b940 part_00066.c:12363

gamedb sql -r . --json --sql "SELECT sd.name dst,sf.name src,count(*) c FROM edges e JOIN symbols sd ON sd.id=e.dst_id JOIN symbols sf ON sf.id=e.src_id WHERE sd.name IN ('FUN_00a07f20','FUN_00a1b6c0','FUN_00a1b940','FUN_00734500','FUN_00a28a50') GROUP BY e.dst_id,e.src_id ORDER BY sd.name,c DESC LIMIT 40"
# -> FUN_00734500 <- FUN_018317f0 ; FUN_00a1b6c0 <- FUN_00a1b940 / FUN_00a1b790 ; FUN_00a1b940 <- FUN_00a09170
```

Bodies read verbatim: `part_00065.c:16795-16884`, `part_00065.c:18039-18135`,
`part_00067.c:1619-1712`, `part_00037.c:14370-14399`, `part_00071.c:20330-20440`.

## Verdict

- **Pad → entity path exists for exactly one local player.** `FUN_00a07f20` resolves one pad
  (`in_ECX[0x1d9]`) and drives per-pad vtable slot `+0x38`; the array `+0x1da` is indexed by that
  single value.
- **No `Player0`, `LocalPlayer`, `InputContext`, `ControlScheme`, `PlayerPadManager`, `Gamepad`
  strings exist in the SP corpus** — "no evidence found" for a multi-local-player input abstraction.
- The `+0x1d9`/`+0x1da` pair is the merge point to attack: a second player needs either a second
  pad-manager instance or a second `+0x1d9` slot, plus a distinct entity to receive the resulting
  movement command.
- Next function to reverse: **`0x00A07F20`** (see SUMMARY.md).
