# Offline compile check of composite.hlsl for every variant x mode x format, with Windows d3dcompiler_47.
import ctypes,sys,itertools
dc=ctypes.WinDLL('d3dcompiler_47')
class M(ctypes.Structure): _fields_=[('n',ctypes.c_char_p),('d',ctypes.c_char_p)]
src=open(sys.argv[1],'rb').read()
base=dict(TM_Exposure='0.0',TM_WhitePoint='6.0',TM_Contrast='1.0',TM_Saturation='1.0',TM_LutMix='0.0',TM_ColourMix='1.0',TM_Gamma='2.2')
bad=0
post=dict(TM_PostOn='1',TM_BloomOn='1',TM_Bloom='1.5',TM_Sharpen='0.5',TM_Vignette='0.3',TM_Temperature='0.2',TM_Tint='-0.1',TM_Vibrance='0.3',TM_Lift='0.02',TM_Gain='1.1')
for comb,mode,fb,srgb,pp in itertools.product('01','0123','01','01','01'):
  defs=dict(base,HAS_COMBINE=comb,TM_Mode=mode,TM_FBFLOAT=fb,TM_OUTSRGB=srgb)
  if pp=='1': defs.update(post)
  arr=(M*(len(defs)+1))(*[M(k.encode(),v.encode()) for k,v in defs.items()],M(None,None))
  code=ctypes.c_void_p(); err=ctypes.c_void_p()
  hr=dc.D3DCompile(src,len(src),b'composite.hlsl',arr,None,b'main',b'ps_5_0',1<<15,0,ctypes.byref(code),ctypes.byref(err))
  if hr:
    bad+=1
    vt=ctypes.cast(err,ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents
    p=ctypes.WINFUNCTYPE(ctypes.c_void_p,ctypes.c_void_p)(vt[3])(err); n=ctypes.WINFUNCTYPE(ctypes.c_size_t,ctypes.c_void_p)(vt[4])(err)
    print(defs['HAS_COMBINE'],mode,fb,srgb,ctypes.string_at(p,n).decode()[:600])
print('variants',2*4*2*2*2,'failed',bad)
