# Disassemble embedded DXBC shaders from AC4BFSP.exe by VA using Windows d3dcompiler_47.
import ctypes,struct,sys,os
EXE=r"D:/SteamLibrary/steamapps/common/Assassin's Creed IV Black Flag/AC4BFSP.exe"
d=open(EXE,'rb').read()
pe=struct.unpack_from('<I',d,0x3c)[0]; ns=struct.unpack_from('<H',d,pe+6)[0]; osz=struct.unpack_from('<H',d,pe+20)[0]; so=pe+24+osz
secs=[(struct.unpack_from('<I',d,so+40*i+20)[0],struct.unpack_from('<I',d,so+40*i+16)[0],struct.unpack_from('<I',d,so+40*i+12)[0]) for i in range(ns)]
def off(v):
  for ro,rs,s in secs:
    if s<=v-0x400000<s+rs: return v-0x400000-s+ro
dc=ctypes.WinDLL('d3dcompiler_47')
class Blob(ctypes.Structure): pass
def dis(va):
  o=off(va); size=struct.unpack_from('<I',d,o+24)[0]; b=d[o:o+size]
  out=ctypes.c_void_p()
  hr=dc.D3DDisassemble(b,len(b),0,None,ctypes.byref(out))
  if hr: return f'hr={hr:#x}'
  vt=ctypes.cast(out,ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents
  getp=ctypes.WINFUNCTYPE(ctypes.c_void_p,ctypes.c_void_p)(vt[3]); gets=ctypes.WINFUNCTYPE(ctypes.c_size_t,ctypes.c_void_p)(vt[4])
  return ctypes.string_at(getp(out),gets(out)).decode('latin1')
if __name__=='__main__':
  for a in sys.argv[1:]:
    t=dis(int(a,16)); open(os.path.join(os.path.dirname(__file__),'..','data','dis_%s.txt'%a),'w').write(t); print(a,len(t.splitlines()),'lines')
