@echo off
rem Builds ZZ_AC4Mods.dll (Community Patches module: loads plugins\*.asi, "AC4 Mods" pages in the Insert window).
rem x86, static CRT. Needs Kamzik's repo, built (Release|x86), for API.h, its ImGui headers and CommunityPatches.lib:
rem set CPREPO to override the default path. Uses VS 2026 Build Tools (v145, as his repo) when installed, else VS 2022.
setlocal
if "%CPREPO%"=="" set CPREPO=D:\AC4-RE\refs\AC4BFCommunityPatches
set VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars32.bat
if not exist "%VCVARS%" set VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat
call "%VCVARS%" >nul || exit /b 1
if not exist "%CPREPO%\obj\Release\Core\CommunityPatches.lib" ( echo build Community Patches Release^|x86 first: %CPREPO%\obj\Release\Core\CommunityPatches.lib is missing & exit /b 1 )
cd /d "%~dp0"
if not exist out mkdir out
cl /nologo /O2 /MT /EHsc /std:c++20 /W4 /LD /D "IMGUI_API=__declspec(dllimport)" /I "%CPREPO%\include\CommunityPatches" /I "%CPREPO%\external\imgui" ZZ_AC4Mods.cpp /Fo:out\ /Fe:out\ZZ_AC4Mods.dll /link /NOLOGO user32.lib "%CPREPO%\obj\Release\Core\CommunityPatches.lib" || exit /b 1
echo built out\ZZ_AC4Mods.dll
