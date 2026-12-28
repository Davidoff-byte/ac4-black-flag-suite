@echo off
rem Builds AC4Healing.asi (x86). "build.bat deploy" also copies it into the TEST copy D:\AC4-HEAL\game\plugins (never AC4-MAIN).
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul
cd /d "%~dp0"
if not exist out mkdir out
set IMGUI=%~dp0..\graphics\third_party\imgui
cl /nologo /O2 /MT /EHa /W3 /LD /I "%IMGUI%" src\ac4healing.cpp src\hud.cpp "%IMGUI%\imgui.cpp" "%IMGUI%\imgui_draw.cpp" "%IMGUI%\imgui_tables.cpp" "%IMGUI%\imgui_widgets.cpp" "%IMGUI%\backends\imgui_impl_dx11.cpp" /Fo:out\ /Fe:out\AC4Healing.asi /link user32.lib kernel32.lib d3d11.lib dxgi.lib || exit /b 1
if not "%1"=="deploy" exit /b 0
set DST=D:\AC4-HEAL\game\plugins
copy /y out\AC4Healing.asi "%DST%\" >nul || exit /b 1
copy /y src\AC4Healing_props.txt "%DST%\" >nul
if not exist "%DST%\AC4Healing.ini" copy /y src\AC4Healing.ini "%DST%\" >nul
echo deployed to %DST%
