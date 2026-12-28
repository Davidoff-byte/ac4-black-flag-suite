"""Blunderbuss shells and throwing knives in Black Flag's economy, as data only (Community Patches ModPackages).

Edits, each checked against the bytes it changes:
  knives(boot)  Game Bootstrap Settings 0x800 (goes into Mods/FcWheel, which already replaces that datafile):
                - the throwing knife item. Black Flag's EconomicSystemSettings field KnifesObject points at
                  0xafd4f6f3, the item a knife throw removes (sub_13FAB80, tool 7), but no datafile of the game defines
                  it. A new InventoryItemSettings with that id: category 8 (tool 7 -> category 8, sub_14AA130),
                  rechargeable, the selector's own knife name line 266843.
                - its UIInventoryItem (ThrowingKnives_MapDesc picture) for stores and the inventory page.
                - category 8 container, level 0: room for 1 -> KNIFE_CAP.
                - the Rechargeables inventory page 0x78bae261c lists the knives and Freedom Cry's shells.
  loot(addon)   Freedom Cry's EconomicSystemSettingsDLCAddon 0xb0fd20646 (dlc_10). With the flag at +0x54 set its
                OnInstall (sub_141C270) clears Black Flag's body-loot ammo list and puts its own in: shells but no
                pistol bullets. Adds bullets (Black Flag's 3-10) and knives back -> Mods/FcLoot.
  shop(df)      a store datafile: Freedom Cry's shells and the knives after the last entry of every shop item group
                that uses the Rechargeables page (see make_shops.py).
"""
import struct
import forgelib as F

KNIFE = 0xafd4f6f3          # ESS KnifesObject (Black Flag), defined here
KNIFE_UI = 0x30FCBB0110      # new UIInventoryItem (ids stay < 0x40_0000_0000: ac4map ids.rs, the game keeps 6 bits of the upper half)
IDS = 0x30FCBB0100           # new embedded object ids (+0..+2 item, +0x11..+0x12 UI)
KNIFE_CAP = 10
KNIFE_PRICE = 30
KNIFE_NAME = 266843          # Oasis line of Black Flag's selector knife item (UIWheelItemTool 0x769adfb01)
KNIFE_TEX = 0x142e1f393      # ThrowingKnives_MapDesc (DataPC_extra)
ROPE = 0x329b20b6a           # ACGA_Rechargeable_Rope_Darts: item template
ROPE_UI = 0xae5ad44ee        # ACGA_UI_Reachargeable_RopeDart: UI template
ITEMS_AT = 0x569             # offset of its item list in that record
ESS = 0x6e1a3e32             # EconomicSystemSettings record in 0x800
PAGE = 0x78bae261c           # ACGA_UI_Page-Rechargeables_All
SHELLS = 0xaae329f30         # DLC_CN_Shotgun_bullet
SHELLS_UI = 0xb3c00f9e0      # DLC_CN_UI_Reachargeable_ShotgunBullet (FC UI addon 0xbf902c835, loaded by FcBlunderbuss)
SHELLS_B_UI = 0x30FCBB0130   # copy of that UI item in the bootstrap: FC's own is not in memory in Edward's campaign
BULLETS = 0x78bae260c        # ACGA_Reachargeable_Bullets
UISTR, ITEM_CLS, UI_CLS = 0x81a7045d, 0xc69075ab, 0xb200a026
Q = lambda v: struct.pack('<Q', v)

def _item(tpl):
    b = bytearray(tpl.body)
    assert len(b) == 91 and b[1:9] == Q(ROPE) and struct.unpack_from('<I', b, 21)[0] == 75 and b[25] == 3
    assert [struct.unpack_from('<QI', b, o) for o in (26, 46, 66)] == [(ROPE + 1, UISTR), (ROPE + 2, UISTR), (ROPE + 3, 0x09a23da0)]
    assert struct.unpack_from('<I', b, 78)[0] == 32, 'rope dart item differs'
    b[1:9] = Q(KNIFE); struct.pack_into('<I', b, 21, KNIFE_PRICE)
    for k, o in enumerate((26, 46, 66)): b[o:o + 8] = Q(IDS + k)
    struct.pack_into('<i', b, 38, KNIFE_NAME); struct.pack_into('<i', b, 58, -1)   # name, no description
    struct.pack_into('<I', b, 78, 8)                                               # Category 8
    return bytes(b)

