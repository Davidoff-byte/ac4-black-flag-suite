# make_wheel.py: Black Flag's weapon selector layout (UIWheelContext_Container 0x6d3d218bc in Game Bootstrap Settings 0x800)
# with the blunderbuss (tool value 20, item 0xa46240a02) given an icon/name and added to the selector rows.
# Input: local/bfwheel.txt (bbdump of that record, retail; not committed). Offsets from dec.py TRACE of the retail body.
import sys,struct; sys.path.insert(0,'tools'); import gbs
b=bytearray(gbs.load('local/bfwheel.txt')[0]['body'])
ITEM=0xa46240a02; H=b'\x00'+ITEM.to_bytes(8,'little')
def wstr(s): return struct.pack('<I',len(s))+s.encode('utf-16le')+b'\0\0' if s else struct.pack('<I',0)
def count(o,expect): n=struct.unpack_from('<I',b,o)[0]; assert n==expect,(hex(o),n); struct.pack_into('<I',b,o,n+1)
# edits from the end backwards so earlier offsets stay valid
assert b[0x26fa:0x26fb]==b'\0' and b[0x26fb:0x2703]==(0x769adfaef).to_bytes(8,'little')
b[0x26fa:0x26fa]=H; count(0x26f6,4)                     # quick selector, left tool row: blunderbuss first (as Freedom Cry)
b[0x2635:0x2635]=H; count(0x257d,20)                    # "Tools" wheel slot: append
assert b[0x181e:0x1822]==b'\0\0\0\0'
ICON=sys.argv[3] if len(sys.argv)>3 else 'IconWeapons_Musket'
b[0x181e:0x1822]=wstr(ICON)                             # FlashIconName (IconWeaponsDLC_Shotgun needs the FcIcon blud, make_blud.py)
assert b[0x17f9:0x1801]==b'\xff\xff\xff\xff\0\0\0\0'
OASIS=int(sys.argv[2]) if len(sys.argv)>2 else -1
b[0x17f9:0x1801]=struct.pack('<i',OASIS)+wstr(sys.argv[1] if len(sys.argv)>1 else 'blunderbuss')  # name: Oasis line (-1 = none) + temp text
open('out/hookfree/bfwheel_body.bin','wb').write(b); print('body',len(b))
