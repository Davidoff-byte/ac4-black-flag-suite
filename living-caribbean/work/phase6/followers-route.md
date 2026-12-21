# Step 5 Followers — chosen-character spawn route (static, 2026-12-21)

Status: **route identified statically; chosen-character spawn NOT proven.** Nothing built for step 5 yet.

## Facts read from AC4BFSP.exe (work\phase6\tools\disasm.py / exe_bytes.py)

- SpawnNPCParams (vt 0x026FD610, ctor sub_189E010) and SpawnShipParams (vt 0x0270A538, ctor sub_197B9A0) both run the
  base SpawningParams ctor sub_462A80 (NPC via the SpawnCharacterParams ctor sub_189DE50, 0x0189DE53).
- Vtable diff (36 slots): slot 31 = the build (ship sub_1996AB0, character sub_1898E20); slot 32 = the template step
  (ship sub_46D6F0; NPC sub_18A03A0 and character sub_189FDE0). The NPC template step sub_18A03A0 ends in the same base
  step sub_46D6F0 (call at 0x018A0421) after its own +0xAC / +0x14 handling.
- The base template setter sub_469CC0(params, &hc) (thiscall, ret 4) copies hc into params+8 (sub_63CCB0) and frees +0x14.
  It is the setter the co-op mod uses for ships (WantJackdaw / ShipLook, live-proven for ships).
- Handles by id: sub_A0BE50(ecx 0x04DD5FA0, idlo, idhi, 0) gives a hard ref; release = lock dec [hc+8], at 0 (low 24 bits)
  sub_A0C160 (co-op spawnlib.cpp HandleRef / HandleUnref). Only usable when the object is already resident.

## Route (UNVERIFIED for NPCs)

1. Learn an armed NPC spec the engine itself submitted (co-op spawnlib library: params vt 0x026FD610).
2. Clone it as spawnlib does for ships; on the clone's params call sub_469CC0(params, &hc) with
   hc = HandleRef(0x7815F7672 CHR_G_M_Assassin or 0x7815F7677 CHR_G_F_Assassin).
3. Submit with sub_569560(spec, owner, ctx, 0, 0) on the game tick; take the built body; drive it (follow/regroup).

## Open, in order (each a numbered check before any follower logic)

- F1 residency: is either assassin template resident outside Tulum? Needs a game-tick HandleRef + immediate unref
  (not read-only: it takes a reference). Live-only fact.
- F2 (static answer 2026-12-21, live proof pending): the character build sub_1898E20 (slot 31) starts with the base build
  sub_46D8E0 (call at 0x01898E2E), the same one ships use; the NPC template step sub_18A03A0 ends in the base step
  sub_46D6F0 (0x018A0421), which takes +0x88 from the template at params+8 (co-op notes 0x0046D7BD / 0x0046D858). So the
  body comes from params+8, the field sub_469CC0 sets. +0xA0 is read after the build (0x01898E3D, not identified).
- F3 port of the spawnlib NPC library and its crash fixes (spec dtor 0x501DF0 redirect, request dtor 0x79C640): ~600 lines
  of co-op v2 code with live history; port, not rewrite.
- Then: LB tap = regroup / call, hold = dismiss (N1 LB events), reales cost, Brotherhood-held Empire areas only.

## Prior art for F1 (read 2026-12-21, ac4map/asi/ac4mapcreator.cpp)

- `ObjById` (line 1813): sub_A0BE50(0x04DD5FA0, lo, hi, 0) on the frame thread (render-camera hook), the reference kept in a
  map; resident = hc[0] & (hc[2] >> 31). The same call the co-op HandleRef uses.
- When the object is not resident, the Map Creator loads it from its forge with AddLoadTask sub_A2A6C0 into the current
  world's forge group (lines 1819-1824; live 2026-12-18). Warning recorded there: an id from a forge the current world
  did not open hangs the loader thread or faults in sub_A062E0. So outside Tulum the assassin template needs a forge the
  world has opened, or this route fails: F1 decides it.

## Earlier live evidence on F1 (bf-coop, read 2026-12-21)

- `bf-coop/P3-SPAWN-REPORT.md:24`: generic assassin 0x07815F7672 = `DataPC_extra_chr\CHR_G_M_Assassin.EntityBuilder`, used by
  SQ02_M40 mission cells 560/561/562/592.
- `bf-coop/SPAWN-RETHINK.md` §9-10 and `P7-SPAWN-REPORT.md`: a live Frida hook on the DynamicReference reader during a
  Havana load read 0x7815F7672 (Nov 2026), from the SQ02_M40 mission datablocks that load with Havana. So during the
  Havana load the reference is read; whether the builder stays resident (hc[2] < 0) is NOT shown. That is still F1.
- Same files: placed spawners pick their character at run time through a ProgressionCharacterSelector (empty in vanilla).
  Editing a spawner's data binding was read by the game but had no visible effect. That is one more reason for the runtime
  template route above.
