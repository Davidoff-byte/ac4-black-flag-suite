# start : run the test copy on a desktop of its own, so it can't be seen, take focus or get real input. Prints its pid.
# mute <pid> : mute only that process's sound (waits up to 90 s for it to open one).
param([string]$what,[int]$procId)
Add-Type @'
using System;using System.Runtime.InteropServices;using System.Text;
public static class H{
[StructLayout(LayoutKind.Sequential,CharSet=CharSet.Unicode)]struct SI{public int cb;public string r,desk,title;public int x,y,w,h,cx,cy,fill,flags;public short show,r2;public IntPtr r3,i,o,e;}
[StructLayout(LayoutKind.Sequential)]struct PI{public IntPtr p,t;public int pid,tid;}
[DllImport("user32.dll",CharSet=CharSet.Unicode,SetLastError=true)]static extern IntPtr CreateDesktopW(string n,IntPtr a,IntPtr b,int f,uint acc,IntPtr s);
[DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]static extern bool CreateProcessW(string app,StringBuilder cmd,IntPtr a,IntPtr b,bool inh,uint fl,IntPtr env,string dir,ref SI s,out PI p);
public static int Start(string exe,string dir){
 IntPtr d=CreateDesktopW("ac4alc",IntPtr.Zero,IntPtr.Zero,0,0x10000000,IntPtr.Zero); if(d==IntPtr.Zero)return -Marshal.GetLastWin32Error();
 SI s=new SI();s.cb=Marshal.SizeOf(typeof(SI));s.desk="WinSta0\\ac4alc";PI p;
 if(!CreateProcessW(exe,new StringBuilder("\""+exe+"\""),IntPtr.Zero,IntPtr.Zero,false,0x4000,IntPtr.Zero,dir,ref s,out p))return -Marshal.GetLastWin32Error();
 System.Threading.Thread.Sleep(6000);return p.pid;}   // keeps the desktop open until the game has its own hold on it
[ComImport,Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")]class Enu{}
[ComImport,Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]interface IEnu{int a(int f,int m,out IntPtr c);int Def(int f,int r,out IDev d);}
[ComImport,Guid("D666063F-1587-4E43-81F1-B948E807363F"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]interface IDev{int Activate(ref Guid g,int c,IntPtr p,[MarshalAs(UnmanagedType.IUnknown)]out object o);}
[ComImport,Guid("77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]interface IMgr{int a(IntPtr g,int f,out IntPtr o);int b(IntPtr g,int f,out IntPtr o);int Sess(out ISE e);}
[ComImport,Guid("E2F5BB11-0570-40CA-ACDD-3AA01277DEE8"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]interface ISE{int Count(out int n);int Get(int i,[MarshalAs(UnmanagedType.IUnknown)]out object s);}
[ComImport,Guid("BFB7FF88-7239-4FC9-8FA2-07C950BE9C6D"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]interface ISC{int a(out int s);int b(out IntPtr s);int c(IntPtr s,IntPtr g);int d(out IntPtr s);int e(IntPtr s,IntPtr g);int f(out Guid g);int g(IntPtr a,IntPtr b);int h(IntPtr n);int i(IntPtr n);int j(out IntPtr s);int k(out IntPtr s);int Pid(out int p);}
[ComImport,Guid("87CE5498-68D6-44E5-9215-6DA47EF883D8"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]interface IVol{int a(float v,IntPtr g);int b(out float v);int Mute(bool m,IntPtr g);int IsMute(out bool m);}
public static int Mute(int pid){int k=0;IDev d;((IEnu)new Enu()).Def(0,1,out d);Guid g=new Guid("77AA99A0-1BD6-484F-8BC7-2C654C9A9B6F");object o;d.Activate(ref g,23,IntPtr.Zero,out o);ISE e;((IMgr)o).Sess(out e);int n;e.Count(out n);
 for(int i=0;i<n;i++){object s;e.Get(i,out s);int p;((ISC)s).Pid(out p);if(p==pid){((IVol)s).Mute(true,IntPtr.Zero);bool m;((IVol)s).IsMute(out m);if(m)k++;}}return k;}
}
'@
if($what -eq 'start'){ if(Get-Process AC4BFSP -EA SilentlyContinue){exit 1} # any AC4 copy running: refuse (one test copy at a time)
  Remove-Item 'D:\AC4-ALC\game\CommunityPatches\CommunityPatches.log' -EA SilentlyContinue; $env:AC4_GAME_DIR='D:\AC4-ALC\game'
  [H]::Start('D:\AC4-ALC\game\AC4BFSP.exe','D:\AC4-ALC\game') }
else { for($i=0;$i -lt 180;$i++){ $k=[H]::Mute($procId); if($k){"muted $k after $($i/2)s";break}; Start-Sleep -Milliseconds 500 } }
