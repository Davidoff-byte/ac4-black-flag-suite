# Who hit a fort's tower (AC4BFSP.exe, read in IDA 2026-12-25)
- 0x017FA3D0 is the damage step of a fort tower (reached through 0x017FAE60). Message: +0x34 attacker cell, +0x38 target cell, +0x40 kind (3 = damage), +0x4C amount, +0x54 weapon kind.
- It adds the amount to the fort's manager +0x40 and, unless the weapon kind is 4, one to +0x3C, only when 0x011DDED0(attacker) is true.
- 0x011DDED0 = the attacker is a ship (0x01038330) and its slot +184 (0x0121F100) returns byte +0x398. That byte has one plain setter, 0x011E98D0, plus the value it gets when the ship is made (0x011FE2A3).
- [SEEN LIVE N29p2-Sa: 10 readings of the Jackdaw set, 13 of other ships clear] the byte is set on the Jackdaw and on no other ship. METHOD: search of the exe for disp32 0x398 in 0x01000000-0x01400000, byte stores listed. COVERED: AC4BFSP.exe only.
- The game empties both counts itself: 0x01B84F00 (+0x3C) and 0x01B84F90 (+0x40), called from the tick 0x01BA0500 (through 0x01B94FD0) when a window ends or the limit is passed, and from 0x01B97670 when the player comes into reach. So a count of 0 does not mean no hit.
