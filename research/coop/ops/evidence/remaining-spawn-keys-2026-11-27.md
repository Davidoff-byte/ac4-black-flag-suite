# Remaining spawn keys — RE 2026-11-27

## Key model (spawn_census.cpp)
SpawnKeyNoteReq (req -> key): kind=SpawnPoint(item,w,loc,&anc); avt=ReadVt(anc).
- **STATIC key** assigned ONLY if kind==1 && avt==0x01E4CE90. key=KeyOf(w) (world point on 0.1m grid; top nibble 5).
- kind==1 && avt!=0x01E4CE90 -> **kind=4** (frame-1 with non-Entity anchor), no static key.
- kind values: 0 none, 1 static, 2 parent (*(e+8)!=0), 3 no anchor, 4 frame-1 non-Entity anchor.
- SpawnPoint requires pos vt==0x01E5F428, else kind=0.
- **CREW key** (minted in SpawnKeyHostNote when no static key): requires (kind==4 || kind==2) && avt==0x01E4A128, anchor=ship, sid=ShipIdOf(anc), (sid>>32)==0 && (sid>>28)==0xF (minted F* ship id; player's own ship has authored id -> skipped). key=(sid<<32)|CrewQ(loc), top nibble F.
- vt==0x01E4A128 = ship entity; vt==0x01E4CE90 = base entity (non-ship anchor gets kind=4).

## Remaining / unkeyed (no shared key yet)
1. **kind==1 but anchor vt != 0x01E4CE90** -> kind=4, no static key. (e.g. ship-anchored kind1 -> kind4.)
2. **kind==3** no-anchor, **kind==0** none, **kind==2 parent** non-ship -> unkeyed unless crew path (kind2 + avt==0x01E4A128 + minted sid).
3. **Crew on player's own ship**: sid authored (not F*) -> skipped. (37 crew bound then excluded.)
4. **AI-ship crews**: k_crewNoShip=... 0 bound (cause unmeasured). Requires kind4/2 + avt==0x01E4A128 + anchor==AI ship + Phase1_ScbHostOf(anchor)==shipLo. Likely failing on kind/avt/anchor or (sid>>28)==0xF. Needs runtime [KeyBind] crew miss + host unkeyed guard lines.
5. **random traffic** (kind1 but no stable world point / no shared anchor) -> no shared key.
6. **Ship crews (kind4) on minted ships**: covered by crew key IF anchor ship + minted sid.

## Coverage
keyed guards 12/32 (rest ship crews); 20 unkeyed = ship crews (kind2); AI-ship crews 0 bound.
Note: earlier comment says static-anchor key only kind==1 && avt==0x01E4CE90; ship-anchored + random unkeyed; crew keys added for kind4/2 ship-anchored.

## Conclusive next step
Run SpawnKeyBind=1 + ShipClassBind=2, read [KeyBind] reqKeys/entKeys/entNoKey/...crewResolved/crewNoShip + host unkeyed guard + crew miss lines to see which kind/avt/sid blocks AI-ship crews. Static scan cannot confirm runtime kind/avt.