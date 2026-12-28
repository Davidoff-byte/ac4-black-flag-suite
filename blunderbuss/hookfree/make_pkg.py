# Build the trimmed Freedom Cry content package body (route B, 2026-12-15).
# Input: local/cp10.txt (bbdump of dlc_10/DataPC_10_dlc.forge entry 0xea8b768f5, retail; not committed).
# Body: 13-byte object header, PackageID u32 (+13), InstallMode u32 (+17), holder count u32 (+21),
# 40-byte embedded ContentAddonHolders, 11-byte tail (World handle, CompleteWorld, AffectsSaveGames = 0).
# Output: out/hookfree/pkg10_trim.bin = InstallMode 0 (Automatic) + only the 9 holders the blunderbuss needs.
# Then: PATCH_FORGE=<game>/dlc_10/DataPC_10_dlc.forge ac4outfit setbody ea8b768f5 ea8b768f5 pkg10_trim.bin FcBlunderbuss <root>
import struct
t=open('local/cp10.txt').read().split('\n')
b=bytes.fromhex(''.join(l.split(':',1)[1].strip() for l in t if l.startswith('  0')))
mine={0xb0fd20646,0xb67969055,0xabac2ea76,0xb88538c66,0xbc3da1485,0xbf902c835,0xb4ea6093b,0xae5995b57,0x9e26d863f,0x9bd3190ae}  # + LocalizationDLCAddon (FC text lines, Additive)
n=struct.unpack_from('<I',b,21)[0]; assert n==48 and len(b)==25+40*n+11
keep=[h for h in (b[25+40*i:65+40*i] for i in range(n)) if struct.unpack_from('<Q',h,19)[0] in mine]
assert len(keep)==len(mine)
open('out/hookfree/pkg10_trim.bin','wb').write(b[:17]+struct.pack('<II',0,len(keep))+b''.join(keep)+b[25+40*n:])