def _ui(tpl):
    b = tpl.body
    name = 'Throwing Knives'.encode('utf-16le') + b'\0\0'
    assert len(b) == 101 and b[1:9] == Q(ROPE_UI) and b[13:22] == b'\0' + Q(ROPE), 'rope dart UI differs'
    assert b[22:34] == Q(ROPE_UI + 1) + struct.pack('<I', UISTR) and struct.unpack_from('<I', b, 38)[0] == 14
    d = 42 + 30; assert b[d:d + 12] == Q(ROPE_UI + 2) + struct.pack('<I', UISTR) and b[d + 16:d + 20] == b'\0\0\0\0'
    assert b[d + 20] == 0 and len(b) == d + 29
    out = (b[:1] + Q(KNIFE_UI) + b[9:13] + b'\0' + Q(KNIFE) +
           Q(IDS + 0x11) + struct.pack('<IiI', UISTR, KNIFE_NAME, 15) + name +
           Q(IDS + 0x12) + struct.pack('<IiI', UISTR, -1, 0) + b'\0' + Q(KNIFE_TEX))
    return out

def _clone(rec, rid, name, body):
    r = type(rec)(rid, rec.cls, name, rec.name_len_raw, rec.prefix, body, list(rec.extra)); return r

def knives(boot):
    assert boot.find(KNIFE) is None and boot.find(KNIFE_UI) is None
    assert not any(IDS <= r.id < IDS + 0x100 for r in boot.records)
    rope, rope_ui = boot.find(ROPE), boot.find(ROPE_UI)
    assert rope.cls == ITEM_CLS and rope_ui.cls == UI_CLS
    boot.records.append(_clone(rope, KNIFE, 'ACGA_Rechargeable_Throwing_Knives', _item(rope)))
    boot.records.append(_clone(rope_ui, KNIFE_UI, 'ACGA_UI_Rechargeable_Throwing_Knives', _ui(rope_ui)))
    # category 8 container, level 0 max
    e = boot.find(ESS); b = bytearray(e.body)
    cs = b.find(struct.pack('<II', 0x549cde97, 8)); assert cs > 0 and b.find(struct.pack('<II', 0x549cde97, 8), cs + 1) < 0
    lv = b.find(struct.pack('<I', 0x7f66dcb3), cs); nxt = b.find(struct.pack('<I', 0x549cde97), cs + 4)
    assert 0 < lv < nxt and struct.unpack_from('<II', b, lv + 4) == (0, 1) and b.find(struct.pack('<I', 0x7f66dcb3), lv + 1) > nxt
    struct.pack_into('<I', b, lv + 8, KNIFE_CAP)
    # The settings' item list (u32 count at ITEMS_AT - 4, then 01 00 <id>) holds a reference to every item of the game. The
    # knife was left out of it (2026-12-22): unloaded when a store asked for it, crash in sub_15C2750 (null + 0x18).
    n = struct.unpack_from('<I', b, ITEMS_AT - 4)[0]; end = ITEMS_AT + 10 * n
    assert n == 1334 and all(b[ITEMS_AT + 10 * i:ITEMS_AT + 10 * i + 2] == b'\x01\0' for i in range(n)), 'item list differs'
    b[end:end] = b'\x01\0' + Q(KNIFE); struct.pack_into('<I', b, ITEMS_AT - 4, n + 1); e.body = bytes(b)
    # inventory page: 5 entries of 01 00 <id>
    p = boot.find(PAGE); b = bytearray(p.body)
    assert struct.unpack_from('<I', b, 13)[0] == 5 and b[17:19] == b'\x01\0' and b[17 + 40:19 + 40] == b'\x01\0' and b[19 + 40:27 + 40] == Q(ROPE_UI)
    b[67:67] = b'\x01\0' + Q(SHELLS_B_UI) + b'\x01\0' + Q(KNIFE_UI); struct.pack_into('<I', b, 13, 7); p.body = bytes(b)

