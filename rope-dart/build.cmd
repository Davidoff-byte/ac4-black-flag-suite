@echo off
rem Builds AC4Rope.asi (32-bit, /MT) into D:\AC4-ROPE\build\
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cd /d "%~dp0"
set IMGUI=%~dp0..\graphics\third_party\imgui
if not exist build\obj mkdir build\obj
cl /nologo /O2 /MT /EHa /LD /std:c++17 /W3 /DNDEBUG /D_CRT_SECURE_NO_WARNINGS /Fobuild\obj\ /I "%IMGUI%" src\rope.cpp src\rope_hud.cpp "%IMGUI%\imgui.cpp" "%IMGUI%\imgui_draw.cpp" "%IMGUI%\imgui_tables.cpp" "%IMGUI%\imgui_widgets.cpp" "%IMGUI%\backends\imgui_impl_dx11.cpp" /Febuild\AC4Rope.asi /link /NOLOGO user32.lib kernel32.lib d3d11.lib dxgi.lib || exit /b 1
echo built %~dp0build\AC4Rope.asi
