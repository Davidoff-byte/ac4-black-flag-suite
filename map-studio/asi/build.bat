@echo off
rem Builds AC4MapCreator.asi (x86) into asi\out.
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul
cd /d "%~dp0"
if not exist out mkdir out
set IMGUI=third_party\imgui\imgui.cpp third_party\imgui\imgui_draw.cpp third_party\imgui\imgui_tables.cpp third_party\imgui\imgui_widgets.cpp third_party\imgui\backends\imgui_impl_dx11.cpp
cl /nologo /std:c++17 /O2 /MT /EHsc /W3 /LD /Ithird_party\imgui ac4mapcreator.cpp overlay.cpp %IMGUI% /Fo:out\ /Fe:out\AC4MapCreator.asi /link user32.lib kernel32.lib d3d11.lib d3dcompiler.lib psapi.lib || exit /b 1
