@echo off
rem Builds CrouchPad.dll (x86, v143) from D:\AC4-STEALTH\src. Never copies anything into a game folder.
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul
msbuild "%~dp0src\source\Modules\CrouchPad\CrouchPad.vcxproj" /nologo /v:m /m:4 /p:Configuration=Release /p:Platform=Win32 /p:PlatformToolset=v143 /p:SolutionDir="%~dp0src\\"
