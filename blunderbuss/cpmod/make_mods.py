"""Freedom Cry's blunderbuss for Black Flag's campaign, as data only (Community Patches ModPackages).

Builds three mod folders from the player's own install (no game data is shipped):
  Mods/FcBlunderbuss  Freedom Cry's content package (dlc_10, PackageID 10) set to Automatic with only the 10 addons the
                      blunderbuss needs: action kit, anim sets, sounds, economy (shells), gameplay settings, graph,
                      action map bank, UI, Code Noir core and Freedom Cry's text lines.
  Mods/FcWheel        Black Flag's weapon selector layout (UIWheelContext_Container in Game Bootstrap Settings) with the
                      blunderbuss item (tool 20) first in the left tool row and in the Tools wheel, named and iconed.
  Mods/FcIcon         Black Flag's HUD icon library "blud" with Freedom Cry's IconWeaponsDLC_Shotgun symbol and texture.
  Mods/FcLoot         Freedom Cry's body-loot ammo list with pistol bullets and throwing knives back (make_ammo.py).

Usage: py make_mods.py "<game folder>" [output folder, default: <game folder>]
Needs AC4BFSP 1.08 data with the Freedom Cry folder (dlc_10). Every edit checks the bytes it changes first.
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import forgelib as F
import make_ammo as A
AMMO = os.environ.get('FCBB_AMMO', '1') == '1'   # knives item/pouch/page (FcWheel) + FcLoot; 0 = the 2026-12-15 build

PKG = 0xea8b768f5          # ContentPackage "DLC_CN" (dlc_10/DataPC_10_dlc.forge)
BOOT = 0x800               # Game Bootstrap Settings (DataPC.forge)
WHEEL = 0x6d3d218bc        # UIWheelContext_Container record in it
BLUD = 0x17da5b25a         # HUD icon library "blud" (DataPC_extra.forge)
BLUDDLC = 0xae5994801      # Freedom Cry's icon library "bludDLC" (dlc_10)
BLUDDLC_TEX = (0xafa430f79, 0xafa430f7b)   # bludDLC_0_MapDesc, bludDLC_0_Map
ITEM = 0xa46240a02         # Black Flag's selector item for tool 20 (no icon or name in retail)
ADDONS = {0xb0fd20646, 0xb67969055, 0xabac2ea76, 0xb88538c66, 0xbc3da1485, 0xbf902c835, 0xb4ea6093b, 0xae5995b57,
          0x9e26d863f, 0x9bd3190ae}
OASIS_SHOTGUN = 40056300   # Freedom Cry's text line "Blunderbuss" (LocalizationDLCAddon)
GAMEFIX = 0x837            # "Game Fix" (DataPC.forge), holds the player's Human_ActionKit
KIT = 0x8099a              # Human_ActionKit (same id in Black Flag and Freedom Cry)
ADEWALE = 0x86ec9bbf7      # DLC_CN_CHR_P_Adewale (dlc_10), holds the blunderbuss action blocks
BLOCKS = (0xa58c76da9, 0x8c87b0afb, 0x8c87b10be, 0xc449c76f7, 0xf80eb66e4)   # Shotgun_QuickShot, Shotgun, Shotgun_Beam,
                                                                              # Shotgun_ComboCounter, ShootingHurtReactions

def wstr(s): return struct.pack('<I', len(s)) + s.encode('utf-16le') + b'\0\0'

def package(body):
    # 13-byte object header, PackageID, InstallMode, holder count, 40-byte holders, 11-byte tail
    n = struct.unpack_from('<I', body, 21)[0]
    assert struct.unpack_from('<I', body, 13)[0] == 10 and n == 48 and len(body) == 25 + 40 * n + 11, 'unexpected package'
    keep = [h for h in (body[25 + 40 * i:65 + 40 * i] for i in range(n)) if struct.unpack_from('<Q', h, 19)[0] in ADDONS]
    assert len(keep) == len(ADDONS)
    return body[:17] + struct.pack('<II', 0, len(keep)) + b''.join(keep) + body[25 + 40 * n:]

def wheel(body):
    b = bytearray(body); H = b'\0' + ITEM.to_bytes(8, 'little')
    def bump(o, expect):
        v = struct.unpack_from('<I', b, o)[0]; assert v == expect, 'selector layout differs (%#x)' % o; struct.pack_into('<I', b, o, v + 1)
    assert len(b) == 10418 and b[0x26fb:0x2703] == (0x769adfaef).to_bytes(8, 'little'), 'selector layout differs'
    b[0x26fa:0x26fa] = H; bump(0x26f6, 4)        # quick selector, left tool row: blunderbuss first
    b[0x2635:0x2635] = H; bump(0x257d, 20)       # Tools wheel slot: appended
    assert b[0x181e:0x1822] == b'\0\0\0\0' and b[0x17f9:0x1801] == b'\xff\xff\xff\xff\0\0\0\0', 'selector item differs'
    b[0x181e:0x1822] = wstr('IconWeaponsDLC_Shotgun')                                   # FlashIconName
    b[0x17f9:0x1801] = struct.pack('<i', OASIS_SHOTGUN) + wstr('blunderbuss')           # name: text line + fallback
    return bytes(b)

# --- Scaleform (GFX) movie inside a FireData record
def _bits(d, p):
    st = {'bit': p * 8}
    def u(n):
        v = 0
        for _ in range(n): v = (v << 1) | ((d[st['bit'] >> 3] >> (7 - (st['bit'] & 7))) & 1); st['bit'] += 1
        return v
    return u, lambda: (st['bit'] + 7) >> 3
def _skip_rect(d, p): u, end = _bits(d, p); n = u(5); u(4 * n); return end()
def _skip_matrix(d, p):
    u, end = _bits(d, p)
    if u(1): n = u(5); u(2 * n)
    if u(1): n = u(5); u(2 * n)
    n = u(5); u(2 * n); return end()
def _bitmap_fills(d):
    p = _skip_rect(d, 2); n = d[p]; p += 1; offs = []
    for _ in range(n):
        t = d[p]; p += 1
        if t == 0: p += 3
        elif 0x40 <= t <= 0x43: offs.append(p); p = _skip_matrix(d, p + 2)
        else: raise ValueError('fill type %#x' % t)
    return offs
def _tags(g, p, end):
    out = []
    while p < end:
        h = struct.unpack_from('<H', g, p)[0]; c, ln = h >> 6, h & 63; q = p + 2
        if ln == 63: ln = struct.unpack_from('<I', g, q)[0]; q += 4
        out.append((c, g[q:q + ln])); p = q + ln
        if c == 0: break
    return out
def _tag(c, d):  # DefineShape always with the long header (as the tested build)
    return struct.pack('<H', (c << 6) | len(d)) + d if len(d) < 63 and c != 2 else struct.pack('<HI', (c << 6) | 63, len(d)) + d
def _movie(body):
    i = body.find(b'UEF'); L = struct.unpack_from('<I', body, i + 4)[0]; g = body[i:i + L]
    return i, L, g, 8 + (5 + 4 * (g[8] >> 3) + 7) // 8 + 4
def _id(d): return struct.unpack_from('<H', d)[0]

def blud(body, dlc_body):
    bi, bL, bg, bp = _movie(body); di, dL, dg, dp = _movie(dlc_body)
    BT = _tags(bg, bp, bL); DT = _tags(dg, dp, dL)
    assert any(c == 56 and b'IconWeaponsDLC_Shotgun\0' in d for c, d in DT), 'bludDLC differs'
    base = max(_id(d) for c, d in BT if c in (2, 22, 32, 83, 39, 246) and len(d) >= 2) + 1
    IMG, SHP, SPR = base, base + 1, base + 2
    img = [d for c, d in DT if c == 246 and _id(d) == 1][0]
    shp = bytearray([d for c, d in DT if c == 2 and _id(d) == 8][0])
    spr = [d for c, d in DT if c == 39 and _id(d) == 9][0]
    img = struct.pack('<H', IMG) + img[2:]
    shp[0:2] = struct.pack('<H', SHP); offs = _bitmap_fills(shp)
    assert [struct.unpack_from('<H', shp, o)[0] for o in offs] == [0xffff, 1]; struct.pack_into('<H', shp, offs[1], IMG)
    inner = _tags(spr, 4, len(spr)); assert [c for c, _ in inner] == [26, 1, 0]
    po = bytearray(inner[0][1]); assert po[0] == 0x06 and struct.unpack_from('<H', po, 3)[0] == 8; struct.pack_into('<H', po, 3, SHP)
    spr = struct.pack('<HH', SPR, 1) + _tag(26, bytes(po)) + _tag(1, b'') + _tag(0, b'')
    add = _tag(246, img) + _tag(2, bytes(shp)) + _tag(39, spr) + _tag(56, struct.pack('<HH', 1, SPR) + b'IconWeaponsDLC_Shotgun\0')
    assert bg[-6:] == bytes.fromhex('400040000000'), 'blud movie end differs'
    ng = bytearray(bg[:-6] + add + bg[-6:]); struct.pack_into('<I', ng, 4, len(ng))
    tail = body[bi + bL:]   # NameCRC, FontDescriptors (0), TextureFiles (1 ref), 4 empty arrays
    assert tail[4:8] == b'\0\0\0\0' and struct.unpack_from('<I', tail, 8)[0] == 1 and tail[12:14] == b'\1\0', 'blud textures differ'
    tail = tail[:8] + struct.pack('<I', 2) + tail[12:22] + b'\1\0' + BLUDDLC_TEX[0].to_bytes(8, 'little') + tail[22:]
    return body[:bi - 4] + struct.pack('<I', len(ng)) + bytes(ng) + tail

def kit(gamefix, adewale):
    """Copy the blunderbuss action blocks (and the animations etc. they use that Game Fix lacks) from Adewale's datafile
    into Game Fix, and add the blocks to Human_ActionKit.ActionBlocks (u32 count at +0xD, then 10-byte refs 01 00 id)."""
    have = {r.id for r in gamefix.records}; src = {r.id: r for r in adewale.records}
    need = set(); q = list(BLOCKS)
    while q:
        rid = q.pop()
        if rid in need: continue
        need.add(rid); b = src[rid].body
        for o in range(13, len(b) - 7):
            v = struct.unpack_from('<Q', b, o)[0]
            if v in src and v not in have and v not in need: q.append(v)
    for r in adewale.records:
        if r.id in need: gamefix.records.append(r)
    k = gamefix.find(KIT); b = bytearray(k.body); n = struct.unpack_from('<I', b, 0xd)[0]
    assert n == 161 and all(b[0x11 + 10 * i] == 1 for i in range(n)), 'Human_ActionKit differs'
    end = 0x11 + 10 * n
    b[end:end] = b''.join(b'\1\0' + x.to_bytes(8, 'little') for x in BLOCKS); struct.pack_into('<I', b, 0xd, n + len(BLOCKS))
    k.body = bytes(b)
    return len(need)

PPM = 0x869cdd37            # PlayerProgressionManager_ACGA (Game Bootstrap Settings)
HIDDEN_BLADE = int(os.environ.get('FCBB_TRIGGER', '0x9f836382'), 16)   # ACGA_HiddenBlade (FCBB_TRIGGER: test only)
GUN = 0x93b4825aa           # DLC_CN_ACGA_WR_Shotgun_01 (Freedom Cry's blunderbuss item)
RULE_IDS = 0xFCBB000000     # new object ids for the copied rule

SHELLS = 0xaae329f30         # DLC_CN_Shotgun_bullet (container 77, rechargeable: shops restock it)
def _rule(b, trigger, item, base, qty=1):
    seg = bytearray(b[0x448:0x5a3])
    assert seg[0x7e:0x86] == (0x7815404f3).to_bytes(8, 'little') and seg[0x127:0x12f] == (0x781540e4c).to_bytes(8, 'little')
    assert seg[0x14e] == 0 and struct.unpack_from('<I', seg, 0xaa)[0] == 3, 'rule 0 differs'
    olds = [0x781540e5e] + list(range(0x781540e60, 0x781540e6c)) + [0x80ffefd46]
    offs = [0x2, 0x13, 0x25, 0x32, 0x3f, 0x4c, 0x60, 0x8e, 0xb2, 0xcc, 0xe4, 0x11a, 0x139, 0x109]
    for k, (old, o) in enumerate(zip(olds, offs)):
        assert struct.unpack_from('<Q', seg, o)[0] == old; struct.pack_into('<Q', seg, o, base + k)
    struct.pack_into('<Q', seg, 0x7e, trigger)            # condition: owns the trigger item
    struct.pack_into('<Q', seg, 0x127, item)              # action: gain the item
    seg[0x14e] = 1                                        # ShowTransactionOnHUD
    assert struct.unpack_from('<I', seg, 0x12f)[0] == 1; struct.pack_into('<I', seg, 0x12f, qty)   # Quantity
    return bytes(seg)

def pouch(b):
    """Give Edward's initial inventory specification (PlayerProgressionCharacterData of ProgressionCharacter 0x5fd638903,
    InventorySpecification 0x5fd63890c) a rechargeable container for category 77, the blunderbuss shells, at level 1
    (Freedom Cry's basic pouch, 8 shells). Elements are 37 bytes: 00, id, class, Category, Level, Count, 3 empty fields."""
    spec = 0x186ed
    assert struct.unpack_from('<QII', b, spec - 8) == (0x5fd63890c, 0xc3bfd283, 45), 'Edward inventory spec differs'
    tpl_at = 0x18fca; tpl = bytearray(b[tpl_at:tpl_at + 37])
    assert tpl[9:13] == b'\x86\x38\xce\x08' and struct.unpack_from('<III', tpl, 13) == (65, 0, 0), 'container template differs'
    struct.pack_into('<Q', tpl, 1, RULE_IDS + 64); struct.pack_into('<III', tpl, 13, 77, 1, 0)
    end = 0x1905e; assert b[end - 37:end - 33] == b'\x00\x0a\x33\x55' and struct.unpack_from('<I', b, end - 24)[0] == 38
    b[end:end] = tpl; struct.pack_into('<I', b, spec + 4, 46)

POUCH = 0xaae32a46e          # DLC_CN_Upgrade_ShotgunBullet_Pouch_Basic (shell pouch level 1, 8 shells)
POUCH_RULE = os.environ.get('FCBB_POUCH', '0') == '1'

def grant(body):
    """Add a world upgrade rule to the player progression manager: once the player owns the hidden blade, gain the
    blunderbuss (ActionQuestItem, shown on the HUD). Built from Black Flag's own rule 0 (owns British cutlass primary ->
    gain the secondary), with its 14 object ids replaced."""
    b = bytearray(body); lst = 0x438
    assert struct.unpack_from('<QII', b, lst) == (0xdde1f3c1, 0xc91a350d, 178), 'progression rules differ'
    pouch(b)                                              # after the rules' offset (0x186ed > 0x10eaa): first
    add = _rule(b, HIDDEN_BLADE, GUN, RULE_IDS) + _rule(b, HIDDEN_BLADE, SHELLS, RULE_IDS + 32, 8)
    n = 180
    if POUCH_RULE: add += _rule(b, HIDDEN_BLADE, POUCH, RULE_IDS + 96); n += 1
    end = 0x10eaa; b[end:end] = add; struct.pack_into('<I', b, lst + 12, n)
    return bytes(b)

WEAPON_ADDON = 0x1aee0d81   # CHR_Weapon_AddOn (Game Bootstrap Settings): build table of weapon add-on skeletons; Edward's
                            # entity builders select its row 9
SHOTGUN_SKEL = 0x89b9b06be  # DLC_CN_Addon_CHR_W_Shotgun: add-on skeleton with Adewale's back bone 0xCD3BF5DF (+ ball joint data)
COL_ID = 0x1f               # Freedom Cry's own table uses column 0x1e for this skeleton; Black Flag's 0x1e is taken
def holster(boot, adewale):
    """Give Edward the blunderbuss back bone the way Freedom Cry gives Adewale his: add the FC shotgun add-on skeleton to
    Black Flag's weapon add-on table (a new Skeleton column, and an entry for it in row 9), and copy the skeleton in."""
    src = {r.id: r for r in adewale.records}
    for rid in (SHOTGUN_SKEL, 0xce89da6b3):
        assert boot.find(rid) is None; boot.records.append(src[rid])
    t = boot.find(WEAPON_ADDON); b = bytearray(t.body)
    assert struct.unpack_from('<I', b, 0x11)[0] == 15, 'weapon add-on table differs'
    col = b'\x08\x96\x83\x36'; cs = [i for i in range(len(b) - 3) if b[i:i + 4] == col][:15]
    stride = cs[1] - cs[0]; assert stride == 0x59 and all(c2 - c1 == stride for c1, c2 in zip(cs, cs[1:]))
    tpl = bytearray(b[cs[13] - 9:cs[13] - 9 + stride])   # column 0x1d, a Skeleton column
    assert tpl[0x23] == 0x1d and tpl[0x44:0x48] == b'\x7c\xcb\xae\x24'
    struct.pack_into("<Q", tpl, 1, RULE_IDS + 48); tpl[0x23] = COL_ID
    rows = [i for i in range(len(b) - 3) if b[i:i + 4] == b'\xd6\x28\x8b\x34']
    assert len(rows) == 29; r9 = rows[9]; seg_end = rows[10] - 8
    p = b.find(b'\x45\x53\xbd\x11', r9); nt = struct.unpack_from('<I', b, p + 4)[0]; q = p + 16 + 16 * nt
    nd = struct.unpack_from('<I', b, q - 4)[0]; assert nd == 9 and q + 26 * nd == seg_end, ('row 9 differs', nd)
    assert all(b[q + 26 * k + 4:q + 26 * k + 16] in (b'\x7c\xcb\xae\x24' + bytes.fromhex('00001c0000000000'), b'\x63\xbe\xec\x22' + bytes.fromhex('00001c0000000000'), b'\x29\x70\x5e\x81' + bytes.fromhex('00001c0000000000')) for k in range(nd))
    ent = struct.pack('<II', COL_ID, 0x24aecb7c) + bytes.fromhex('00001c0000000000') + b'\x01\x00' + SHOTGUN_SKEL.to_bytes(8, 'little')
    e = q + 26 * nd
    b[e:e] = ent; struct.pack_into('<I', b, q - 4, nd + 1)                   # row 9 entry (insert before the column, later offset)
    c_end = cs[14] - 9 + stride; b[c_end:c_end] = tpl; struct.pack_into('<I', b, 0x11, 16)
    t.body = bytes(b)

GUN_DF = 0x8c8abba6d        # DLC_CN_CHR_W_P_Shotgun_Basic (dlc_10): the blunderbuss entity, with its WeaponSoundSet
SOUNDSET = 0xf90f8a78b      # DLC_CN_WeaponSoundSet_Gun_Shotgun: every SoundEvent is empty in the DLC copy
# (field, ShortID offset, MaxDistance offset, event, range): FC's own fire and reload events, all in BF's sounds_sfx.pck
# Fire: Black Flag's pistol blast E66573C8 by default. FC's own 26976680 (FCBB_FIRE=26976680) plays its blast layer ~16 dB
# under BF's pistol (Wwise layer 01C40F5A at -6 dB in sounds_sfx.pck), which only a bank edit or a hook can raise.
FIRE_EVENT = int(os.environ.get('FCBB_FIRE', 'E66573C8'), 16)
SOUNDS = [('SoundFire', 0x1cc5, 0x1ccd, FIRE_EVENT, 50.0), ('SoundReloadA', 0x1d01, 0x1d09, 0x0042224C, 12.0),
          ('SoundReloadB', 0x1d3d, 0x1d45, 0x0042224F, 12.0), ('SoundReloadC', 0x1d79, 0x1d81, 0x0042224E, 12.0)]
def sound(body):
    """Fill the blunderbuss sound set's fire and reload events (offsets from the reflection decode of this record)."""
    b = bytearray(body); assert len(b) == 7737, 'sound set differs'
    for name, o, r, ev, rng in SOUNDS:
        assert struct.unpack_from('<I', b, o)[0] == 0 and struct.unpack_from('<f', b, r)[0] == 0.0, name
        struct.pack_into('<I', b, o, ev); struct.pack_into('<f', b, r, rng)
    return bytes(b)

MAP_CONTEXT, MAP_NEW = 0x2c0a868a6, (0x2c20b3e012, 0x2c20b3e014)
def mapcreator(game, boot):
    """Mods/MapCreatorMap (the map editor's pack) also replaces Game Bootstrap Settings, and Community Patches loads one
    whole datafile per id (equal rank: the first folder found wins). Carry its three records here: MapContext (one more
    tile table and world info) and the two new ones. Read only; nothing when that pack is not installed."""
    f = os.path.join(game, 'Mods', 'MapCreatorMap', 'DataPC_MapCreatorMap.forge')
    if not os.path.exists(f): return
    m = F.Datafile(F.find_entry(f, BOOT).read())
    retail = F.Datafile(F.find_entry(os.path.join(game, 'DataPC.forge'), BOOT).read())
    assert boot.find(MAP_CONTEXT).body == retail.find(MAP_CONTEXT).body, 'MapContext already changed here'
    assert m.prefetch == boot.prefetch, 'map pack prefetch differs'
    i = next(k for k, r in enumerate(boot.records) if r.id == MAP_CONTEXT); boot.records[i] = m.find(MAP_CONTEXT)
    for rid in MAP_NEW:
        assert boot.find(rid) is None and m.find(rid) is not None; boot.records.append(m.find(rid))

def preset(game, boot):
    """Mods/CombatPreset (the combat presets, data) ships three Game Bootstrap Settings records as their own files:
    FightSettings, 0xbc7 and 0x16bc5031. A pack that replaces the whole bootstrap (this one) hides them, so carry
    them here. Read only; nothing when that pack is not installed. FCBB_PRESET=<forge> picks another preset file."""
    f = os.environ.get('FCBB_PRESET') or os.path.join(game, 'Mods', 'CombatPreset', 'DataPC_CombatPreset.forge')
    if not os.path.exists(f): return
    retail = F.Datafile(F.find_entry(os.path.join(game, 'DataPC.forge'), BOOT).read())
    have = {e.id for e in F.forge_entries(f)}
    for rid in (0xe4e9a528, 0xbc7, 0x16bc5031):
        if rid not in have: continue
        p = F.Datafile(F.find_entry(f, rid).read()).records[0]
        i = next(k for k, r in enumerate(boot.records) if r.id == rid)
        assert boot.records[i].body == retail.find(rid).body, 'record %x already changed here' % rid
        assert (p.cls, p.name, len(p.body)) == (boot.records[i].cls, boot.records[i].name, len(boot.records[i].body))
        boot.records[i].body = p.body

def build(game, out):
    dlc = os.path.join(game, 'dlc_10', 'DataPC_10_dlc.forge')
    made = []
    def one(name, entry, df):
        stored = df.serialize(); assert F.Datafile(stored).records[0].body == df.records[0].body
        p = os.path.join(out, 'Mods', name, 'DataPC_%s.forge' % name)
        F.write_forge(p, game, [(entry.id, entry.cls, entry.name, stored)]); made.append(p)
    e = F.find_entry(dlc, PKG); d = F.Datafile(e.read()); d.records[0].body = package(d.records[0].body); one('FcBlunderbuss', e, d)
    e = F.find_entry(os.path.join(game, 'DataPC.forge'), BOOT); d = F.Datafile(e.read())
    r = d.find(WHEEL); r.body = wheel(r.body)
    assert not any(RULE_IDS <= x.id < RULE_IDS + 128 for x in d.records)
    r = d.find(PPM); r.body = grant(r.body)
    holster(d, F.Datafile(F.find_entry(dlc, ADEWALE).read()))
    if AMMO: A.knives(d); A.shells_ui(d, dlc)
    mapcreator(game, d)
    preset(game, d)
    one('FcWheel', e, d)
    if AMMO:
        e = F.find_entry(dlc, 0xb0fd20646); d = F.Datafile(e.read()); A.loot(d); one('FcLoot', e, d)
    e = F.find_entry(dlc, GUN_DF); d = F.Datafile(e.read()); r = d.find(SOUNDSET); r.body = sound(r.body); one('FcSound', e, d)
    e = F.find_entry(os.path.join(game, 'DataPC_extra.forge'), BLUD); d = F.Datafile(e.read())
    src = F.Datafile(F.find_entry(dlc, BLUDDLC).read())
    d.records[0].body = blud(d.records[0].body, src.records[0].body)
    for rid in BLUDDLC_TEX:
        assert d.find(rid) is None; d.records.append(src.find(rid))
    one('FcIcon', e, d)
    e = F.find_entry(os.path.join(game, 'DataPC.forge'), GAMEFIX); d = F.Datafile(e.read())
    kit(d, F.Datafile(F.find_entry(dlc, ADEWALE).read())); one('FcKit', e, d)
    return made

if __name__ == '__main__':
    if len(sys.argv) < 2: sys.exit(__doc__)
    for p in build(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else sys.argv[1]): print(p, os.path.getsize(p))
