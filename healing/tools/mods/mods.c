#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
int main(int c,char**v){DWORD pid=atoi(v[1]);unsigned a=strtoul(v[2],0,16);HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid);MODULEENTRY32 m={sizeof m};
for(BOOL ok=Module32First(s,&m);ok;ok=Module32Next(s,&m)){unsigned b=(unsigned)(size_t)m.modBaseAddr;if(a>=b&&a<b+m.modBaseSize||strstr(m.szModule,"dxgi")||strstr(m.szModule,"d3d11")||strstr(m.szModule,"verlay")||strstr(m.szModule,"Luma"))printf("%08X %08X %s\n",b,m.modBaseSize,m.szModule);}}