def shells_ui(boot, dlc_forge):
    """Copy the shells' UI item (name, picture; it still points at Freedom Cry's shells item) into the bootstrap, where the
    Rechargeables page holds it. Freedom Cry's own stays unloaded in Edward's campaign: "Unspecified name" in the store."""
    assert boot.find(SHELLS_B_UI) is None
    ui = F.Datafile(F.find_entry(dlc_forge, 0xbf902c837).read()).find(SHELLS_UI); u = bytearray(ui.body)
    assert u[1:9] == Q(SHELLS_UI) and u[13:22] == b'\0' + Q(SHELLS) and u[22:30] == Q(SHELLS_UI + 3)
    d = u.find(Q(SHELLS_UI + 4)); assert d > 30 and u.count(Q(SHELLS_UI + 4)) == 1
    u[1:9] = Q(SHELLS_B_UI); u[22:30] = Q(IDS + 0x31); u[d:d + 8] = Q(IDS + 0x32)
    boot.records.append(_clone(ui, SHELLS_B_UI, 'FC_UI_Shotgun_bullet_Store', bytes(u)))

def _reward(rid, item, lo, hi): return Q(rid) + struct.pack('<I', 0x5112f60b) + b'\0' + Q(item) + struct.pack('<II', lo, hi)

def loot(addon):
    """Body loot ammo list of Freedom Cry's economy addon: + pistol bullets 3-10, + throwing knives 1-3."""
    r = addon.records[0]; b = bytearray(r.body)
    assert r.id == 0xb0fd20646 and r.cls == 0xd9049cf5 and len(b) == 7290
    at = 0x1a66; assert b[at] == 1 and struct.unpack_from('<I', b, at + 1)[0] == 5, 'FC loot list differs'
    first = at + 5; end = first + 5 * 29
    items = [struct.unpack_from('<Q', b, first + 29 * k + 13)[0] for k in range(5)]
    assert items == [0x78bae2614, 0x78bae2610, 0xafd4f6f8, 0x329b20b6a, SHELLS], [hex(i) for i in items]
    b[end:end] = _reward(IDS + 0x20, BULLETS, 3, 10) + _reward(IDS + 0x21, KNIFE, 1, 3)
    struct.pack_into('<I', b, at + 1, 7); r.body = bytes(b)

SHOP_ITEM = 0xe0e2e1d1
def shop(rec, new_id):
    """Every ShopItemGroup of `rec` whose page is the Rechargeables page gets shells and knives (price multiplier 1).
    Entries are 36 bytes: 04 00, id, class, f32 PriceMultiplier, 00 item, 00 UIItemInfo. Returns groups changed."""
    b = bytearray(rec.body); G = struct.pack('<I', 0xfde32981); i = b.find(G); n = 0
    while i >= 0:
        cnt = struct.unpack_from('<I', b, i + 4)[0]; p = i + 8; have = []
        for _ in range(cnt):
            assert b[p:p + 2] == b'\x04\0' and b[p + 10:p + 14] == struct.pack('<I', SHOP_ITEM), hex(p)
            have.append(struct.unpack_from('<Q', b, p + 19)[0]); p += 36
        if b[p] == 0 and struct.unpack_from('<Q', b, p + 1)[0] == PAGE:
            add = b''
            for item, ui in ((SHELLS, SHELLS_UI), (KNIFE, KNIFE_UI)):
                if item in have: continue
                add += b'\x04\0' + Q(new_id()) + struct.pack('<If', SHOP_ITEM, 1.0) + b'\0' + Q(item) + b'\0' + Q(ui)
            if add:
                b[p:p] = add; struct.pack_into('<I', b, i + 4, cnt + len(add) // 36); n += 1
        i = b.find(G, i + 4)
    rec.body = bytes(b); return n
