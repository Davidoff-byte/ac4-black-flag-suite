@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul 2>&1
cd /d "%~dp0.."
if not exist out\t mkdir out\t
cl /nologo /Od /Zi /MTd /EHsc /DAC4GFX_TEST /Ithird_party\imgui tools\test_overlay.cpp src\overlay.cpp third_party\imgui\imgui.cpp third_party\imgui\imgui_draw.cpp third_party\imgui\imgui_tables.cpp third_party\imgui\imgui_widgets.cpp third_party\imgui\backends\imgui_impl_dx11.cpp /Fo:out\t\ /Fe:out\test_overlay.exe /link user32.lib kernel32.lib d3dcompiler.lib dxguid.lib >out\t\build.txt || (type out\t\build.txt & exit /b 1)
out\test_overlay.exe
